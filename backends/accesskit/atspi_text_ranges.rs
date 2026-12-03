// SPDX-License-Identifier: MIT
impl PlatformNode {
    pub fn cui_replace_text_range(&self, start: i32, end: i32, replacement: &str) -> Result<bool> {
        if start < 0 || end < start || replacement.len() > 4096 {
            return Ok(false);
        }
        self.resolve_for_text_with_context(|node, tree, context| {
            if node.is_read_only_or_disabled()
                || !node.data().supports_action(Action::ReplaceSelectedText)
            {
                return Ok(false);
            }
            let Some(first) = text_position_from_offset(&node, start) else {
                return Ok(false);
            };
            let Some(last) = text_position_from_offset(&node, end) else {
                return Ok(false);
            };
            // The consumer can resolve a scalar inside a grapheme to its start.
            if first.to_global_usv_index() != start as usize
                || last.to_global_usv_index() != end as usize
            {
                return Ok(false);
            }
            let first = first.to_degenerate_range().to_text_selection().anchor;
            let last = last.to_degenerate_range().to_text_selection().anchor;
            let (target_node, target_tree) =
                tree.state().locate_node(node.id()).ok_or(Error::Defunct)?;
            // The pinned ActionData has no combined range/value variant. The
            // owned CUI shim decodes this private envelope before the C ABI.
            let value = format!(
                "cui-range-v1:{}:{}:{}:{}:{replacement}",
                first.node.0, first.character_index, last.node.0, last.character_index,
            );
            context.do_action(ActionRequest {
                action: Action::ReplaceSelectedText,
                target_tree,
                target_node,
                data: Some(ActionData::Value(value.into())),
            });
            Ok(true)
        })
    }
}
