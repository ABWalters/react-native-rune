//! The host's ops (see `host/backend.h`), decoded into the nodes to draw.

use std::cell::RefCell;
use std::collections::HashMap;

use rn_rune_sdk::{Component, Value, host, serde_json};

use crate::controls::Control;

pub const UNIT: f32 = 64.0;
pub const KIND_TEXT: u32 = 1;
pub const KIND_SCROLL: u32 = 2;
pub const KIND_MODAL: u32 = 6;

const CREATE: u32 = 1;
const DELETE: u32 = 2;
const INSERT: u32 = 3;
const REMOVE: u32 = 4;
const NODE: u32 = 5;
const TEXT: u32 = 6;
const INPUT: u32 = 7;
const SCROLL: u32 = 8;
const ROOT: u32 = 9;
const FOCUS: u32 = 10;
const CLEAR: u32 = 11;
const A11Y: u32 = 12;
const ADDON: u32 = 13;
const COMMAND: u32 = 14;
const IMAGE: u32 = 15;
const TRANSFORM: u32 = 16;

pub const CLIP: u32 = 1;
pub const POINTER_NONE: u32 = 2;
pub const POINTER_BOX_NONE: u32 = 4;
pub const POINTER_BOX_ONLY: u32 = 8;
pub const HIDDEN: u32 = 16;
pub const HOVER: u32 = 32;

const MULTILINE: u32 = 1;
const EDITABLE: u32 = 2;
const SECURE: u32 = 4;
const SUBMITS: u32 = 8;
const BLURS: u32 = 16;
const AUTOFOCUS: u32 = 32;

const RUN_WORDS: usize = 15;
const TEXT_HEADER_WORDS: usize = 9;

#[derive(Clone, Default)]
pub struct Boxed {
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
    pub flags: u32,
    pub fill: u32,
    pub opacity: f32,
    /// Top-left, top-right, bottom-right, bottom-left.
    pub radius: [f32; 4],
    /// Left, top, right, bottom.
    pub border: [f32; 4],
    pub border_colour: [u32; 4],
    pub shadow: u32,
    pub shadow_offset: [f32; 2],
    pub shadow_blur: f32,
    /// `RN_TRANSFORM`'s matrix, in points.
    pub transform: Option<[f32; 6]>,
}

#[derive(Clone)]
pub struct Run {
    pub colour: u32,
    pub size: f32,
    pub line_height: f32,
    pub spacing: f32,
    pub weight: f32,
    pub mono: bool,
    pub style: u32,
    /// Behind the text; transparent for none.
    pub background: u32,
    /// Of underlines and strike-throughs.
    pub line_colour: u32,
    /// Transparent for none.
    pub shadow: u32,
    /// Offset x, y and blur.
    pub shadow_shape: [f32; 3],
    /// Bytes of `Text::content`.
    pub start: usize,
    pub end: usize,
}

#[derive(Clone, Default)]
pub struct Text {
    pub align: u32,
    pub max_lines: u32,
    /// Where an overflowing line is cut: 0 clipped, 1 at the end, 2 the start, 3 the middle.
    pub ellipsis: u32,
    pub selectable: bool,
    /// Left, top, right, bottom.
    pub inset: [f32; 4],
    pub content: String,
    pub runs: Vec<Run>,
}

#[derive(Clone, Default)]
pub struct Input {
    pub value: String,
    pub placeholder: String,
    pub placeholder_colour: u32,
    pub colour: u32,
    pub size: f32,
    pub weight: f32,
    pub mono: bool,
    pub multiline: bool,
    pub editable: bool,
    pub secure: bool,
    /// Enter submits, and `blurs` then drops the keyboard.
    pub submits: bool,
    pub blurs: bool,
    pub autofocus: bool,
    pub inset: [f32; 4],
    pub serial: u32,
    /// The selection React asked for, in bytes, and how often it has asked (0: never).
    pub select: [usize; 2],
    pub select_serial: u32,
}

/// What a node tells a screen reader, see `RN_A11Y`.
#[derive(Clone, Default)]
pub struct Access {
    pub flags: u32,
    pub role: String,
    pub label: String,
    pub hint: String,
    pub value: String,
}

/// An add-on component's instance, which lives as long as its node.
pub struct Addon {
    pub props: Value,
    /// Drawing changes it, while the scene is only read.
    pub component: RefCell<Box<dyn Component>>,
}

/// What an image node shows, see `RN_IMAGE`.
pub struct Picture {
    pub uri: String,
    /// React Native's resize mode: cover, contain, stretch, center, repeat.
    pub mode: u32,
    pub tint: Option<u32>,
    /// How many of its pixels make a point.
    pub scale: f32,
    /// Padding and border: left, top, right, bottom.
    pub inset: [f32; 4],
}

#[derive(Default)]
pub struct Node {
    pub access: Access,
    pub kind: u32,
    pub children: Vec<i32>,
    pub boxed: Boxed,
    pub text: Option<Text>,
    pub input: Option<Input>,
    pub addon: Option<Addon>,
    pub image: Option<Picture>,
    pub control: Option<Control>,
    pub scroll: [f32; 2],
}

#[derive(Default)]
pub struct Scene {
    pub nodes: HashMap<i32, Node>,
    pub root: i32,
    /// Focus changes to carry out: node and whether it takes or gives up the focus.
    pub focus: Vec<(i32, bool)>,
    /// Which images there are, or what they show, may have changed.
    pub pictures_changed: bool,
}

fn points(word: u32) -> f32 {
    word as i32 as f32 / UNIT
}

fn four(words: &[u32]) -> [f32; 4] {
    [points(words[0]), points(words[1]), points(words[2]), points(words[3])]
}

fn string(blob: &[u8], offset: u32, len: u32) -> &str {
    let bytes = blob.get(offset as usize..(offset + len) as usize).unwrap_or_default();
    std::str::from_utf8(bytes).unwrap_or_default()
}

/// A text block: the payload of a TEXT op after its tag, also what `measure` receives.
pub fn text_block(words: &[u32], blob: &[u8]) -> Text {
    let mut text = Text {
        align: words[0],
        max_lines: words[1],
        ellipsis: words[2],
        selectable: words[8] != 0,
        inset: four(&words[3..]),
        ..Text::default()
    };
    let (runs, _) = words[TEXT_HEADER_WORDS..].as_chunks::<RUN_WORDS>();
    for run in runs.iter().take(words[7] as usize) {
        let start = text.content.len();
        text.content.push_str(string(blob, run[8], run[9]));
        text.runs.push(Run {
            colour: run[0],
            size: points(run[2]),
            line_height: points(run[3]),
            spacing: points(run[4]),
            weight: run[5] as f32,
            mono: run[6] == 1,
            style: run[7],
            background: run[1],
            line_colour: run[10],
            shadow: run[11],
            shadow_shape: [points(run[12]), points(run[13]), points(run[14])],
            start,
            end: text.content.len(),
        });
    }
    text
}

impl Scene {
    /// The modals shown, in the order they are drawn: those met in the tree, then those inside
    /// them. From the whole tree, as a modal shows even when what owns it is scrolled away.
    pub fn modals(&self) -> Vec<i32> {
        let mut found = Vec::new();
        self.find_modals(self.root, &mut found);
        let mut next = 0;
        while let Some(&tag) = found.get(next) {
            self.find_modals(tag, &mut found);
            next += 1;
        }
        found
    }

    fn find_modals(&self, tag: i32, found: &mut Vec<i32>) {
        let Some(node) = self.nodes.get(&tag) else { return };
        for &child in &node.children {
            let Some(below) = self.nodes.get(&child) else { continue };
            if below.boxed.flags & HIDDEN != 0 {
                continue;
            }
            if below.kind == KIND_MODAL {
                found.push(child);
            } else {
                self.find_modals(child, found);
            }
        }
    }

    fn node(&mut self, tag: u32) -> &mut Node {
        self.nodes.entry(tag as i32).or_default()
    }

    pub fn apply(&mut self, mut words: &[u32], blob: &[u8]) {
        while words.len() >= 2 {
            let (op, len) = (words[0], words[1] as usize);
            if len < 2 || len > words.len() {
                return;
            }
            let a = &words[2..len];
            words = &words[len..];
            match op {
                CREATE => *self.node(a[0]) = Node { kind: a[1], ..Node::default() },
                DELETE => {
                    let gone = self.nodes.remove(&(a[0] as i32));
                    self.pictures_changed |= gone.is_some_and(|node| node.image.is_some());
                }
                INSERT => {
                    let (tag, index) = (a[1] as i32, a[2] as usize);
                    let children = &mut self.node(a[0]).children;
                    children.insert(index.min(children.len()), tag);
                }
                REMOVE => self.node(a[0]).children.retain(|tag| *tag != a[1] as i32),
                NODE => {
                    self.node(a[0]).boxed = Boxed {
                        x: points(a[1]),
                        y: points(a[2]),
                        w: points(a[3]),
                        h: points(a[4]),
                        flags: a[5],
                        fill: a[6],
                        opacity: a[7] as f32 / 1000.0,
                        radius: four(&a[8..]),
                        border: four(&a[12..]),
                        border_colour: [a[16], a[17], a[18], a[19]],
                        shadow: a[20],
                        shadow_offset: [points(a[21]), points(a[22])],
                        shadow_blur: points(a[23]),
                        transform: None,
                    }
                }
                TRANSFORM => {
                    let factor = |v: u32| v as i32 as f32 / 65536.0;
                    let matrix = [
                        factor(a[1]),
                        factor(a[2]),
                        factor(a[3]),
                        factor(a[4]),
                        points(a[5]),
                        points(a[6]),
                    ];
                    self.node(a[0]).boxed.transform = Some(matrix);
                }
                TEXT => self.node(a[0]).text = Some(text_block(&a[1..], blob)),
                IMAGE => {
                    let uri = string(blob, a[1], a[2]);
                    let tint = (a[4] != 0).then_some(a[5]);
                    let (mode, scale, inset) = (a[3], points(a[6]), four(&a[7..]));
                    let node = self.node(a[0]);
                    // An inline image's URI is the whole file: keep the one already held.
                    let (held, changed) = match node.image.take() {
                        Some(old) if old.uri == uri => (old.uri, false),
                        _ => (uri.to_owned(), true),
                    };
                    node.image = Some(Picture { uri: held, mode, tint, scale, inset });
                    self.pictures_changed |= changed;
                }
                ADDON => {
                    let props = serde_json::from_str(string(blob, a[3], a[4])).unwrap_or_default();
                    let name = string(blob, a[1], a[2]);
                    let node = self.node(a[0]);
                    if let Some(control) = Control::parse(name, &props) {
                        node.control = Some(control);
                    } else if let Some(addon) = &mut node.addon {
                        addon.props = props;
                    } else if let Some(component) = host::create(name) {
                        node.addon = Some(Addon { props, component: RefCell::new(component) });
                    }
                }
                COMMAND => {
                    let args = serde_json::from_str(string(blob, a[3], a[4])).unwrap_or_default();
                    if let Some(addon) = &mut self.node(a[0]).addon {
                        addon.component.get_mut().command(string(blob, a[1], a[2]), &args);
                    }
                }
                A11Y => {
                    let text = |i: usize| string(blob, a[i], a[i + 1]).to_owned();
                    self.node(a[0]).access = Access {
                        flags: a[1],
                        role: text(2),
                        label: text(4),
                        hint: text(6),
                        value: text(8),
                    };
                }
                INPUT => {
                    self.node(a[0]).input = Some(Input {
                        value: string(blob, a[1], a[2]).to_owned(),
                        placeholder: string(blob, a[3], a[4]).to_owned(),
                        placeholder_colour: a[5],
                        colour: a[6],
                        size: points(a[7]),
                        weight: a[8] as f32,
                        mono: a[9] == 1,
                        multiline: a[10] & MULTILINE != 0,
                        editable: a[10] & EDITABLE != 0,
                        secure: a[10] & SECURE != 0,
                        submits: a[10] & SUBMITS != 0,
                        blurs: a[10] & BLURS != 0,
                        autofocus: a[10] & AUTOFOCUS != 0,
                        inset: four(&a[11..]),
                        serial: a[15],
                        select: [a[16] as usize, a[17] as usize],
                        select_serial: a[18],
                    })
                }
                SCROLL => self.node(a[0]).scroll = [points(a[1]), points(a[2])],
                ROOT => self.root = a[0] as i32,
                FOCUS => self.focus.push((a[0] as i32, a[1] != 0)),
                CLEAR => *self = Scene { pictures_changed: true, ..Scene::default() },
                _ => {}
            }
        }
    }
}
