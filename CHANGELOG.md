# Changelog

## 0.1.2

- **F6 in REAPER now really focuses the plugin window.** 0.1.1 fixed only
  part of the problem: REAPER gave focus to a hidden window that the plugin
  uses to send spoken messages to the screen reader. That window now passes
  focus on, so F6 lands on the preset list, or on the control you used last.

## 0.1.1

- **F6 in REAPER now focuses the plugin window.** Focus goes to the first
  control, the preset list, so the screen reader reads it. If you press F6
  to leave and come back, focus returns to the control you used last. Before,
  focus landed on the window's scroll area and the screen reader read nothing.

## 0.1.0

First public release.

- **Synthesized, monophonic 808 bass** for hip-hop, trap and drill, as VST3 on
  Windows and macOS, and AU on macOS.
- **Glide without sighted help.** A note that starts while the previous one is
  held slides to it. Three REAPER scripts write or remove the overlap for the
  selected notes and say through OSARA what they changed: Slide selected notes
  into next note, Remove slide from selected notes, and Set slide overlap.
- **Glide controls:** Legato or Always mode (Always also slides from a
  release tail, without overlaps), time or tempo-synced length, the same time
  for any interval or time per octave, linear or exponential curve, retrigger
  options, and last, lowest or highest note priority.
- **The 808 sound:** pitch-drop punch with a curve and velocity control,
  click (noise, tick or knock), AHDSR envelope with a tempo-synced decay
  option, clean harmonics for phones and laptops, seven saturation types with
  oversampling, low-pass filter, and stereo width that keeps the sub in mono.
- **Kick ducking** from a sidechain send, with a Check Ducking button that says
  whether the routing works.
- **Factory presets**, all peaking near -6 dBFS, and your own presets with
  categories: Save, Save As, Rename, Delete, Import, Export, Open Folder, and
  Previous and Next.
- **Accessible everywhere:** 50 host parameters with plain names and values in
  units, grouped in sections for OSARA, and a plugin window that works with
  NVDA, JAWS, Narrator and VoiceOver. F1 speaks the focused control's help,
  and messages are spoken through OSARA in REAPER.
- **Easy with a mouse too:** help text on hover, double-click a slider to
  reset it, click a value to type one, and a visible focus outline.
- **Windows installer** that also installs the REAPER scripts and adds them to
  the Actions list.
