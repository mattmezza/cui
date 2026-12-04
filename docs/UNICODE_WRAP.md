# Source-compatible contextual wrapping

`cui_text_paragraph_colored(..., wrap=true, ...)` now computes visual rows at the
current frame's assigned width using the frozen runtime's actual candidate and
fallback policy. It retains all original UTF-8 bytes, including trailing spaces,
and intersects color spans with each final row. `wrap=false`, ordinary `cui_text`
and the existing unwrapped contextual APIs retain their previous behavior.

`cui_text_paragraph` also offers `CUI_TEXT_WRAP_ANYWHERE`. It fills each row
up to the last safe boundary that fits, using the same advances and cluster
preparation while skipping the word-candidate search. This policy preserves
explicit breaks, whitespace, byte ranges, alignment and the capacity contract.
[Usage](TEXT.md#choose-how-a-paragraph-wraps)

The word policy comes from gpui-pre **0.3.8**, the exact dependency of frozen GPUI Kit
commit `87d10ae5e1299d1be18670a37570c5402f952e34`. StyledText calls
`LineLayout::compute_wrap_boundaries`; its classifier is
`LineWrapper::is_word_char`. This is not the Unicode default word algorithm,
UAX #14, CSS line breaking, or the separate editor-oriented `wrap_line` helper.

The source considers ASCII letters/digits, its explicit Latin/Cyrillic/Vietnamese/
combining-mark/Bengali ranges, selected punctuation and three glue characters to
be word characters. A word character following an ASCII space creates a candidate;
a non-word character other than ASCII space creates a candidate after the first
non-space character. On overflow it selects the last candidate, otherwise falls
back before the overflowing item. Only ASCII space has that special whitespace
role; tabs and Unicode spaces follow their explicit classifier result. State and
advance accounting follow the measured LineLayout implementation, including its
preservation of spaces in the previous row. Nonbreaking glue still participates in
fallback when an entire token cannot fit, as in the source.

CUI deliberately restricts candidates and fallback to extended grapheme boundaries
and, when available, shaped-cluster boundaries. Combining sequences, emoji ZWJ/
modifier sequences, regional-indicator pairs, Hangul clusters and Indic conjuncts
stay intact. A single indivisible cluster wider than the width occupies its own
overflowing row. After a word break moves part of a word to a new row, Core
checks those clusters again from the new line start. A word that still exceeds
the width splits at a safe boundary. The requirement to preserve complete graphemes
takes precedence over a source platform that emits multiple glyph items for one
grapheme.

Existing `cui_config.text_geometry_line` supplies a full contextual shaped session.
Core queries the whole selected line's selection rectangles once, sorts them by
original byte offset, and unions shaped-cluster boundaries with grapheme boundaries.
Advances are copied into bounded frame storage and the session is released before
layout publication. The full range uses the provider's reported advance.
Untracked soft breaks use the stored cluster advances. Tracked layout queries
the provider when a soft break changes the contextual range. Native font
callers can use `cui_font_text_geometry_line`.

Hosts that supply measurements alone, including the Canvas gallery, measure
the whole explicit line for intrinsic width and for the decision to keep it
intact. If a soft break is needed, Core estimates break positions from individual
grapheme advances. When the sum crosses the pane width, Core can measure the
candidate as a shaped run before breaking. If it fits, the measured advance
becomes the basis for estimating the rest of that row. At most two such probes
per row keep this work bounded. This lets words such as `AVAVAV` stay together
when kerning makes them fit. Core measures each selected row for draw width,
alignment and per-line gradients and subdivides it at grapheme boundaries if it
still exceeds the pane. Soft break positions on measurement-only hosts remain
approximate. RTL and mixed text retain their complete original
paragraph for contextual bidi shaping of every row. Row ranges remain contiguous
logical original-byte ranges in source order. Draw-list conversion reuses the
validated paragraph and row offsets. [Reflow measurements](PERFORMANCE.md#wrapped-paragraph-draw-lists)
This is a source-policy port with these explicit adaptations, not a claim of
pixel parity across platform shapers or every GPUI style refinement.

The two opt-in hooks in the pinned Clay header allow custom intrinsic width/minimum
and final wrapping after width sizing and before height propagation. Ordinary
untracked text keeps its standard wrapping path. Core carries each submission's
frame-owned metadata through layout and draw-list conversion. Its normal clipping,
prepaint and bounds tracking operate on the resulting visual rows. Their full
height contributes to the minimum height of content-sized Rows and Columns,
so following controls start after the last row during a narrow resize. Explicit
height limits and clipping remain effective. Give text an explicit inner width
when a scroll owner intentionally allows wider content.

Strict UTF-8 validation, grapheme preparation, geometry extraction, and conservative
storage/element reservation finish before publication. Heap work and copied frame
metadata are bounded by configured frame storage. Invalid input or preflight
capacity failure publishes no layout. Exhausting final wrapped-row or clipped-span
capacity marks a Core capacity error and empties the draw list; the next frame
starts clean. Callbacks used for measurement/geometry cannot submit UI mutations.
Grapheme scans and measurement-only preparation are linear in text length; geometry
preparation uses one bulk query and an O(n log n) sort. Core scans forward, with
a second scan of the clusters moved by a word break, and checks capacity before
each append. If capacity or contextual shaping
fails, Core rolls back the current element's rows and publishes an empty draw list
with the frame error. A masked Label submits its display bytes, so copied cluster
metadata contains only those display scalars.

## Provenance and validation

- Runtime source: [gpui-pre 0.3.8 LineLayout](https://docs.rs/crate/gpui-pre/0.3.8/source/src/text_system/line_layout.rs)
  and [LineWrapper](https://docs.rs/crate/gpui-pre/0.3.8/source/src/text_system/line_wrapper.rs).
  [Official crate archive](https://crates.io/api/v1/crates/gpui-pre/0.3.8/download).
  SHA256 `d7f0bc3ebba070f8981b3f8e905a12f47d27794a30d029e59cdb9edf7a4b3360`.
  The classifier/candidate policy was ported into C; the copyright/license notice
  for the Apache-2.0 runtime appears below.
- `src/core/cui_unicode_grapheme.h` copies the exact Unicode 17 generated grapheme
  ranges and UAX #29 scan from `src/base/cui_edit.c` at `74bdb58b`, with private names
  and a bounded forward helper. It adds no Core dependency on Base and downloads
  no new Unicode data. TextView shares this scanner for wrapping, pointer hit
  testing and keyboard selection. Official input URLs/hashes remain in
  `third_party/unicode/17.0.0/manifest.json`; the shared Unicode V3 notice is below.
- The Core private include `cui_unicode_grapheme.h` must be expanded by distribution
  generation. The patched Clay header and pin are described in its adjacent PIN.md;
  integrators update the dependency checksum and generated distribution together.

`test_unicode_wrap_source` runs all 766 vendored official grapheme conformance
fixtures and source-specific narrow-width cases covering punctuation, glue,
leading/trailing spaces, tabs, Unicode spaces, CJK, RTL, combining marks, emoji,
Indic and Hangul. It checks exact original row bytes/spans, oversized atomic
clusters, legacy/nowrap behavior, current-frame prepaint/bounds, shaped ligature
cluster preservation, capacity recovery and linear measurement-call growth.
`test_contextual_wrap_source` retains paragraph/Unicode-separator and copied software
snapshot coverage. The headless Chromium probe shapes the bundled Geist font and
checks centered text through pane resizing, including joined runs that measure
narrower or wider than their isolated graphemes. Native font and Chromium cases
verify that a moved word splits into fitting rows after pane resize. Defining
`CUI_TEST_WRAP_RENDERER`
additionally enables real-font raster tests. The Unicode test accepts a primary
font path and optional RTL fallback font path. Sanitizer and WASI builds exercise
the same portable code.

## GPUI runtime attribution

Copyright 2022 - 2025 Zed Industries, Inc.


   Licensed under the Apache License, Version 2.0 (the "License");
   you may not use this file except in compliance with the License.
   You may obtain a copy of the License at


       http://www.apache.org/licenses/LICENSE-2.0


   Unless required by applicable law or agreed to in writing, software
   distributed under the License is distributed on an "AS IS" BASIS,
   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
   See the License for the specific language governing permissions and
   limitations under the License.




Apache License
                           Version 2.0, January 2004
                        http://www.apache.org/licenses/


   TERMS AND CONDITIONS FOR USE, REPRODUCTION, AND DISTRIBUTION


   1. Definitions.


      "License" shall mean the terms and conditions for use, reproduction,
      and distribution as defined by Sections 1 through 9 of this document.


      "Licensor" shall mean the copyright owner or entity authorized by
      the copyright owner that is granting the License.


      "Legal Entity" shall mean the union of the acting entity and all
      other entities that control, are controlled by, or are under common
      control with that entity. For the purposes of this definition,
      "control" means (i) the power, direct or indirect, to cause the
      direction or management of such entity, whether by contract or
      otherwise, or (ii) ownership of fifty percent (50%) or more of the
      outstanding shares, or (iii) beneficial ownership of such entity.


      "You" (or "Your") shall mean an individual or Legal Entity
      exercising permissions granted by this License.


      "Source" form shall mean the preferred form for making modifications,
      including but not limited to software source code, documentation
      source, and configuration files.


      "Object" form shall mean any form resulting from mechanical
      transformation or translation of a Source form, including but
      not limited to compiled object code, generated documentation,
      and conversions to other media types.


      "Work" shall mean the work of authorship, whether in Source or
      Object form, made available under the License, as indicated by a
      copyright notice that is included in or attached to the work
      (an example is provided in the Appendix below).


      "Derivative Works" shall mean any work, whether in Source or Object
      form, that is based on (or derived from) the Work and for which the
      editorial revisions, annotations, elaborations, or other modifications
      represent, as a whole, an original work of authorship. For the purposes
      of this License, Derivative Works shall not include works that remain
      separable from, or merely link (or bind by name) to the interfaces of,
      the Work and Derivative Works thereof.


      "Contribution" shall mean any work of authorship, including
      the original version of the Work and any modifications or additions
      to that Work or Derivative Works thereof, that is intentionally
      submitted to Licensor for inclusion in the Work by the copyright owner
      or by an individual or Legal Entity authorized to submit on behalf of
      the copyright owner. For the purposes of this definition, "submitted"
      means any form of electronic, verbal, or written communication sent
      to the Licensor or its representatives, including but not limited to
      communication on electronic mailing lists, source code control systems,
      and issue tracking systems that are managed by, or on behalf of, the
      Licensor for the purpose of discussing and improving the Work, but
      excluding communication that is conspicuously marked or otherwise
      designated in writing by the copyright owner as "Not a Contribution."


      "Contributor" shall mean Licensor and any individual or Legal Entity
      on behalf of whom a Contribution has been received by Licensor and
      subsequently incorporated within the Work.


   2. Grant of Copyright License. Subject to the terms and conditions of
      this License, each Contributor hereby grants to You a perpetual,
      worldwide, non-exclusive, no-charge, royalty-free, irrevocable
      copyright license to reproduce, prepare Derivative Works of,
      publicly display, publicly perform, sublicense, and distribute the
      Work and such Derivative Works in Source or Object form.


   3. Grant of Patent License. Subject to the terms and conditions of
      this License, each Contributor hereby grants to You a perpetual,
      worldwide, non-exclusive, no-charge, royalty-free, irrevocable
      (except as stated in this section) patent license to make, have made,
      use, offer to sell, sell, import, and otherwise transfer the Work,
      where such license applies only to those patent claims licensable
      by such Contributor that are necessarily infringed by their
      Contribution(s) alone or by combination of their Contribution(s)
      with the Work to which such Contribution(s) was submitted. If You
      institute patent litigation against any entity (including a
      cross-claim or counterclaim in a lawsuit) alleging that the Work
      or a Contribution incorporated within the Work constitutes direct
      or contributory patent infringement, then any patent licenses
      granted to You under this License for that Work shall terminate
      as of the date such litigation is filed.


   4. Redistribution. You may reproduce and distribute copies of the
      Work or Derivative Works thereof in any medium, with or without
      modifications, and in Source or Object form, provided that You
      meet the following conditions:


      (a) You must give any other recipients of the Work or
          Derivative Works a copy of this License; and


      (b) You must cause any modified files to carry prominent notices
          stating that You changed the files; and


      (c) You must retain, in the Source form of any Derivative Works
          that You distribute, all copyright, patent, trademark, and
          attribution notices from the Source form of the Work,
          excluding those notices that do not pertain to any part of
          the Derivative Works; and


      (d) If the Work includes a "NOTICE" text file as part of its
          distribution, then any Derivative Works that You distribute must
          include a readable copy of the attribution notices contained
          within such NOTICE file, excluding those notices that do not
          pertain to any part of the Derivative Works, in at least one
          of the following places: within a NOTICE text file distributed
          as part of the Derivative Works; within the Source form or
          documentation, if provided along with the Derivative Works; or,
          within a display generated by the Derivative Works, if and
          wherever such third-party notices normally appear. The contents
          of the NOTICE file are for informational purposes only and
          do not modify the License. You may add Your own attribution
          notices within Derivative Works that You distribute, alongside
          or as an addendum to the NOTICE text from the Work, provided
          that such additional attribution notices cannot be construed
          as modifying the License.


      You may add Your own copyright statement to Your modifications and
      may provide additional or different license terms and conditions
      for use, reproduction, or distribution of Your modifications, or
      for any such Derivative Works as a whole, provided Your use,
      reproduction, and distribution of the Work otherwise complies with
      the conditions stated in this License.


   5. Submission of Contributions. Unless You explicitly state otherwise,
      any Contribution intentionally submitted for inclusion in the Work
      by You to the Licensor shall be under the terms and conditions of
      this License, without any additional terms or conditions.
      Notwithstanding the above, nothing herein shall supersede or modify
      the terms of any separate license agreement you may have executed
      with Licensor regarding such Contributions.


   6. Trademarks. This License does not grant permission to use the trade
      names, trademarks, service marks, or product names of the Licensor,
      except as required for reasonable and customary use in describing the
      origin of the Work and reproducing the content of the NOTICE file.


   7. Disclaimer of Warranty. Unless required by applicable law or
      agreed to in writing, Licensor provides the Work (and each
      Contributor provides its Contributions) on an "AS IS" BASIS,
      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
      implied, including, without limitation, any warranties or conditions
      of TITLE, NON-INFRINGEMENT, MERCHANTABILITY, or FITNESS FOR A
      PARTICULAR PURPOSE. You are solely responsible for determining the
      appropriateness of using or redistributing the Work and assume any
      risks associated with Your exercise of permissions under this License.


   8. Limitation of Liability. In no event and under no legal theory,
      whether in tort (including negligence), contract, or otherwise,
      unless required by applicable law (such as deliberate and grossly
      negligent acts) or agreed to in writing, shall any Contributor be
      liable to You for damages, including any direct, indirect, special,
      incidental, or consequential damages of any character arising as a
      result of this License or out of the use or inability to use the
      Work (including but not limited to damages for loss of goodwill,
      work stoppage, computer failure or malfunction, or any and all
      other commercial damages or losses), even if such Contributor
      has been advised of the possibility of such damages.


   9. Accepting Warranty or Additional Liability. While redistributing
      the Work or Derivative Works thereof, You may choose to offer,
      and charge a fee for, acceptance of support, warranty, indemnity,
      or other liability obligations and/or rights consistent with this
      License. However, in accepting such obligations, You may act only
      on Your own behalf and on Your sole responsibility, not on behalf
      of any other Contributor, and only if You agree to indemnify,
      defend, and hold each Contributor harmless for any liability
      incurred by, or claims asserted against, such Contributor by reason
      of your accepting any such warranty or additional liability.


   END OF TERMS AND CONDITIONS

## Unicode generated data notice

UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright © 1991-2026 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.
