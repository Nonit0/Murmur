// The tray drop: a StatusNotifierItem with a two-line menu, over sd-bus.
#include "murmur_host.h"
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <systemd/sd-bus.h>
#include <time.h>
#include <unistd.h>

#define ITEM_PATH "/StatusNotifierItem"
#define MENU_PATH "/StatusNotifierItem/Menu"
#define WATCHER "org.kde.StatusNotifierWatcher"

static sd_bus *bus;
static char bus_name[64];
static uint8_t *icon; // ARGB32, network byte order
static int icon_size;
static char tip[128] = "Ready";

static int prop_str(sd_bus *b, const char *path, const char *iface, const char *prop, sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)b; (void)path; (void)iface; (void)u; (void)e;
	const char *v = "";
	if (!strcmp(prop, "Category")) v = "ApplicationStatus";
	else if (!strcmp(prop, "Id")) v = "murmur";
	else if (!strcmp(prop, "Title")) v = "Murmur";
	else if (!strcmp(prop, "Status")) v = "Active";
	return sd_bus_message_append(m, "s", v);
}

static int prop_menu(sd_bus *b, const char *path, const char *iface, const char *prop, sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)b; (void)path; (void)iface; (void)prop; (void)u; (void)e;
	return sd_bus_message_append(m, "o", MENU_PATH);
}

static int prop_false(sd_bus *b, const char *path, const char *iface, const char *prop, sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)b; (void)path; (void)iface; (void)prop; (void)u; (void)e;
	return sd_bus_message_append(m, "b", 0);
}

static int append_icon(sd_bus_message *m) {
	sd_bus_message_open_container(m, 'a', "(iiay)");
	if (icon) {
		sd_bus_message_open_container(m, 'r', "iiay");
		sd_bus_message_append(m, "ii", icon_size, icon_size);
		sd_bus_message_append_array(m, 'y', icon, (size_t)icon_size * (size_t)icon_size * 4);
		sd_bus_message_close_container(m);
	}
	return sd_bus_message_close_container(m);
}

static int prop_icon(sd_bus *b, const char *path, const char *iface, const char *prop, sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)b; (void)path; (void)iface; (void)prop; (void)u; (void)e;
	return append_icon(m);
}

static int prop_tip(sd_bus *b, const char *path, const char *iface, const char *prop, sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)b; (void)path; (void)iface; (void)prop; (void)u; (void)e;
	sd_bus_message_open_container(m, 'r', "sa(iiay)ss");
	sd_bus_message_append(m, "s", "");
	sd_bus_message_open_container(m, 'a', "(iiay)");
	sd_bus_message_close_container(m);
	sd_bus_message_append(m, "ss", "Murmur", tip);
	return sd_bus_message_close_container(m);
}

static int m_activate(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	mm_push(MM_EV_TRAY, 1, 0, 0, 0);
	return sd_bus_reply_method_return(m, "");
}
static int m_ignore(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	return sd_bus_reply_method_return(m, "");
}

static const sd_bus_vtable item_vtable[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_PROPERTY("Category", "s", prop_str, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("Id", "s", prop_str, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("Title", "s", prop_str, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("Status", "s", prop_str, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("IconName", "s", prop_str, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("IconPixmap", "a(iiay)", prop_icon, 0, 0),
	SD_BUS_PROPERTY("ToolTip", "(sa(iiay)ss)", prop_tip, 0, 0),
	SD_BUS_PROPERTY("ItemIsMenu", "b", prop_false, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("Menu", "o", prop_menu, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_METHOD("Activate", "ii", "", m_activate, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("SecondaryActivate", "ii", "", m_activate, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("ContextMenu", "ii", "", m_ignore, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("Scroll", "is", "", m_ignore, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_SIGNAL("NewToolTip", "", 0),
	SD_BUS_VTABLE_END,
};

// ---- com.canonical.dbusmenu ----

static const char *labels[] = {NULL, "Open Murmur", "Quit"};

static void menu_props(sd_bus_message *r, int id) {
	sd_bus_message_open_container(r, 'a', "{sv}");
	if (id == 0) sd_bus_message_append(r, "{sv}", "children-display", "s", "submenu");
	else sd_bus_message_append(r, "{sv}", "label", "s", labels[id]);
	sd_bus_message_close_container(r);
}

static void menu_leaf(sd_bus_message *r, int id) {
	sd_bus_message_open_container(r, 'r', "ia{sv}av");
	sd_bus_message_append(r, "i", id);
	menu_props(r, id);
	sd_bus_message_open_container(r, 'a', "v");
	sd_bus_message_close_container(r);
	sd_bus_message_close_container(r);
}

static int m_layout(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	int parent = 0, depth = -1;
	sd_bus_message_read(m, "ii", &parent, &depth);
	sd_bus_message *r = NULL;
	int rc = sd_bus_message_new_method_return(m, &r);
	if (rc < 0) return rc;
	sd_bus_message_append(r, "u", 1u);
	if (parent == 1 || parent == 2) {
		menu_leaf(r, parent);
	} else {
		sd_bus_message_open_container(r, 'r', "ia{sv}av");
		sd_bus_message_append(r, "i", 0);
		menu_props(r, 0);
		sd_bus_message_open_container(r, 'a', "v");
		for (int i = 1; depth != 0 && i <= 2; i++) {
			sd_bus_message_open_container(r, 'v', "(ia{sv}av)");
			menu_leaf(r, i);
			sd_bus_message_close_container(r);
		}
		sd_bus_message_close_container(r);
		sd_bus_message_close_container(r);
	}
	rc = sd_bus_send(NULL, r, NULL);
	sd_bus_message_unref(r);
	return rc;
}

static int m_group(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	sd_bus_message *r = NULL;
	int rc = sd_bus_message_new_method_return(m, &r);
	if (rc < 0) return rc;
	sd_bus_message_open_container(r, 'a', "(ia{sv})");
	for (int i = 0; i <= 2; i++) {
		sd_bus_message_open_container(r, 'r', "ia{sv}");
		sd_bus_message_append(r, "i", i);
		menu_props(r, i);
		sd_bus_message_close_container(r);
	}
	sd_bus_message_close_container(r);
	rc = sd_bus_send(NULL, r, NULL);
	sd_bus_message_unref(r);
	return rc;
}

static int m_property(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	int id = 0;
	sd_bus_message_read(m, "i", &id);
	return sd_bus_reply_method_return(m, "v", "s", id == 1 || id == 2 ? labels[id] : "");
}

static int m_event(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	int id = 0;
	const char *what = "";
	sd_bus_message_read(m, "is", &id, &what);
	if (!strcmp(what, "clicked") && (id == 1 || id == 2)) mm_push(MM_EV_TRAY, id + 1, 0, 0, 0);
	return sd_bus_reply_method_return(m, "");
}

static int m_about(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	return sd_bus_reply_method_return(m, "b", 0);
}

static int menu_prop(sd_bus *b, const char *path, const char *iface, const char *prop, sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)b; (void)path; (void)iface; (void)u; (void)e;
	if (!strcmp(prop, "Version")) return sd_bus_message_append(m, "u", 3u);
	return sd_bus_message_append(m, "s", !strcmp(prop, "TextDirection") ? "ltr" : "normal");
}

static const sd_bus_vtable menu_vtable[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_PROPERTY("Version", "u", menu_prop, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("TextDirection", "s", menu_prop, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_PROPERTY("Status", "s", menu_prop, 0, SD_BUS_VTABLE_PROPERTY_CONST),
	SD_BUS_METHOD("GetLayout", "iias", "u(ia{sv}av)", m_layout, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("GetGroupProperties", "aias", "a(ia{sv})", m_group, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("GetProperty", "is", "v", m_property, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("Event", "isvu", "", m_event, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("AboutToShow", "i", "b", m_about, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_SIGNAL("LayoutUpdated", "ui", 0),
	SD_BUS_SIGNAL("ItemsPropertiesUpdated", "a(ia{sv})a(ias)", 0),
	SD_BUS_VTABLE_END,
};

static void register_item(void) {
	int rc = sd_bus_call_method_async(bus, NULL, WATCHER, "/StatusNotifierWatcher", WATCHER,
		"RegisterStatusNotifierItem", NULL, NULL, "s", bus_name);
	mm_debug("tray registration sent as %s (%d)", bus_name, rc);
}

// The bar can restart. Register again whenever a tray host appears.
static int owner_changed(sd_bus_message *m, void *u, sd_bus_error *e) {
	(void)u; (void)e;
	const char *name = "", *old = "", *now = "";
	sd_bus_message_read(m, "sss", &name, &old, &now);
	if (now && *now) register_item();
	return 0;
}

int32_t murmur_tray_start(const uint32_t *argb, size_t len, int32_t size) {
	if ((size_t)size * (size_t)size > len) return 0;
	icon = malloc((size_t)size * (size_t)size * 4);
	if (!icon) return 0;
	for (int i = 0; i < size * size; i++) { // straight alpha, big endian
		uint32_t p = argb[i], a = p >> 24, r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
		if (a) {
			r = r * 255 / a;
			g = g * 255 / a;
			b = b * 255 / a;
		}
		icon[i * 4] = (uint8_t)a;
		icon[i * 4 + 1] = (uint8_t)(r > 255 ? 255 : r);
		icon[i * 4 + 2] = (uint8_t)(g > 255 ? 255 : g);
		icon[i * 4 + 3] = (uint8_t)(b > 255 ? 255 : b);
	}
	icon_size = size;
	int rc = sd_bus_open_user(&bus);
	if (rc < 0) {
		mm_log("no session bus, so no tray icon: %s", strerror(-rc));
		bus = NULL;
		return 0;
	}
	snprintf(bus_name, sizeof bus_name, "org.kde.StatusNotifierItem-%d-1", (int)getpid());
	sd_bus_add_object_vtable(bus, NULL, ITEM_PATH, "org.kde.StatusNotifierItem", item_vtable, NULL);
	sd_bus_add_object_vtable(bus, NULL, MENU_PATH, "com.canonical.dbusmenu", menu_vtable, NULL);
	sd_bus_request_name(bus, bus_name, 0);
	sd_bus_add_match_async(bus, NULL,
		"type='signal',sender='org.freedesktop.DBus',interface='org.freedesktop.DBus',"
		"member='NameOwnerChanged',arg0='" WATCHER "'", owner_changed, NULL, NULL);
	register_item();
	return 1;
}

void murmur_tray_tip(const uint8_t *text, size_t len) {
	mm_cstr(tip, sizeof tip, text, len);
	if (bus) sd_bus_emit_signal(bus, ITEM_PATH, "org.kde.StatusNotifierItem", "NewToolTip", "");
}

// Reads the desktop's reduced-motion preference. 1 means reduce.
int32_t murmur_reduced_motion(void) {
	if (!bus) return 0;
	sd_bus_message *r = NULL;
	sd_bus_error err = SD_BUS_ERROR_NULL;
	uint32_t v = 0;
	sd_bus_message *m = NULL;
	if (sd_bus_message_new_method_call(bus, &m, "org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
			"org.freedesktop.portal.Settings", "ReadOne") >= 0) {
		sd_bus_message_append(m, "ss", "org.freedesktop.appearance", "reduced-motion");
		if (sd_bus_call(bus, m, 300000, &err, &r) >= 0) sd_bus_message_read(r, "v", "u", &v);
	}
	sd_bus_message_unref(m);
	sd_bus_message_unref(r);
	sd_bus_error_free(&err);
	return v == 1;
}

int mm_bus_fd(void) { return bus ? sd_bus_get_fd(bus) : -1; }
int mm_bus_events(void) { return bus ? sd_bus_get_events(bus) : 0; }
int mm_bus_timeout_ms(void) {
	uint64_t us = 0;
	if (!bus || sd_bus_get_timeout(bus, &us) < 0 || us == UINT64_MAX) return -1;
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	uint64_t now = (uint64_t)ts.tv_sec * 1000000 + (uint64_t)ts.tv_nsec / 1000;
	return us <= now ? 0 : (int)((us - now + 999) / 1000);
}
void mm_bus_process(void) {
	if (!bus) return;
	while (sd_bus_process(bus, NULL) > 0) {}
	sd_bus_flush(bus);
}
