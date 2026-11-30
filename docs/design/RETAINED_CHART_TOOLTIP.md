# Retained Chart tooltip checkpoint

## Current coverage

| Route | State and values | Timing and lifetime |
| --- | --- | --- |
| Immediate Chart | Caller owns the Chart state and supplies model data. The typed tooltip builder reads a datum and copies a title and rows. | The builder runs synchronously when a tooltip is painted. Input geometry and modal eligibility come from the selected Chart strategy. Info and the builder are callback-local. |
| Retained Chart legacy scalar model | The node owns scalar data. The stock tooltip and default hover are automatic. | No user tooltip callback and no queue record for hover. |
| Retained Chart model V1 | The node copies all seven models. Optional pointer and keyboard datum activations produce copied typed records. | Stock tooltip content is painted in current-frame prepaint. Activations are queued separately. Keyboard datum navigation has its own readout. |

## Additive contract

A companion C header, `cui/cui_bridge_chart.h`, declares a versioned setter for
an optional typed builder, userdata and tooltip appearance. Set it on the app
owner thread between steps. The node copies the descriptor and optional
appearance, validates appearance with the existing Chart rules, and keeps the
prior configuration on error. Replacing the model preserves the registration.
A scalar-model downgrade makes it dormant until a V1 model is installed.
Passing NULL clears it. Style without a builder uses stock content.

The callback borrows the same typed datum info and bounded builder as immediate
Chart. The function and userdata are borrowed until registration replacement,
clear, node removal or app destruction. The bridge never destroys userdata.
Callback-local strings can be copied through the builder helpers. No view into
callback data can survive the call without a caller-owned copy. The existing
limits are 32 rows, 4,096 aggregate bytes and 1,024 bytes per string.

The callback runs synchronously during end-frame prepaint for each Chart with a
visible eligible pointer tooltip. Disabled, inert and omitted Charts do not run
it. It can run again on the next paint for the same datum. It builds
presentation only. The same-app bridge entry points guarded by the ordinary step
check return Invalid State. App destruction during this builder returns
without destroying the app and can be retried after the step. The callback must
not reenter CUI or release active userdata. Frame-side actions belong in the
existing after-step notification path.

False or a failed builder operation fails the frame through the existing
Chart layout error. Input already processed, external callback side effects and
borrowed raster writes are outside that rollback. Tooltip construction adds no
queue events, leaves input consumption and datum activation unchanged, and
does not change the keyboard readout.

## Alternatives and delivery

A new declarative-only format would reduce callback lifetime concerns but would
omit conditional rows and application-specific formatting. A separate tooltip
renderer or a new event channel would duplicate working C semantics. Reuse the
existing builder and appearance rules. Export title and row helpers through the
bridge DLL so a C consumer can link the shared bridge alone. Keep the FFI header
and ABI unchanged. Python, JavaScript, TypeScript, Go and Rust retain their
existing Chart subset without this synchronous builder.

This checkpoint precedes one production slice with the header, retained
registration and prepaint adapter, the C dashboard example, component and skill
metadata, bundled sources and headless regression coverage. Verify copied
descriptors, typed datum values, queue independence, callback-local strings,
disabled and dormant behavior, teardown protection, callback failure and
recovery. Keep the direct C tooltip and prior retained interactions covered.
