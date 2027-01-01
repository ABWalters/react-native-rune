//! React Native's `Switch` and `ActivityIndicator`, drawn from their props.

use rn_rune_sdk::Value;
use rune::{Color, El, Shadow, el};

pub const SWITCH: &str = "Switch";
pub const SPINNER: &str = "ActivityIndicatorView";

/// How many dots a spinner has, and how many steps it takes in a second.
const DOTS: u32 = 8;
pub const STEPS: f64 = 10.0;

pub enum Control {
    Switch { on: bool, disabled: bool, off_track: u32, on_track: u32, thumb: u32 },
    Spinner { animating: bool, hides: bool, colour: u32 },
}

impl Control {
    pub fn parse(name: &str, props: &Value) -> Option<Self> {
        let flag = |prop: &str, unset: bool| props[prop].as_bool().unwrap_or(unset);
        // React Native sends a colour as 0xAARRGGBB, signed on some platforms.
        let colour = |prop: &str, unset: u32| props[prop].as_i64().map_or(unset, |c| c as u32);
        match name {
            SWITCH => Some(Self::Switch {
                on: flag("value", false),
                disabled: flag("disabled", false),
                off_track: colour("tintColor", 0xffd1d5db),
                on_track: colour("onTintColor", 0xff34c759),
                thumb: colour("thumbTintColor", 0xffffffff),
            }),
            SPINNER => Some(Self::Spinner {
                animating: flag("animating", true),
                hides: flag("hidesWhenStopped", true),
                colour: colour("color", 0xff999999),
            }),
            _ => None,
        }
    }

    pub fn spins(&self) -> bool {
        matches!(self, Self::Spinner { animating: true, .. })
    }

    /// What to draw in a box of `w` by `h` points. `step` moves a spinner on.
    pub fn draw(&self, w: f32, h: f32, step: u32) -> Option<El> {
        let colour =
            |c: u32| Color::srgba_u8((c >> 16) as u8, (c >> 8) as u8, c as u8, (c >> 24) as u8);
        let frame = el().absolute(0.0, 0.0).size(w, h);
        match *self {
            Self::Switch { on, disabled, off_track, on_track, thumb } => {
                let knob = (h - 4.0).max(0.0);
                let x = if on { w - knob - 2.0 } else { 2.0 };
                let track =
                    frame.radius(h / 2.0).fill(colour(if on { on_track } else { off_track }));
                let knob = el()
                    .absolute(x, 2.0)
                    .size(knob, knob)
                    .radius(knob / 2.0)
                    .fill(colour(thumb))
                    .box_shadow(Shadow {
                        x: 0.0,
                        y: 1.0,
                        blur: 3.0,
                        spread: 0.0,
                        color: colour(0x40000000),
                        inset: false,
                    });
                let track = track.child(knob);
                Some(if disabled { track.opacity(0.5) } else { track })
            }
            Self::Spinner { animating, hides, colour: tint } => {
                if !animating && hides {
                    return None;
                }
                let size = w.min(h);
                let dot = size * 0.16;
                let radius = (size - dot) / 2.0;
                Some(frame.children((0..DOTS).map(|i| {
                    let angle = i as f32 / DOTS as f32 * std::f32::consts::TAU;
                    // The dot at the step is the brightest, and those it has left fade.
                    let age = (step + DOTS - i) % DOTS;
                    let alpha = (tint >> 24) * (DOTS - age) / DOTS;
                    el().absolute(
                        w / 2.0 - dot / 2.0 + radius * angle.sin(),
                        h / 2.0 - dot / 2.0 - radius * angle.cos(),
                    )
                    .size(dot, dot)
                    .radius(dot / 2.0)
                    .fill(colour(tint & 0x00ff_ffff | alpha << 24))
                })))
            }
        }
    }
}
