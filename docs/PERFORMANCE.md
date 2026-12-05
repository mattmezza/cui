# Measured performance

Development host: Intel Core Ultra 5 235U (14 logical CPUs), Arch Linux x86_64 kernel7.2.8, GCC16.2.1, default unoptimized CMake build. `./build/cui_bench`:500 frames composing100 boxes+text at800×600, Clay culls outside viewport;28000 visible draw commands total. CPU `clock()` measurement:98.079ms total /0.196ms per composed frame in the initial run. This is CPU layout/draw-list generation, not end-to-end GPU frame time, and excludes renderer/text shaping and OS scheduling. Reproduce with `make bench`; numbers are not a comparison to other frameworks.

SDL_Renderer has bounded persistent glyph textures (256 LRU entries,4MiB coverage budget), text tint reuse tested. SDL_GPU has a1024×1024 grayscale atlas with4096 cached masks and32768 per-frame quad entries; uploads only after newly cached glyph masks. Atlas exhaustion returns failure instead of claiming successful output. GPU batching/regression thresholds and workload-specific measurement remain pending.

## Quiet text fields

A focused editable field changes its caret every 500 ms during normal idle
blinking. The WASM gallery schedules those edges through
`cui_get_redraw_schedule()`. Headless Chromium advances a controlled browser
clock across three successive edges and counts one submitted frame at each
edge and zero in between. Typing during the hidden phase repaints promptly
and restarts the visible phase. With reduced motion the focused caret stays
visible and submits zero frames over the subsequent 600 ms.

This measures submitted frames. The scheduled host still runs composition,
layout and paint on each frame it submits. On SDL3, `cui_sdl3_wait_redraw()`
lets a manual host sleep until the next edge, with input able to wake it
earlier. The headless SDL regression checks that elapsed waiting and time spent
before the wait both advance the caret. The responsive starter uses
`cui_sdl3_run_with_options` for the same scheduling in the SDL-owned loop.
Headless SDL callback checks cover a quiet blink, early typing, a 620 ms reduced
motion interval without a submitted frame, and shutdown with a pending timer.
Sleeping between frames depends on SDL's event-wait support. Physical macOS and
Windows behavior remains to be measured.
[Browser regression](../tests/web/test_ime.py) · [Host scheduling](CORE.md#redraw-scheduling)

## Wrapped paragraph draw lists

Core keeps the validated paragraph and each wrapped row's byte range. It uses
those ranges directly when emitting draw commands for explicit paragraphs and
contextual lines. Ordinary text can contain several hard paragraphs and still
locates the enclosing paragraph during conversion.

The headless Chromium fixture submits a 3,072-byte paragraph with one color span
and fixed 10 px advances. Each configuration warms 10 frames and measures 41
calls to `cui_end_frame` with `performance.now()`. Both builds use Zig 0.16.0,
WASM `-O1`, the same fixture and host, and the same two-CPU affinity. Submission,
browser font shaping, pixel rendering and presentation fall outside the timed
interval. Values are p50 / p95 wall time in milliseconds for this workload.

| Width | Rows | Before `51e59fbf0` | With validated ranges |
| ---: | ---: | ---: | ---: |
| 80 px | 384 | 6.10 / 10.40 | 0.20 / 0.30 |
| 40 px | 768 | 12.20 / 12.40 | 0.40 / 1.20 |

To reproduce with Zig 0.16.0 and the pinned Playwright browser available, run
the probe against the current Core and the same fixture against the old Core.

```sh
mkdir -p build/paragraph-before
git archive 51e59fbf0 src/core include third_party/clay | tar -x -C build/paragraph-before
uv run tests/web/test_unicode_wrap_core.py --core-root build/paragraph-before --benchmark
uv run tests/web/test_unicode_wrap_core.py --benchmark
```

### Many separate labels

Core carries each text element's frame-owned metadata through width measurement,
wrapping and draw-list conversion. A label can find its source and paint owner
directly. The record uses that owner's pointer in place of a redundant length,
which is already available from the source range.

The same fixture also submits 384 and 768 separate, one-line labels in a column.
These measurements use the `cui_end_frame` interval and the same settings as the
paragraph workload above. Values are p50 / p95 wall time in milliseconds.

| Labels | Before `e57d0cc95` | With direct metadata |
| ---: | ---: | ---: |
| 384 | 0.30 / 0.50 | 0.20 / 0.30 |
| 768 | 1.00 / 1.10 | 0.30 / 0.40 |

Use `e57d0cc95` in the `git archive` command above to reproduce this baseline.

## Shaped text in the WASM gallery

The opt-in shaped gallery reuses its font-owned glyph coverage. Each face
has 128 cache slots with up to 16 KiB of coverage per slot. The three-face
static font benchmark setup can retain up to 6 MiB of coverage plus slot
metadata. A supplied variable face can open up to nine independent weight
instances that borrow the same font bytes. Glyph coverage is allocated on
demand per instance. Larger glyphs bypass the cache.
The Draw V2 text painter can read a source cell directly when the raster
and destination grids match. Resampled text keeps the bilinear path.
Both paths preserve clipping and distinguish zero-coverage cells from
pixels outside the glyph.

The shaped renderer also reuses finished Canvas tiles from the previous
frame. A tile matches by text command order, exact rendering inputs,
viewport, device scale and effective clip. Up to 128 commands can carry
over, bounded by 4 MiB of RGBA payload and 256 KiB of copied keys, plus
Canvas and JavaScript overhead. The current frame can prepare up to 16 MiB
of tile payload. Uncached commands still paint in order. Composition and
layout run for every frame.

Headless Chromium 149, Core Ultra 5 235U, Arch Linux x86-64, two
logical CPUs. Each workload warms 30 frames and measures 60 calls to the
gallery's frame renderer, one per animation frame. The DataTable
alternates the pointer between two visible rows of the 1,000-row demo.
Theme draws the mixed-direction gradient sample at 30 px. Northstar shows
its Overview page. The changing-width workload changes the preview width
before each timed frame. Reduced motion is active so scheduled animations
do not alter the workload.

All timings are p50 / p95 in milliseconds.

| Workload | Canvas | Original shaped | Shaped with glyph cache | Shaped with glyph and tile caches |
| --- | ---: | ---: | ---: | ---: |
| Theme, 1280 px, DPR 1 | 9.90 / 20.40 | 24.15 / 36.10 | 13.30 / 24.70 | 3.50 / 8.90 |
| Theme, 390 px, DPR 2 | 16.95 / 29.10 | 33.65 / 53.10 | 18.90 / 30.20 | 3.40 / 5.90 |
| Theme with 3 px tracking, 390 px, DPR 2 | — | 34.85 / 49.60 | 19.70 / 33.30 | 4.60 / 6.00 |
| DataTable hover, 1280 px, DPR 2 | 4.10 / 7.60 | 18.60 / 24.50 | 10.70 / 19.80 | 4.70 / 10.00 |
| Northstar, 1280 px, DPR 2 | 3.60 / 8.40 | 31.10 / 39.20 | 22.10 / 29.70 | 5.15 / 10.90 |
| Northstar, 1280 px, DPR 2, changing preview width | 13.70 / 15.20 | — | — | 31.30 / 34.30 |

Times cover synchronous layout and draw submission, including
accessibility DOM updates. Browser compositor work and display latency fall
outside the timed interval. The shaped builds use the same WASI SDK 34
MinSizeRel settings and font files. The Canvas build uses Zig 0.16.0 at
`-O2` with browser-resolved fonts. The changing-width result is from
Chromium and the shaped profile remains opt-in.

Before tile reuse, DataTable at DPR 2 uploaded 347,332 bytes of shaped
tiles through Canvas `putImageData`. Northstar uploaded 922,012 bytes.
The 390 px Theme uploaded 1,240,504 bytes at natural spacing and 1,326,776
bytes with tracking. With reuse, the sampled warm frames for those demos
uploaded zero tile bytes. Northstar uploaded 922,012 bytes again when the
width changed. The Canvas Theme still uploaded 523,116 bytes at DPR 2.
These are explicit transfers and exclude browser-internal copies.
The benchmark also reports the current WASM linear memory size, which can
differ from resident memory and excludes Canvas storage.

With the same pinned regex archive in both builds, the shaped build with
Adwaita Sans and Mono took 7.30 / 15.10 ms for steady Northstar and
28.00 / 32.70 ms during preview resize. The corresponding Canvas times
were 3.70 / 8.70 ms and 13.70 / 15.00 ms. The shaped module was 6.27 MB
raw and 2.24 MB with local gzip, plus 4.94 MB of raw font files. The Canvas
module was 13.84 MB raw and 5.24 MB with local gzip. These are stored
payload sizes. Actual transfers depend on browser caching and server encoding.

Keeping tiles whose glyphs are unaffected by the resize cut the sampled
Northstar resize upload from 852,896 to 29,104 bytes. In the follow-up
Chromium 149 run with the same font files, regex archive and workload,
Northstar's shaped resize took 21.60 / 29.60 ms. Canvas took 13.05 / 20.50 ms.
At a steady width, shaped Northstar took 8.20 / 12.20 ms and Canvas took
4.15 / 6.10 ms. Both steady profiles uploaded zero tile bytes. The two
runs measure CPU frame submission and their timings vary with host load.
The resized Northstar frame matches a cold redraw pixel for pixel.

Build the [shaped profile](TYPOGRAPHY_ROADMAP.md#shared-shaper-in-wasm)
and the ordinary gallery from the same revision with the same regex
setting. Set the two directories below to those builds. The baseline
shaped build is `ab7377420`. The shaped build with glyph caching and
direct sampling is `65d524ef7`.

```sh
uv run tests/web/bench_gallery_typography.py \
  --canvas-directory "$CUI_CANVAS_GALLERY" \
  --shaped-directory "$CUI_SHAPED_GALLERY"
```

## Retained bridge startup allocations

On Linux x86-64 the bridge node record fell from 73,440 to 6,848 bytes.
Only live Attachment nodes now allocate the 66,600-byte state that owns
their title animation and tooltip. The event record also returned from
80 to 72 bytes by sharing storage for text and ButtonGroup snapshots.

At the default limits of 256 nodes and 256 events, the four bridge
constructor allocations total 1,785,928 bytes, down from 18,902,120 bytes
before these changes. The calculation uses the compiled record sizes and
includes the reserved node at index zero. It excludes allocator overhead,
Core and native host allocations, and resources owned by live nodes.
These are allocation requests. Resident memory depends on which pages
the app touches and how many Attachments it creates.

The [frozen bridge regression](../tests/test_bridge_icon_legacy.py) checks
draw commands, nontext pixels and events against its original fixture. Its
allocation checks keep the same constructor allocation counts and event
record sizes and enforce the frozen node and total byte limits.

## Native DataTable inbox

The SDL software fixture keeps the viewport and columns constant and moves
the pointer between rows halfway through a 1,000- or 10,000-message inbox.
Each measured frame processes two motion events and checks that the last one
determines the highlighted row in the submitted draw list. Both model sizes
call the renderer for 30 virtual cells and emit 166 draw commands per frame.
One native wheel tick then moves the inbox by 48 logical pixels.

After those timed frames, the test also prepends a new message while the
viewport starts halfway through a row. It checks that the selected key and
its cell's vertical position and keyboard focus stay fixed, that the latest pointer sample
highlights the correct key on the rebind frame, and that Down moves selection
to the following message. The cell callback still runs only within the
viewport and its overscan. The timings below exclude the rebind.

Private X11 with SDL 3.4.18, SDL software rendering, vsync off, Inter, GCC
16.2.1 Release, and one CPU on the Core Ultra 5 235U. Measured 90 warm frames
per size. Values are p50 / p95 wall time in milliseconds.

| Rows | SDL poll | CUI composition | SDL software render and present | Total |
| ---: | ---: | ---: | ---: | ---: |
| 1,000 | .009 / .016 | .166 / .205 | 4.737 / 4.883 | 4.909 / 5.087 |
| 10,000 | .008 / .015 | .161 / .201 | 4.744 / 4.911 | 4.918 / 5.102 |

Timing starts just before SDL polling and ends when software submission and
present return. Physical input, scanout, display latency, model binding and
sorting fall outside that interval. This workload submits a virtual window
and reuses the bound model throughout. The test asserts work counts and
same-frame hover. Timings are diagnostic and vary across hosts.

```sh
cmake --build build --target test_sdl_inbox_hover
python scripts/test_local.py --build-dir build -- -R '^sdl_inbox_hover$' -V
```

### Retained C DataTable snapshots

The optional bridge setter owns a copy of every submitted cell and builds
key indexes for the actual row count. Replace the snapshot when data changes
and reuse it across frames. A requested capacity of 10,000 with zero rows
allocates only the empty matrix and a minimal key index. The C bridge
allows 10,000 rows per opted-in table and 32 MiB of retained allocation
requests per app, including copied strings, metadata and Base indexes.
Allocator overhead and caller-owned inputs are excluded.

This fixture uses 128 ASCII bytes per cell, 2 or 16 columns, a 340×160
logical pixel table, GCC 16.2.1 Release and one CPU on the Core Ultra 5
235U. It measures mean CPU time for allocation, validation, copying,
indexing and replacement, and separately measures a steady headless
bridge step with no renderer. The allocation probe counts requested bytes
and observes both matrices while replacing one. Semantic cell counts
include overscan. The same source string is reused in the input fixture.

| Setter | Rows × columns | Replace | Steady step | Retained | Peak | Semantic cells |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Ordinary keyed | 32 × 2 | 13.2 µs | 73.0 µs | 13,670 B | 27,340 B | 10 |
| Capacity | 32 × 2 | 12.8 µs | 72.7 µs | 13,670 B | 27,340 B | 10 |
| Capacity | 1,000 × 2 | 394.2 µs | 72.8 µs | 388,854 B | 777,708 B | 10 |
| Capacity | 10,000 × 2 | 4.23 ms | 72.6 µs | 4,269,894 B | 8,539,788 B | 10 |
| Ordinary keyed | 32 × 16 | 99.7 µs | 122.1 µs | 78,728 B | 157,456 B | 20 |
| Capacity | 32 × 16 | 100.2 µs | 122.6 µs | 78,728 B | 157,456 B | 20 |
| Capacity | 1,000 × 16 | 3.26 ms | 122.6 µs | 2,418,952 B | 4,837,904 B | 20 |
| Capacity | 10,000 × 16 | 34.76 ms | 124.5 µs | 24,569,992 B | 49,139,984 B | 20 |

The largest wide replacement took 34.76 ms on this host. For data that
changes on every frame, consider the C11 [borrowed model](TABLE.md#virtual-datatable)
and its row-anchor helpers. Use the bridge setter for bounded owned snapshots.
This workload also sweeps allocator failures at every replacement allocation.
The ordinary keyed and opt-in rows above use the same current bridge build.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCUI_BUILD_BRIDGE=ON
cmake --build build --target test_bridge_data_table_capacity_allocations
CUI_TEST_DATA_TABLE_BENCHMARK=1 python scripts/test_local.py --build-dir build \
  -V -R '^bridge_data_table_capacity_allocations$'
~~~

## Core hover with individually submitted rows

`cui_bench_hover` submits every row into a 500×480 clipped box. It moves the
pointer across the visible rows and verifies exactly one matching ID after
the first frame. It queries all submitted IDs against the prior snapshot
before composing each new frame. This measures CPU time without a renderer.

GCC 16.2.1 Release, one CPU on the Core Ultra 5 235U, 25 measured frames
after the initial frame. Times are p50 / p95 in milliseconds.

| Rows | Hover before | Hover after | Whole frame before | Whole frame after |
| ---: | ---: | ---: | ---: | ---: |
| 100 | .010 / .011 | .002 / .002 | .101 / .108 | .092 / .103 |
| 1,000 | .697 / .709 | .010 / .014 | 4.061 / 4.120 | 3.367 / 3.807 |
| 4,000 | 10.701 / 11.012 | .038 / .041 | 56.922 / 58.750 | 46.340 / 47.675 |

The first query scans the clipped semantic snapshot for the pointer location.
Subsequent queries reuse up to 32 overlapping semantic indices. More than
32 overlaps can still require a scan for the requested ID. The foremost
focusable paint root is found across all overlaps. The cache uses 296 bytes
per context on the measured 64-bit build and makes no heap allocations.

### Box submission and semantic ancestry

Using the same workload, the next change replaces repeated scans of submitted
box IDs with a per-frame set keyed by the exact layout identity. Named boxes
still reject duplicate and aliased IDs. While resolving the semantic snapshot,
Core records the first matching semantic for each painted box. Parent lookup
can then walk actual layout ancestors directly.

| Rows | Submission before → after | End frame before → after | Whole frame before → after |
| ---: | ---: | ---: | ---: |
| 100 | .079 / .091 → .044 / .051 | .050 / .057 → .031 / .040 | .133 / .155 → .079 / .101 |
| 1,000 | 2.585 / 2.738 → 1.119 / 1.143 | .815 / .865 → .310 / .329 | 3.425 / 3.605 → 1.440 / 1.486 |
| 4,000 | 36.711 / 38.376 → 12.516 / 12.916 | 9.811 / 10.258 → 1.398 / 1.585 | 46.652 / 48.380 → 13.992 / 14.520 |

These are separate before/after runs on the same host and settings. The box ID
set uses the same eight bytes per configured element as the previous ID array.
Core clears the set after a frame with boxes, so reset work scales with the
configured element limit. The semantic owner field fits in existing box
metadata padding on the measured 64-bit layout.

Core still composes all submitted rows. The remaining CPU time and actual
rendering time depend on widget count and content. Use a virtualized component
for long lists when the layout permits it. The native DataTable workload above
also includes SDL rendering and presentation.

```sh
cmake --build build --target cui_bench_hover
./build/cui_bench_hover
```

## Textarea width resize

With wrapping off, a width-only resize can keep the measured rows and adjust
the horizontal scroll limit from the cached widest row. A simultaneous edit
can keep the rows before its paragraph. Font, metric and wrap-mode changes
invalidate the row cache, and folds or inline tokens use the full layout path.

The headless regression opens 200,000 lines and resizes across widths that
both fit and clip the longest line. It checks that each resize calls the host
text measurer fewer than 1,000 times, including a resize with a late edit. The
previous width-sensitive cache caused measurements across the entire document
on each width change. The same fixture checks scroll ranges and caret geometry.
It also exercises the width assigned by a later sibling with a 4 KiB frame
arena. Unwrapped paint copies the viewport's paragraphs so this step can
display the last row of the document within the frame budget.

```sh
cmake --build build --target test_textarea
python scripts/test_local.py --build-dir build -- -R '^textarea$'
```

## Hosted check scheduling

Portable CI runs at most two CTest processes at once and sets
`CMAKE_BUILD_PARALLEL_LEVEL=2` for nested consumer builds. Each test uses its own
process and temporary consumer directories; reference fixtures remain read-only.
On Linux, use `python scripts/test_local.py --build-dir build` to isolate the
display for local tests.

The portable Ubuntu Release job uses four workers for its primary compile on
GitHub's four-core public runner. The other portable builds, nested builds and
CTest keep two workers. [Runner specifications](https://docs.github.com/en/actions/reference/runners/github-hosted-runners#standard-github-hosted-runners-for-public-repositories)

| Successful Ubuntu Release job | Compile workers | Compile | CTest | Job total |
| --- | ---: | ---: | ---: | ---: |
| [Alpha.12 baseline](https://github.com/mattmezza/cui/actions/runs/45905181988/job/140200121683) | 2 | 933 s | 83 s | 1,026 s |
| [Alpha.13 precursor](https://github.com/mattmezza/cui/actions/runs/45915851860/job/140234881707) | 4 | 770 s | 94 s | 875 s |
| [Alpha.13 release](https://github.com/mattmezza/cui/actions/runs/45919514206/job/140246631179) | 4 | 430 s | 53 s | 490 s |

The four-worker jobs finished 151 and 536 seconds ahead of the two-worker
baseline. Their CTest times differed by 41 seconds with the same worker limit.
The jobs used different source revisions and hosted runners. The timings describe
observed wall time and leave the isolated effect of worker count undetermined.

The baseline Windows Debug job in [run 41249695765](https://github.com/mattmezza/cui/actions/runs/41249695765)
spent 165.88 seconds on `agent_skill_contract` and 98.43 seconds on
`binding_package_source_manifest`. Bounded overlap targets this serial cost;
these timings are a baseline, not measured savings from the scheduling change.
Hosted duration, memory use and any contention regressions still need comparison.

December 4 Windows Debug jobs exposed how much these tests can vary. The full
source archive test passed in 177 seconds in one run. In the next run, `npm pack`
reached its 120-second deadline, and two CMake configuration probes running
alongside it each reached their 60-second deadlines. The Windows archive test
now reserves both CTest slots. Its larger bounded timeout covers source staging,
the npm pack subprocess and the installed-source probe. The two configuration
probes have their own 180-second limits on Windows. Other platforms keep their
existing limits. [Earlier job](https://github.com/mattmezza/cui/actions/runs/47389331296/job/145238139890)
· [Timed-out job](https://github.com/mattmezza/cui/actions/runs/47400493685/job/145277304426)

The next [Windows Debug run](https://github.com/mattmezza/cui/actions/runs/47418946422/job/145342062783)
completed the isolated package check in 109.60 seconds and both requirement
probes within 25 seconds. Its DropdownButton distribution check timed out. That test also configured
a second docless package tree. The source-manifest check already
configures the packaged bridge and root CMake projects without docs, then
builds and tests two package consumers. The DropdownButton check tests the
standalone C definitions, C++ header and generation under a Windows code page.

Alpha.22 portable Release spent 131.48 seconds on `agent_skill_contract`
on Windows and 67.96 seconds on macOS. It was the last test to finish on
both, about 89 and 44 seconds after the last other test respectively.
[Windows job](https://github.com/mattmezza/cui/actions/runs/46940171179/job/143672277118)
· [macOS job](https://github.com/mattmezza/cui/actions/runs/46940171179/job/143672277395)

Portable Debug runs the offline skill suite on every platform. The dedicated
skill jobs cover Python 3.9 and 3.12. Portable Release skips only the duplicate
`agent_skill_contract` run, which exercises Python scripts and repository archives
without loading the compiled library. Release checks still cover generated
skill freshness and package consumers. Local CTest includes the full suite.
The historical test times show where the delay occurred. Hosted savings will
depend on how the runner schedules the remaining tests.

The installed-bindings job validates the embedded and source-only Go artifacts
in independent clean consumers. The same Rust crate is built and exercised once
alongside the embedded Go artifact. The runner still checks that the installed
executables work after removing build sources and blocking compiler tools.
Hosted timing for this change is pending.

### Release tag scheduling

The two alpha.6 version tags triggered six additional workflow runs after the
same commit passed the main-branch release checks. GitHub reported 38 started
jobs and 13,015 seconds (about 217 minutes) summed across job start-to-finish
times. This sum includes successful and failed jobs and measures neither wall
time nor billed minutes. The build and evidence runs alone accounted for 12,213
seconds. [Library-tag build](https://github.com/mattmezza/cui/actions/runs/45734713874)
· [Go-tag build](https://github.com/mattmezza/cui/actions/runs/45734713599)
· [Library-tag bindings](https://github.com/mattmezza/cui/actions/runs/45734713629)
· [Go-tag bindings](https://github.com/mattmezza/cui/actions/runs/45734713625)
· [Library-tag Speech](https://github.com/mattmezza/cui/actions/runs/45734713957)
· [Go-tag Speech](https://github.com/mattmezza/cui/actions/runs/45734713556)

Branch pushes and pull requests continue to qualify source. The build,
native binding and optional Speech workflows now filter push events to branches.
Speech keeps its existing path filter, and bindings and Speech remain available
through manual dispatch. Pages already builds and deploys on main pushes.
Both alpha.7 tags resolved to the verified main revision. GitHub reported zero
tag-triggered push runs when checked 68 seconds after the push.
[Alpha.7 scheduling receipt](validation/alpha7-release.json)

## Browser probe transport

Eleven standalone headless browser probes use `route_wasm_probe` from
`tests/web/wasm_probe.py`. The helper serves the compiled reactor as
`application/wasm` through Playwright request interception.
Create the Chromium page with `offline=True` and pass the returned URL to
`WebAssembly.compileStreaming(fetch(url))`. The page receives the exact
local file. This avoids expanding each byte into a Playwright argument.

One Linux comparison used the same 5,954,126-byte Popover appearance reactor,
Zig 0.16.0, Playwright 1.58.0 and one CPU at nice 19. Each run opened a fresh
headless browser and passed the same eight Canvas cases. Timings exclude Zig
compilation. Peak RSS comes from Linux `getrusage`. The child column reports
the largest peak for a reaped child.

| Transport | Elapsed | Python peak RSS | Child peak RSS |
| --- | ---: | ---: | ---: |
| Playwright integer array | 70.893 s | 2,666,500 KiB | 1,413,528 KiB |
| Intercepted binary fetch | 2.133 s | 72,392 KiB | 257,576 KiB |

Run `uv run tests/web/test_popover_appearance.py --output build/popover-appearance-probe`
for the end-to-end fixture. The local comparison isolates the browser phase.
Hosted shard timings still need measurement.

### Pages browser setup

Pages uses Playwright's pinned Chromium headless shell and bundled FFmpeg.
The browser cache key includes the installation mode and Playwright version.
Browser probes let Playwright select its installed executable. The optional
`--chromium` argument lets developers test a different local binary.
Each shard installs or reuses the pinned browser and verifies that it starts.
If the runner is missing shared libraries, the shard installs Playwright’s
Chromium system dependencies and retries the launch. Every shard tests the same
built gallery artifact. Deployment waits for all five shards.

In the [three-shard baseline](https://github.com/mattmezza/cui/actions/runs/47279397861)
the longest browser shard took 10 minutes 49 seconds. The build took 3 minutes
2 seconds, and the deploy job took 15 seconds. The five-shard split preserves all
88 browser check steps. Based on the recorded step durations, the new groups
each carry 5 minutes 6 seconds to 5 minutes 47 seconds of checks, plus runner
setup. Two additional runners perform setup and download the same artifact.
The first [five-shard run](https://github.com/mattmezza/cui/actions/runs/47281687227)
took 11 minutes 27 seconds from push to verification, compared with 14 minutes
16 seconds for the baseline. Its longest browser shard took 7 minutes
48 seconds. Runner speed and cache warmth vary across runs.

The Resizable audit starts each isolated browser case at its target viewport
and component route. One local comparison on the same gallery build and
Chrome Headless Shell 149.0.7827.55 took 62.4 seconds before the change and
57.8 seconds after it. All 24 mouse, touch, disabled and keyboard case results
matched. Hosted workflow savings have not been measured.

## Generated output timestamps

The SDK, amalgamation and agent-skill generators compare generated bytes with
existing files before writing. Identical generation preserves file modification
times, avoiding timestamp-only invalidation of C/C++ consumers, Go wrapper
translation units and bundled SDK sources. This is not a build cache: generation
and freshness checks still compute their outputs, and changed/missing files are
written normally. SDK provenance is still recalculated; a changed revision or
source-diff receipt changes its bytes and therefore its timestamp.

Previously, all SDK wrappers/sources and all distribution headers were rewritten
even when identical. Running the canonical sequence after a documentation-only
change could therefore mark both native header consumers and foreign SDK
consumers dirty independently. Skill resources were also always rewritten,
although that alone does not establish a native compile dependency. No rebuild
count or elapsed-time saving is claimed without a measured build comparison.

Run the small offline entrypoint regression with
`python tests/test_generator_writes.py`. It uses temporary mini-repositories and
checks fixed nanosecond timestamps, output repair, changed input, read-only
`--check` failures and existing stale-file policy. It performs no compilation,
dependency installation or canonical generation. SDK obsolete files/wrappers
still require explicit review; amalgamation still leaves unrelated files alone.
Use the normal SDK → amalgamation → skill sequence and freshness checks when
updating actual generated resources.
