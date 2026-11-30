# Tree row heights

| Surface | Existing layout and interaction | Proposed addition |
| --- | --- | --- |
| Base C | The caller owns the preorder data, options and frame state. Viewport and reveal use one fallback height. Pointer drops use the previously painted, clipped row bounds. | Borrow an optional parallel array of height overrides with the authored rows. Provide their projected offset and extent for custom layouts. |
| Styled C | The shared painter submits virtualized semantics and passive row content at the same fixed height. | Use the same model projection for semantics, scrollbar, row boxes, decorations and existing drop targets. |
| Retained C | The bridge owns model storage and authored Item handles. It rebuilds the projection during Step. | Set a height on an Item between steps. An Item move keeps its height. The shared layout applies it at the next Step. |
| WASM | The gallery submits immediate C and mirrors its semantics in the browser. | Give an existing file explorer example multiline rows with explicit heights. Verify geometry and pointer interaction headlessly. |
| Python, JavaScript, TypeScript, Go, Rust | The retained builders expose the fixed-height C component. | The component and all existing events remain supported. Dedicated row-height authoring remains open. |

Keep the existing C struct layouts and functions. Add a rebuild function
that borrows a parallel array of finite logical pixel heights. Zero uses
the Tree option's fallback height, positives are in [1, 4096], and NULL
uses uniform rows. The array shares the immutable lifetime of authored
rows. A failed rebuild preserves the previous model. A legacy rebuild
clears overrides. Expansion, collapse and filtering preserve them.

When first needed, allocate a bounded model-owned prefix projection with
one entry per capacity slot plus a sentinel. Each entry records the
sum of explicit heights and the number of fallback rows up to that
position. This supports a changing fallback height and out-of-view
rows without calling author code during geometry queries. Viewport lookup
uses binary search while mixed heights are active. The uniform path
retains direct arithmetic and needs no separate allocation. Report mixed
projection memory through the existing model accounting.

The application owns measuring dynamic content and rebuilding when authored
heights change. Measuring only submitted rows would leave unknown offscreen
positions, unstable scroll totals and unreliable reveal. Adding heights to
the existing public row or options structs would change their layout and
by-value ABI. Automatic measurement and resize-based scroll anchoring remain
separate work. Until changed explicitly the component keeps its current
logical scroll offset, clamped to the latest projection.

Preserve event vocabulary, ownership, ordering, timing, and disabled or
inert semantics. Ordinary wheel steps continue using the Tree-wide fallback
height; precise wheel and touch scrolling remain in logical pixels. Source
and destination release evidence still comes from the previous complete
frame. Test viewport boundaries, changed fallback, collapsed and filtered rows,
atomic validation, reveal of rows taller than the viewport, stale geometry,
paint and semantic alignment, and retained Item moves and reset.
