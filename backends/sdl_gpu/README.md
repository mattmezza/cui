# SDL GPU renderer

The Vulkan/SPIR-V adapter submits mesh commands through a dedicated vertex buffer
and premultiplied triangle pipeline. The fragment shader evaluates quadratic
coverage from interpolated ST derivatives; it never rasterizes a mesh bitmap.
The frame limit is 196608 mesh vertices and 32768 draw records. Invalid meshes
or capacity overflow reject the frame before the render pass changes the target.

The RGBA8 UNORM target retains the existing byte-domain primitive behavior. Linear
premultiplied paint is unpremultiplied, sRGB encoded, and premultiplied by alpha
and analytic coverage before ONE/ONE_MINUS_SRC_ALPHA blending. This conversion
preserves colors alongside byte primitives; it is not linear-light framebuffer
compositing. The native pixel tests require a real Vulkan device and window,
and exercise overlap, transformed placement, DPI clipping and curve coverage.

Coverage follows the frozen lockfile's `gpui-pre-wgpu 0.3.8` shader function
`src/shaders.wgsl::fs_path_rasterization`, including the norm of both S
derivatives in its0.001 solid fast path. Intel Vulkan readback checks numeric
coverage for ordinary and vertical-S triangles, mixed rectangle/mesh ordering,
borrowed vertices, mesh capacity failure and unknown-command rejection.

## Native text

Use the same `cui_font` for Core text geometry and SDL_GPU rendering. Solid and
span-colored glyphs use the native shaper's positioned coverage. Enable native
Bidi and check `CUI_TEXT_CAP_LETTER_SPACING` to use cluster letter spacing.
Uniform drawable scales through 16× use physical glyph rasters submitted in
logical coordinates. Unequal X/Y scales and scales above 16× use the 1× raster.
The 1024 × 1024 coverage atlas holds one density at a time and reuses glyph
coverage when only tracking or ink changes. Capacity failure rejects the frame.
If the swapchain size changes after preparation and the new size needs a
different text density, the adapter preserves the previous completed surface
when available and returns `false` so the host can submit a fresh frame.
Linear glyph gradients sample the resolved axis in the fragment shader.
The shader reads coverage from the same atlas. A painted command submits a
176-byte uniform with its projection, positions and colors. Pass the draw
list and stop arrays intact until the synchronous render call returns.

Run the windowless glyph preparation check through `test_local.py` with
`-R '^sdl_gpu_text$'`. With `CUI_GPU_TESTS=ON`, `sdl_gpu_gradient` forces SDL's
offscreen driver and checks Vulkan readback through a headless swapchain. The
optional `sdl_gpu_lifecycle` test exercises late-density-change recovery with a
Vulkan-capable display or with `SDL_VIDEO_DRIVER=offscreen` when the installed
Vulkan driver supports a headless swapchain.
