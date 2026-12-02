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
    print('Generated original 1200×630 share card' + (' from existing captures.' if args.social_only else ' and captured real CUI workspace previews.'))


def capture(server, args, output):
    with sync_playwright() as p:
        options = {'headless': True}
        if args.chromium:
            options['executable_path'] = args.chromium
        browser = p.chromium.launch(**options)
        page = browser.new_page(viewport={'width': 1280, 'height': 1000}, device_scale_factor=2)
        page.goto(f'http://127.0.0.1:{server.server_port}/#Resizable')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Resizable"')
        page.evaluate('document.fonts.ready')
        for mode in ['light', 'dark']:
            page.evaluate("mode=>{const input=document.querySelector('#theme');input.value=mode==='dark'?'1':'0';input.dispatchEvent(new Event('change'))}", mode)
            page.wait_for_function("mode=>document.body.classList.contains('dark')===(mode==='dark')", arg=mode)
            page.wait_for_timeout(100)
            page.locator('#preview').screenshot(path=str(output / f'cui-workspace-{mode}.png'))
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
    art.thumbnail((520, 360), Image.Resampling.LANCZOS)
    card.paste(art, (664, 28))
    screenshot = Image.open(output / 'cui-workspace-light.png').convert('RGB')
    screenshot.thumbnail((480, 210), Image.Resampling.LANCZOS)
    x, y = 665, 354
    draw.rounded_rectangle((x-5,y-5,x+screenshot.width+5,y+screenshot.height+5), radius=8, fill='#dfe4dc')
    card.paste(screenshot, (x, y))
    draw.line((55, 548, 1145, 548), fill='#dfe4dc')
    draw.text((57, 577), 'Components / Documentation / Live examples', font=small, fill='#626d65')
    draw.text((887, 577), 'matteo.merola.co/cui', font=small, fill='#226349')
    card.save(output / 'cui-social.png', optimize=True)


if __name__ == '__main__':
    main()
