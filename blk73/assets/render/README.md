# BLK-73 asset renderer

The editor's knobs, lamps and faceplate are 3D renders (Blender Cycles), not
drawings. The rendered PNGs in `blk73/assets/` are committed and embedded in the
plugin, so building the plugin never needs Blender. Re-render only when changing
the look.

```bash
python3 -m venv .venv && .venv/bin/pip install bpy numpy pillow   # bpy 5.x wheel
.venv/bin/python render_assets.py ..                 # everything (~35 min on 4 cores)
.venv/bin/python render_assets.py .. cap trim        # just some assets
```

| File | Frames | Angles (clockwise from 12 o'clock) | Size |
|------|--------|-------------------------------------|------|
| `gain_red.png` | 11 | −150° … +150° | 240 px |
| `ring_5.png` | 5 | −60° … +60° | 240 px |
| `ring_7.png` | 7 | −90° … +90° | 240 px |
| `cap.png` | 129 | −150° … +150° | 140 px |
| `trim.png` | 129 | −150° … +150° | 128 px |
| `lamp.png` | 2 (off, on) | — | 96 × 64 |
| `plate.png` | 1 | — | 2200 × 1400 |

Strips are vertical; frame *k* sits at `y = k × width`. Everything is rendered at
twice the editor's base size so the largest window size stays sharp. The angle
table must match `blk73/plugin/ui/Assets.h`.
