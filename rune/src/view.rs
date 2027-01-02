//! The scene as Rune elements, and measuring its text with Rune's text system.

use std::cell::Cell;

use rn_rune_sdk::{Context, Handle};
use rune::image::{Image, SurfaceFit};
use rune::text::{Span, TextHighlight, add_static_font, with_families};
use rune::{
    Align, Color, Drag, El, Key, KeyEvent, Phase, Shadow, TextStyle, Tx, WheelEvent, el, rich,
    text_input,
};

use crate::a11y;
use crate::scene::*;
use crate::{MONO, SANS, State, callbacks, edited, resize, settle, watch_selection};

pub fn key(tag: i32) -> String {
    format!("n{tag}")
}

fn colour(argb: u32) -> Color {
    Color::srgba_u8((argb >> 16) as u8, (argb >> 8) as u8, argb as u8, (argb >> 24) as u8)
}

fn visible(argb: u32) -> bool {
    argb >> 24 != 0
}

/// An image fills its box inside the padding and border.
fn draw_image(element: El, picture: &Picture, image: &Image, b: &Boxed) -> El {
    let [left, top, right, bottom] = picture.inset;
    let (w, h) = ((b.w - left - right).max(0.0), (b.h - top - bottom).max(0.0));
    if picture.inset == [0.0; 4] {
        return paint(element, picture, image, w, h);
    }
    // Rune places children inside the border.
    let mut inner = el().absolute(left - b.border[0], top - b.border[1]).size(w, h);
    if b.radius[0] > 0.0 {
        let inset = left.max(top).max(right).max(bottom);
        inner = inner.radius((b.radius[0] - inset).max(0.0));
    }
    element.child(paint(inner, picture, image, w, h))
}

/// React Native's resize modes. Centre and repeat go by the image's own size.
fn paint(element: El, picture: &Picture, image: &Image, w: f32, h: f32) -> El {
    let tinted = |el: El| match picture.tint {
        None => el,
        Some(tint) => el.pixels_tint(colour(tint)),
    };
    let scale = picture.scale.max(1.0 / 64.0);
    let own = image.size().map(|[w, h]| [w as f32 / scale, h as f32 / scale]);
    match (picture.mode, own) {
        (1, _) => tinted(element.pixels_fit(image.pixels(), SurfaceFit::Fit)),
        (2, _) => tinted(element.pixels_fit(image.pixels(), SurfaceFit::Stretch)),
        (3, Some([iw, ih])) if iw <= w && ih <= h => {
            let centred = el().absolute(((w - iw) / 2.0).round(), ((h - ih) / 2.0).round());
            element.child(tinted(centred.size(iw, ih).pixels(image.pixels())))
        }
        (3, _) => tinted(element.pixels_fit(image.pixels(), SurfaceFit::Fit)),
        (4, Some(own)) => tinted(element.pixels_tile(image.pixels(), own)),
        _ => tinted(element.pixels_fit(image.pixels(), SurfaceFit::Fill)),
    }
}

fn style(run: &Run) -> TextStyle {
    let mut style = TextStyle::new(run.size, run.weight);
    if run.line_height > 0.0 {
        style = style.lh(run.line_height);
    }
    if run.spacing != 0.0 {
        style = style.tracking(run.spacing);
    }
    if run.mono {
        style = style.mono();
    }
    if run.style & 1 != 0 {
        style = style.italic();
    }
    style
}

/// The runs of a text as Rune's spans over its content.
fn spans(text: &Text) -> Vec<Span> {
    text.runs
        .iter()
        .map(|run| {
            let mut span = Span::new(run.start, run.end)
                .color(colour(run.colour))
                .weight(run.weight)
                .size(run.size);
            if run.mono {
                span = span.mono();
            }
            if run.style & 1 != 0 {
                span = span.italic();
            }
            if run.style & 2 != 0 {
                span = span.underline(colour(run.line_colour));
            }
            span
        })
        .collect()
}

/// The fonts and families for measuring on a thread other than the window's.
fn prepare_thread() {
    thread_local!(static READY: Cell<bool> = const { Cell::new(false) });
    static FONTS: std::sync::Once = std::sync::Once::new();
    FONTS.call_once(|| {
        for font in crate::fonts() {
            add_static_font(font);
        }
    });
    if !READY.replace(true) {
        std::mem::forget(with_families(SANS, MONO));
    }
}

pub fn measure(text: &Text, max: Option<f32>) -> (f32, f32) {
    let Some(first) = text.runs.first() else { return (0.0, 0.0) };
    prepare_thread();
    let (style, spans) = (style(first), spans(text));
    let one_line = text.max_lines == 1;
    let (w, h) = rune::text::measure(&text.content, &spans, style, max.filter(|_| !one_line));
    if one_line {
        return (max.map_or(w, |max| w.min(max)), h);
    }
    if text.max_lines > 1 {
        let lines = rune::text::measure_lines(&text.content, style, max).len() as u32;
        if lines > text.max_lines {
            return (w, h * text.max_lines as f32 / lines as f32);
        }
    }
    (w, h)
}

fn label(text: &Text, w: f32, h: f32) -> Option<El> {
    let first = text.runs.first()?;
    let [left, top, right, bottom] = text.inset;
    let struck = |run: &Run| {
        (run.style & 4 != 0).then(|| (run.start, run.end, Some(colour(run.line_colour))))
    };
    let width = (w - left - right).max(0.0);
    let mut height = (h - top - bottom).max(0.0);
    // `ellipsizeMode="clip"` cuts below the last line the limit allows, however tall the box.
    let cut = text.max_lines > 0 && text.ellipsis == 0;
    if cut {
        height = height.min(measure(text, Some(width + 0.5)).1);
    }
    let mut label = rich(text.content.as_str(), spans(text))
        .font(style(first))
        .color(colour(first.colour))
        .absolute(left, top)
        // A measured width rounded to the pixel grid must not wrap the last word.
        .size(width + 0.5, height);
    label = label.strikes(text.runs.iter().filter_map(struck));
    if text.runs.iter().any(|run| visible(run.background)) {
        let behind: Vec<_> = text
            .runs
            .iter()
            .filter(|run| visible(run.background))
            .map(|run| TextHighlight::new(run.start..run.end, colour(run.background)))
            .collect();
        label = label.highlight_texts(move |_| behind.clone());
    }
    // Rune shadows a whole element: the first run's is the text's.
    if visible(first.shadow) {
        let [x, y, blur] = first.shadow_shape;
        label = label.text_shadow(x, y, blur, colour(first.shadow));
    }
    if text.selectable {
        label = label.selectable(true);
    }
    if text.max_lines != 1 {
        label = label.wrap();
    }
    if cut {
        label = label.clip_corners([0.0; 4]);
    } else if text.max_lines > 0 {
        label = label.max_lines(text.max_lines as usize);
        label = match text.ellipsis {
            2 => label.elide_head(),
            3 => label.elide_middle(),
            _ => label,
        };
    }
    match text.align {
        1 => label = label.align(Align::Center),
        2 => label = label.align(Align::End),
        _ => {}
    }
    Some(label)
}

fn field(tag: i32, input: &Input, access: &Access, s: &State, w: f32, h: f32) -> Option<El> {
    let state = s.fields.get(&tag)?;
    watch_selection(tag, state);
    let edit = &state.edit;
    let mut font = TextStyle::new(input.size, input.weight);
    if input.mono {
        font = font.mono();
    }
    let [left, top, right, bottom] = input.inset;
    let mut field = text_input(edit, font)
        .key(key(tag))
        .color(colour(input.colour))
        .placeholder(input.placeholder.as_str(), colour(input.placeholder_colour))
        .absolute(0.0, 0.0)
        .size(w, h)
        .pl(left)
        .pt(top)
        .pr(right)
        .pb(bottom)
        .read_only(!input.editable)
        .on_edit(move |s: &mut State| &mut s.fields.get_mut(&tag).expect("field").edit)
        .on_input_change(move |s: &mut State, tx: &mut Tx| {
            edited(s, tag);
            settle(s, tx);
        })
        .on_key_preview(move |s: &mut State, ev: &KeyEvent, tx: &mut Tx| {
            let name = match &ev.key {
                Key::Text(text) if !ev.mods.cmd => text.as_str(),
                Key::Enter => "Enter",
                Key::Backspace => "Backspace",
                _ => return false,
            };
            let cb = callbacks();
            // SAFETY: the host's callback, on the drawing thread, with a buffer that outlives it.
            unsafe { (cb.key)(cb.ctx, tag, name.as_ptr(), name.len() as u32) };
            settle(s, tx);
            false
        })
        .on_focus_change(move |s: &mut State, focused: bool, tx: &mut Tx| {
            let cb = callbacks();
            // SAFETY: the host's callback, on the drawing thread.
            unsafe { (cb.focus)(cb.ctx, tag, i32::from(focused)) };
            settle(s, tx);
        });
    field = if input.multiline {
        field.return_inserts_newline(!input.submits)
    } else {
        field.single_line().align_y(Align::Center)
    };
    field = a11y::field(field, access);
    if input.submits {
        let blurs = input.blurs;
        field = field.on_submit(move |s: &mut State, tx: &mut Tx| {
            let cb = callbacks();
            // SAFETY: the host's callback, on the drawing thread.
            unsafe { (cb.submit)(cb.ctx, tag) };
            if blurs {
                tx.blur();
            }
            settle(s, tx);
        });
    }
    // Last: masking applies to the field as built so far.
    if input.secure {
        field = field.secure();
    }
    Some(field)
}

/// Where a node is in the window, for the positions of its events.
#[derive(Clone, Copy)]
struct At {
    x: f32,
    y: f32,
}

/// What a node takes from the node above it.
#[derive(Clone, Copy, Default)]
struct Parent {
    /// Its border box in the window.
    at: [f32; 2],
    /// Its left and top border: Rune places children inside the border, React Native's frames
    /// start outside it.
    border: [f32; 2],
    scroll: [f32; 2],
    /// The part of the window a scroll view above shows: left, top, right, bottom.
    view: Option<[f32; 4]>,
    /// Inside a scaled or turned view, where `at` is not where it is drawn.
    turned: bool,
}

fn node(
    scene: &Scene,
    s: &State,
    tag: i32,
    parent: Parent,
    targets: &mut a11y::Targets,
) -> Option<El> {
    let node = scene.nodes.get(&tag)?;
    let b = &node.boxed;
    if b.flags & HIDDEN != 0 {
        return None;
    }
    // A transform that only moves the box is part of where it is: Rune draws any other into a
    // layer of its own.
    let ([dx, dy], matrix) = match b.transform {
        Some([1.0, 0.0, 0.0, 1.0, tx, ty]) => ([tx, ty], None),
        other => ([0.0, 0.0], other),
    };
    let (left, top) = (b.x + dx, b.y + dy);
    let at =
        At { x: parent.at[0] + left - parent.scroll[0], y: parent.at[1] + top - parent.scroll[1] };
    let x = left - parent.scroll[0] - parent.border[0];
    let y = top - parent.scroll[1] - parent.border[1];
    // Boxes a scroll view does not show are not built: the list keeps many screens mounted.
    if parent.view.is_some_and(|[left, top, right, bottom]| {
        !parent.turned
            && matrix.is_none()
            && b.h > 0.0
            && (at.x + b.w <= left || at.x >= right || at.y + b.h <= top || at.y >= bottom)
    }) {
        return None;
    }
    let mut element = el().key(key(tag)).size(b.w, b.h);
    element = element.absolute(x, y);
    if let Some(matrix) = matrix {
        element = element.transform_matrix(matrix);
    }
    if visible(b.fill) {
        element = element.fill(colour(b.fill));
    }
    if b.opacity < 1.0 {
        element = element.opacity(b.opacity);
    }
    if b.radius.iter().any(|r| *r > 0.0) {
        element = element.radius(b.radius[0]);
    }
    // React Native marks every text as clipping, which would cut off its shadow. Text that
    // `ellipsizeMode="clip"` cuts still needs the box.
    let shadowed = node.text.as_ref().is_some_and(|text| {
        let cut = text.max_lines > 0 && text.ellipsis == 0;
        !cut && text.runs.first().is_some_and(|run| visible(run.shadow))
    });
    if b.flags & CLIP != 0 && !shadowed {
        element = element.clip_corners(b.radius);
    }
    let [left, top, right, bottom] = b.border;
    let mut sides = Vec::new();
    if b.border.iter().any(|w| *w > 0.0) {
        let widths = [top, right, bottom, left];
        let colours = [1, 2, 3, 0].map(|i| b.border_colour[i]);
        let drawn: Vec<u32> = (0..4).filter(|&i| widths[i] > 0.0).map(|i| colours[i]).collect();
        if drawn.windows(2).all(|pair| pair[0] == pair[1]) {
            element = element.border_sides(widths, colour(drawn[0]));
        } else {
            // Rune's border has one colour, so sides of different colours are boxes.
            let edges = [
                [0.0, 0.0, b.w, top],
                [b.w - right, 0.0, right, b.h],
                [0.0, b.h - bottom, b.w, bottom],
                [0.0, 0.0, left, b.h],
            ];
            for (edge, c) in edges.into_iter().zip(colours) {
                if edge[2] > 0.0 && edge[3] > 0.0 && visible(c) {
                    sides.push(
                        el().absolute(edge[0] - left, edge[1] - top)
                            .size(edge[2], edge[3])
                            .fill(colour(c)),
                    );
                }
            }
        }
    }
    if visible(b.shadow) {
        element = element.box_shadow(Shadow {
            x: b.shadow_offset[0],
            y: b.shadow_offset[1],
            blur: b.shadow_blur,
            spread: 0.0,
            color: colour(b.shadow),
            inset: false,
        });
    }
    if b.flags & HOVER != 0 && b.flags & POINTER_NONE == 0 {
        element = element.on_hover_change(move |s: &mut State, over: bool, tx: &mut Tx| {
            tell(tag, if over { "pointerEnter" } else { "pointerLeave" });
            settle(s, tx);
        });
    }
    if b.flags & POINTER_NONE != 0 {
        element = element.inert();
    } else if b.flags & POINTER_BOX_NONE == 0 && node.input.is_none() {
        element = element.on_drag(move |s: &mut State, d: &mut Drag, tx: &mut Tx| {
            let cb = callbacks();
            let phase = match d.phase {
                Phase::Down => 0,
                Phase::Up if d.cancelled() => 2,
                Phase::Up => 1,
                Phase::Move => 3,
            };
            let (x, y) = ((at.x + d.x) * UNIT, (at.y + d.y) * UNIT);
            // SAFETY: the host's callback, on the drawing thread.
            unsafe { (cb.pointer)(cb.ctx, phase, tag, x as i32, y as i32) };
            settle(s, tx);
        });
    }
    for side in sides {
        element = element.child(side);
    }
    if let Some(text) = &node.text {
        element = element.children(label(text, b.w, b.h));
    }
    if let (Some(picture), Some(shown)) = (&node.image, s.images.shown.get(&tag)) {
        element = draw_image(element, picture, shown.visible(), b);
    }
    if let Some(control) = &node.control {
        if control.spins() {
            s.spun.set(true);
        }
        element = element.children(control.draw(b.w, b.h, s.step));
    }
    if let Some(addon) = &node.addon {
        let context = Context {
            props: &addon.props,
            width: (b.w - left - right).max(0.0),
            height: (b.h - top - bottom).max(0.0),
            handle: Handle::new(tag),
        };
        element = element.child(addon.component.borrow_mut().draw(&context));
    }
    if let Some(input) = &node.input {
        element = element.children(field(tag, input, &node.access, s, b.w, b.h));
    } else {
        let target = (tag, [(at.x + b.w / 2.0) * UNIT, (at.y + b.h / 2.0) * UNIT]);
        let (described, activatable) = a11y::element(element, scene, node, target);
        element = described;
        if activatable {
            targets.insert(key(tag), target);
        }
    }
    let below = Parent {
        at: [at.x, at.y],
        border: [left, top],
        scroll: node.scroll,
        view: if node.kind == KIND_SCROLL {
            Some([at.x, at.y, at.x + b.w, at.y + b.h])
        } else {
            parent.view
        },
        turned: parent.turned || matrix.is_some(),
    };
    let box_only = b.flags & POINTER_BOX_ONLY != 0;
    for child in &node.children {
        if scene.nodes.get(child).is_some_and(|node| node.kind == KIND_MODAL) {
            continue; // see build()
        }
        if let Some(mut child) = self::node(scene, s, *child, below, targets) {
            if box_only {
                child = child.inert();
            }
            element = element.child(child);
        }
    }
    Some(element)
}

/// Tells the host of something the user did to a view: a modal to close, or the pointer.
fn tell(tag: i32, name: &str) {
    let cb = callbacks();
    let json = b"{}";
    // SAFETY: the host's callback, on the drawing thread, with buffers that outlive the call.
    unsafe {
        (cb.event)(cb.ctx, tag, name.as_ptr(), name.len() as u32, json.as_ptr(), json.len() as u32)
    };
}

pub fn build(scene: &Scene, s: &State) -> El {
    let mut targets = a11y::Targets::new();
    // Noted as the tree is built, so a spinner that is scrolled away costs nothing.
    let spun = s.spun.replace(false);
    let root = node(scene, s, scene.root, Parent::default(), &mut targets);
    // Over everything else, in the order they are met, as the host's hit test expects.
    let modals: Vec<El> = scene
        .modals()
        .into_iter()
        .filter_map(|tag| {
            let modal = node(scene, s, tag, Parent::default(), &mut targets)?;
            Some(modal.on_escape(move |s: &mut State, tx: &mut Tx| {
                tell(tag, "requestClose");
                settle(s, tx);
            }))
        })
        .collect();
    // The first spinner to be drawn needs a poll, which asks for the wakes that turn it.
    if s.spun.get() && !spun {
        crate::wake();
    }
    // Rune keeps the keyboard and the screen reader inside the last modal.
    let over =
        modals.into_iter().map(|modal| a11y::activation(modal.modal_trap(), targets.clone()));
    let window = el()
        .w_full()
        .h_full()
        .on_layout_tx(|s: &mut State, [_, _, w, h]: [f32; 4], tx: &mut Tx| {
            resize(s, w, h, tx.scale());
            settle(s, tx);
        })
        .on_wheel(|s: &mut State, e: WheelEvent, tx: &mut Tx| {
            let cb = callbacks();
            let units = |v: f32| (v * UNIT) as i32;
            // SAFETY: the host's callback, on the drawing thread. Rune's delta is how far the
            // content moves; the host's is how far the view moves along it.
            unsafe { (cb.wheel)(cb.ctx, units(e.x), units(e.y), units(-e.dx), units(-e.dy)) };
            settle(s, tx);
            true
        })
        .children(root)
        .children(over)
        .children(crate::alert::dialog(s.window[1]));
    a11y::activation(window, targets)
}
