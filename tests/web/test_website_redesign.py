#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Headless regression for the public home, docs and live gallery shell."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright


class ProjectPages(SimpleHTTPRequestHandler):
    def translate_path(self, path):
        # Exercise the actual project-Pages prefix, including deep-link reloads.
        if path.startswith('/cui/'):
            path = path[4:]
        return super().translate_path(path)

    def log_message(self, *_):
        pass


def verify_initial_home(browser, base):
    page = browser.new_page()
    try:
        # A missing or slow runtime must not leave the home hero behind
        # the component gallery placeholder.
        page.route('**/gallery.wasm', lambda route: route.abort())
        page.goto(base, wait_until='networkidle')
        assert page.locator('#home-page h1').is_visible()
        assert page.locator('#gallery-page').is_hidden()
        assert page.locator('#sidebar').is_hidden()
        assert page.get_by_role('link', name='Download native source').is_visible()
        assert page.evaluate('window.cuiGallery === undefined')
        page.goto(base + 'components/button/', wait_until='networkidle')
        assert page.locator('#home-page').is_hidden()
        assert page.locator('#gallery-page').is_visible()
    finally:
        page.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--url', help='Optional published Pages base URL')
    parser.add_argument('--chromium')
    parser.add_argument('--screenshots', type=Path)
    args = parser.parse_args()
    server = None
    if args.url:
        base = args.url.rstrip('/') + '/'
    else:
        server = ThreadingHTTPServer(('127.0.0.1', 0), partial(ProjectPages, directory=str(args.directory)))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        base = f'http://127.0.0.1:{server.server_port}/cui/'
    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            verify_initial_home(browser, base)
            context = browser.new_context(viewport={'width': 1440, 'height': 1000}, permissions=['clipboard-read', 'clipboard-write'], color_scheme='light')
            page = context.new_page()
            errors = []
            page.on('pageerror', lambda error: errors.append(str(error)))
            shell_requests = []
            page.on('request', lambda request: shell_requests.append(urlsplit(request.url)))
            page.goto(base)
            page.wait_for_function('window.cuiGallery && document.body.classList.contains("home-route")')
            page.evaluate('document.fonts.ready')
            shell_assets = [url for url in shell_requests
                            if url.path.endswith(('.js', '.css', '.woff2'))]
            scripts = [url for url in shell_assets if url.path.endswith('/gallery.js')]
            assert len(scripts) == 1, scripts
            prefix = scripts[0].path.removesuffix('gallery.js')
            assert prefix.startswith('/cui/gallery-assets/'), prefix
            assert {prefix + asset for asset in ('gallery.css', 'gallery.js', 'secure_input.js',
                    'modules/cui_usage.js', 'modules/cui_control_shadow_usage.js',
                    'assets/fonts/geist.woff2', 'assets/fonts/geist-mono.woff2')} <= {url.path for url in shell_assets}
            assert all(url.path.startswith(prefix) and not url.query for url in shell_assets), shell_assets
            assert any(url.path == prefix + 'gallery.wasm' and not url.query for url in shell_requests), shell_requests
            assert page.locator('#home-page h1').inner_text() == 'Make something\nworth clicking.'
            assert page.locator('#sidebar').is_hidden()
            assert page.evaluate('document.fonts.check("16px Geist") && document.fonts.check("16px \\"Geist Mono\\"")')
            page.wait_for_function('''() => {
                const img = document.querySelector('.hero-object img');
                return img.complete && img.naturalWidth > 0;
            }''')
            workspace = page.locator('.workspace-preview')
            workspace.scroll_into_view_if_needed()
            page.wait_for_function('document.querySelector(".media-light img").currentSrc.endsWith("cui-workspace-light.png")')
            assert page.locator('.menu-search-icon').is_visible()
            page.get_by_role('link', name='Open live demo').click()
            page.wait_for_function('window.cuiGallery?.renderedComponent==="Northstar workspace"')
            assert page.locator('link[rel=canonical]').get_attribute('href').endswith('/cui/examples/northstar/')
            live_description = page.locator('meta[property="og:description"]').get_attribute('content')
            assert 'responsive navigation' in live_description
            page.reload()
            page.wait_for_function('window.cuiGallery?.renderedComponent==="Northstar workspace"')
            assert page.locator('meta[property="og:description"]').get_attribute('content') == live_description
            page.locator('.brand').first.click()
            page.wait_for_function('document.body.classList.contains("home-route")')
            page.get_by_role('link', name='Read the source and build guide').click()
            page.wait_for_function('document.querySelector("#docs-title").textContent.startsWith("Northstar")')
            page.locator('.brand').first.click()
            page.wait_for_function('document.body.classList.contains("home-route")')
            with page.expect_download() as downloaded:
                page.get_by_role('link', name='Download native source').click()
            assert downloaded.value.suggested_filename == 'cui-native.tar.gz'
            assert downloaded.value.failure() is None
            for button, code in [('copy-install', 'install-code'), ('copy-quickstart', 'quickstart-code')]:
                page.locator('#'+button).click()
                expected = page.locator('#'+code).text_content()
                assert page.evaluate('navigator.clipboard.readText()') == expected
            page.locator('#menu').click()
            assert page.locator('#search').evaluate('(e)=>e===document.activeElement')
            page.locator('#menu').click()
            page.keyboard.press('/')
            assert page.locator('#search').evaluate('(e)=>e===document.activeElement')
            page.locator('#search').fill('Button')
            page.locator('#catalog a', has_text='Button').first.click()
            page.wait_for_function('cuiGallery.renderedComponent==="Button"')
            assert not page.locator('#sidebar').is_hidden()
            page.locator('#search').fill('')
            # Every frozen manifest entry must still be routable and render real WASM.
            names = page.evaluate('cuiGallery.catalog.components.map(c=>c.name)')
            assert len(names) == 78
            for name in names:
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>cuiGallery.renderedComponent===name', arg=name)
            page.goto(base+'docs/native-app-starter/')
            page.wait_for_selector('#docs-content pre')
            assert page.locator('#docs-title').inner_text() == 'Build your first native CUI app'
            assert page.locator('#docs-markdown').get_attribute('href')
            assert '/cui/' in page.locator('link[rel=canonical]').get_attribute('href')
            if args.screenshots:
                args.screenshots.mkdir(parents=True, exist_ok=True)
                page.screenshot(path=str(args.screenshots/'docs-desktop.png'))
            page.reload()
            page.wait_for_selector('#docs-content pre')
            page.locator('.brand').first.click()
            page.wait_for_function('document.body.classList.contains("home-route")')
            # System appearance follows the browser, explicit appearance wins, both persist.
            page.emulate_media(color_scheme='dark')
            page.wait_for_function('document.body.classList.contains("dark")')
            page.locator('#palette-trigger').click()
            light_id = page.evaluate('cuiGallery.themes.find(t=>t.mode==="light").id')
            page.locator(f'[data-palette="{light_id}"]').click()
            assert not page.locator('body').evaluate('(e)=>e.classList.contains("dark")')
            page.reload()
            page.wait_for_function('window.cuiGallery')
            assert not page.locator('body').evaluate('(e)=>e.classList.contains("dark")')
            for width in [1440, 960, 700, 390, 320]:
                page.set_viewport_size({'width':width, 'height':900})
                assert page.evaluate('document.documentElement.scrollWidth <= innerWidth'), f'Overflow at {width}'
                assert page.locator('.hero-actions .action-primary').is_visible()
                assert page.locator('.benefit-icon').first.evaluate('(e)=>e.scrollHeight<=e.clientHeight')
                assert page.locator('header').evaluate('(e)=>e.scrollWidth<=e.clientWidth'), f'Header overflow at {width}'
                if width == 390:
                    workspace.scroll_into_view_if_needed()
                    page.wait_for_function('document.querySelector(".media-light img").currentSrc.endsWith("cui-workspace-light-mobile.png")')
                if args.screenshots and width in [1440,390]:
                    args.screenshots.mkdir(parents=True, exist_ok=True)
                    page.screenshot(path=str(args.screenshots/f'home-{width}.png'), full_page=True)
            page.set_viewport_size({'width':1440, 'height':1000})
            page.locator('#palette-trigger').click()
            page.locator('[data-palette="default-dark"]').click()
            workspace.scroll_into_view_if_needed()
            page.wait_for_function('document.querySelector(".media-dark img").currentSrc.endsWith("cui-workspace-dark.png")')
            page.evaluate('window.scrollTo(0,0)')
            if args.screenshots:
                page.screenshot(path=str(args.screenshots/'home-dark.png'))
            page.evaluate('location.hash="Button"')
            page.wait_for_function('cuiGallery.renderedComponent==="Button"')
            if args.screenshots:
                page.screenshot(path=str(args.screenshots/'gallery-desktop.png'))
            page.emulate_media(reduced_motion='reduce')
            assert page.locator('.hero-object img').evaluate('(e)=>getComputedStyle(e).animationName') == 'none'
            assert not errors, errors
            no_script = browser.new_page(java_script_enabled=False)
            no_script.goto(base)
            assert no_script.get_by_role('heading', level=1).inner_text() == 'CUI: beautiful interfaces in portable C11'
            assert no_script.locator('#static-index').is_visible()
            no_script.goto(base + 'examples/northstar/')
            no_script.get_by_role('link', name='Read the source and build guide').click()
            assert no_script.url == base + 'docs/composed_apps/'
            assert no_script.get_by_role('heading', name='Northstar: a composed native CUI application').is_visible()
            browser.close()
            print('PASS: 78 live families, project-Pages reloads, fonts, media, clipboard, search, theme persistence, five viewport widths and reduced motion.')
    finally:
        if server:
            server.shutdown()
            server.server_close()


if __name__ == '__main__':
    main()
