//! `librn_rune`: the host's drawing library on Rune's public API, unmodified. Every mounted node is
//! an absolutely placed Rune element, built again after each change, as a Rune app's view is.

mod a11y;
mod alert;
mod controls;
mod ffi;
mod images;
mod scene;
mod view;

use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};

use rune::{AppSpec, Cx, El, TextEdit, Tx, Waker};

use crate::ffi::Callbacks;
use crate::scene::{Scene, UNIT};

/// The families the app names, registered from the files in `RNRUNE_FONTS`.
const SANS: &str = "Inter";
const MONO: &str = "JetBrains Mono";

thread_local! {
    /// Written by `apply`, read by the view. All on the drawing thread.
    static SCENE: RefCell<Scene> = RefCell::new(Scene::default());
    static CLIPBOARD: RefCell<Option<String>> = const { RefCell::new(None) };
    /// Selections the view found moved, for the host: tag, start, end.
    static MOVED: RefCell<Vec<(i32, usize, usize)>> = const { RefCell::new(Vec::new()) };
    static CALLBACKS: RefCell<Option<Callbacks>> = const { RefCell::new(None) };
}

static WAKER: Mutex<Option<Waker>> = Mutex::new(None);
static WOKEN: AtomicBool = AtomicBool::new(false);
static DIRTY: AtomicBool = AtomicBool::new(false);
static FRAMES: AtomicBool = AtomicBool::new(false);
static QUIT: AtomicBool = AtomicBool::new(false);
static SIZE: OnceLock<(u32, u32)> = OnceLock::new();

pub struct Field {
    pub edit: TextEdit,
    serial: u32,
    /// What the host was last told the field holds.
    reported: String,
    select_serial: u32,
    /// The selection the host knows of, as anchor and caret.
    selection: Cell<(usize, usize)>,
}

impl Field {
    fn new(input: &scene::Input) -> Self {
        let edit = TextEdit::new(input.value.as_str());
        Self {
            serial: input.serial,
            reported: input.value.clone(),
            select_serial: 0,
            selection: Cell::new((edit.anchor, edit.focus)),
            edit,
        }
    }
}

#[derive(Default)]
pub struct State {
    pub fields: HashMap<i32, Field>,
    pub images: images::Images,
    /// What the host was last told: the window's size in points and the screen's scale.
    window: [f32; 3],
    /// When the host is next told of a frame, on Rune's clock.
    frame_due: f64,
    /// The desktop's colour scheme the host was last told, true for dark.
    dark: Cell<Option<bool>>,
    /// How far the spinners have turned.
    pub step: u32,
    /// Whether the last view built has a turning spinner in it.
    pub spun: Cell<bool>,
}

fn callbacks() -> Callbacks {
    CALLBACKS.with_borrow(|c| c.expect("callbacks are set before the app runs"))
}

/// Notes a field's selection, as the view is the one thing that sees every move of it.
pub fn watch_selection(tag: i32, field: &Field) {
    let now = (field.edit.anchor, field.edit.focus);
    if field.selection.replace(now) == now {
        return;
    }
    MOVED.with_borrow_mut(|moved| moved.push((tag, now.0.min(now.1), now.0.max(now.1))));
    wake();
}

/// Asks Rune to poll.
pub fn wake() {
    if let Some(wake) = WAKER.lock().unwrap().as_ref() {
        wake();
    }
}

/// Carries out what the host asked for during a callback.
pub fn settle(s: &mut State, tx: &mut Tx) -> bool {
    let focus = SCENE.with_borrow_mut(|scene| {
        let mut autofocus = Vec::new();
        for (tag, node) in &scene.nodes {
            let Some(input) = &node.input else { continue };
            let field = s.fields.entry(*tag).or_insert_with(|| {
                if input.autofocus {
                    autofocus.push((*tag, true));
                }
                Field::new(input)
            });
            if field.serial != input.serial {
                *field = Field::new(input);
            }
            if field.select_serial != input.select_serial {
                field.select_serial = input.select_serial;
                field.edit.set_selection(input.select[0], input.select[1]);
            }
        }
        s.fields.retain(|tag, _| scene.nodes.contains_key(tag));
        autofocus.append(&mut scene.focus);
        autofocus
    });
    for (tag, on) in focus {
        if on {
            tx.focus(view::key(tag), false);
        } else {
            tx.blur();
        }
    }
    if let Some(text) = CLIPBOARD.take() {
        tx.copy(text);
    }
    if QUIT.load(Ordering::Relaxed) {
        tx.quit();
    }
    // React Native has no implicit transitions.
    tx.instant();
    let redraw = rn_rune_sdk::host::take_redraw();
    DIRTY.swap(false, Ordering::Relaxed) || redraw
}

/// Tells the host of a field's new text.
pub fn edited(s: &mut State, tag: i32) {
    let Some(field) = s.fields.get_mut(&tag) else { return };
    if field.edit.text == field.reported {
        return;
    }
    field.reported.clone_from(&field.edit.text);
    let cb = callbacks();
    let text = field.reported.as_bytes();
    // SAFETY: the host's callback, on the drawing thread, with a buffer that outlives the call.
    unsafe { (cb.text)(cb.ctx, tag, text.as_ptr(), text.len() as u32) };
}

fn poll(s: &mut State, _now: f64, tx: &mut Tx) -> bool {
    let cb = callbacks();
    // A window can move to a screen of another scale and keep its size.
    if s.window[2] != tx.scale() {
        let [w, h] = match s.window {
            [_, _, 0.0] => SIZE.get().map(|&(w, h)| [w as f32, h as f32]).expect("size"),
            [w, h, _] => [w, h],
        };
        resize(s, w, h, tx.scale());
    }
    if WOKEN.swap(false, Ordering::AcqRel) {
        // SAFETY: as above.
        unsafe { (cb.wake)(cb.ctx) };
    }
    // By the clock: Rune tells apps neither the screen's beat nor its rate, and runs frames that
    // change nothing back to back.
    if FRAMES.load(Ordering::Acquire) {
        const FRAME: f64 = 1.0 / 60.0;
        let now = tx.clock();
        // A wake a shade early still counts.
        if now >= s.frame_due - 0.001 {
            // Keeps the beat, unless a frame or more has been missed.
            s.frame_due = if now - s.frame_due < FRAME { s.frame_due + FRAME } else { now + FRAME };
            // SAFETY: as above.
            unsafe { (cb.frame)(cb.ctx) };
        }
        tx.wake_at(s.frame_due);
    }
    let turned = turn(s, tx);
    for event in rn_rune_sdk::host::take_events() {
        let (name, json) = (event.name.as_bytes(), event.json.as_bytes());
        // SAFETY: as above, with buffers that outlive the call.
        unsafe {
            (cb.event)(
                cb.ctx,
                event.tag,
                name.as_ptr(),
                name.len() as u32,
                json.as_ptr(),
                json.len() as u32,
            )
        };
    }
    // After the callbacks above, which can change what an image shows.
    if let Some(waker) = WAKER.lock().unwrap().clone() {
        SCENE.with_borrow_mut(|scene| s.images.sync(scene, &waker));
    }
    let loaded = s.images.finished();
    let redraw = turned || !loaded.is_empty();
    for (tag, name, json) in loaded {
        // SAFETY: as above.
        unsafe {
            (cb.event)(
                cb.ctx,
                tag,
                name.as_ptr(),
                name.len() as u32,
                json.as_ptr(),
                json.len() as u32,
            )
        };
    }
    for (tag, start, end) in MOVED.take() {
        // SAFETY: as above.
        unsafe { (cb.selection)(cb.ctx, tag, start as u32, end as u32) };
    }
    settle(s, tx) || redraw
}

/// Moves the spinners on, and asks to be woken for the next step. True if they moved.
fn turn(s: &mut State, tx: &mut Tx) -> bool {
    if !s.spun.get() {
        return false;
    }
    let now = tx.clock() * controls::STEPS;
    tx.wake_at((now.floor() + 1.0) / controls::STEPS);
    let step = now as u64 as u32;
    std::mem::replace(&mut s.step, step) != step
}

/// Tells the host the window's size and the screen's scale.
pub fn resize(s: &mut State, w: f32, h: f32, scale: f32) {
    s.window = [w, h, scale];
    let cb = callbacks();
    // SAFETY: the host's callback, on the drawing thread.
    unsafe { (cb.resize)(cb.ctx, (w * UNIT) as i32, (h * UNIT) as i32, scale) };
}

fn render(s: &State, cx: &mut Cx<State>) -> El {
    // Rune renders again when the desktop turns light or dark.
    let dark = cx.system_dark();
    if s.dark.replace(Some(dark)) != Some(dark) {
        let cb = callbacks();
        // SAFETY: the host's callback, on the drawing thread.
        unsafe { (cb.scheme)(cb.ctx, i32::from(dark)) };
    }
    SCENE.with_borrow(|scene| view::build(scene, s))
}

fn setup(_: &mut State, waker: Waker) {
    *WAKER.lock().unwrap() = Some(waker.clone());
    rn_rune_sdk::host::set_waker(waker.clone());
    waker();
}

/// The fonts in `RNRUNE_FONTS`, kept for as long as the process runs.
fn fonts() -> &'static [&'static [u8]] {
    static FONTS: OnceLock<Vec<&'static [u8]>> = OnceLock::new();
    FONTS.get_or_init(|| {
        let Some(dir) = std::env::var_os("RNRUNE_FONTS") else { return Vec::new() };
        let mut paths: Vec<_> = std::fs::read_dir(dir)
            .into_iter()
            .flatten()
            .filter_map(|entry| Some(entry.ok()?.path()))
            .filter(|path| path.extension().is_some_and(|ext| ext == "ttf"))
            .collect();
        paths.sort();
        paths
            .into_iter()
            .filter_map(|path| std::fs::read(path).ok())
            .map(|bytes| &*bytes.leak())
            .collect()
    })
}

fn run(width: u32, height: u32) {
    let _ = SIZE.set((width, height));
    let spec = AppSpec::<State> {
        setup: Some(setup),
        poll: Some(poll),
        fonts: fonts(),
        families: (SANS, MONO),
        ..AppSpec::new("React Native", (width as f32, height as f32), State::default, render)
    };
    rune::run(spec);
}
