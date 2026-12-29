//! What image nodes show. Rune decodes; the host hears once when a source loads or fails.

use std::collections::HashMap;
use std::hash::{DefaultHasher, Hash, Hasher};
use std::sync::Arc;

use rune::Waker;
use rune::image::{Image, ImageCache};

use crate::scene::{Node, Scene};

pub struct Shown {
    uri: String,
    image: Image,
    /// What it showed before, until the new source has loaded or failed.
    old: Option<Image>,
    started: bool,
    reported: bool,
}

impl Shown {
    pub fn visible(&self) -> &Image {
        match &self.old {
            Some(old) if self.image.size().is_none() && self.image.error().is_none() => old,
            _ => &self.image,
        }
    }
}

#[derive(Default)]
pub struct Images {
    cache: Option<ImageCache>,
    pub shown: HashMap<i32, Shown>,
}

impl Images {
    /// Starts loading what the scene has newly asked for. `waker` draws again once it has.
    pub fn sync(&mut self, scene: &mut Scene, waker: &Waker) {
        if !std::mem::take(&mut scene.pictures_changed) {
            return;
        }
        let sourced = |n: &Node| n.image.as_ref().is_some_and(|image| !image.uri.is_empty());
        self.shown.retain(|tag, _| scene.nodes.get(tag).is_some_and(sourced));
        for (tag, node) in &scene.nodes {
            let Some(wanted) = node.image.as_ref().filter(|_| sourced(node)) else { continue };
            if self.shown.get(tag).is_some_and(|s| s.uri == wanted.uri) {
                continue;
            }
            let cache = self.cache.get_or_insert_with(|| ImageCache::new(waker.clone()));
            let image = load(cache, &wanted.uri);
            let old = self.shown.get(tag).map(|s| s.visible().clone());
            let old = old.filter(|image| image.size().is_some());
            let uri = wanted.uri.clone();
            let shown = Shown { uri, image, old, started: false, reported: false };
            self.shown.insert(*tag, shown);
            // It may be in the cache already, and then nothing else would wake us.
            waker();
        }
    }

    /// The loads that have finished since the last call: tag, event name and its JSON.
    pub fn finished(&mut self) -> Vec<(i32, &'static str, String)> {
        let mut done = Vec::new();
        for (tag, shown) in &mut self.shown {
            if !shown.started {
                shown.started = true;
                done.push((*tag, "loadStart", "{}".to_owned()));
            }
            if shown.reported {
                continue;
            }
            if shown.image.error().is_some() {
                done.push((*tag, "error", "{}".to_owned()));
            } else if let Some([w, h]) = shown.image.size() {
                done.push((*tag, "load", format!("{{\"width\":{w},\"height\":{h}}}")));
            } else {
                continue;
            }
            shown.reported = true;
            shown.old = None;
        }
        done
    }
}

/// A file (a path or `file:` URL), an inline `data:` URL, or `http:` or `https:`.
fn load(cache: &ImageCache, uri: &str) -> Image {
    if let Some(data) = uri.strip_prefix("data:") {
        let bytes = match data.split_once(',') {
            Some((kind, text)) if kind.ends_with(";base64") => base64(text),
            _ => Vec::new(),
        };
        return cache.load(bytes);
    }
    if uri.starts_with("http:") || uri.starts_with("https:") {
        let url = uri.to_owned();
        // A failed fetch gives no bytes, which fails to decode.
        return cache.fetch_keyed(key(uri), move |limit| {
            Ok(Arc::from(rn_net::get(&url, limit).unwrap_or_default()))
        });
    }
    // The width is only for vector files, and is part of the cache's key: it must not vary.
    cache.url(uri, 512.0, 1.0)
}

fn key(uri: &str) -> [u8; 32] {
    let mut key = [0; 32];
    for (seed, part) in key.chunks_mut(8).enumerate() {
        let mut hasher = DefaultHasher::new();
        (seed, uri).hash(&mut hasher);
        part.copy_from_slice(&hasher.finish().to_le_bytes());
    }
    key
}

/// Bytes of standard base64; what is not of its alphabet is skipped.
fn base64(text: &str) -> Vec<u8> {
    let (mut bits, mut held, mut bytes) = (0u32, 0, Vec::with_capacity(text.len() * 3 / 4));
    for c in text.bytes().take_while(|&c| c != b'=') {
        let value = match c {
            b'A'..=b'Z' => c - b'A',
            b'a'..=b'z' => c - b'a' + 26,
            b'0'..=b'9' => c - b'0' + 52,
            b'+' => 62,
            b'/' => 63,
            _ => continue,
        };
        bits = bits << 6 | u32::from(value);
        held += 6;
        if held >= 8 {
            held -= 8;
            bytes.push((bits >> held) as u8);
        }
    }
    bytes
}
