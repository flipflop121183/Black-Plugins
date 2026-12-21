# Black Plugins

This repository holds the Black Plugins products and the storefront that sells them.

- [BLK-73 plugin](#blk-73--class-a-preamp-and-inductor-eq)
- [Storefront](#storefront)

## BLK-73 — Class-A preamp, inductor EQ and bus compressor

A channel strip modelled on the classic British Class-A console module: a transformer-coupled
mic/line preamp followed by a stepped inductor EQ, with a stereo bus compressor after it. Built as a circuit-informed model, not a
curve-matched EQ with a waveshaper bolted on.

![BLK-73 editor](docs/blk73-editor.png)

### What is modelled
| Stage | Model |
|---|---|
| Input transformer (Mic) | Flux-domain core saturation with a flux-scaled hysteresis lag: distortion rises as frequency falls, so lows thicken while highs stay clean |
| Preamp | Single-ended Class-A stage (biased transfer curve): 2nd harmonic at moderate drive, odd harmonics take over toward clipping |
| High-pass | 18 dB/oct: Off / 50 / 80 / 160 / 300 Hz |
| Low shelf | Resonant 2nd-order shelf with the inductor "bump and dip": Off / 35 / 60 / 110 / 220 Hz, ±16 dB |
| Mid bell | Broad inductor bell, Q tightens with gain: Off / 360 / 700 / 1.6k / 3.2k / 4.8k / 7.2k Hz, ±18 dB |
| High shelf | 12 kHz, ±16 dB |
| Output | Class-A output stage + output transformer |
| Compressor | Stereo-linked feed-forward bus compressor after the channel: threshold −30…+10 dBu, ratio 1.5 / 2 / 3 / 4 / 6 : 1 with a 6 dB soft knee, attack 2 ms (FAST) or 20 ms, recovery 0.1 / 0.4 / 0.8 / 1.5 s or AUTO (program-dependent: short peaks recover fast, sustained compression slowly), makeup 0…+20 dB. Off by default, so older sessions sound the same |

Everything non-linear runs at 2x / 4x / 8x oversampling (Quality). Latency is reported to the
host and the Mix control is latency-aligned. Calibration: −18 dBFS = 0 dBu.

**Extras the hardware lacks:** Auto Gain (audition drive at equal loudness), Mix (parallel
saturation), Phase, Output trim, resizable 75–200 % UI.

### Interface
A photoreal rack module operated like the hardware: knobs, lamps and the faceplate are 3D
renders (Blender Cycles, script in `blk73/assets/render/`), not drawings.
- **Concentric EQ knobs:** the outer ring selects frequency, the inner cap sets boost/cut.
  The part under the pointer is highlighted; a drag stays on the part you grabbed.
- **Stepped switches click between detents** (Gain, frequency rings); continuous controls
  take Shift-drag for fine adjustment, the mouse wheel, and double-click to reset.
- **Lamp buttons** for Mic, Phase, EQ In, Comp In and Fast; hover or drag shows a value read-out.
- **Compressor screen** above the compressor controls: the transfer curve with the live input
  level riding it (drag sideways to set threshold, up/down to step the ratio, double-click to
  reset), 4 s of gain-reduction history, IN / GR / OUT meters with peak hold (click to clear),
  a large GR read-out and a status line. It only polls while it is on screen and repaints only
  when something changes.
- **Compressor controls:** Ratio ring around a Threshold cap, Recovery ring around a Makeup cap.
- **EXTRAS drawer** (closed by default) holds Mix, Auto Gain, Quality and the EQ curve.

### CPU (stereo instance, 44.1 kHz, Xeon 2.3 GHz)
| Quality | % of one core |
|---|---|
| 2x | 2.6 % |
| 4x (default) | 4.4 % |
| 8x | 9.1 % |

### Build
```bash
# Plugin (VST3 + Standalone); fetches JUCE 8.0.4
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
# → build/blk73/plugin/BLK73_artefacts/Release/VST3/BLK-73.vst3

# DSP unit tests only (no JUCE download)
cmake -S . -B build-tests -DBLK73_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests
```
Linux needs: `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev`.

CI (`.github/workflows/build.yml`) builds and pluginval-validates the VST3 on Linux, macOS
(universal) and Windows and uploads each as an artifact.

### Trademarks
BLK-73 is an independent product. It is not affiliated with or endorsed by AMS Neve. "Neve"
and "1073" are trademarks of their owner and are used, where at all, only to describe the
hardware that inspired this model.

## Storefront

The storefront for blackplugins.io: a Next.js site exported as static files.

### Run it

```bash
npm install
npm run dev
```

### Build for hosting

```bash
npm run build
```

The finished site is written to `out/`. Upload the contents of that folder to the
site's `public_html`.

### Things you will want to change

Everything editable is in `src/lib/site.ts`:

- **Product images** — put screenshots in `public/products/` and set each
  product's `image` (and `site.heroImage`). Until a path is set the page shows a
  labelled empty frame.
- **Checkout links** — each product and the bundle has a Stripe Payment Link.
  The current ones are Stripe **test** links; swap in live links before selling.
- **Support email** — currently the placeholder `support@example.com`.
- **Email signup** — set `newsletterAction` to your email provider's form
  endpoint to show the "10% off" section. It stays hidden while empty.
- **Prices, copy, FAQ** — plain text in the same file.

### Storefront preview safety

Checkout defaults to disabled in `src/lib/site.ts`. Do not enable until all live Stripe links, fulfillment, licensing, compatibility, support and purchase terms are verified. Test links are blocked even if checkout is enabled. The thank-you route is a return page, not payment verification. The generated product graphics are abstract artwork and must not be represented as screenshots. Replace them with verified interface captures when available.

Manual acceptance: test every combination of the three product choices (8 states); confirm totals 0/49/99/29/119/78/119/119 as appropriate, compare bundle pricing, check keyboard operation at 390 and 1440 pixels, ensure no test checkout links are actionable and direct visits to /thank-you do not claim payment success.
