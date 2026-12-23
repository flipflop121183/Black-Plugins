# GUARDRAILS — hard rules

## Trademarks (legal exposure)
- Never use "Neve", "1073" or "2254" in a product name, UI, asset, plugin metadata, preset name or marketing headline.
- Descriptive "inspired by the classic British Class-A console module" copy is fine. Any reference to the trademark owner stays in the README's existing disclaimer.
- The panel is our own styling, not a faceplate replica. Don't copy the hardware's colours, layout or knob caps.

## Git and GitHub
- **Never merge or approve a PR.** The owner (`flipflop121183`) merges.
- Open PRs as **drafts**. Fill in the PR body with what changed and how it was verified.
- Never force-push or rewrite history on a branch someone else is working on. Never skip, disable or loosen a test to get CI green. Find the root cause.
- Verify every review-bot finding before acting on it:
  - **Codex P1 (red):** must be fixed.
  - **Codex P2 (yellow):** optional. Reply on its thread, and include the fix in your next push instead of making a push just for it, unless the owner says otherwise.

## Storefront (`src/`, `public/`, `tests/storefront.py`)
- The storefront was rebuilt on `main` on 2026-12-22 (commit `170fafa`). Don't change it as a side effect of plugin work.
- Touch it only when the owner asks, in a separate PR that changes nothing else.

## Secrets and privacy
- No signing certificates, Stripe keys, tokens or passwords in the repo, in commits or in PR text. Use CI secrets.
- Don't publish the owner's personal contact details.

## Engineering
- **Tests first:** write a test that fails, then make it pass. Don't skip this for small changes.
- **DSP stays JUCE-free** in `blk73/dsp/`, with unit tests in `blk73/tests/`.
- **Realtime safety on the audio thread:** no allocation, no locks, no logging. Meters use atomics only.
- **New parameters must not change old sessions:** each one defaults to a neutral value, and the `old_sessions_load_with_comp_off` pattern proves it.
- **Every parameter needs a panel control:** `every_parameter_has_a_control` enforces it.
- **Before calling work done:** plugin tests pass, DSP tests pass, pluginval passes at strictness 10, and CI is green on all three OS.
