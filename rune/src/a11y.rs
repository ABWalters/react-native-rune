//! React Native's accessibility props on Rune's elements, which Rune gives to the screen reader.

use std::collections::HashMap;

use rune::a11y::Action;
use rune::{El, Key, KeyEvent, LiveRegion, Tx};

use crate::scene::{self, Access, KIND_SCROLL, KIND_TEXT, Node, Scene};
use crate::{State, callbacks, settle};

const HIDDEN: u32 = 1;
const ACCESSIBLE: u32 = 2;
const DISABLED: u32 = 4;
const BUSY: u32 = 8;
const SELECTED: u32 = 16;
const UNSELECTED: u32 = 32;
const EXPANDED: u32 = 64;
const COLLAPSED: u32 = 128;
const CHECKED: u32 = 256;
const UNCHECKED: u32 = 512;
const MIXED: u32 = 1024;
const POLITE: u32 = 2048;
const ASSERTIVE: u32 = 4096;

/// Rune's name for a React Native `accessibilityRole` or `role`.
fn role(name: &str) -> Option<&'static str> {
    Some(match name {
        "button" | "imagebutton" | "togglebutton" | "keyboardkey" => "button",
        "header" | "heading" => "heading",
        "image" | "img" => "img",
        "search" => "searchbox",
        "adjustable" | "slider" => "slider",
        "tabbar" | "tablist" => "tablist",
        "alert" => "alert",
        "alertdialog" => "alertdialog",
        "article" => "article",
        "checkbox" => "checkbox",
        "combobox" => "combobox",
        "dialog" => "dialog",
        "grid" => "grid",
        "link" => "link",
        "list" => "list",
        "listitem" => "listitem",
        "main" => "main",
        "menu" => "menu",
        "menubar" => "menubar",
        "menuitem" => "menuitem",
        "navigation" => "navigation",
        "option" => "option",
        "progressbar" => "progressbar",
        "radio" => "radio",
        "radiogroup" => "radiogroup",
        "region" => "region",
        "scrollbar" => "scrollbar",
        "spinbutton" => "spinbutton",
        "status" => "status",
        "switch" => "switch",
        "tab" => "tab",
        "tabpanel" => "tabpanel",
        "timer" => "timer",
        "toolbar" => "toolbar",
        "tooltip" => "tooltip",
        _ => return None,
    })
}

/// What both boxes and text fields can say.
fn described(mut element: El, access: &Access) -> El {
    let has = |flag| access.flags & flag != 0;
    if has(HIDDEN) {
        element = element.a11y_hidden();
    }
    if !access.label.is_empty() {
        element = element.label(access.label.as_str());
    }
    if !access.hint.is_empty() {
        element = element.description(access.hint.as_str());
    }
    if has(BUSY) {
        element = element.busy(true);
    }
    if let Some(role) = role(&access.role) {
        element = element.role(role);
    }
    if has(DISABLED) {
        element = element.aria_disabled(true);
    }
    if has(SELECTED | UNSELECTED) {
        element = element.a11y_selected(has(SELECTED));
    }
    if has(EXPANDED | COLLAPSED) {
        element = element.expanded(has(EXPANDED));
    }
    if has(CHECKED | UNCHECKED) {
        element = element.checked(has(CHECKED));
    }
    if has(MIXED) {
        element = element.checked_mixed();
    }
    if has(POLITE) {
        element = element.live_region(LiveRegion::Polite);
    }
    if has(ASSERTIVE) {
        element = element.live_region(LiveRegion::Assertive);
    }
    element
}

pub fn field(element: El, access: &Access) -> El {
    described(element, access)
}

/// The text shown inside a node, which names it when React gives it no label.
fn text_within(scene: &Scene, node: &Node, into: &mut Vec<String>) {
    for child in node.children.iter().filter_map(|tag| scene.nodes.get(tag)) {
        if child.access.flags & HIDDEN != 0 || child.boxed.flags & scene::HIDDEN != 0 {
            continue;
        }
        if !child.access.label.is_empty() {
            into.push(child.access.label.clone());
            continue;
        }
        into.extend(child.text.iter().map(|text| text.content.clone()));
        text_within(scene, child, into);
    }
}

/// `target` is the node's tag and where to tap it, for keyboards and screen readers to activate.
/// Returns the element and whether they can.
pub fn element(element: El, scene: &Scene, node: &Node, target: Target) -> (El, bool) {
    let access = &node.access;
    let has = |flag| access.flags & flag != 0;
    let mut element = described(element, access);
    let mut activatable = false;
    let role = role(&access.role);
    if !access.value.is_empty() {
        element = element.a11y_value(access.value.as_str());
    }
    // React Native calls text and scroll views accessible too, which have nothing to activate.
    let plain = node.kind == KIND_TEXT || node.kind == KIND_SCROLL;
    let control = matches!(role, Some("button" | "link"));
    if has(ACCESSIBLE) && !plain && access.label.is_empty() {
        let mut words = Vec::new();
        text_within(scene, node, &mut words);
        if !words.is_empty() {
            element = element.label(words.join(" "));
        }
    }
    if has(ACCESSIBLE) && !has(DISABLED) && (!plain || control) {
        element = element.a11y_actions(&[Action::Click]).focusable(true).on_key(
            move |s: &mut State, ev: &KeyEvent, tx: &mut Tx| {
                let presses = matches!(&ev.key, Key::Enter)
                    || matches!(&ev.key, Key::Text(text) if text == " ");
                if presses {
                    activate(s, target, tx);
                }
                presses
            },
        );
        activatable = true;
    }
    (element, activatable)
}

/// A node's tag, and its centre in the host's units.
pub type Target = (i32, [f32; 2]);

/// The nodes a screen reader can activate, by element key.
pub type Targets = HashMap<String, Target>;

/// Presses a node: React's `onAccessibilityTap` if it has one, else a tap on it.
fn activate(s: &mut State, (tag, [x, y]): Target, tx: &mut Tx) {
    let cb = callbacks();
    // SAFETY: the host's callbacks, on the drawing thread.
    unsafe {
        if (cb.activate)(cb.ctx, tag) == 0 {
            (cb.pointer)(cb.ctx, 0, tag, x as i32, y as i32);
            (cb.pointer)(cb.ctx, 1, tag, x as i32, y as i32);
        }
    }
    settle(s, tx);
}

/// Rune offers an action on an element only where a parent of it takes it, so one handler, on the
/// window's root, serves every node.
pub fn activation(root: El, targets: Targets) -> El {
    root.on_a11y_action(move |s: &mut State, key: &str, action: Action, tx: &mut Tx| {
        let Some(&target) = targets.get(key).filter(|_| action == Action::Click) else {
            return false;
        };
        activate(s, target, tx);
        true
    })
}
