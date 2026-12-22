# BLK-73 handoff package for Hermes

**Start here.** This folder is the full handoff of BLK-73 to Hermes.

BLK-73 is Black Plugins' channel-strip plugin: a VST3 and a Standalone app. It contains:
- a Class-A preamp;
- a stepped inductor EQ;
- a stereo bus compressor with an interactive screen.

Code, tests and CI are in this repository. Everything here was true at handoff, **2026-12-21 06:50 UTC**. Re-verify anything you act on, because the repo moves.

| File | What it is for |
|---|---|
| [`STATE.md`](STATE.md) | What exists, how it fits together, what is verified and with what evidence |
| [`RUNBOOK.md`](RUNBOOK.md) | Build, test, validate, render assets, ship a change |
| [`BACKLOG.md`](BACKLOG.md) | Ranked tasks with acceptance criteria (H-01 …) |
| [`GUARDRAILS.md`](GUARDRAILS.md) | Hard rules: trademarks, git, merging, secrets, tests |
| [`handoff.json`](handoff.json) | The same facts, machine-readable |

## First three moves
1. **Get PR #6 to the owner.** It fixes makeup gain in the compressor curve and stale knob read-outs on mouse-wheel turns. CI is green, and it is a draft waiting on the owner. Only the owner merges. See H-01.
2. **Put BLK-73 on the storefront.** Done in PR #6: listed at $49 (the owner's price) with the real interface screenshot. Its Stripe link is still an empty placeholder, so it shows "Compare pricing" until the owner supplies a live link. See H-02.
3. **Close the release gap.** There is no signed or notarised build and no installer, so it can't ship to customers yet. See H-03 and H-04.

## Status in one line
On `main`, the full plugin is green on Linux, macOS and Windows: DSP tests, plugin tests, and pluginval at strictness 10. Revenue from BLK-73 is $0, because it isn't listed and checkout is disabled site-wide.
