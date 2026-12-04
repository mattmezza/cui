# CUI website redesign validation

The redesign updates the homepage, documentation and gallery shell, and sharing
metadata for all 78 component families.

## Checks

- `python scripts/build_web.py --output build/web --zig <cached Zig 0.16.0>`:
  passes, compiling actual C/WASM with `-Wall -Wextra -Wpedantic -Werror`.
  The publication build on the alpha.21 base produces 722 shareable pages. The
  development build produces 803. Both use the Pages base path and downloads.
  The system Zig is 0.17.0; the build correctly rejects it, so the pinned cached
  0.16.0 toolchain was used.
- `python tests/test_sharing.py`: 6 tests pass, covering the complete route and
  canonical inventory, Open Graph/Twitter tags, image dimensions, no-JavaScript
  content, deterministic regeneration, home structured data and the shared
  discovery links. Individual pages link to the full static index on the homepage.
  Moving the index reduced the development build's generated share-page HTML
  from 119,695,086 to 51,527,878 bytes uncompressed.
- `uv run tests/web/test_website_redesign.py --directory build/web --chromium
  <cached Chromium 1228>/chrome-linux64/chrome --screenshots build/redesign-review`:
  passes in headless Chromium. It visits all 78 frozen component families and
  waits for each real WASM render; checks direct `/cui/docs/native-app-starter/`
  visits and reloads, installed fonts and artwork, both copy buttons, the visible
  search control and `/` shortcut, system/explicit theme changes and persistence,
  page/header bounds at 1440, 960, 700, 390 and 320 px, icon bounds and reduced motion.
  It also checks the homepage links into Northstar and its source guide, mobile
  and dark workspace media, the canonical Northstar share URL after reload, the
  actual starter archive download, and the guide link with JavaScript disabled.
- `python tests/test_agent_skill.py`: 20 tests pass. The integrated branch includes
  a regenerated resource index and a starter guide that leads with the current
  native source bundle.
- `python scripts/test_local.py --build-dir build -- -R` for `native_bundle_contents`,
  `composed_app_interactions` and `agent_skill_contract`: 3 checks pass on the
  development branch. The publication branch passed `native_bundle_contents`
  and `agent_skill_contract`.
- `node --check web/gallery.js`, Python compilation checks and `git diff --check`:
  pass.

Pass `--screenshots build/redesign-review` to the browser check to capture the
homepage at desktop and mobile widths, plus dark, docs and gallery previews.
Pass `--url https://matteo.merola.co/cui/` to verify the public site with the
same checks. Public builds `72cea9ad6` and `f41e55df` passed all 78 gallery
routes, the homepage, fonts, media, navigation, starter download and theme
checks. The latter also passed the live Canvas gradient and paragraph direction
checks at DPR 1 and 2, including 128 px text in a 320 px viewport and copyable
usage. The test checks the complete wrapped text across line boundaries so
different host fonts can split the punctuation differently.
[Pages run](https://github.com/mattmezza/cui/actions/runs/46981407688)

The follow-up at `ac10e55d23dcfbadbbe8bb33b60fa2119ac83f9e` passed all three
Pages browser jobs and the post-deploy revision and download checks. A
separate headless Chromium run against the public URL verified TextView's
Geist Mono inline and fenced code, default fallback, same-frame wrapping,
copied C usage and pointer, keyboard, secondary and accessibility link
activation.
[Pages run](https://github.com/mattmezza/cui/actions/runs/46993071739)

The public build at `225519a7a4b6a54246a99ecad26f772cb8558087` passed all
three browser jobs and the post-deploy revision check. Independent checks on
the public URL confirmed the native starter and headers, all 78 gallery
routes, and pointer activation on an image inside a TextView link.
[Pages run](https://github.com/mattmezza/cui/actions/runs/46998667250)

The browser ran headless. These checks cover website presentation, discoverability
and gallery routing. Full component, binding and platform acceptance remain separate.

## Media and positioning

Geist Sans and Geist Mono 1.9.2 are self-hosted with pinned package provenance and
the SIL Open Font License. The abstract bracket artwork was generated with
Runware using only the public prompt recorded in `web/assets/PROVENANCE.md`.
The workspace exhibit shows real CUI renders of Northstar at desktop and mobile
widths. The share card uses the same desktop app capture. Decorative component
cards use HTML and CSS. The product copy draws on the public headers, starter
guide and component manifest.

## Deployed DatePicker

Headless Chromium verified the public Pages build at `72cea9ad6f17c7861530efcffde2c7a9d47d4e08`.
The tester checked the revision before and after the three runs. Each ran
with desktop pointer and emulated touch. The standard scenario exercised
month and day navigation, localized date and range entry, and scrolling in
a short window. The actions scenario covered presets, Clear, Delete and
disabled state. The DateTime scenario covered time-segment editing,
confirmation, localized patterns and presets. The displayed C11 examples
compiled against the matching headers. Touch hardware acceptance is tracked
separately.
[Public build metadata](https://matteo.merola.co/cui/build-info.json) ·
[Pages run](https://github.com/mattmezza/cui/actions/runs/46964607371)

```sh
python scripts/verify_developer_site.py --revision 72cea9ad6f17c7861530efcffde2c7a9d47d4e08
uv run tests/web/test_date_picker_presentation_gallery.py --url https://matteo.merola.co/cui/
uv run tests/web/test_date_picker_actions_gallery.py --url https://matteo.merola.co/cui/
uv run tests/web/test_date_time_picker_gallery.py --url https://matteo.merola.co/cui/
```

## Deployed Attachment, Resizable and VideoPlayer

Headless Chromium verified the public build at `fe57f68dcb08bdfa186189e70d17e10960a374c9`.
The public build receipt matched this revision across the runs.

- Attachment passed 62 cases across design sizes, densities and orientations.
  The checks covered uncropped filename and subtitle text, the Open action,
  actual subtitle pixels and horizontal touch navigation on mobile.
- Resizable passed 24 geometry cases at three widths, covering both axes,
  both densities, pointer and touch drag, keyboard resize and disabled grips.
- VideoPlayer decoded video frames and audio bytes, painted skip and mute
  icons, and handled seek, keyboard and touch sound controls. Fullscreen
  targeted the player stage and Escape returned to the gallery. Audio was
  decoded with browser output muted by the headless harness. Speakers and
  native playback still need physical acceptance.

[Public build metadata](https://matteo.merola.co/cui/build-info.json) ·
[Pages run](https://github.com/mattmezza/cui/actions/runs/47336016974)

```sh
python scripts/verify_developer_site.py --revision fe57f68dcb08bdfa186189e70d17e10960a374c9
uv run tests/web/test_attachment_sizes.py --url https://matteo.merola.co/cui/
uv run tests/web/test_resizable_drag.py --url https://matteo.merola.co/cui/
uv run tests/web/test_video_player_gallery.py --url https://matteo.merola.co/cui/
```
