# Retained Calendar and DatePicker presentation

| Existing path | State and input | Result, timing and lifetime |
| --- | --- | --- |
| Immediate Base and Styled | The app owns Calendar navigation, dates and optional borrowed locale tables. The shared picker uses the locale for the week start, Calendar labels and day names. Styled DatePicker accepts an optional trigger pattern and design size. | Selection and popup observations run in the documented order with unchanged copied values. Locale and formatting are presentation inputs. |
| Retained C Calendar and DatePicker | Nodes own selection and navigation. Calendar and DatePicker use ISO formatting. DatePicker range mode currently supplies a literal placeholder as a pattern, so the trigger can display the same placeholder for both endpoints. | Owner assignments are silent. Input queues copied DATE or DATE_RANGE records before any corresponding popup close. The queue uses ISO text. |
| Python, JS/TS, Go and Rust | The existing retained single-date controls expose the date and ordinary change hooks. | Native wrappers for locale and display settings remain follow-up work. Existing events, ABI and binding behavior stay compatible. |

Add a copied, optional V1 presentation record for Calendar and DatePicker.
Accept ISO and the seven existing built-in locale tables. Apply their week
start, Calendar and choice labels, and numeric day names. An optional counted
trigger pattern, minimal trigger paint and focus-ring visibility apply only
to DatePicker. Keep design size on the common retained size setter and forward
it to the Styled DatePicker trigger. Calendar cells keep their own geometry.
A null record or an all-default V1 record restores the default presentation.

Reuse the shared Calendar and Styled DatePicker rendering. With no custom
pattern, the range trigger shows both endpoints in the selected numeric order
using the locale's separator. When a retained picker supplies a trigger
presentation or is in range mode, keep the caller's accessible trigger name
and expose the rendered date text as its description. A selected range
keeps its start and end connected by the existing spaced slash. For an empty
picker, retain the normal placeholder and omit the date description.

Validate the record before changing owned state. The versioned record has
fixed-width fields, bounded inline UTF-8 pattern bytes and no platform
types or live pointers. The existing date pattern renderer validates tokens,
characters, and bounded expansion for every month in the chosen locale.
A tail beyond the explicit length is ignored, never retained or rendered.
Configuration is owner-thread only between bridge steps. Allocate only for
an opt-in configuration and release it on reset/removal/shutdown. Failure
preserves the previous settings. Reset and replacements leave the value,
Calendar cursor, popup openness and pending queue entries alone. Presentation
changes emit no new events. ISO text and copied typed dates stay canonical,
including for localized controls.

A locale-specific event value would change the shared bridge protocol and
caller parsing. A bespoke retained formatter would duplicate the immediate
formatter and its accessibility policy. Borrowing locale table strings in a
retained node would create long-lived references without an existing ownership
protocol. The built-in tables and copied pattern cover the locale and format
controls already used by the gallery. Custom locale tables remain available
through the immediate C API.

Validate no-config compatibility, actual rendered trigger and Calendar text,
accessible name/description, week start, historical navigation, live config
while open, invalid input preserving state, silent reset, and stable
ISO notifications after localized selection. Keep immediate Calendar and
DatePicker regression tests and update the runnable C example, website
references and consumer skill metadata.
