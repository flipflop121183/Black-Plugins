# STATE: BLK-73 at handoff (2026-12-21)

## Repository
- **Repo:** `flipflop121183/Black-Plugins`. It holds both the BLK-73 plugin (`blk73/`) and the Next.js storefront (`src/`, `public/`).
- **`main`:** at `fd75c33`, the merge of PR #4. That merge contains:
  - the hardware UI;
  - the compressor and screen (from PR #5);
  - the meter-peak fix.
- **Open:** PR #6 (draft, CI green), branch `claude/modest-goldberg-wfl94e` → `main`. One commit, `bea35e6`, with two fixes:
  - the transfer curve now includes makeup gain;
  - concentric-knob read-outs now refresh on mouse-wheel turns.
- **Merged history:** PR #2 and #3 (DSP and plugin), #4 (hardware UI), #5 (compressor and screen, merged into #4's branch).

## Product
| Item | Value |
|---|---|
| Name | BLK-73 (company "Black Plugins", bundle id `com.blackplugins.blk73`, codes `Blkp` / `Bk73`) |
| Formats built | VST3, Standalone. **Not built:** AU, AAX, CLAP |
| Framework | JUCE 8.0.4 via CMake FetchContent, C++20 |
| UI | Photoreal hardware panel 1100×700, resizable 75–200 %; film-strip knobs rendered in Blender |

## Signal chain (`blk73/dsp/`, JUCE-free, header-only)
1. **Input stage:**
   - Mic/Line input transformer (`Saturation.h`): flux-domain core saturation plus hysteresis.
   - Class-A preamp.
2. **EQ** (`Filters.h`):
   - HPF: 18 dB/oct, Off / 50 / 80 / 160 / 300 Hz.
   - Low shelf: Off / 35 / 60 / 110 / 220 Hz, ±16 dB.
   - Mid bell: Off / 360 / 700 / 1.6k / 3.2k / 4.8k / 7.2k Hz, ±18 dB.
   - High shelf: 12 kHz, ±16 dB.
3. **Output stage:** Class-A output stage and transformer.
4. **Compressor** (`Compressor.h`):
   - Feed-forward, stereo-linked, 6 dB soft knee.
   - Ratio 1.5 / 2 / 3 / 4 / 6 : 1. Threshold −30…+10 dBu.
   - Attack 2 ms (FAST) or 20 ms.
   - Recovery 0.1 / 0.4 / 0.8 / 1.5 s, or AUTO, which depends on the program: 0.35 s after a burst, 1.56 s after sustained compression.
   - Makeup 0…+20 dB.
   - Defaults to off, so old sessions sound identical.
- **Oversampling** (Quality): everything non-linear runs at 2× / 4× / 8×. Latency is reported to the host and the Mix control is latency-aligned. Calibration: −18 dBFS = 0 dBu.
- **CPU** (stereo, 44.1 kHz, Xeon 2.3 GHz, compressor off): 2.3 % at 2×, 4.7 % at 4×, 9.3 % at 8×. Compressor-on cost has **not been measured** (H-07).

## Plugin layer (`blk73/plugin/`)
- **`PluginProcessor`:**
  - 20 parameters (`Parameters.h`), driven through the APVTS (JUCE's parameter tree).
  - The compressor runs at the oversampled rate after both channels.
  - Meters: the audio thread keeps a lock-free running max; the editor takes and resets it each poll (`publishMeters` / `takeMeters`).
- **`PluginEditor`:**
  - Channel row: Gain, Mic, Phase, HPF/High, Mid, Low, EQ In, Output.
  - Compressor band:
    - `CompScreen`, the screen: transfer curve you can drag (sideways = threshold, up/down = ratio), 4 s gain-reduction history, IN/GR/OUT meters, status line. It polls at 30 Hz only while on screen and repaints only on change.
    - Ratio/Threshold and Recovery/Makeup concentric knobs.
    - COMP IN and FAST lamps.
  - EXTRAS drawer: Mix, Auto Gain, Quality and the EQ curve.
- **`ui/Controls`:**
  - `ParamControl` (drag in pixels, detents, wheel, double-click reset as one gesture).
  - `StripKnob`, `ConcentricKnob`, `LampButton`.
- **Assets:** `blk73/assets/*.png`, rendered by `blk73/assets/render/render_assets.py` (Blender bpy). The faceplate (`plate.png`) is 2200×1400, about 3 MB.

## Verification on `main` (evidence)
| Check | Result | Where |
|---|---|---|
| DSP unit tests (41, incl. 10 compressor) | pass | CI `dsp-tests` on `fd75c33`'s parents; local |
| Plugin tests (`blk73_plugin_tests`) | 0 failed checks | CI all 3 OS; local |
| pluginval strictness 10 | SUCCESS | CI all 3 OS (GUI tests under xvfb on Linux) |
| PR #6 head `bea35e6` | 8/8 checks green | GitHub checks API, 2026-12-21 06:04 UTC |

## Commercial state
- **Storefront:** rebuilt on `main` on 2026-12-22 (`170fafa`) as an eight-product catalog. 808 BASS ($49), ZEUS ($99) and KEY DETECT ($29) are priced, with a $119 bundle of those three. BLK-73 is listed as a preview with no price or checkout. PR #6 does not touch the storefront.
- **Checkout:** `checkoutEnabled: false`, and every Stripe link is a `test_` link.
- **Support:** the support email is empty.
- **Revenue:** verified revenue from BLK-73 is **$0**.
