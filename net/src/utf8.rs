/// How many bytes can be handed over without splitting a UTF-8 character. Bytes that are not
/// UTF-8 at all are all handed over.
pub fn whole(bytes: &[u8]) -> usize {
    let tail = bytes.len().saturating_sub(3);
    for start in (tail..bytes.len()).rev() {
        let length = match bytes[start] {
            0x80..=0xBF => continue,
            0xC0..=0xDF => 2,
            0xE0..=0xEF => 3,
            0xF0..=0xF7 => 4,
            _ => 1,
        };
        return if start + length > bytes.len() { start } else { bytes.len() };
    }
    bytes.len()
}

#[cfg(test)]
mod tests {
    use super::whole;

    #[test]
    fn a_split_character_is_held_back() {
        let text = "a€😀".as_bytes();
        for end in 0..=text.len() {
            assert!(std::str::from_utf8(&text[..whole(&text[..end])]).is_ok(), "{end}");
        }
        assert_eq!(whole(text), text.len());
    }
}
