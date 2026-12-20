# Black Plugins

## BLK-73 — Class-A preamp and inductor EQ

A channel strip modelled on the classic British Class-A console module: a transformer-coupled
mic/line preamp followed by a stepped inductor EQ. Built as a circuit-informed model, not a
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

Everything non-linear runs at 2x / 4x / 8x oversampling (Quality). Latency is reported to the
host and the Mix control is latency-aligned. Calibration: −18 dBFS = 0 dBu.

**Extras the hardware lacks:** Auto Gain (audition drive at equal loudness), Mix (parallel
saturation), Phase, Output trim, resizable 75–200 % UI.

### CPU (stereo instance, 44.1 kHz, Xeon 2.3 GHz)
| Quality | % of one core |
|---|---|
| 2x | 1.8 % |
| 4x (default) | 3.6 % |
| 8x | 7.0 % |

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
