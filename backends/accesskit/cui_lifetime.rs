// SPDX-License-Identifier: MIT
// Private ownership extension to pinned accesskit-c; no upstream ABI changes.
use crate::{
    text_selection, unix_adapter, ActionHandlerCallback, ActivationHandlerCallback, BoxCastPtr,
    DeactivationHandlerCallback, FfiActionHandler, FfiActivationHandler, FfiDeactivationHandler,
};
use accesskit::{
    ActionData, ActionHandler, ActionRequest, ActivationHandler, DeactivationHandler, NodeId,
    TextPosition, TextSelection, TreeUpdate,
};
use accesskit_unix::Adapter;
use std::{ffi::c_void, sync::Arc};
struct Owner {
    userdata: *mut c_void,
    release: extern "C" fn(*mut c_void),
}
unsafe impl Send for Owner {}
unsafe impl Sync for Owner {}
impl Drop for Owner {
    fn drop(&mut self) {
        (self.release)(self.userdata);
    }
}
struct Activation {
    inner: FfiActivationHandler,
    _owner: Arc<Owner>,
}
impl ActivationHandler for Activation {
    fn request_initial_tree(&mut self) -> Option<TreeUpdate> {
        self.inner.request_initial_tree()
    }
}
type RangeHandler = extern "C" fn(u64, text_selection, *const u8, usize, *mut c_void);

fn decode_range(value: &str) -> Option<(TextSelection, &str)> {
    let mut parts = value.strip_prefix("cui-range-v1:")?.splitn(5, ':');
    let anchor = TextPosition {
        node: NodeId(parts.next()?.parse().ok()?),
        character_index: parts.next()?.parse().ok()?,
    };
    let focus = TextPosition {
        node: NodeId(parts.next()?.parse().ok()?),
        character_index: parts.next()?.parse().ok()?,
    };
    Some((TextSelection { anchor, focus }, parts.next()?))
}

struct Action {
    inner: FfiActionHandler,
    owner: Arc<Owner>,
    range: RangeHandler,
}
impl ActionHandler for Action {
    fn do_action(&mut self, request: ActionRequest) {
        if request.action == accesskit::Action::ReplaceSelectedText {
            if let Some(ActionData::Value(value)) = &request.data {
                if let Some((selection, replacement)) = decode_range(value) {
                    (self.range)(
                        request.target_node.0,
                        selection.into(),
                        replacement.as_ptr(),
                        replacement.len(),
                        self.owner.userdata,
                    );
                    return;
                }
            }
        }
        self.inner.do_action(request);
    }
}
struct Deactivation {
    inner: FfiDeactivationHandler,
    _owner: Arc<Owner>,
}
impl DeactivationHandler for Deactivation {
    fn deactivate_accessibility(&mut self) {
        self.inner.deactivate_accessibility();
    }
}
#[no_mangle]
pub extern "C" fn cui_accesskit_unix_adapter_new_owned_v2(
    activation: ActivationHandlerCallback,
    action: ActionHandlerCallback,
    range: RangeHandler,
    deactivation: DeactivationHandlerCallback,
    userdata: *mut c_void,
    release: extern "C" fn(*mut c_void),
) -> *mut unix_adapter {
    let owner = Arc::new(Owner { userdata, release });
    BoxCastPtr::to_mut_ptr(Adapter::new(
        Activation {
            inner: FfiActivationHandler::new(activation, userdata),
            _owner: owner.clone(),
        },
        Action {
            inner: FfiActionHandler::new(action, userdata),
            owner: owner.clone(),
            range,
        },
        Deactivation {
            inner: FfiDeactivationHandler::new(deactivation, userdata),
            _owner: owner,
        },
    ))
}
