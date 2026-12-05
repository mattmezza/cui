# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Real WASM shaping, geometry, and software pixels presented in headless Canvas."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
from threading import Thread

from playwright.sync_api import sync_playwright

FIXTURE = Path(__file__).resolve().with_name('shaped_text_fixture')
TILE_HOST = FIXTURE.parents[2] / 'web/modules/cui_shaped_text.js'


class QuietHandler(SimpleHTTPRequestHandler):
    def log_message(self, *_args):
        pass


def check(page, scale):
    def snapshot(sample, spacing, variant=0, height=240, density=scale):
        return page.evaluate('args => probe.snapshot(...args)', [sample, spacing, variant, density, height])

    def uploaded():
        return page.evaluate('probe.lastUpload()')

    assert page.evaluate('probe.rejects()')
    for sample in range(7):
        for spacing in (6, -1):
            clusters = page.evaluate('([sample, spacing]) => probe.shaping(sample, spacing)', [sample, spacing])
            if sample in (0, 2, 3):
                assert clusters == 1, (sample, spacing, clusters)
            else:
                assert clusters > 1, (sample, spacing, clusters)

    for sample in (0, 2, 3):
        natural, tracked = snapshot(sample, 0), snapshot(sample, 6)
        assert natural == tracked and natural['red'] + natural['blue'] > 0, (natural, tracked)
    natural, tracked, tight = (snapshot(1, spacing) for spacing in (0, 6, -1))
    assert tracked['scale'] == scale and tracked['rows'] == 1 and tracked['red'] and tracked['blue']
    assert tracked['left'] == natural['left'] == tight['left']
    assert tracked['right'] - natural['right'] == 6 and natural['right'] - tight['right'] == 1
    for sample in (4, 5):
        natural, tracked = snapshot(sample, 0), snapshot(sample, 6)
        assert natural['red'] and tracked['hash'] != natural['hash'] and tracked['right'] > natural['right']
    wide = snapshot(6, 6)
    page.set_viewport_size({'width': 320, 'height': 360})
    narrow = snapshot(6, 6)
    assert wide['red'] and wide['blue'] and narrow['red'] and narrow['blue']
    assert narrow['rows'] > wide['rows'] and narrow['width'] == 312 and narrow['right'] < narrow['width']
    page.set_viewport_size({'width': 600, 'height': 360})
    assert snapshot(6, 6) == wide
    overlap = snapshot(7, 6)
    assert overlap['rows'] == 2 and 0 < overlap['bytes'] < 560 * 240 * scale * scale * 4 // 6
    assert uploaded() == overlap['bytes']
    assert snapshot(7, 6) == overlap and uploaded() == 0
    assert page.evaluate('probe.rejectsSmallTile()')
    assert page.evaluate('probe.rejectsMalformedClips()')
    assert snapshot(7, 6) == overlap and uploaded() == 0
    # The same cached glyphs still compose at their current position in the painter order.
    snapshot(7, 6, 7)
    assert uploaded() == 0
    assert snapshot(7, 6) == overlap and uploaded() == 0
    for variant in [1, 2, 3, 4, 5, 6]:
        changed = snapshot(7, 6, variant)
        assert 0 < uploaded() <= changed['bytes'], variant
        assert snapshot(7, 6, variant) == changed and uploaded() == 0, variant
    page.evaluate('probe.clearTiles()')
    assert snapshot(7, 6) == overlap and uploaded() == overlap['bytes']
    assert snapshot(7, 6, 10) == overlap and uploaded() == 0

    # An unchanged line keeps its tile while another line reflows or clips.
    wide = snapshot(7, 0, 8)
    page.set_viewport_size({'width': 500, 'height': 360})
    assert snapshot(7, 0, 8, height=160)['bytes'] == wide['bytes'] and uploaded() == 0
    page.set_viewport_size({'width': 140, 'height': 360})
    clipped = snapshot(7, 0, 8)
    assert clipped['blue'] < wide['blue'] and 0 < uploaded() < clipped['bytes']
    page.set_viewport_size({'width': 600, 'height': 360})
    assert snapshot(7, 0, 8) == wide and 0 < uploaded() < wide['bytes']
    clipped = snapshot(7, 0, 8, height=86)
    assert clipped['blue'] < wide['blue'] and 0 < uploaded() < clipped['bytes']
    assert snapshot(7, 0, 8) == wide and 0 < uploaded() < wide['bytes']

    # Empty tiles must not obscure text that enters the viewport on growth.
    page.set_viewport_size({'width': 140, 'height': 360})
    hidden = snapshot(7, 0, 9)
    page.set_viewport_size({'width': 600, 'height': 360})
    visible = snapshot(7, 0, 9)
    assert visible['bytes'] > hidden['bytes'] and 0 < uploaded() < visible['bytes']
    other_density = snapshot(7, 0, 9, density=3 - scale)
    assert uploaded() == other_density['bytes']
    assert snapshot(7, 0, 9) == visible and uploaded() == visible['bytes']
    if scale == 1:
        assert page.evaluate('probe.cacheBudget(129, 1)') == [516, 4, 516]
        assert page.evaluate('probe.cacheBudget(5, 512)') == [5 << 20, 1 << 20, 5 << 20]
    page.evaluate('probe.destroy()')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wasm', type=Path, required=True)
    parser.add_argument('--font', type=Path, required=True, help='Latin face with an fi ligature, such as Noto Sans')
    parser.add_argument('--rtl-font', type=Path, required=True, help='Arabic face, such as Noto Sans Arabic')
    parser.add_argument('--chromium', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(prefix='cui-wasm-shaped-text-') as directory:
        for source, name in ((FIXTURE / 'index.html', 'index.html'), (args.wasm, 'probe.wasm'),
                             (args.font, 'latin.ttf'), (args.rtl_font, 'rtl.ttf'),
                             (TILE_HOST, 'cui_shaped_text.js')):
            shutil.copyfile(source, Path(directory) / name)
        with ThreadingHTTPServer(('127.0.0.1', 0), partial(QuietHandler, directory=directory)) as server:
            thread = Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                with sync_playwright() as playwright:
                    browser = playwright.chromium.launch(headless=True, executable_path=args.chromium)
                    for scale in (1, 2):
                        page = browser.new_page(viewport={'width': 600, 'height': 360}, device_scale_factor=scale)
                        page.on('console', lambda msg: print(msg.text) if msg.type == 'error' else None)
                        page.goto(f'http://127.0.0.1:{server.server_port}/')
                        page.wait_for_function('window.probe || window.probeError')
                        error = page.evaluate('window.probeError')
                        assert error is None, error
                        check(page, scale)
                        page.close()
            finally:
                server.shutdown()
                thread.join()
    print('PASS: WASM tracking, clusters, reflow, clipped tile reuse and resize at DPR 1 and 2')


if __name__ == '__main__':
    main()
