# Date picker display patterns

The [frozen DatePicker reference](https://gpui-kit.com/versions/v0.7.1/component/date-picker/#with-custom-date-format)
shows numeric, abbreviated and full month patterns. CUI currently formats
numeric dates through `cui_date_format_locale`. Styled DateTime adds a fixed
time suffix. The Calendar uses localized day and navigation labels.

| Presentation | Existing trigger layout and semantics | Proposed opt-in |
| --- | --- | --- |
| DatePicker, including Calendar forwarding | Styled numeric text, joined endpoints in range mode. Base uses the caller name with ISO and replaces it with a numeric value for explicit locale. | Render the chosen pattern for each selected endpoint, with the existing separator. Retain the caller name and expose the selected text as its semantic description. |
| DatePicker with date-only actions | Same numeric presentation. Outer value may differ from the retained Calendar value after a preset. | Format the final outer value and shape, including preset and clear behavior. |
| DateTime | Numeric date plus 24/12-hour clock. The trigger keeps its caller name. | Format the final civil date and time as one value, with tokens chosen by the caller. |

Add pure portable `cui_date_format_pattern` and `cui_date_time_format_pattern`
helpers with a fixed token set, the selected locale's month names and a bounded
UTF-8 result. Pattern input is at most 96 bytes, output per value at most 191
bytes. Size queries and writes use the same validation. Invalid input and short
buffers never expose partial text. No platform date service, allocation, text
input parsing or timezone conversion is needed.

Use three additive Styled `_present` entry points with a submission-borrowed
pattern and the existing optional typed handler for that family. A missing or
unusable pattern falls back to the corresponding current presentation. Format
the final applied value once, at existing trigger semantics registration, and
reuse the copied bytes for paint. Keep the trigger role, focus, popup mechanics,
typed payloads and event ordering. Pure Base custom presentations can use the
formatter in their own layout. Legacy public entry points, layouts, and option
and state struct layouts keep their existing ABI and defaults.

Changing a by-value options struct would alter the existing C ABI. A stylesheet
or OS locale could choose month names but could not independently choose token
order for two pickers in one frame. A formatting callback would need an extra
invocation and borrowing contract for the common declarative cases. The bounded
pattern covers those cases and retains the pure formatting helpers for custom
composition.

Verify numeric and localized patterns, invalid UTF-8/token/size fallback, range
endpoints, actions and precision, semantic label and description, and changes
to presentation while an observer is attached. Keep installed C header, native
distribution and WASM preview/copy references current. Retained C and foreign
builders have no pattern setter in this slice. Typed entry and calendar systems
remain separate work.

## Verification

- Thirteen focused Linux checks passed in the isolated display wrapper,
  including the legacy pickers, both DateTime distributions and freshness.
- WASI passed the Base-only picker, picker events and Styled DateTime suites.
- Headless Chromium checked both date stories with mouse and touch emulation.
  The visible text and semantic description agreed, the change count stayed
  steady on a format switch, and copied C11 for all three modes compiled.
- The C guide example compiled with warnings treated as errors. The generated
  headers, SDK source trees and agent skill passed their freshness checks.
  All 20 agent skill tests passed.
