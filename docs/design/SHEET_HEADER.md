# Sheet header composition

| Current route | Ownership, timing and events |
| --- | --- |
| Styled C Sheet | The caller supplies title and description on each frame. The title supplies the panel name and renders as the fixed text next to Close. Body and Footer use ordinary component events. |
| Retained C Sheet | The bridge owns copied text, child lifetimes and close state. Direct children submit in the scrolling body, apart from the optional named Footer. The bridge queues child events and Sheet Close through their existing paths. |

The pinned [Sheet title API](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/sheet.rs) supports authored content in the title lane before the built-in Close. Add a synchronous header renderer in immediate C and a named Header Row in retained C. Both replace the visual title in the fixed lane before the scrolling body. The title string still supplies the panel name. In composed mode, the panel carries that name directly so that interactive header descendants remain accessible without a Label ancestor. A supplied description and the built-in Close keep their normal placement and behavior. An empty retained Header falls back to the text title.

The styled composition bundles existing presentation, the nonmodal choice and an optional borrowed header callback. The callback runs once during a successful submission, before the body. Its userdata is valid through that call and can be stack-local. Children use their own existing component event contracts. No callback is retained, and no new event payload, handler architecture or close action is introduced.

The retained factory creates one Header Row per Sheet. It may be created or removed between steps, and ordinary children use the existing bounded node storage. The Header submits before Body and Footer regardless of creation order. Clicks keep the child handle and do not close the Sheet by themselves. Failed creation leaves the prior tree and output untouched. Removing the row removes descendants; it synthesizes no event. The C bridge and immediate C share the same header callback implementation. Dedicated language-builder factories remain follow-up.

Using an ordinary first body row would scroll the title away and alter existing body layout. A new full panel subclass would need to reproduce resize, motion and modal behavior. Reusing the same fixed title lane preserves both. Verify title and child semantics, keyboard and pointer activation, fixed geometry while scrolling, independent Close, empty-header fallback and header removal in C and in the WASM story.
