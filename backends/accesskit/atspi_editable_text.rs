// SPDX-License-Identifier: MIT
#[interface(name = "org.a11y.atspi.EditableText")]
impl EditableTextInterface {
    fn set_text_contents(&self, new_contents: &str) -> fdo::Result<bool> {
        self.0
            .set_text_contents(new_contents)
            .map_err(self.map_error())
    }

    fn insert_text(&self, position: i32, text: &str, length: i32) -> fdo::Result<bool> {
        let count = match length {
            -1 => text.len(),
            0.. => (length as usize).min(text.len()),
            _ => return Ok(false),
        };
        let Some(value) = text.get(..count) else {
            return Ok(false);
        };
        self.0
            .cui_replace_text_range(position, position, value)
            .map_err(self.map_error())
    }

    fn copy_text(&self, start_pos: i32, end_pos: i32) -> fdo::Result<()> {
        if self
            .0
            .cui_clipboard_text_range(start_pos, end_pos, 1)
            .map_err(self.map_error())?
        {
            Ok(())
        } else {
            Err(unsupported())
        }
    }

    fn cut_text(&self, start_pos: i32, end_pos: i32) -> fdo::Result<bool> {
        self.0
            .cui_clipboard_text_range(start_pos, end_pos, 2)
            .map_err(self.map_error())
    }

    fn delete_text(&self, start_pos: i32, end_pos: i32) -> fdo::Result<bool> {
        self.0
            .cui_replace_text_range(start_pos, end_pos, "")
            .map_err(self.map_error())
    }

    fn paste_text(&self, position: i32) -> fdo::Result<bool> {
        self.0
            .cui_clipboard_text_range(position, position, 3)
            .map_err(self.map_error())
    }
}
