# CUI website redesign validation

This work changes the static website presentation and sharing metadata. It does
not change public C APIs, the 78-entry component manifest or component behavior.

## Checks

- `python scripts/build_web.py --output build/web --zig <cached Zig 0.16.0>`:
  passes, compiling actual C/WASM with `-Wall -Wextra -Wpedantic -Werror`.
  Produces 802 shareable pages with the existing Pages base path and downloads.
  The system Zig is 0.17.0; the build correctly rejects it, so the pinned cached
  0.16.0 toolchain was used.
- `python tests/test_sharing.py`: 6 tests pass, covering the complete route and
  canonical inventory, Open Graph/Twitter tags, image dimensions, no-JavaScript
  content, deterministic regeneration and home structured data.
- `uv run tests/web/test_website_redesign.py --directory build/web --chromium
  <cached Chromium 1228>/chrome-linux64/chrome --screenshots build/redesign-review`:
  passes in headless Chromium. It visits all 78 frozen component families and
  waits for each real WASM render; checks direct `/cui/docs/native-app-starter/`
  visits and reloads, installed fonts and artwork, both copy buttons, the visible
  search control and `/` shortcut, system/explicit theme changes and persistence,
  page/header bounds at 1440, 960, 700, 390 and 320 px, icon bounds and reduced motion.
- `python tests/test_agent_skill.py`: 20 tests pass. No generated skill resources
  or public source contracts changed.
- `node --check web/gallery.js`, Python compilation checks and `git diff --check`:
  pass.

Preview screenshots are local build artifacts: `build/redesign-review/` contains
`home-1440.png`, `home-390.png`, `home-dark.png`, `docs-desktop.png` and
`gallery-desktop.png`.

The integrator explicitly approved website-specific verification in this isolated
worktree instead of duplicating the native build. Native CTest and GPU hardware
acceptance are not claimed here. No native windows were opened; this work does
not establish complete behavior, binding or platform parity.

## Media and positioning

Geist Sans and Geist Mono 1.9.2 are self-hosted with pinned package provenance and
the SIL Open Font License. The abstract bracket artwork was generated with
Runware using only the public prompt recorded in `web/assets/PROVENANCE.md`.
The hero's workspace exhibit and the separate screenshot in the share card are
real CUI renders. Decorative component cards are HTML/CSS illustrations, not
claims of additional implemented behavior. No compiler-speed comparison,
customer quote or adoption metric was introduced.

The versioned-release link in `docs/NATIVE_APP_STARTER.md` is outside this branch;
the integrator is updating that source and its generated skill references.
