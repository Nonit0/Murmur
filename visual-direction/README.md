# MURMUR — visual direction

**Keep the desktop quiet. Save the splatter for the window.**

Murmur is a background dictation tool. A user should be able to dictate all day without opening its window. The tiny drop, the recorder and the history window each use the same waveform motif at a different scale.

[Open the interactive reference](Murmur.html) · [View the five illustrated boards](Murmur.pdf) · [See the isolated window](History.png)

![Murmur’s open window, with the wordmark and waveform splatter above three history entries](Desktop.png)

## What belongs to Murmur

Murmur consists of the **tray drop, temporary recorder and optional window**. The mountain wallpaper, blood moon, desktop bar, example editor and sample copy stage the demonstration. The native app should fit the user’s own desktop and leave the foreground editor in place.

The reference opens on History to show the design. In everyday use, the resting state is [the tray alone](Idle.png). The demo’s Space key, simulated timer, “Try dictation” action and reopen hints make the browser preview easy to try. Keep the demo hints out of the everyday desktop. Show the actual configured shortcut and active model in the finished product.

## 01 · The everyday interaction

| Moment | Visual direction |
|---|---|
| [Ready](Tray.png) | A single scarlet droplet among the tray icons. The five cutouts form a waveform. The mark is steady and the microphone is idle. No floating toolbar. |
| [Listening](Recording.png) | A small capsule rises at the bottom center of the active display. Keep the cursor and current application visible. The timer, moving bars and action buttons make capture unambiguous. |
| [Insert](Inserted.png) | On release or confirmation, the capsule leaves and the finished sentence stays at the cursor. Leave focus with the writer. Skip a success banner. |
| Cancel | The muted × or Escape dismisses the capsule. Preserve the original text and selection. |
| [Open](History.png) | Select the tray drop to see recent text. The splatter blooms once and settles. Closing or minimizing returns to the tray. |

<img src="Recorder.png" alt="Recorder with cancel, scarlet sound bars, elapsed time and confirm" width="402">

### The recorder is the main interface

The recorder measures about **401 × 76 logical pixels** on a 1120 × 840 stage, about 28 pixels above its lower edge. Use the proportions as a guide, allowing for desktop scaling. Keep it compact on large monitors. If it would cover the caret, move it clear of the text.

- Read left to right from a muted circular cancel button through 33 rounded, vertically centered bars and an ivory elapsed timer to a scarlet confirmation button with a dark check.
- Let short coral accents interrupt the red waveform. In the live product the bars should follow sound level. Quiet speech should still register. The capsule itself stays fixed in size.
- A thin wine-red edge, restrained glow and nearly opaque black interior keep the controls readable over light and dark content. Keep the splatter out of the recorder.
- In the demonstration, faint draft text becomes a corrected sentence. A useful reference is “hyper land” becoming “Hyprland.” The sample editor illustrates the result. It is separate from the recorder.

## 02 · The window

The [desktop reference](Desktop.png) contains an approximately **829 × 629** window. Rounded corners, a one-pixel wine edge and a soft dark shadow hold one continuous surface. At this scale the side gutters are about 36 pixels. The header and footer stay in place while the content scrolls.

1. **Top left.** Pair the waveform drop with one tightly set uppercase MURMUR. Align a small glowing status dot, “Ready,” a quiet slash and the active model underneath. Leave clear space around the wordmark.
2. **Top right.** Keep the [original splatter](assets/splatter.png) clipped to the window. Its transparent canvas spans about 58% of the width, beginning around 42.5% from the left. The dense center sits near 73% of the window width. Preserve the oblique spray, grain, satellite droplets and dark waveform. The controls stay legible above it.
3. **Navigation.** History, Dictionary and Settings share one tab row. Mark the active tab with ivory lettering and a short, two-pixel red underline. Keep search at the far right in History.
4. **Footer.** A subtly warmer strip holds the mic and shortcut hint at left and the primary action at right. This is the only large filled red control in the window.

| View | What stays easy to scan |
|---|---|
| [History](History.png) | Three recent entries in the first desktop frame. Dim timestamps at left, natural sentence text in the center, fine copy icons at right. A copied row gets a brief checkmark. |
| [Dictionary](Dictionary.png) | Pair “When I say” with “Write this.” A small red arrow separates the heard phrase from the preferred spelling. Keep the remove action on the far edge. |
| [Settings](Settings.png) | One setting per row, controls aligned right. Use short model names, a visible shortcut, and compact switches for cleanup and history. |

## 03 · Color and lettering

| Role | Reference | Use |
|---|---|---|
| Window | `#0E0B0D` | Warm, near-black surface with a faint burgundy wash beneath the splatter |
| Window edge / divider | `#7C3941` / `#302023` | A defined silhouette and much quieter internal separators |
| Identity / action | `#FA2341` / `#FF2946` | Flat scarlet wordmark, tray icon, active underline, waveform and confirmation |
| Motion accent | `#FF8986` | Occasional waveform highlights |
| Primary / transcript | `#FFF3EC` / `#F1E5E3` | Warm ivory controls and readable text |
| Quiet text | `#A99499` | Timestamps and secondary information |

Use [Anton](fonts/anton.woff2) for the wordmark alone, [OpenMono Kinky](fonts/openmono-kinky-400.woff2) for the interface and a system sans serif for dictated sentences. At the desktop reference size these are about 79, 18 and 19 logical pixels respectively. Keep the waveform cutouts visible in the [SVG mark](assets/drop.svg). The fonts travel with their [Anton](fonts/Anton-OFL.txt) and [OpenMono](fonts/OpenMono-OFL.txt) licenses.

## 04 · Motion and smaller frames

- **Window.** Open from the tray side over roughly 350 ms. The splatter spreads from 36% scale, overshoots slightly and settles by 600 ms. Close in about 200 ms. Tab changes leave the artwork still.
- **Capsule.** Fade and rise by about a third of its own height over 250–260 ms. Reverse on exit. Preserve a legible timer and an explicit capture state with reduced motion. Avoid idle pulsing.
- **Compact.** Keep one row for the tabs, one column for time and a fixed copy action. Preserve breathing room between the wordmark and the dark waveform.
- **Narrow.** Move the timestamp above each sentence and keep the copy control beside it. Keep the tray, primary action and navigation reachable. Use the phone-size frame to check how the layout handles a narrow window.

![Compact view](Compact.png)

<img src="Phone.png" alt="Narrow Murmur window with timestamps above entries" width="390">

## 05 · Review the result

1. Close the window. After the demo hint fades, is the tray drop the only visible sign of Murmur?
2. Can a user start, confirm or cancel dictation without switching windows? Is it obvious exactly when the mic is active?
3. Does each transcript read like something you wrote, with the metadata quiet enough to ignore?
4. Can you switch all three tabs without the header jumping or splatter replaying?
5. Does the design still read as Murmur on an ordinary light desktop, with the sample wallpaper removed?

**Handoff boundary.** The unchanged interactive mockup is the reference for appearance and timing. It uses sample data and scripted dictation. The captures are at 2× density. Reuse the supplied vector mark and transparent splatter directly. The frame dimensions above describe the mockup and should scale with the user’s desktop.
