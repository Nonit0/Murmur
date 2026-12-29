# Desktops

Murmur types into Wayland and X11 apps on every desktop here. I use it on Hyprland 0.57. I tested the others in virtual machines, with KDE Plasma 6.8 and 6.3, GNOME 51 and 48, Sway 1.12, Wayfire 0.11, Niri 26.04, COSMIC 1.12, labwc 0.20, and the Ubuntu flavors below.

## Ubuntu flavors

I tested these flavors in the session they start by default, with 26.04.1 and 24.04.5.

| Flavor | 26.04 | 24.04 |
|---|---|---|
| Ubuntu | Hold F9 | Press the key you bind to start and again to finish |
| Kubuntu | Hold F9 | Hold Right Ctrl |
| Xubuntu, Lubuntu, Ubuntu Cinnamon, Ubuntu MATE, and Ubuntu Unity | Hold Right Ctrl | Hold Right Ctrl |
| Ubuntu Budgie | Press the key you bind to start and again to finish | Hold Right Ctrl |
| Ubuntu Kylin | Hold Right Ctrl | Not tested |

To hold a key on Ubuntu 24.04, choose **Ubuntu on Xorg** at the login screen. Murmur then works as on [Cinnamon and other X11 desktops](#cinnamon-and-other-x11-desktops).

## Hyprland

Murmur binds its keys by itself and does not change your configuration.

## KDE Plasma

When Murmur starts for the first time, KDE shows you its two keys, F9 to dictate and Super+Alt+V to paste the last dictation. To change a key later, click **Hold to speak** or **Paste last** in Settings, and KDE opens its page for it. Do the same if you declined, because KDE does not ask again. The dictation key has to be an ordinary key there. Right Ctrl alone does not work.

From Plasma 6.7 on, Murmur types the text if all your keyboard layouts have its characters and Caps Lock is off. Otherwise, and on older versions, it pastes the text with Shift+Insert and then puts your clipboard back.

KDE keeps Escape for itself. Click the X on the recorder to cancel.

## GNOME

GNOME asks once whether Murmur may use F9 and Super+Alt+V. If you cancel, it asks again at the next start, or when you click **Hold to speak** in Settings. The dictation key has to be an ordinary key there. Right Ctrl alone does not work.

- Murmur types through IBus, which most distributions install with GNOME. It becomes your input method while you dictate, and then puts yours back. During that time it sees which keys you press. It acts on Escape only and keeps nothing.
- GNOME lets no app draw over the others, so there is no recorder. Murmur writes a line at the text cursor, or in the top left corner when no text field is in use.
- GNOME has no tray. Open the window from the app list, or with `murmur open`. Ubuntu adds a tray.
- Only the app in front may use the clipboard, so `murmur copy-last` does not work from a terminal. Copy the text from History.

GNOME 46 lets no app ask for keys. In Settings, open **Keyboard** and **View and Customize Shortcuts**, and add a custom shortcut for `murmur toggle` and one for `murmur paste-last`. Press the first one to start, and again to finish.

## Cinnamon and other X11 desktops

These are Cinnamon, MATE, Xfce, LXQt, Unity, UKUI, Budgie 10.9, and the X11 sessions of KDE Plasma and GNOME. Hold Right Ctrl to dictate, and press Super+Alt+V to paste the last dictation. Murmur takes both keys by itself, and you can change them in Settings.

- Where IBus runs, Murmur types through it. It becomes your input method while you dictate, and then puts yours back. During that time it sees which keys you press. It acts on Escape only and keeps nothing. Apps that do not use IBus get the text key by key.
- Xfce and KDE Plasma use Ctrl+Escape themselves. When you cancel with Escape while you hold Right Ctrl, they act on it too.

## Budgie

Budgie 10.10 runs on labwc. In its Control Center, open **Keyboard**, and add a custom shortcut for `murmur toggle` and one for `murmur paste-last`. Press the first one to start, and again to finish. Budgie 10.9 is an X11 desktop.

## Sway

Add this to `~/.config/sway/config`.

	exec murmur daemon
	bindsym --no-repeat F9 exec murmur start
	bindsym --release F9 exec murmur stop
	bindsym Mod4+Mod1+v exec murmur paste-last

## Wayfire

Make sure that `autostart` and `command` are in the list of plugins in `~/.config/wayfire.ini`, and add these lines to their sections.

	[autostart]
	murmur = murmur daemon

	[command]
	binding_murmur = KEY_F9
	command_murmur = murmur start
	release_binding_murmur_stop = KEY_F9
	command_murmur_stop = murmur stop
	binding_murmur_paste = <super> <alt> KEY_V
	command_murmur_paste = murmur paste-last

## Niri

Niri starts `murmur.service` when you log in. Press F9 to start, and again to finish. Add this to `~/.config/niri/config.kdl`.

	binds {
	    F9 repeat=false { spawn "murmur" "toggle"; }
	    Mod+Alt+V repeat=false { spawn "murmur" "paste-last"; }
	}

## COSMIC

COSMIC starts `murmur.service` when you log in. In its settings, add a custom keyboard shortcut for `murmur toggle` and one for `murmur paste-last`. Press the first one to start, and again to finish.

## labwc

Press F9 to start, and again to finish. Add this to `~/.config/labwc/autostart`.

	murmur daemon &

Add this to the `<keyboard>` section of `~/.config/labwc/rc.xml`.

	<keybind key="F9" onRelease="yes"><action name="Execute" command="murmur toggle" /></keybind>
	<keybind key="W-A-v"><action name="Execute" command="murmur paste-last" /></keybind>

## A key for a second language

Add the code of a language to `murmur toggle`, as in `murmur toggle de`, and that dictation is in German. Settings stays as it is. Bind the command to a free key in your desktop. Press the key to start, and again to finish.

To hold the key instead, run `murmur start de` when you press it and `murmur stop` when you release it. On Hyprland, add this to `~/.config/hypr/hyprland.lua`, or to `~/.config/hypr/bindings.lua` on Omarchy.

	hl.bind("F10", hl.dsp.exec_cmd("murmur start de"), { ignore_mods = true })
	hl.bind("F10", hl.dsp.exec_cmd("murmur stop"), { ignore_mods = true, release = true, transparent = true })

Add this to the config on Sway.

	bindsym --no-repeat F10 exec murmur start de
	bindsym --release F10 exec murmur stop

## Keys you bind yourself

- Use the full path to `murmur` if your desktop does not find it.
- Click the X on the recorder to cancel, or bind a key to `murmur cancel`.
- Change the keys in your desktop's configuration. **Hold to speak** and **Paste last** in Settings cannot change them here.
