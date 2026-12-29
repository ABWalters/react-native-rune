//! The C interface for the host. Keep in step with include/rn_net.h.

use std::ffi::{CStr, CString, c_char, c_void};
use std::ptr::null;
use std::time::Duration;

use base64::Engine;

use crate::{Body, Event, Failure, Part, Request};

#[repr(C)]
pub struct Pair {
    name: *const c_char,
    value: *const c_char,
}

#[repr(C)]
pub struct RawPart {
    name: *const c_char,
    headers: *const Pair,
    header_count: usize,
    text: *const c_char,
    text_len: usize,
    uri: *const c_char,
}

#[repr(C)]
pub struct RawRequest {
    method: *const c_char,
    url: *const c_char,
    headers: *const Pair,
    header_count: usize,
    body: *const u8,
    body_len: usize,
    base64: *const c_char,
    parts: *const RawPart,
    part_count: usize,
    timeout_ms: u32,
    incremental: bool,
}

#[repr(C)]
pub struct RawEvent {
    kind: i32,
    status: u32,
    headers: *const Pair,
    header_count: usize,
    data: *const u8,
    len: usize,
    received: i64,
    total: i64,
}

struct Context(*mut c_void);
// SAFETY: the host's callback takes it on the networking thread and nothing else touches it.
unsafe impl Send for Context {}

/// # Safety
/// `text` is null or a C string.
unsafe fn text(text: *const c_char) -> Option<String> {
    // SAFETY: as above.
    (!text.is_null()).then(|| unsafe { CStr::from_ptr(text) }.to_string_lossy().into_owned())
}

/// # Safety
/// `start` is null or points to `count` values.
unsafe fn list<'a, T>(start: *const T, count: usize) -> &'a [T] {
    if start.is_null() {
        return &[];
    }
    // SAFETY: as above.
    unsafe { std::slice::from_raw_parts(start, count) }
}

/// # Safety
/// As `list`, of pairs of C strings.
unsafe fn pairs(start: *const Pair, count: usize) -> Vec<(String, String)> {
    // SAFETY: as above.
    unsafe { list(start, count) }
        .iter()
        // SAFETY: as above.
        .map(|p| unsafe { (text(p.name).unwrap_or_default(), text(p.value).unwrap_or_default()) })
        .collect()
}

/// # Safety
/// `raw` is as include/rn_net.h says, and `callback` may be called with `context` on any thread.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rnnet_send(
    raw: *const RawRequest,
    callback: unsafe extern "C" fn(*mut c_void, *const RawEvent),
    context: *mut c_void,
) -> u64 {
    // SAFETY: the host's request, as above.
    let request = unsafe {
        let raw = &*raw;
        let body = if !raw.parts.is_null() {
            let parts = list(raw.parts, raw.part_count).iter().map(|p| Part {
                name: text(p.name).unwrap_or_default(),
                headers: pairs(p.headers, p.header_count),
                // With its length: a field may hold a NUL.
                text: (!p.text.is_null()).then(|| {
                    String::from_utf8_lossy(list(p.text.cast::<u8>(), p.text_len)).into_owned()
                }),
                uri: text(p.uri),
            });
            Body::Form(parts.collect())
        } else if let Some(encoded) = text(raw.base64) {
            let decoded = base64::engine::general_purpose::STANDARD.decode(encoded);
            decoded.map_or_else(|e| Body::Invalid(format!("bad base64 body: {e}")), Body::Bytes)
        } else if !raw.body.is_null() {
            Body::Bytes(list(raw.body, raw.body_len).to_vec())
        } else {
            Body::None
        };
        Request {
            method: text(raw.method).unwrap_or_default(),
            url: text(raw.url).unwrap_or_default(),
            headers: pairs(raw.headers, raw.header_count),
            body,
            timeout: (raw.timeout_ms > 0).then(|| Duration::from_millis(raw.timeout_ms.into())),
            incremental: raw.incremental,
        }
    };
    let context = Context(context);
    crate::send(request, move |event| {
        let context = &context;
        let mut raw = RawEvent {
            kind: 0,
            status: 0,
            headers: null(),
            header_count: 0,
            data: null(),
            len: 0,
            received: 0,
            total: -1,
        };
        // What the pointers in `raw` point into.
        let (strings, list, error): (Vec<(CString, CString)>, Vec<Pair>, String);
        match event {
            Event::Response { status, headers } => {
                let c = |s: String| CString::new(s).unwrap_or_default();
                strings = headers.into_iter().map(|(k, v)| (c(k), c(v))).collect();
                list = strings
                    .iter()
                    .map(|(k, v)| Pair { name: k.as_ptr(), value: v.as_ptr() })
                    .collect();
                raw.status = status.into();
                (raw.headers, raw.header_count) = (list.as_ptr(), list.len());
            }
            Event::Body { data, received, total } => {
                raw.kind = 1;
                (raw.data, raw.len) = (data.as_ptr(), data.len());
                raw.received = received as i64;
                raw.total = total.map_or(-1, |t| t as i64);
            }
            Event::Done(done) => {
                raw.kind = 2;
                (raw.status, error) = match done {
                    Ok(()) => (0, String::new()),
                    Err(Failure::TimedOut) => (1, "the request timed out".into()),
                    Err(Failure::Cancelled) => (2, String::new()),
                    Err(Failure::Error(text)) => (0, text),
                };
                (raw.data, raw.len) = (error.as_ptr(), error.len());
            }
        }
        // SAFETY: the host's callback and context.
        unsafe { callback(context.0, &raw) };
    })
}

#[unsafe(no_mangle)]
pub extern "C" fn rnnet_cancel(id: u64) {
    crate::cancel(id);
}
