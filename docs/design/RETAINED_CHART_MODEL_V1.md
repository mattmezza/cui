# Retained Chart data model checkpoint

Immediate C can draw seven chart kinds, including multiple Line, Area and
Radar series, OHLC Candlesticks and Sankey flows. The retained bridge owns
only one scalar per datum and exposes Line, Area, Bar and Pie. That prevents
retained C apps from using several Chart behaviors that already have a
renderer and a typed tooltip.

| Entry point | Ownership and publication | Interaction |
| --- | --- | --- |
| Immediate Chart | Caller provides arrays, UTF-8 strings, callback data and raster storage through frame consumption. | Pointer geometry drives highlight and tooltip. Tooltip callbacks follow their existing presentation lifetimes. |
| Legacy retained Chart | Existing setters copy up to 64 labels and scalar values. Legacy kind values are 0 through 3. | Automatic default tooltip and hover paint. Setters emit no queue records. |
| Retained model V1 | One checked call copies the entire dataset and kind. Includes primary values and names, optional color overrides, extra series, OHLC fields and flow links. | Uses the existing Chart mark and tooltip behavior. Valid replacement resets hover state. Setting data or hovering emits no retained queue records. |
| Foreign language builders | Keep the currently shipped scalar data, four kinds and existing wrappers. | Rich data remain C-only until the binding milestone. |

## Contract

Keep the existing 64-datum and 512×512 raster limits. Allow seven extra
series and up to 256 links. All retained text is bounded at 128 UTF-8 bytes
per label or name. Retain the existing finite scalar range for supplied
numeric values. Line, Area and Radar accept matching extra series values.
Candlestick checks each low, open, close and high. Sankey checks endpoints
and reuses the shared solver to reject cycles. A model can be empty to
clear the chart. Invalid input, capacity failures and allocation failures
leave the previous data, kind and hover state in place.

Calling the old data setter replaces data using the original scalar shape
and discards rich parts on a legacy kind. On a rich-only kind it rejects
the mutation. Calling the old kind setter selects one of the four legacy
kinds, clears rich-only parts and retains the primary scalar data. The
legacy datum getter continues to report each copied label and scalar.
New callers can replace all model data in one operation without a
temporary empty or incompatible kind. Each completed model owns its CPU
storage and is freed on replacement or removal between steps.

Using separate kind, series and link setters would leave mixed versions
of a dataset installed after a failed update. Passing borrowed C Chart
options would expose callback and frame lifetimes to a retained API.
The versioned setter copies only the data needed by the established
renderer. Existing bridge structs, callbacks and event queue stay
compatible.

## Delivery

Add a runnable retained C sales and flow example. Verify copying,
bounded validation, atomic failure, legacy transitions, mark rendering,
multiple tooltip rows and no queue changes using headless tests.
Update the C guide, roadmap and generated consumer references.
