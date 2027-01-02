//! `Alert`: a dialog over everything else, which keeps the keyboard until it is answered.

use std::cell::RefCell;

use rune::{Color, El, Key, KeyEvent, ScrollSpec, TextStyle, Tx, col, el, row, text};

use crate::{State, callbacks, settle};

pub struct Alert {
    id: i32,
    title: String,
    message: String,
    /// Each button's style (`n`ormal, `c`ancel or `d`estructive) and label.
    buttons: Vec<(char, String)>,
}

thread_local! {
    static ALERTS: RefCell<Vec<Alert>> = const { RefCell::new(Vec::new()) };
}

/// Adds an alert from the host's block, or takes all down when `id` is 0.
pub fn show(id: i32, block: &[u8]) {
    if id == 0 {
        ALERTS.with_borrow_mut(Vec::clear);
        return;
    }
    let mut parts = block.split(|&b| b == 0).map(|part| String::from_utf8_lossy(part).into_owned());
    let (title, message) = (parts.next().unwrap_or_default(), parts.next().unwrap_or_default());
    let buttons = parts
        .filter_map(|part| {
            let mut label = part.chars();
            Some((label.next()?, label.as_str().to_owned()))
        })
        .collect();
    ALERTS.with_borrow_mut(|alerts| alerts.push(Alert { id, title, message, buttons }));
}

fn answer(id: i32, index: usize, s: &mut State, tx: &mut Tx) {
    ALERTS.with_borrow_mut(|alerts| alerts.retain(|alert| alert.id != id));
    let cb = callbacks();
    // SAFETY: the host's callback, on the drawing thread.
    unsafe { (cb.alert)(cb.ctx, id, index as i32) };
    settle(s, tx);
}

/// The newest alert, if any. It is drawn in the light look the app's window has.
pub fn dialog(window: f32) -> Option<El> {
    ALERTS.with_borrow(|alerts| {
        let alert = alerts.last()?;
        let id = alert.id;
        let black = Color::srgba_u8(0, 0, 0, 255);
        let buttons = alert.buttons.iter().enumerate().map(|(index, (style, label))| {
            let colour = match style {
                'd' => Color::srgba_u8(215, 0, 21, 255),
                _ => Color::srgba_u8(0, 95, 204, 255),
            };
            el().key(format!("alert-{id}-{index}"))
                .px(16.0)
                .py(8.0)
                .radius(8.0)
                .focusable(true)
                .role("button")
                .fill(Color::srgba_u8(235, 235, 240, 255))
                .child(text(label.clone()).color(colour).font(TextStyle::new(15.0, 500.0)))
                .on_press(move |s: &mut State, tx: &mut Tx| answer(id, index, s, tx))
                // The library presses on Space only; Return presses a button too.
                .on_key(move |s: &mut State, ev: &KeyEvent, tx: &mut Tx| {
                    let presses = matches!(ev.key, Key::Enter);
                    if presses && !tx.key_repeat() {
                        answer(id, index, s, tx);
                    }
                    presses
                })
        });
        // Long words scroll, so that the buttons stay in the window.
        let words = col()
            .key(format!("alert-{id}-words"))
            .scroll(ScrollSpec::default())
            // Room for the padding round them and a row of buttons.
            .max_h((window - 150.0).max(40.0))
            .gap(12.0)
            .child(text(alert.title.clone()).wrap().color(black).font(TextStyle::new(17.0, 700.0)))
            .child(
                text(alert.message.clone()).wrap().color(black).font(TextStyle::new(14.0, 400.0)),
            );
        let panel = col()
            .w(300.0)
            .padding(20.0)
            .gap(12.0)
            .radius(12.0)
            .fill(Color::srgba_u8(255, 255, 255, 255))
            .child(words)
            .child(row().wrap().gap(8.0).children(buttons));
        // Each alert is its own dialog, so the next one takes the keyboard again.
        let scrim = col()
            .key(format!("alert-{id}"))
            .absolute(0.0, 0.0)
            .w_full()
            .h_full()
            .fill(Color::srgba_u8(0, 0, 0, 100))
            .items_center()
            .justify_center()
            // Nothing under it takes the pointer or the wheel.
            .on_drag(|_: &mut State, _, _: &mut Tx| {})
            .on_wheel(|_: &mut State, _, _: &mut Tx| true)
            .child(panel)
            .modal_trap();
        let cancel = alert.buttons.iter().position(|(style, _)| *style == 'c');
        Some(match cancel {
            Some(index) => {
                scrim.on_escape(move |s: &mut State, tx: &mut Tx| answer(id, index, s, tx))
            }
            None => scrim,
        })
    })
}
