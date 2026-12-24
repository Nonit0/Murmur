// Speech recognition on one worker thread, with whisper.cpp or its Parakeet engine.
#include "murmur_host.h"
#include <ggml-backend.h>
#include <parakeet.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#include <whisper.h>

enum { ENGINE_WHISPER = 0, ENGINE_PARAKEET = 1 };

struct gpu {
	ggml_backend_dev_t dev;
	char id[256], name[256];
};

static struct {
	pthread_t thread;
	bool started;
	pthread_mutex_t lock;
	pthread_cond_t cond;
	// requests, guarded by lock
	bool want_load, want_run, want_unload;
	char path[1024];
	char preference[256];
	int32_t request;
	int engine;
	float *pcm;
	int pcm_len, job;
	char prompt[2048], lang[16];
	// results, guarded by lock
	char *text;
	atomic_bool abort;
	// Immutable after the worker publishes MM_EV_GPUS.
	struct gpu *gpus;
	int gpu_count;
	// owned by the worker
	struct whisper_context *w;
	struct parakeet_context *p;
	char loaded[1024];
	char loaded_preference[256];
	int active_gpu;
} s = {.lock = PTHREAD_MUTEX_INITIALIZER, .cond = PTHREAD_COND_INITIALIZER};

static int64_t now_ms(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void lib_log(enum ggml_log_level level, const char *text, void *user) {
	(void)user;
	size_t n = strlen(text);
	while (n && text[n - 1] == '\n') n--;
	if (!n) return;
	if (level == GGML_LOG_LEVEL_ERROR) mm_log("engine: %.*s", (int)n, text);
	else mm_debug("engine: %.*s", (int)n, text);
}

static bool should_abort(void *user) {
	(void)user;
	return atomic_load(&s.abort);
}

// The engines count only GPUs, in ggml order. CUDA and nvidia-smi can disagree on that order.
static void discover_gpus(void) {
	size_t count = ggml_backend_dev_count();
	s.gpus = calloc(count, sizeof *s.gpus);
	for (size_t i = 0; s.gpus && i < count; i++) {
		ggml_backend_dev_t dev = ggml_backend_dev_get(i);
		enum ggml_backend_dev_type type = ggml_backend_dev_type(dev);
		if (type != GGML_BACKEND_DEVICE_TYPE_GPU && type != GGML_BACKEND_DEVICE_TYPE_IGPU) continue;
		struct ggml_backend_dev_props props = {0};
		ggml_backend_dev_get_props(dev, &props);
		struct gpu *gpu = &s.gpus[s.gpu_count++];
		gpu->dev = dev;
		snprintf(gpu->name, sizeof gpu->name, "%s", props.description ? props.description : props.name);
		if (props.device_id && *props.device_id)
			snprintf(gpu->id, sizeof gpu->id, "%s", props.device_id);
		else
			snprintf(gpu->id, sizeof gpu->id, "%s:%s", props.name, gpu->name);
	}
	mm_push(MM_EV_GPUS, s.gpu_count, 0, 0, 0);
}

int32_t murmur_speech_gpu(int32_t index, int32_t id, uint8_t *out, size_t cap) {
	if (index < 0 || index >= s.gpu_count) return 0;
	const char *value = id ? s.gpus[index].id : s.gpus[index].name;
	size_t n = strlen(value);
	if (n > cap) return 0;
	memcpy(out, value, n);
	return (int32_t)n;
}

static int pick_gpu(const char *path, const char *preference) {
	if (!strcmp(preference, "cpu")) return -1;
	bool automatic = !strcmp(preference, "auto");
	struct stat st;
	size_t need = stat(path, &st) == 0 ? (size_t)st.st_size + ((size_t)st.st_size >> 1) + (256u << 20) : 0;
	int best = -1;
	size_t best_free = 0;
	for (int index = 0; index < s.gpu_count; index++) {
		if (!automatic && strcmp(preference, s.gpus[index].id)) continue;
		ggml_backend_dev_t dev = s.gpus[index].dev;
		size_t free_mem = 0, total = 0;
		ggml_backend_dev_memory(dev, &free_mem, &total);
		mm_debug("gpu %d %s: %zu of %zu MiB free", index, ggml_backend_dev_description(dev), free_mem >> 20, total >> 20);
		if (free_mem > best_free && free_mem >= need) {
			best = index;
			best_free = free_mem;
		}
	}
	if (best < 0 && !automatic) mm_log("selected GPU unavailable or low on memory, using CPU");
	return best;
}

static void unload(void) {
	if (s.w) whisper_free(s.w);
	if (s.p) parakeet_free(s.p);
	s.w = NULL;
	s.p = NULL;
	if (s.loaded[0]) mm_log("model unloaded");
	s.loaded[0] = 0;
}

static bool load(const char *path, int engine, const char *preference) {
	unload();
	int64_t t = now_ms();
	int gpu = pick_gpu(path, preference);
	mm_log("loading %s on %s", path, gpu >= 0 ? s.gpus[gpu].name : "CPU");
	if (engine == ENGINE_PARAKEET) {
		struct parakeet_context_params cp = parakeet_context_default_params();
		cp.use_gpu = gpu >= 0;
		cp.gpu_device = gpu >= 0 ? gpu : 0;
		s.p = parakeet_init_from_file_with_params(path, cp);
	} else {
		struct whisper_context_params cp = whisper_context_default_params();
		cp.use_gpu = gpu >= 0;
		cp.gpu_device = gpu >= 0 ? gpu : 0;
		cp.flash_attn = true;
		s.w = whisper_init_from_file_with_params(path, cp);
	}
	if (!s.w && !s.p) {
		mm_log("loading failed");
		return false;
	}
	snprintf(s.loaded, sizeof s.loaded, "%s", path);
	snprintf(s.loaded_preference, sizeof s.loaded_preference, "%s", preference);
	s.active_gpu = gpu;
	mm_log("model ready in %lld ms", (long long)(now_ms() - t));
	return true;
}

static char *run(const float *pcm, int n, const char *prompt, const char *lang);

// The first pass builds the kernels and buffers. Doing it here keeps it out of a dictation.
static void warm_up(void) {
	int64_t t = now_ms();
	int n = 16000 * 3;
	atomic_store(&s.abort, false);
	float *hum = malloc((size_t)n * sizeof(float));
	// A pulsing hum and a prompt reach the decoder paths that silence skips.
	for (int i = 0; hum && i < n; i++) {
		double at = i / 16000.0;
		hum[i] = (float)(0.1 * sin(at * 880.0) * sin(at * 2300.0) * (1.0 + sin(at * 25.0)));
	}
	if (hum) free(run(hum, n, "Murmur.", "en"));
	free(hum);
	mm_log("engine warm in %lld ms", (long long)(now_ms() - t));
}

static int threads(void) {
	long n = sysconf(_SC_NPROCESSORS_ONLN) / 2;
	return n < 1 ? 1 : n > 8 ? 8 : (int)n;
}

static char *join_segments(int n, const char *(*get)(void *, int), void *ctx) {
	size_t len = 1;
	for (int i = 0; i < n; i++) len += strlen(get(ctx, i));
	char *out = malloc(len);
	if (!out) return NULL;
	out[0] = 0;
	for (int i = 0; i < n; i++) strcat(out, get(ctx, i));
	return out;
}

static const char *w_seg(void *c, int i) { return whisper_full_get_segment_text(c, i); }
static const char *p_seg(void *c, int i) { return parakeet_full_get_segment_text(c, i); }

static char *run(const float *pcm, int n, const char *prompt, const char *lang) {
	if (s.p) {
		struct parakeet_full_params fp = parakeet_full_default_params(PARAKEET_SAMPLING_GREEDY);
		fp.n_threads = threads();
		fp.no_context = true;
		if (parakeet_full(s.p, fp, pcm, n) != 0) return NULL;
		return join_segments(parakeet_full_n_segments(s.p), p_seg, s.p);
	}
	struct whisper_full_params fp = whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH);
	fp.beam_search.beam_size = 5;
	fp.n_threads = threads();
	fp.no_context = true;
	fp.no_timestamps = n < 28 * 16000; // longer clips need timestamps to advance the window
	fp.suppress_nst = true;
	fp.print_progress = fp.print_realtime = fp.print_timestamps = fp.print_special = false;
	fp.language = lang[0] ? lang : "auto";
	fp.initial_prompt = prompt[0] ? prompt : NULL;
	fp.abort_callback = should_abort;
	if (whisper_full(s.w, fp, pcm, n) != 0) return NULL;
	return join_segments(whisper_full_n_segments(s.w), w_seg, s.w);
}

// NVIDIA compiles the engine's kernels for some cards on first use, which can take a minute. A
// cache of our own keeps other CUDA programs from pushing the result out.
static void own_kernel_cache(void) {
	const char *base = getenv("XDG_CACHE_HOME"), *home = getenv("HOME");
	char path[1024];
	if (getenv("CUDA_CACHE_PATH") || (!base && !home)) return;
	if (base && *base) snprintf(path, sizeof path, "%s/murmur", base);
	else snprintf(path, sizeof path, "%s/.cache/murmur", home);
	mkdir(path, 0700); // CUDA creates only the last folder itself
	strncat(path, "/cuda", sizeof path - strlen(path) - 1);
	setenv("CUDA_CACHE_PATH", path, 1);
}

static void *worker(void *arg) {
	(void)arg;
	whisper_log_set(lib_log, NULL);
	parakeet_log_set(lib_log, NULL);
	ggml_log_set(lib_log, NULL);
	ggml_backend_load_all();
	discover_gpus();
	for (;;) {
		pthread_mutex_lock(&s.lock);
		while (!s.want_load && !s.want_run && !s.want_unload) pthread_cond_wait(&s.cond, &s.lock);
		char path[1024], prompt[2048], lang[16];
		char preference[sizeof s.preference];
		memcpy(preference, s.preference, sizeof preference);
		int32_t request = s.request;
		memcpy(path, s.path, sizeof path);
		memcpy(prompt, s.prompt, sizeof prompt);
		memcpy(lang, s.lang, sizeof lang);
		int engine = s.engine, n = s.pcm_len, job = s.job;
		bool do_load = s.want_load, do_run = s.want_run, do_unload = s.want_unload && !do_load && !do_run;
		float *pcm = NULL;
		if (do_run) {
			pcm = s.pcm;
			s.pcm = NULL;
			atomic_store(&s.abort, false);
		}
		s.want_load = s.want_run = s.want_unload = false;
		pthread_mutex_unlock(&s.lock);

		if (do_unload) unload();
		if (!do_load && !do_run) continue;

		int64_t t = now_ms();
		bool fresh = strcmp(path, s.loaded) || strcmp(preference, s.loaded_preference);
		if (fresh && !load(path, engine, preference)) {
			mm_push(MM_EV_SPEECH, MM_SPEECH_LOAD_FAILED, 0, request, -1);
			free(pcm);
			continue;
		}
		if (fresh) warm_up();
		if (do_load || fresh) mm_push(MM_EV_SPEECH, MM_SPEECH_LOADED, (int32_t)(now_ms() - t), request, s.active_gpu);
		if (!do_run) continue;
		t = now_ms();
		char *text = run(pcm, n, prompt, lang);
		free(pcm);
		int took = (int)(now_ms() - t);
		if (!text) {
			mm_log("transcription %s after %d ms", atomic_load(&s.abort) ? "cancelled" : "failed", took);
			mm_push(MM_EV_SPEECH, MM_SPEECH_RUN_FAILED, took, job, 0);
			continue;
		}
		mm_log("transcribed %.1f s of audio in %d ms", n / 16000.0, took);
		pthread_mutex_lock(&s.lock);
		free(s.text);
		s.text = text;
		pthread_mutex_unlock(&s.lock);
		mm_push(MM_EV_SPEECH, MM_SPEECH_TEXT, took, job, 0);
	}
	return NULL;
}

// Parakeet in whisper.cpp 1.9.5 aborts the whole process while it loads. 1.9.6 fixes it.
int32_t murmur_speech_parakeet_ok(void) {
	int a = 0, b = 0, c = 0;
	sscanf(parakeet_version(), "%d.%d.%d", &a, &b, &c);
	return a * 10000 + b * 100 + c >= 10906;
}

void murmur_speech_start(void) {
	if (s.started) return;
	own_kernel_cache();
	s.started = pthread_create(&s.thread, NULL, worker, NULL) == 0;
}

int32_t murmur_speech_load(const uint8_t *path, size_t path_len, int32_t engine, const uint8_t *gpu, size_t gpu_len) {
	murmur_speech_start();
	pthread_mutex_lock(&s.lock);
	mm_cstr(s.path, sizeof s.path, path, path_len);
	mm_cstr(s.preference, sizeof s.preference, gpu, gpu_len);
	int32_t request = s.request = s.request == INT32_MAX ? 1 : s.request + 1;
	s.engine = engine;
	s.want_load = true;
	pthread_cond_signal(&s.cond);
	pthread_mutex_unlock(&s.lock);
	return request;
}

// Transcribes a copy of `pcm` with the model from the last load call.
int32_t murmur_speech_run(const float *pcm, size_t n, const uint8_t *prompt, size_t prompt_len,
	const uint8_t *lang, size_t lang_len, int32_t job) {
	float *copy = malloc(n * sizeof(float));
	if (!copy) return 0;
	memcpy(copy, pcm, n * sizeof(float));
	murmur_speech_start();
	pthread_mutex_lock(&s.lock);
	free(s.pcm);
	s.pcm = copy;
	s.pcm_len = (int)n;
	s.job = job;
	mm_cstr(s.prompt, sizeof s.prompt, prompt, prompt_len);
	mm_cstr(s.lang, sizeof s.lang, lang, lang_len);
	s.want_run = true;
	pthread_cond_signal(&s.cond);
	pthread_mutex_unlock(&s.lock);
	return 1;
}

void murmur_speech_cancel(void) { atomic_store(&s.abort, true); }

void murmur_speech_unload(void) {
	if (!s.started) return;
	pthread_mutex_lock(&s.lock);
	s.want_unload = true;
	pthread_cond_signal(&s.cond);
	pthread_mutex_unlock(&s.lock);
}

int32_t murmur_speech_text(uint8_t *out, size_t len) {
	pthread_mutex_lock(&s.lock);
	size_t n = s.text ? strlen(s.text) : 0;
	if (n > len) n = len;
	if (n) memcpy(out, s.text, n);
	pthread_mutex_unlock(&s.lock);
	return (int32_t)n;
}
