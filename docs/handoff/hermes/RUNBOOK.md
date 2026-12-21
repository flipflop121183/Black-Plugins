# RUNBOOK

All commands run from the repo root.

## Build
```bash
# Full plugin (VST3 + Standalone). The first configure downloads JUCE 8.0.4.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
# → build/blk73/plugin/BLK73_artefacts/Release/VST3/BLK-73.vst3

# DSP tests only (no JUCE, fast)
cmake -S . -B build-tests -DBLK73_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests
```
On Linux, install first: `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev` (plus `xvfb` for headless GUI tests).

## Test
```bash
build/blk73/plugin/blk73_plugin_tests     # prints PASS/FAIL per test; must end "0 failed checks"
ctest --test-dir build-tests              # DSP
pluginval --strictness-level 10 --validate-in-process --validate build/blk73/plugin/BLK73_artefacts/Release/VST3/BLK-73.vst3
```
- **pluginval:** download it from the Tracktion/pluginval GitHub releases. Add `--skip-gui-tests` only when there is no display.
- **UI snapshot for review:** run `BLK73_SNAPSHOT=/path/out.png BLK73_SNAPSHOT_SCALE=1 build/blk73/plugin/blk73_plugin_tests`.
  - Add `BLK73_SNAPSHOT_OPEN=1` to open the EXTRAS drawer.
  - The snapshot shows the compressor engaged, with demo meter data.
  - Refresh `docs/blk73-editor.png` whenever the panel changes.

## CI (`.github/workflows/build.yml`)
- Runs on every push and every PR:
  - `dsp-tests`;
  - then `plugin` on ubuntu-22.04, macos-latest (universal binary) and windows-2022.
- Each OS job runs build → processor tests → pluginval strictness 10, then uploads the VST3 as an artifact (`BLK-73-VST3-<OS>`).
- **MSVC:** don't use `M_PI` (MSVC doesn't define it); use `juce::MathConstants` or a local constant. Watch for warning C4458 (a local hiding a class member).
- **macOS arm64:** FMA leaves about 1e-6 residue on snapped parameter values. Compare those with a tolerance (`near()` in the tests).

## Assets
- The Blender bpy 5.3 wheel needs Python 3.13. Render with:
  ```bash
  cd blk73/assets && <venv>/bin/python render/render_assets.py . [names…]
  ```
- See `blk73/assets/render/README.md` for frame counts, angles and sizes.
- The plate render takes about 15 min on CPU.
- If you change a size, update `assets_present_and_sized` in `ProcessorTests.cpp`.

## Ship a change
1. Branch from `main`.
2. Write the failing test first. The plugin tests are one list in `main()` of `ProcessorTests.cpp`.
3. Make the change. Build, run the plugin tests, the DSP tests and pluginval.
4. Push and open a **draft** PR. Watch CI on all 3 OS.
5. Answer the review bots:
   - Codex posts findings with P1 or P2 badges. Verify each one before acting.
   - Hostinger's comments are storefront previews; ignore them for plugin work.
6. The owner merges. **Never merge yourself.**
