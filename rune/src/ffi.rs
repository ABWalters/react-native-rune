//! The C interface of `host/backend.h`.

use std::ffi::c_void;
use std::sync::OnceLock;
use std::sync::atomic::Ordering;

use crate::scene::{UNIT, text_block};
use crate::{CALLBACKS, CLIPBOARD, DIRTY, FRAMES, QUIT, SCENE, WAKER, WOKEN, alert, view};

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Callbacks {
    pub ctx: *mut c_void,
    pub resize: unsafe extern "C" fn(*mut c_void, i32, i32, f32),
    pub wake: unsafe extern "C" fn(*mut c_void),
    pub pointer: unsafe extern "C" fn(*mut c_void, i32, i32, i32, i32),
    pub wheel: unsafe extern "C" fn(*mut c_void, i32, i32, i32, i32),
    pub text: unsafe extern "C" fn(*mut c_void, i32, *const u8, u32),
    pub focus: unsafe extern "C" fn(*mut c_void, i32, i32),
    pub closed: unsafe extern "C" fn(*mut c_void),
    pub submit: unsafe extern "C" fn(*mut c_void, i32),
    pub activate: unsafe extern "C" fn(*mut c_void, i32) -> i32,
    pub key: unsafe extern "C" fn(*mut c_void, i32, *const u8, u32),
    pub selection: unsafe extern "C" fn(*mut c_void, i32, u32, u32),
    pub event: unsafe extern "C" fn(*mut c_void, i32, *const u8, u32, *const u8, u32),
    pub frame: unsafe extern "C" fn(*mut c_void),
    pub scheme: unsafe extern "C" fn(*mut c_void, i32),
    pub alert: unsafe extern "C" fn(*mut c_void, i32, i32),
}

/// # Safety
/// `ptr` is null only when `len` is 0, and otherwise points at `len` values.
unsafe fn slice<'a, T>(ptr: *const T, len: u32) -> &'a [T] {
    if len == 0 {
        return &[];
    }
    // SAFETY: the caller's contract.
    unsafe { std::slice::from_raw_parts(ptr, len as usize) }
}

/// # Safety
/// `callbacks` points at the host's callbacks, which stay valid while this runs.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rn_backend_run(
    callbacks: *const Callbacks,
    width: u32,
    height: u32,
    _title: *const u8,
    _title_len: u32,
) -> i32 {
    // SAFETY: the caller's contract.
    CALLBACKS.set(Some(unsafe { *callbacks }));
    crate::run(width, height);
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn rn_backend_wake() {
    WOKEN.store(true, Ordering::Release);
    let waker = WAKER.lock().unwrap().clone();
    if let Some(wake) = waker {
        wake();
    }
}

/// # Safety
/// The pointers and lengths describe the host's buffers.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rn_backend_apply(
    words: *const u32,
    nwords: u32,
    blob: *const u8,
    len: u32,
) {
    // SAFETY: the caller's contract.
    let (words, blob) = unsafe { (slice(words, nwords), slice(blob, len)) };
    SCENE.with_borrow_mut(|scene| scene.apply(words, blob));
    DIRTY.store(true, Ordering::Relaxed);
}

/// # Safety
/// The pointers and lengths describe the host's buffers; `width` and `height` are writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rn_backend_measure(
    words: *const u32,
    nwords: u32,
    blob: *const u8,
    len: u32,
    max_width: i32,
    width: *mut i32,
    height: *mut i32,
) {
    // SAFETY: the caller's contract.
    let (words, blob) = unsafe { (slice(words, nwords), slice(blob, len)) };
    let max = (max_width >= 0).then_some(max_width as f32 / UNIT);
    let (w, h) = view::measure(&text_block(words, blob), max);
    // SAFETY: the caller's contract.
    unsafe {
        *width = (w * UNIT).ceil() as i32;
        *height = (h * UNIT).ceil() as i32;
    }
}

/// # Safety
/// `utf8` and `len` describe the host's buffer.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rn_backend_clipboard(utf8: *const u8, len: u32) {
    // SAFETY: the caller's contract.
    let bytes = unsafe { slice(utf8, len) };
    CLIPBOARD.set(Some(String::from_utf8_lossy(bytes).into_owned()));
}

#[unsafe(no_mangle)]
pub extern "C" fn rn_backend_frames(on: i32) {
    if !FRAMES.swap(on != 0, Ordering::AcqRel) && on != 0 {
        rn_backend_wake();
    }
}

/// # Safety
/// `block` and `len` describe the host's buffer.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rn_backend_alert(id: i32, block: *const u8, len: u32) {
    // SAFETY: the caller's contract.
    alert::show(id, unsafe { slice(block, len) });
    DIRTY.store(true, Ordering::Relaxed);
    rn_backend_wake();
}

#[unsafe(no_mangle)]
pub extern "C" fn rn_backend_quit() {
    QUIT.store(true, Ordering::Relaxed);
    rn_backend_wake();
}

/// # Safety
/// `utf8` and `len` are writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rn_backend_components(utf8: *mut *const u8, len: *mut u32) {
    static NAMES: OnceLock<String> = OnceLock::new();
    let names = NAMES.get_or_init(|| rn_rune_sdk::host::names().join("\n"));
    // SAFETY: the caller's contract.
    unsafe {
        *utf8 = names.as_ptr();
        *len = names.len() as u32;
    }
}
