# Retained Notification Close appearance

The Close button is a Ghost Button in its own portal and focus scope. The
legacy card mounts it when hovered or expanded. The responsive card also
mounts it on the leading card before hover, with its own lane. Its semantic
name is Close. Its activation starts dismissal and the stack queues the
owner's Close event after exit. The Body and Actions slots, card activation,
timer and other cards each keep their existing ownership.

## Additive surface contract

Allow a retained Notification under Row/Column ancestry to copy one Close
override while open or closed. Root View is also a supported app root for
Notification appearance. A Notification itself cannot serve as the app root. The V1 record has optional
normal, hovered and pressed fills, icon ink, focus ink, focus treatment,
cursor, corner radii and an embedded icon key. Use the existing Button focus
modes and publish a common cursor enumeration with the values already used
by Disclosure. The Close icon remains at the existing size and has the same
semantic name. Supply a bounded, null-terminated catalog name or path for
a glyph override. Arbitrary SVG loaders and resource handles have separate
ownership contracts.

Apply fills through the shared Button style phases. An omitted fill uses the
current theme for that phase, including when the normal fill is overridden.
Pressed supersedes hovered. The Button's existing focus-visible gate and
focus treatment select the focus paint. The close callback, portal placement,
hit region, focus order, responsive lane and transition timing stay in the
existing code. Fade authored colors on the stack clock. Changes to appearance
do not emit events. A hidden Close button keeps its configuration until it
is submitted again.

Keep a fixed, pointer-free V1 record behind a single optional retained
allocation. A size symbol allows older shared providers to be detected.
A successful call replaces the whole override. A zero mask or null with size
zero restores the theme. Active fields and reserved header values are
validated before mutation. Reset and node removal free the record.
Unrecognized or unembedded icons fail validation and leave existing art in
place. Explicit transparent ink, square corners and the default cursor are
valid present values.

## Review and verification

- Use the real Button renderer to preserve state precedence, focus behavior,
  and stable semantic geometry. A new overlay or second interactive control
  would interfere with dismissal, hit testing and accessibility.
- Keep the card and Close override separate so either can fall back to the
  theme independently. Existing immediate Notification calls and card APIs
  continue using the same layout, painting and event paths.
- First validate the retained C bridge and demonstrate it in the Reports
  workspace. Follow with typed language builders when the C surface passes.
- Exercise actual headless paint commands and pixels, pointer feedback and
  capture, keyboard and accessibility dismissal, hover-only visibility,
  animated exit, independent reset, and stale-handle safety. Existing canvas
  checks should still pass for unstyled Notifications.
