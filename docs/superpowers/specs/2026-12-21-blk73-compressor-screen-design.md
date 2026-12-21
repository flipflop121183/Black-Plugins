# BLK-73 compressor + interactive screen — design

Status: option 1 chosen by the user, 2026-12-21 ("Add Full Interactive Digital Screen above
the Compressor" → add a compressor to BLK-73 with a full interactive screen above it).

## Intent

A channel strip with dynamics is worth more and is more usable than preamp + EQ alone.
Add a compressor modelled on the classic British diode-bridge bus compressor/limiter that
traditionally sits next to this kind of channel, and a large interactive digital screen
above it that shows and edits what the compressor is doing.

## Goals

- Compressor after the channel (preamp → EQ → output stage → **compressor**), stereo-linked, like a
  bus compressor patched after the module.
- Hardware-style controls on the panel, operated like the rest of BLK-73:
  - concentric **Ratio** ring (1.5, 2, 3, 4, 6 : 1) around a **Threshold** cap (−30 … +10 dBu);
  - concentric **Recovery** ring (100 ms, 400 ms, 800 ms, 1.5 s, AUTO) around a **Makeup** cap (0 … +20 dB);
  - **FAST** attack lamp (2 ms when lit, 20 ms otherwise); **COMP IN** lamp.
- Screen directly above those controls, in a glass display window:
  - transfer curve (input vs output, −40 … +20 dBu) with the live input level as a dot;
    drag horizontally to set Threshold, vertically to set Ratio (snaps to steps);
    double-click resets both;
  - scrolling gain-reduction history (last ~4 s);
  - IN / GR / OUT bar meters with peak hold and a large GR read-out;
  - a status line with the current settings.
- Accurate: static gain reduction matches the ratio/threshold law (soft 6 dB knee).

## Non-goals

- No sidechain input, no external key, no pre/post-EQ switch, no limiter section.
- No change to existing parameters or their behaviour.

## Anti-goals

- Old sessions must sound identical: COMP IN defaults off and every new parameter defaults
  to a neutral value. State saved before this change must load.
- Engaging/disengaging COMP IN must not click (crossfade).
- The screen must not repaint when nothing moves; it polls only while the editor is showing.
- No "Neve"/"2254" text anywhere.

## Approaches considered

1. **Feed-forward, linked peak/RMS detector in the dB domain with program-dependent
   (AUTO) recovery (chosen).** Exact static law, testable, stable at every ratio, cheap.
2. Feedback detector (closer to the vintage topology). Its static curve depends on ratio
   in a non-obvious way and is harder to calibrate and test; the audible difference at
   these ratios is small.
3. Full diode-bridge circuit model. Far more CPU and risk for a first version.

## Decided

- DSP: `blk73/dsp/Compressor.h`, header-only, unit-tested, runs at the oversampled rate
  on the stereo pair after both channels. Detector: max(|L|,|R|) smoothed (1 ms),
  dB gain computer with 6 dB soft knee, attack/release smoothing of gain reduction in dB.
  AUTO recovery: the release time grows from 100 ms toward 1.5 s the longer the input has
  been asking for more than 1 dB of reduction (3 s to build, 1.5 s to drain), so short
  peaks recover fast and sustained compression recovers slowly.
- Parameters (new IDs): `compIn` (bool, off), `compThresh` (−30…+10 dBu, 0), `compRatio`
  (choice 1.5/2/3/4/6, default 2:1), `compFast` (bool, off), `compRec` (choice
  0.1/0.4/0.8/1.5 s/Auto, default 0.4 s), `compMakeup` (0…+20 dB, 0).
- Metering: processor publishes input peak, output peak and gain reduction (dB) per block
  through atomics; the screen applies its own ballistics.
- Editor grows to 1100 × 700 base (plate re-rendered at 2200 × 1400). The channel row stays
  as it is; a compressor band below it holds the screen (top) and controls (bottom).
- The EXTRAS drawer stays at the bottom edge.

## Left to the builder

- Exact coordinates, meter colours and the screen's typography.
- Detector smoothing details beyond the time constants above.
