// SPDX-License-Identifier: MIT
impl PlatformNode {
    pub fn cui_replace_text_range(&self, start: i32, end: i32, replacement: &str) -> Result<bool> {
        self.cui_text_range(start, end, replacement, None)
    }

    pub fn cui_clipboard_text_range(&self, start: i32, end: i32, operation: u8) -> Result<bool> {
        self.cui_text_range(start, end, "", Some(operation))
    }

    fn cui_text_range(
        &self,
        start: i32,
        end: i32,
        replacement: &str,
        clipboard: Option<u8>,
    ) -> Result<bool> {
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
            let range = format!(
                "{}:{}:{}:{}",
                first.node.0, first.character_index, last.node.0, last.character_index,
            );
            let value = match clipboard {
                Some(op) => format!("cui-clipboard-v1:{range}:{op}"),
                None => format!("cui-range-v1:{range}:{replacement}"),
            };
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
