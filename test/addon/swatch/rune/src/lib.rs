//! An add-on as an example: a coloured box with a label and a count of its clicks.

use std::cell::Cell;
use std::rc::Rc;

use rn_rune_sdk::rune::{Color, Drag, El, Phase, Tx, el, text};
use rn_rune_sdk::{Component, Context, Value, register as add, serde_json::json};

#[derive(Default)]
struct Swatch {
    presses: Rc<Cell<u32>>,
}

impl Component for Swatch {
    fn draw(&mut self, context: &Context) -> El {
        let number = |name: &str| context.props[name].as_u64().unwrap_or(0) as u32;
        let colour = number("colour");
        eprintln!("dbg draw {colour:06x} {}", self.presses.get());
        let [r, g, b] = [(colour >> 16) as u8, (colour >> 8) as u8, colour as u8];
        let label = context.props["label"].as_str().unwrap_or_default();
        let (presses, handle) = (self.presses.clone(), context.handle);
        el().size(context.width, context.height)
            .fill(Color::srgba_u8(r, g, b, 255))
            .on_drag_any(move |d: &mut Drag, _: &mut Tx| {
                if matches!(d.phase, Phase::Up) && !d.cancelled() {
                    presses.set(presses.get() + 1);
                    handle.emit("swatchPress", &json!({ "presses": presses.get() }));
                    handle.redraw();
                }
            })
            .child(text(format!("{label} {}", self.presses.get())))
    }

    fn command(&mut self, name: &str, _: &Value) {
        if name == "reset" {
            self.presses.set(0);
        }
    }
}

pub fn register() {
    add("RnrSwatch", || Box::<Swatch>::default());
}
