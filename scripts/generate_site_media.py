#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0", "pillow==11.3.0"]
# ///
"""Capture real CUI WASM presentation and compose original website/share media."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from PIL import Image, ImageDraw, ImageFont
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=ROOT / 'build/web')
    parser.add_argument('--chromium')
    parser.add_argument('--social-only', action='store_true', help='Recompose the share card from existing product captures')
    parser.add_argument('--font', type=Path, default=Path('/usr/share/fonts/noto/NotoSans-Regular.ttf'))
    args = parser.parse_args()
    output = ROOT / 'web/assets'
    if not args.social_only:
        server = ThreadingHTTPServer(('127.0.0.1', 0), partial(SimpleHTTPRequestHandler, directory=str(args.directory)))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            capture(server, args, output)
        finally:
            server.shutdown()
            server.server_close()
    compose_social(output, args.font)
    print('Generated the 1200×630 share card from Northstar workspace captures.')


def capture(server, args, output):
    with sync_playwright() as p:
        options = {'headless': True}
        if args.chromium:
            options['executable_path'] = args.chromium
        browser = p.chromium.launch(**options)
        for name, viewport, height_ratio in [('desktop', 1440, 0.60), ('mobile', 390, 1.40)]:
            page = browser.new_page(viewport={'width': viewport, 'height': 1080},
                                    device_scale_factor=2, reduced_motion='reduce')
            page.goto(f'http://127.0.0.1:{server.server_port}/examples/northstar/')
            page.wait_for_function('window.cuiGallery?.renderedComponent==="Northstar workspace"')
            for mode, theme in [('light', 'aurora-light'), ('dark', 'catppuccin-macchiato')]:
                page.locator('#palette-trigger').click()
                page.locator(f'[data-palette="{theme}"]').click()
                page.wait_for_function('theme=>cuiGallery.themeChoice===theme', arg=theme)
                page.evaluate('document.fonts.ready')
                page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
                assert page.evaluate('cuiGallery.exports.gallery_error()===0')
                capture_path = output / f'cui-workspace-{mode}{"-mobile" if name == "mobile" else ""}.png'
                page.locator('#preview').screenshot(path=str(capture_path))
                with Image.open(capture_path) as screenshot:
                    cropped = screenshot.crop((0, 0, screenshot.width,
                                               min(screenshot.height, round(screenshot.width * height_ratio))))
                cropped.save(capture_path, optimize=True)
            page.close()
        browser.close()


def compose_social(output, font):
    # Public decorative art + a separate real product capture. No generated UI.
    card = Image.new('RGB', (1200, 630), '#f7f8f4')
    draw = ImageDraw.Draw(card)
    heading = ImageFont.truetype(str(font), 68)
    brand = ImageFont.truetype(str(font), 25)
    subtitle = ImageFont.truetype(str(font), 23)
    small = ImageFont.truetype(str(font), 16)
    draw.rounded_rectangle((54, 46, 102, 94), radius=10, fill='#202824')
    draw.text((64, 49), 'c_', font=brand, fill='#b6dfba')
    draw.text((118, 54), 'CUI', font=brand, fill='#202824')
    draw.text((54, 151), 'Make something', font=heading, fill='#202824')
    draw.text((54, 229), 'worth clicking.', font=heading, fill='#226349')
    draw.text((57, 341), 'Beautiful interfaces. Plain C.', font=subtitle, fill='#626d65')
    draw.text((57, 396), 'Portable C11 · Your host · Your renderer', font=small, fill='#626d65')
    art = Image.open(output / 'cui-composition.webp').convert('RGB')
    art.thumbnail((490, 330), Image.Resampling.LANCZOS)
    mask = Image.new('L', art.size)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, art.width - 1, art.height - 1), radius=20, fill=255)
    card.paste(art, (655, 35), mask)
    screenshot = Image.open(output / 'cui-workspace-light.png').convert('RGB')
    screenshot.thumbnail((400, 205), Image.Resampling.LANCZOS)
    x, y = 1140 - screenshot.width, 316
    draw.rounded_rectangle((x - 5, y - 5, x + screenshot.width + 5, y + screenshot.height + 5),
                           radius=8, fill='#dfe4dc')
    card.paste(screenshot, (x, y))
    draw.line((55, 548, 1145, 548), fill='#dfe4dc')
    draw.text((57, 577), 'Components / Documentation / Live examples', font=small, fill='#626d65')
    draw.text((887, 577), 'matteo.merola.co/cui', font=small, fill='#226349')
    card.save(output / 'cui-social.png', optimize=True)


if __name__ == '__main__':
    main()
