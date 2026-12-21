# BLK-73 Hardware UI Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the flat editor with a photoreal, hardware-operated rack module (Blender-rendered knobs and plate, concentric dual knobs, lamp buttons, extras drawer).

**Architecture:** A bpy script renders film-strip PNGs and a bare faceplate at 2x base size; PNGs are committed and embedded with `juce_add_binary_data` (`BLK73Assets`). Small JUCE components (`StripKnob`, `ConcentricKnob`, `LampButton`, `Drawer`) draw frames from strips and bind to APVTS parameters through `ParameterAttachment`. JUCE draws legends as flat silk-screen ink.

**Tech Stack:** Blender 5.3 (`bpy` wheel, Cycles CPU), JUCE 8.0.4, C++20, CMake.

**Spec:** `docs/superpowers/specs/2026-12-20-blk73-hardware-ui-design.md`

## Global Constraints

- No DSP, parameter ID, range or state changes.
- No "Neve" or "1073" text in UI, assets, filenames or metadata; finish is dark charcoal anodised, red gain knob, BLK-73 / Black Plugins branding.
- Editor resizable 0.75x–2x with fixed aspect; assets rendered at 2x base.
- Editor must not repaint when idle (no free-running timers that repaint unconditionally).
- pluginval strictness 10 and all existing tests stay green on Linux/macOS/Windows.
- CI does not run Blender; rendered PNGs are committed.

## Review Focus

1. Dragging that starts on the inner cap and wanders onto the ring must keep driving the inner parameter until mouse-up — test in Task 3.
2. Host automation changes a parameter while the editor is open → the knob frame follows without user input — test in Task 2 (`strip_follows_automation`).
3. Stepped controls at every size never show an in-between frame; value→frame is exact at each step — test in Task 2.
4. Editor opened at 2x then 0.75x stays aspect-locked and draws without asset scaling artifacts (images drawn with high-quality resampling) — snapshot check in Task 5.
5. Drawer open/closed state does not leak into processing or saved parameter state — test in Task 6.

---

### Task 1: Asset renderer and embedding

**Files:**
- Create: `blk73/assets/render/render_assets.py`, `blk73/assets/render/README.md`
- Create (generated, committed): `blk73/assets/*.png`
- Create: `blk73/plugin/Assets.h`
- Modify: `blk73/plugin/CMakeLists.txt`
- Test: `blk73/plugin/tests/ProcessorTests.cpp`

**Interfaces:**
- Produces: binary data namespace `BLK73Assets`; `blk73::ui::assets::load(const char* name) -> juce::Image` (cached), and these vertical strips (frame height = width):
  - `gain_red.png` 11 frames, 240 px
  - `ring_5.png` 5 frames, 240 px; `ring_7.png` 7 frames, 240 px (outer selector rings, transparent centre)
  - `cap.png` 129 frames, 140 px (inner boost/cut cap, transparent, own contact shadow)
  - `trim.png` 129 frames, 120 px
  - `lamp.png` 2 frames (off, on), 96×64 px each, stacked vertically
  - `plate.png` full faceplate at 2x base size, opaque
- Rotation convention for every strip: frame 0 at −135°, last frame at +135° (clockwise), indicator up at centre.

- [ ] **Step 1: Write failing test `assets_present_and_sized`** — for each name above `load(name).isValid()`; `gain_red` height == 11 × width; `ring_5` 5×; `ring_7` 7×; `cap` and `trim` 129×; `lamp` height == 2 × 64; `plate` width == 2 × `Blk73Editor::kBaseW`.
- [ ] **Step 2: Run** `cmake --build build --target blk73_plugin_tests && ./build/.../blk73_plugin_tests` → FAIL (no Assets.h).
- [ ] **Step 3: Write `render_assets.py`** (run with the bpy venv: `python render_assets.py <outdir>`): Cycles CPU, transparent film, orthographic top-down camera with slight perspective tilt baked into one fixed key light + softbox + HDRI-like world gradient; knurled skirts via array modifier; brushed-anodised plate via noise texture anisotropic BSDF; shadow-catcher plane for transparent parts; screws in the plate corners. Rotate the knob object per frame, render, stitch frames into a strip with Pillow.
- [ ] **Step 4: Render, inspect a contact sheet visually, iterate until photoreal; commit PNGs.**
- [ ] **Step 5: `juce_add_binary_data(BLK73Assets SOURCES ../assets/*.png)`, link it to BLK73; implement `Assets.h`.**
- [ ] **Step 6: Run tests** → PASS.
- [ ] **Step 7: Commit.**

### Task 2: Film-strip knob bound to a parameter

**Files:**
- Create: `blk73/plugin/ui/StripKnob.h`, `blk73/plugin/ui/StripKnob.cpp`
- Test: `blk73/plugin/tests/ProcessorTests.cpp`

**Interfaces:**
- Consumes: `assets::load`.
- Produces: `class StripKnob : juce::Component` — `StripKnob(juce::RangedAudioParameter&, juce::Image strip, int numFrames)`; `int frameIndex() const`; `void setDragPixelsForFullRange(int)`; drag (vertical+horizontal), shift = fine (×0.15), wheel, double-click = default; begin/end change gestures; uses `juce::ParameterAttachment`. Free function `int frameForValue(float normalised, int numFrames, int numSteps)` (numSteps 0 = continuous).

- [ ] **Step 1: Failing tests** `strip_frame_mapping` (`frameForValue(0,11,11)==0`, `(1,11,11)==10`, `(0.5,11,11)==5`, `(0.5,129,0)==64`, every choice step of `hpf` lands on a distinct exact frame), `strip_follows_automation` (set `gain` param via `setValueNotifyingHost`, dispatch the message loop once, `frameIndex()` matches), `stepped_drag_snaps` (simulate a drag of 1/3 of a step on `hpf` knob: value unchanged; 2/3 of a step: next step).
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.** Stepped params accumulate drag in normalised space and set the nearest step; draw frame with `drawImage` (high-quality resampling) into the component bounds.
- [ ] **Step 4: Run** → PASS. **Step 5: Commit.**

### Task 3: Concentric dual knob

**Files:**
- Create: `blk73/plugin/ui/ConcentricKnob.h`, `.cpp`
- Test: `blk73/plugin/tests/ProcessorTests.cpp`

**Interfaces:**
- Consumes: `StripKnob` drag/step logic (reuse via a shared `ParamDragger` helper inside `StripKnob.h`).
- Produces: `ConcentricKnob(RangedAudioParameter& outer, Image ringStrip, int ringFrames, RangedAudioParameter& inner, Image capStrip, int capFrames)`; `enum class Part { none, inner, outer }`; `Part partAt(juce::Point<float>) const` (inner when distance < `capRadiusFraction` = 0.29 × width); hover highlight of the part under the pointer.

- [ ] **Step 1: Failing tests** `concentric_hit_test` (centre → inner; 0.4×width from centre → outer; corner → none), `concentric_drag_routes` (drag from centre changes only `midGain`; drag from ring changes only `midFreq`), `concentric_drag_is_captured` (drag starting on cap that ends on ring changes only the inner param).
- [ ] **Step 2: Run** → FAIL. **Step 3: Implement** (ring drawn first, cap on top). **Step 4: Run** → PASS. **Step 5: Commit.**

### Task 4: Lamp push-button

**Files:**
- Create: `blk73/plugin/ui/LampButton.h`, `.cpp`
- Test: `blk73/plugin/tests/ProcessorTests.cpp`

**Interfaces:**
- Produces: `LampButton(RangedAudioParameter& boolOrTwoChoiceParam, juce::String legend)`; click toggles; draws `lamp.png` frame 0/1 with a pressed offset (1 px down) while the mouse is down; legend drawn below in silk-screen ink.

- [ ] **Step 1: Failing test** `lamp_toggles_param` (click on `eqIn` lamp flips it; click on `input` lamp flips Line↔Mic).
- [ ] **Step 2–4: Run fail, implement, run pass. Step 5: Commit.**

### Task 5: Faceplate editor

**Files:**
- Modify: `blk73/plugin/PluginEditor.h`, `PluginEditor.cpp`, `LookAndFeel.h/.cpp` (keep only what the drawer still uses)
- Create: `blk73/plugin/ui/Legends.h` (silk-screen text + scale-mark drawing helpers)
- Test: `blk73/plugin/tests/ProcessorTests.cpp`

**Interfaces:**
- Consumes: Tasks 1–4.
- Produces: `Blk73Editor::kBaseW = 1100`, `kBaseH = 360` (Task 1's `plate.png` is rendered at 2200×720 to match). Layout left→right: Preamp (red gain `StripKnob` with legends −20…+30, MIC and PHASE lamps), High (`ConcentricKnob` hpf ring_5 / highGain cap, legends OFF 50 80 160 300 and ±16), Mid (midFreq ring_7 / midGain cap, OFF .36 .7 1.6 3.2 4.8 7.2 / ±18), Low (lowFreq ring_5 / lowGain cap, OFF 35 60 110 220 / ±16), EQ IN lamp, Output trim `StripKnob` (−24…+12), drawer handle at bottom edge, BLK-73 / BLACK PLUGINS plate branding.
- Value tooltip: while hovering or dragging any control, a small dark label near it shows the formatted value; hidden otherwise.

- [ ] **Step 1: Update `editor_renders_and_resizes`** to new base size, and add `every_parameter_has_a_control` (except `mix`, `autoGain`, `quality` which live in the drawer — checked in Task 6): walk the editor's children for attached params and expect the set `{gain,input,phase,hpf,highGain,midFreq,midGain,lowFreq,lowGain,eqIn,output}`.
- [ ] **Step 2: Run** → FAIL. **Step 3: Implement.** **Step 4: Run** → PASS; save `BLK73_SNAPSHOT` and look at it at 1x and 2x; iterate visuals until it reads as hardware.
- [ ] **Step 5: Commit.**

### Task 6: Extras drawer

**Files:**
- Create: `blk73/plugin/ui/Drawer.h`, `.cpp`
- Modify: `PluginEditor.cpp` (move `CurveView`, Mix knob, Auto Gain toggle, Quality combo into the drawer)
- Test: `blk73/plugin/tests/ProcessorTests.cpp`

**Interfaces:**
- Produces: `Drawer : juce::Component` with `void setOpen(bool, bool animate)`, `bool isOpen() const`; closed by default; slides up over the lower part of the plate (~160 ms, `ComponentAnimator`); handle click toggles.

- [ ] **Step 1: Failing tests** `drawer_closed_by_default`, `drawer_holds_extras` (open drawer contains controls for `mix`, `autoGain`, `quality`), `drawer_state_not_saved` (toggle drawer, `getStateInformation` before/after identical).
- [ ] **Step 2–4: Run fail, implement, run pass. Step 5: Commit.**

### Task 7: Verify and ship

- [ ] Full build, `ctest`, pluginval strictness 10 locally; check idle CPU of the editor (no repaint when idle: count `paint` calls over 1 s with no input == 0 after first paint).
- [ ] Replace `docs/blk73-editor.png` with the new snapshot; README UI notes.
- [ ] Push, open draft PR, watch CI.
