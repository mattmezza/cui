# Retained Chart datum navigation checkpoint

| Path | Owner and lifetime | Input and events |
| --- | --- | --- |
| Direct Styled C and legacy retained Chart | The caller or bridge owns the model, respectively. Hover survives through the existing frame presentation. | The plot is an image outside the Tab order. Pointer hover identifies a datum under the cursor. |
| Retained Model V1 pointer capture | The bridge snapshots the datum from the last successfully painted model. It copies the label into the existing bounded FIFO. | An admitted primary release with matching press and release datums produces a typed ACTIVATE. Capture does not consume the release or set a selection. |
| Proposed retained Model V1 navigation | The bridge owns one inspection index. It begins at the first datum, survives focus departure and resets on replacement. No separate retained selection is created. The app owns what activation opens or selects. | Opt in to one Tab stop on the chart. Unmodified arrows step by model order and Home and End jump to each end. Navigation is silent. Enter, Space and a targeted semantic Activate use the existing typed ACTIVATE with real source and event index. |

## Contract

Add a versioned C setter to enable datum navigation independently of pointer
capture. Both use the existing collection notification payload. A keyboard or
accessibility record has the same datum label and value policy as pointer
capture and an unknown pointer type. A Candle uses its close and a Sankey
node its throughput. The index and copied label describe the model active at
capture. Every data item is browsable, even if its value gives it no painted area.

Arrows clamp at each end and can repeat. Enter uses Core key-down activation
and Space uses its matching release. Targeted accessibility Focus and Activate
use Core admission and contain no synthetic pointer evidence. Process accepted
actions in input order within the chart, so a batch of arrows and activations
uses the datum current at each activation. A navigation key is handled by the
focused chart, including at a bound. ACTIVATE is an applied notification with
no owner approval phase. Pointer release and keyboard or accessibility
activation capture preserve their ordinary input-consumption policies.

The previously successful model must have participated in navigation before
handling its input. Disabled, omitted, inert, clipped or replaced charts and
frames without a successful prior presentation reject stale events. Selection
and model writes remain quiet. The optional focused chart keeps its image role
and exposes the current datum in its semantic description. Existing charts
keep their Tab behavior and pointer hover. Use the existing chart focus color
and a focused datum treatment without changing the plot's dimensions.

## Alternatives and rollout

One focus target per point would add up to 64 Tab stops per chart and would
need standalone semantics and hit geometry for overlapping or empty marks.
An ordinal Slider would misrepresent read-only visitation as an adjustable
chart value. A single optional focus target fits the current Core contract.
A separate app-authored data table stays an option for rich assistive
technology exploration. Native screen-reader traversal and a data-oriented
semantic view are separate acceptance work.

Land this design first. Implement and test C focus navigation, source tagging,
paint and stale-model guards alongside the existing pointer coverage. Extend
the dashboard and generated references. Preserve immediate C and existing
language APIs. The new setter and interaction are outside current foreign
builders and the gallery preview.
