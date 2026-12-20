# BLK-73 hardware UI — design

Status: approved (option B), 2026-12-20.

## Intent

The current editor reads as a flat web page. Buyers in this category judge a
channel-strip plugin on sight, and a flat UI says "cheap clone". The editor must
look like a real piece of rack hardware and be operated the way the hardware
is operated, so that anyone who has used the classic British console module
finds every control where their hands expect it.

## Goals

- Photoreal surface: metal faceplate with texture, screws, silk-screened legends,
  3D knobs with real lighting, specular highlights and contact shadows, lit
  push-buttons.
- Hardware operation: concentric dual knobs (outer ring = frequency selector,
  inner cap = boost/cut), stepped controls that click between detents, a red
  stepped gain switch, lamp push-buttons.
- Modern extras kept but out of the way: Mix, Auto Gain, Quality and the EQ
  curve live in a drawer that is closed by default.
- Crisp at every editor size (0.75x – 2x).

## Non-goals

- No change to DSP, parameters, parameter IDs or saved state. Old sessions
  must load unchanged.
- No new plugin formats, presets or licensing in this piece of work.

## Anti-goals

- **Not a replica of the original faceplate.** No grey-blue paint, no original
  knob colour scheme copied wholesale, no "Neve"/"1073" text or logo anywhere
  (UI, assets, metadata). Layout and operation follow the hardware; finish
  and branding are ours: dark charcoal anodised panel, red gain knob kept,
  BLK-73 / Black Plugins branding.
- Looking real but feeling wrong (knobs that drag the wrong control, steps
  that don't snap) counts as failure.
- No regression in pluginval strictness 10 or CPU (the editor must not repaint
  continuously when idle).

## Approaches considered

1. **Pre-rendered 3D assets (chosen).** Knobs, caps, buttons and the bare
   faceplate are modelled and rendered in Blender (Cycles) by a script kept
   in the repo; JUCE shows frames from film-strips. This is how UAD, Softube
   and Arturia get photoreal results: lighting stays fixed while the knob
   turns, which is what real gear looks like. Costs binary size (a few MB)
   and a render step when assets change.
2. Procedural vector drawing with heavier gradients. No assets, infinitely
   scalable, but it never stops looking drawn — the problem we are fixing.
3. WebView UI (HTML/CSS). Literally what the user said it must not look like.

## Decided

- Layout: one horizontal rack-style module, signal-flow left to right:
  - **Preamp:** red stepped gain switch (11 positions, −20 … +30 dB, legends
    around it), MIC/LINE lamp button, PHASE lamp button.
  - **High:** concentric — outer ring = high-pass selector (Off/50/80/160/300),
    inner cap = 12 kHz shelf gain (±16).
  - **Mid:** concentric — outer ring = mid frequency (Off/0.36/0.7/1.6/3.2/4.8/7.2 k),
    inner cap = mid gain (±18).
  - **Low:** concentric — outer ring = low frequency (Off/35/60/110/220),
    inner cap = low gain (±16).
  - **EQ IN** lamp button.
  - **Output:** small grey trim knob (−24 … +12 dB).
  - A drawer handle on the panel opens a tray with Mix, Auto Gain, Quality and
    the EQ curve.
- Mic/Line stays a separate button rather than being folded into the gain
  switch; the gain parameter keeps its −20 … +30 range (no state break).
- Concentric interaction: pointer inside the cap radius drives the inner
  (gain) parameter, on the ring drives the outer (frequency) parameter; the
  same split applies to mouse-wheel. Hover shows a subtle highlight on the
  part that would move. Shift-drag = fine adjust on continuous controls.
  Double-click resets that part to default.
- Stepped controls snap to detents while dragging (no in-between frames).
- Value read-out: a small engraved-style tooltip near the control while
  dragging or hovering, not permanent text, so the panel looks like hardware.
- Assets: Blender (bpy 5.x) script in `blk73/assets/render/`; rendered PNGs
  committed under `blk73/assets/` and embedded with `juce_add_binary_data`.
  CI does not run Blender.
- Assets rendered at 2x the base size so the largest editor size stays sharp.
- Legends (numbers, labels) are drawn by JUCE as flat silk-screen ink over the
  rendered plate; real silk-screen is flat, so this matches the hardware and
  stays crisp at every size.

## Left to the builder

- Exact base size and coordinates (aspect ratio may change from 960×400).
- Number of frames per strip (must look smooth; stepped strips need one frame
  per position).
- Materials, lighting rig and render sample counts.
- Font choice (embedded OFL font allowed).
- Drawer animation details.
