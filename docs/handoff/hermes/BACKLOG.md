# BACKLOG — ranked by return on effort

Status legend: **READY** (can start now), **OWNER** (needs an owner decision or account access), **BLOCKED**.
Effort is an estimate (S ≤ ½ day, M ≤ 2 days, L > 2 days). Nothing here is done unless marked.

| ID | Task | Why it pays | Effort | Status |
|---|---|---|---|---|
| H-01 | Get PR #6 merged | Ships two visible fixes already built and green | S | OWNER |
| H-02 | List BLK-73 on the storefront | Product can't sell while it's invisible | S | IN PR #6 at $49 (owner-set); live Stripe link still OWNER |
| H-03 | Signed + notarised macOS build, signed Windows build | Unsigned plugins are blocked by macOS Gatekeeper and flagged by Windows SmartScreen | M | OWNER |
| H-04 | Installers (macOS .pkg, Windows .exe/.msi) | Customers need a one-click install into the standard VST3 folder | M | READY after H-03 |
| H-05 | Licensing / activation | No copy protection or entitlement check exists | L | OWNER |
| H-06 | Factory presets | Fast first impression; demo-able sounds | S | READY |
| H-07 | Measure CPU with the compressor on; update README table | Published numbers must be true | S | READY |
| H-08 | AU (and later AAX/CLAP) formats | Logic Pro users need AU; AAX needs Avid's developer program | M / L | OWNER for AAX |
| H-09 | Shrink `plate.png` (~3 MB) | Smaller binary, faster load | S | READY |
| H-10 | Refresh `docs/blk73-editor.png` after H-01 | Screenshot should show the makeup-corrected curve | S | READY after H-01 |

## Acceptance criteria

**H-01: merge PR #6**
- Mark it ready for review only if the owner asks. Answer any bot findings on it, using the verify-first rule in GUARDRAILS.
- Done when the owner has merged it and `main` CI is green.

**H-02: BLK-73 on the storefront**
- Add a `products` entry in `src/lib/site.ts` with:
  - name "BLK-73";
  - kind "Channel strip";
  - features taken from `STATE.md`.
- Use `docs/blk73-editor.png` as the image (copy it to `public/products/`). It is a real interface capture, so it meets the README rule against placeholder art.
- Price and the Stripe link are **owner decisions**. Leave the checkout URL as a clearly marked placeholder, and keep `checkoutEnabled: false`.
- Copy must follow the trademark rules in GUARDRAILS.
- Done when `npm run build` succeeds and a draft PR shows the listing in the Hostinger preview.

**H-03: code signing**
- **macOS:** Developer ID Application certificate, `codesign` with hardened runtime, `notarytool` submit, then staple.
- **Windows:** an Authenticode certificate and `signtool`.
- Certificates are secrets. They live in CI secrets, never in the repo.
- Done when a CI release job produces signed artifacts and `spctl --assess` passes on macOS.

**H-04: installers**
- Install the VST3 to the system VST3 folder and the Standalone app to Applications / Program Files.
- The installer itself must be signed (depends on H-03).

**H-05: licensing**
- Choose an approach first, as a decision memo for the owner: serial key, online activation, or a hosted license service. Give pros, cons and cost for each.
- Don't build until the owner picks one.

**H-06: presets**
- Use the APVTS state format (`getStateInformation`), so presets load in any host.
- Ship 10–20 presets for common sources: vocal, kick, snare, bass, bus.
- Add a test that every preset loads and round-trips.

**H-07: CPU with the compressor on**
- Extend `report_cpu` in `ProcessorTests.cpp` to run once with `compIn = 1`, and update the README table.

**H-08: AU format**
- Add `AU` to `FORMATS` in `blk73/plugin/CMakeLists.txt`.
- Validate with `auval -v aufx Bk73 Blkp` on macOS CI.

**H-09: smaller plate**
- Try lossless optimisation first, then palette quantisation, checked visually against the original at 2×.
- `assets_present_and_sized` must still pass.

**H-10: new screenshot**
- Regenerate the screenshot (RUNBOOK) after H-01 merges and commit it.
