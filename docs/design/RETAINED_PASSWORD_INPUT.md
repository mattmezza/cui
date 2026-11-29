# Retained password Input checkpoint

Audited at `9b71e9a3`. This slice extends retained C Input and InputGroup
with the password presentation and input rules used by immediate C.

| Surface | State ownership and interaction | Evidence, delivery and lifetime |
| --- | --- | --- |
| Immediate Input and InputGroup | The caller owns the edit model. The text event facade can dispatch a proposed or applied edit and submission. The reducer maintains the existing input handling and aggregate result. | Synchronous callbacks borrow their event during dispatch. Masked fields suppress the text in event payloads and accessibility values, prohibit clipboard Copy/Cut and mask text used for presentation. |
| Retained Input, including Form and visible keyed DataTable cells | The bridge owns the edit model. It emits Change on the aggregate result. Opted-in fields capture each eligible Enter in the existing Styled callback. | The FIFO copies the final text for Change and the text at each Enter for Submit. Enter retains its existing keyboard evidence. Owners consume the shared queue after step. |
| Retained InputGroup | The group owns the inner edit model. It captures Submit and aggregate Change as Input does. A Button addon can also activate. | Submit records precede the aggregate Change for that submission. A same-submission addon activation follows Change and has its own owner. |
| Retained Settings Input | Settings binds the field's existing edit model and copies its initial value into a reset buffer. It renders through its own plain Input path. | Ordinary Change uses the existing copied-text queue. Resets can enqueue between frames. |
| Foreign language builders | Python, JS/TS, Go and Rust expose plain-text access and callbacks at their documented levels. | No foreign wrapper accepts password configuration or exposes deliberate password retrieval. |

## Proposed contract

- The owner can opt an Input or InputGroup into current-password or new-password
  purpose before its first successful text write or submission to the reducer.
  Configuration is permanent for that node. Repeating the same purpose is
  idempotent. Settings descendants are rejected before the field is modified.
  Removal followed by creation gives a fresh node and identifier.
- Reuse the existing Styled masking, semantic redaction, IME contract and
  clipboard restrictions. Keep live values bounded at the existing 4096 UTF-8
  byte limit. Retain no undo history for password fields. The normal silent
  setter still writes or clears the owner value. An explicit password-only
  copy operation provides caller-owned bytes, with the existing capacity retry
  convention. The generic getter rejects password fields.
- Change retains the current aggregation and applied-state semantics. Its
  password category is identified by a new tag in the 64-bit V2 capability
  mask. It carries the ordinary owner and frame fields, with zero snapshot bytes
  and no value union member. Older consumers see ordinary Change with empty
  text. Submit remains separately opt-in and retains keyboard metadata. It
  carries no text and leaves its text-presence flag clear. Omitted, disabled
  and inert behavior stays governed by existing edit and dispatch rules.
- The node never copies password text into the FIFO, including legacy
  envelopes. Polling consumes once and performs no edits. No new handler
  lifetime, input consumption, propagation, proposal or shutdown rules are
  introduced. Owner copies read the live model, so multiple deferred submits
  expose their order and source while copies still return the current value.
  The UI and queue redaction contract makes no guarantee about process memory
  erasure or what external input providers and owner code retain.

## Alternatives and compatibility

Allowing dynamic masked/unmasked conversion would leave ordinary queued copies,
old presentation and semantic data, and possible clipboard data. Limit
configuration to unused fields. Sending bullets or an empty ordinary TEXT
record would be indistinguishable from a model snapshot. Use a dedicated tag
for capable consumers and preserve the old Change envelope. Reusing the
generic getter would disclose credentials to unchanged logging and form
helpers. Require explicit copy. Settings needs a separately reviewed design
for password defaults and is outside this slice.

The immediate C API and all existing retained defaults stay as they are.
Keep the notification record layout, ABI version and queue. Python, JS/TS,
Go and Rust may continue using plain Input and InputGroup. Password builder
wrappers and their provider checks follow in a separate slice.

## Delivery and verification

1. Commit this checkpoint before changing production code.
2. Implement the additive C configuration and copy functions, typed Change
   tag and redacted Submit. Add a runnable C example and documentation, and
   regenerate the SDK, distribution and consumer index.
3. Verify both retained field kinds through headless editing with UTF-8 and
   Enter ordering. Check opt-in and stale handles, owner reads, legacy poll
   compatibility, queue capacity, masked drawing and semantic output, password
   input purpose, and clipboard behavior. Keep the plain-text and immediate
   password regressions in the same test run.
