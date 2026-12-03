# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Core contextual UTF-8 wrapping with real Chromium Canvas measurements."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import shutil
import statistics
import subprocess
import threading
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[2]
HTML = '''<!doctype html><canvas></canvas><script>
(async()=>{
 const module=await WebAssembly.compile(await(await fetch('probe.wasm')).arrayBuffer());
 const ctx=document.querySelector('canvas').getContext('2d'), decoder=new TextDecoder('utf-8',{fatal:true});
 const geist=await new FontFace('Probe Geist','url(geist.woff2)').load();
 document.fonts.add(geist);
 let e; let measures=0;
 function measure(text,size=16,family=0){
  ctx.font=`${size}px ${family?'"Probe Geist"':'monospace'}`;
  ctx.fontKerning=family?'normal':'none';
  return ctx.measureText(text).width;
 }
 const imports={};for(const i of WebAssembly.Module.imports(module)){
  (imports[i.module]??={})[i.name]=i.name==='canvas_width'?(ptr,length,size,family)=>{
   ++measures;return measure(decoder.decode(new Uint8Array(e.memory.buffer,ptr,length)),size,family);
  }:i.name==='proc_exit'?()=>{throw Error('WASI exit')}:()=>0;
 }
 e=new WebAssembly.Instance(module,imports).exports;e._initialize?.();
 if(e.probe_init())throw Error('init');
 window.probe={e,measure,snapshot(sample,width){
  if(e.probe_frame(sample,width))throw Error('frame');
  const bytes=new Uint8Array(e.memory.buffer,e.probe_text(),e.probe_length());
  const text=decoder.decode(bytes),encode=new TextEncoder();
  const family=sample>=6?1:0,size=family?38:16;
  const segments=Array.from(new Intl.Segmenter('en',{granularity:'grapheme'}).segment(text));
  const boundaries=new Set(segments.map(s=>encode.encode(text.slice(0,s.index)).length));boundaries.add(bytes.length);
  const rows=Array.from({length:e.probe_count()},(_,i)=>{
   const f=Array.from({length:10},(_,field)=>e.probe_row(i,field));
   const line=decoder.decode(new Uint8Array(e.memory.buffer,e.probe_row_text(i),f[8]));
   return {f,line,paragraph:decoder.decode(new Uint8Array(e.memory.buffer,e.probe_row_paragraph(i),f[7])),measured:measure(line,size,family),clusters:Array.from(new Intl.Segmenter('en',{granularity:'grapheme'}).segment(line)).length,
    valid:boundaries.has(f[0])&&boundaries.has(f[1])&&!!e.probe_boundary(f[0])&&!!e.probe_boundary(f[1]),
    spans:Array.from({length:f[6]},(_,j)=>Array.from({length:3},(_,field)=>e.probe_span(i,j,field)))};
  });
  const whole=measure(text,size,family);
  const isolated=segments.reduce((sum,part)=>sum+measure(part.segment,size,family),0);
  return {text,length:bytes.length,width:e.probe_width(),split:e.probe_split(),rows,measures,whole,isolated};
 }};
})().catch(error=>{window.probeError=String(error);throw error;});
</script>'''


def verify(snapshot, *, centered=False):
    rows = snapshot['rows']
    assert rows and snapshot['measures'] > 0, snapshot
    assert ''.join(row['line'] for row in rows) == snapshot['text'], snapshot
    offset = 0
    for index, row in enumerate(rows):
        start, end, x, y, width, height, _, paragraph_length, length, kind = row['f']
        assert kind == 2 and row['valid'] and row['paragraph'] == snapshot['text'], row
        assert start == offset and end - start == length and paragraph_length == snapshot['length'], row
        expected_x = 4 + (snapshot['width'] - row['measured']) / 2 if centered else 4
        assert abs(x - expected_x) < .02, row
        if centered:
            assert abs(width - row['measured']) < .02 and height == 48, row
            assert abs(y - (4.25 + index * 48)) < .02, row
        else:
            assert y == 4 + index * 20 and height == 20, row
            assert row['measured'] <= width + .2, row
        if width > snapshot['width'] + .1:
            assert row['clusters'] == 1, (snapshot, row)
        expected = []
        for a, b, red in ((0, snapshot['split'], 200), (snapshot['split'], snapshot['length'], 10)):
            if max(a, start) < min(b, end):
                expected.append([max(a, start), min(b, end), red])
        assert row['spans'] == expected, row
        offset = end
    assert offset == snapshot['length'], snapshot


def verify_kerned_word_wrap(page):
    # The whole word fits with kerning but not with isolated advances.
    # It must stay intact even when the full paragraph still wraps.
    word_width, isolated = page.evaluate('''() => {
        const word = 'AVAVAV', measure = text => probe.measure(text, 38, 1);
        return [measure(word), Array.from(word).reduce((sum, c) => sum + measure(c), 0)];
    }''')
    assert isolated - word_width > 2, (word_width, isolated)
    threshold = word_width + 9
    for width, first_line in ((threshold, 'AVAVAV'), (220, 'AVAVAV '),
                              (threshold, 'AVAVAV')):
        value = page.evaluate('(width)=>probe.snapshot(6,width)', width)
        assert len(value['rows']) > 1 and value['rows'][0]['line'] == first_line, value
        verify(value, centered=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/unicode-wrap-core-probe')
    parser.add_argument('--core-root', type=Path, default=ROOT, help='Optional older Core/Clay tree for regression proof')
    parser.add_argument('--chromium')
    parser.add_argument('--benchmark', action='store_true', help='Time end_frame on text-heavy frames')
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(ROOT / 'web/assets/fonts/geist.woff2', out / 'geist.woff2')
    core = args.core_root.resolve()
    assert subprocess.check_output(['zig', 'version'], text=True).strip() == '0.16.0'
    exports = ['probe_init', 'probe_frame', 'probe_count', 'probe_text', 'probe_length',
               'probe_width', 'probe_split', 'probe_boundary', 'probe_row', 'probe_row_text',
               'probe_row_paragraph', 'probe_span', 'probe_submit_long_paragraph',
               'probe_submit_labels', 'probe_finish_timed_frame']
    subprocess.run(['zig', 'cc', '-target', 'wasm32-wasi', '-mexec-model=reactor', '-std=c11', '-O1',
                    '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-I', str(core / 'include'),
                    '-I', str(core / 'third_party/clay'), str(ROOT / 'tests/web/unicode_wrap_fixture.c'),
                    str(core / 'src/core/cui.c'), '-lm', '-Wl,-z,stack-size=8388608',
                    *[f'-Wl,--export={name}' for name in exports], '-o', str(out / 'probe.wasm')], check=True)
    (out / 'index.html').write_text(HTML)
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *_args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(out)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(headless=True, executable_path=args.chromium)
            page = browser.new_page()
            errors = []
            page.on('pageerror', lambda error: errors.append(str(error)))
            page.goto(f'http://127.0.0.1:{server.server_port}')
            page.wait_for_function('window.probe || window.probeError')
            assert not page.evaluate('window.probeError'), errors
            for sample in range(6):
                snapshots = []
                for width in (240, 72, 28, 9, 160, 72):
                    value = page.evaluate('([sample,width])=>probe.snapshot(sample,width)', [sample, width])
                    assert abs(value['width'] - (width - 8)) < .01, value
                    verify(value)
                    snapshots.append(value)
                assert len(snapshots[1]['rows']) > len(snapshots[0]['rows']), snapshots
                assert [r['line'] for r in snapshots[1]['rows']] == [r['line'] for r in snapshots[-1]['rows']], snapshots
            kerned = page.evaluate('probe.snapshot(6, 1200)')
            assert kerned['isolated'] - kerned['whole'] > 4, kerned
            fitting_width = (kerned['whole'] + kerned['isolated']) / 2 + 8
            for width, row_count in ((fitting_width, 1), (220, 4), (fitting_width, 1)):
                value = page.evaluate('(width)=>probe.snapshot(6,width)', width)
                assert len(value['rows']) == row_count, value
                verify(value, centered=True)
            if core == ROOT or not args.benchmark:
                verify_kerned_word_wrap(page)
            arrows = page.evaluate('probe.snapshot(7, 1200)')
            assert arrows['whole'] - arrows['isolated'] > 4, arrows
            narrow = (arrows['whole'] + arrows['isolated']) / 2 + 8
            for width, fits in ((arrows['whole'] + 10, True), (narrow, False), (45, False)):
                value = page.evaluate('(width)=>probe.snapshot(7,width)', width)
                assert (len(value['rows']) == 1) == fits, value
                verify(value, centered=True)
            if core == ROOT or not args.benchmark:
                limits = page.evaluate('''() => {
                    const measure = text => probe.measure(text, 38, 1);
                    return [Math.max(measure('i iii'), measure('Wi')), measure('iiiW')];
                }''')
                assert limits[0] < limits[1], limits
                narrow = sum(limits) / 2 + 8
                for width, expected in ((narrow, ['i ', 'iii', 'Wi']),
                                        (220, ['i iiiWi']),
                                        (narrow, ['i ', 'iii', 'Wi'])):
                    value = page.evaluate('(width)=>probe.snapshot(8,width)', width)
                    assert [row['line'] for row in value['rows']] == expected, value
                    verify(value, centered=True)
            assert not errors, errors
            if args.benchmark:
                for width, expected_rows in ((80, 384), (40, 768), (0, 384), (0, 768)):
                    durations = page.evaluate('''([width,count]) => {
                      const e=probe.e, durations=[];
                      for(let i=0;i<51;i++){
                        const submission=width?e.probe_submit_long_paragraph(width):e.probe_submit_labels(count);
                        if(submission)throw Error('submit');
                        const start=performance.now();
                        const error=e.probe_finish_timed_frame();
                        const elapsed=performance.now()-start;
                        const rows=e.probe_count(), end=e.probe_row(count-1,1);
                        if(error||rows!==count||end!==(width?3072:14)||
                           (width&&e.probe_span(count-1,0,1)!==3072)){
                         throw Error(`width=${width}, expected=${count}, status=${error}, rows=${rows}, end=${end}`);
                        }
                        if(i>=10)durations.push(elapsed);
                      }
                      return durations;
                    }''', [width, expected_rows])
                    p50 = statistics.median(durations)
                    p95 = statistics.quantiles(durations, n=100, method='inclusive')[94]
                    kind = 'rows' if width else 'labels'
                    print(f'{expected_rows} {kind}, end_frame wall time p50={p50:.2f} ms p95={p95:.2f} ms')
            browser.close()
    finally:
        server.shutdown()
    print('Core Unicode wrapping PASS with Canvas measurements and centered Geist text')


if __name__ == '__main__':
    main()
