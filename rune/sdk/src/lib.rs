//! What an add-on component is written against. Experimental: it can change in any way.
//!
//! An add-on's crate has a `pub fn register()` that calls [`register`] for each component its
//! package.json names.

use std::sync::{Mutex, PoisonError};

pub use rune;
pub use serde_json::{self, Value};

/// One mounted component. It lives as long as React keeps the view, scrolled into sight or not.
pub trait Component {
    /// What is drawn inside the view's box, behind React's children. Runs on every rebuild.
    fn draw(&mut self, context: &Context) -> rune::El;
    /// A command React sent with `codegenNativeCommands`.
    fn command(&mut self, _name: &str, _args: &Value) {}
}

pub struct Context<'a> {
    /// The props React set, by name.
    pub props: &'a Value,
    /// The room inside the view's borders.
    pub width: f32,
    pub height: f32,
    pub handle: Handle,
}

/// Reaches React and the window from a component's handlers.
#[derive(Clone, Copy)]
pub struct Handle {
    tag: i32,
}

impl Handle {
    /// Only the host makes these.
    #[doc(hidden)]
    pub fn new(tag: i32) -> Self {
        Self { tag }
    }

    /// Calls the prop `on<Name>`, which the component's spec declares as a `DirectEventHandler`.
    pub fn emit(&self, name: &str, payload: &Value) {
        lock(&EVENTS).push(Event { tag: self.tag, name: name.into(), json: payload.to_string() });
        wake();
    }

    /// Draws again, after a handler changed what the component holds.
    pub fn redraw(&self) {
        *lock(&REDRAW) = true;
        wake();
    }
}

pub type Factory = fn() -> Box<dyn Component>;

static COMPONENTS: Mutex<Vec<(&'static str, Factory)>> = Mutex::new(Vec::new());
static EVENTS: Mutex<Vec<Event>> = Mutex::new(Vec::new());
static REDRAW: Mutex<bool> = Mutex::new(false);
static WAKER: Mutex<Option<rune::Waker>> = Mutex::new(None);

/// Makes `name`, as the component's spec gives it to `codegenNativeComponent`, available to React.
pub fn register(name: &'static str, factory: Factory) {
    lock(&COMPONENTS).push((name, factory));
}

fn lock<T>(mutex: &Mutex<T>) -> std::sync::MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

fn wake() {
    let waker = lock(&WAKER).clone();
    if let Some(wake) = waker {
        wake();
    }
}

/// The host's side of the above.
#[doc(hidden)]
pub mod host {
    use super::*;

    pub struct Event {
        pub tag: i32,
        pub name: String,
        pub json: String,
    }

    pub fn names() -> Vec<&'static str> {
        lock(&COMPONENTS).iter().map(|(name, _)| *name).collect()
    }

    pub fn create(name: &str) -> Option<Box<dyn Component>> {
        let factory = lock(&COMPONENTS).iter().find(|(n, _)| *n == name).map(|(_, f)| *f);
        factory.map(|make| make())
    }

    pub fn set_waker(waker: rune::Waker) {
        *lock(&WAKER) = Some(waker);
    }

    pub fn take_events() -> Vec<Event> {
        std::mem::take(&mut *lock(&EVENTS))
    }

    pub fn take_redraw() -> bool {
        std::mem::take(&mut *lock(&REDRAW))
    }
}

use host::Event;
