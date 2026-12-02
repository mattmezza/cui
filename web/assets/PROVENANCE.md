# Original CUI gallery media

`alpine-lake-original.png` was generated on 2026-10-12 using the built-in imagegen tool for this project. It is an illustrative alpine scene, not a photograph of a verified real location. No upstream GPUI branding or media was used.

Prompt: “A polished editorial landscape image of a serene alpine lake in Switzerland, mountain ridges in the background and a small wooden lakeside cabin, clear early morning light, natural greens and turquoise water with warm sunlit stone, realistic fine detail. Wide horizontal 16:9 landscape. No people, text, UI, brands, logos or watermark.”

`alpine-lake.jpg` is the web derivative. `../gallery_image.inc` embeds a 256×144 RGBA derivative for the real C/WASM Image and Attachment loader. The original generated PNG is retained here; ImageMagick performed format conversion and resizing. The gallery's ready image is static; animation remains tested separately by the image model tests.

## CUI website product media

The `cui-workspace-*.png` files are original Northstar workspace screenshots.
They show the actual C/WASM app at desktop and mobile widths in Aurora Light
and Catppuccin Macchiato. The capture script crops each region from a device-scale-2
Chromium render. The 1200×630 `cui-social.png` combines the light desktop capture,
abstract Runware artwork and Geist text.

Regenerate with `uv run scripts/generate_site_media.py --directory build/web
--chromium /path/to/chrome --font /path/to/Geist-Regular.ttf`. The script pins
Playwright 1.58.0 and Pillow 11.3.0. Use `--social-only` to recompose the share
card from the saved captures. The website distributes licensed Geist WOFF2
webfonts separately.

## Current README capture

`../../docs/screenshots/readme-workspace.png` was captured on 2026-10-13 from the
actual Northstar composed C/WASM application, using the Aurora Light preset and
Chromium at device scale 2. It shows real CUI navigation, account controls,
buttons and cards. Regenerate with `uv run scripts/capture_readme.py --directory
build/web --chromium /path/to/chrome` after building the current web gallery.
The script pins Playwright 1.58.0. This browser-adapter capture does not certify
complete component or native-platform parity.

## Website redesign artwork and fonts (2026-12-02)

`cui-composition.webp` was generated through Runware with `bfl:flux@3-image-klein`.
It is abstract decorative artwork, not a CUI render or product capability claim.
Only this public art prompt was sent; no repository content, user information or
reference image was transmitted:

> Editorial 3D still life for a minimalist programming library website: three sculptural interlocking rounded square brackets made of matte mint green ceramic and brushed silver, one small warm orange sphere, floating gently above an ivory background with soft natural shadows. Architectural Swiss design, calm precise playful composition, luxurious material detail, airy negative space, isometric camera, studio daylight. No text, letters, logos, interface, watermark or people. Wide horizontal composition.

`fonts/` contains unmodified Geist Sans and Geist Mono 1.9.2 variable WOFF2 assets,
self-hosted with their SIL Open Font License and pinned upstream package provenance.
`favicon.svg` is original CUI vector artwork made for this site.
