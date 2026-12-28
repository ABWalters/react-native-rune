# react-native-rune

Run a React Native app as a native desktop window, drawn by
[Rune](https://github.com/anomalyco/rune), with no browser. It runs real React Native (Hermes,
Fabric and Yoga) and uses Rune only to draw and to take input.

**Status: early, Linux (Wayland) only.** Linux, macOS and Windows with the same interface is the
goal; see [the plan](docs/plans/rune-bridge.md). Rune is pre-release, and this project pins one
revision of it.

## Try it

You need Clang, CMake 3.25+, Node 22+, Rust (via rustup), ICU headers, `libxkbcommon` and
`libwayland-client`. Ninja is used when installed. The first build downloads and compiles React
Native's C++ core and Hermes.

```sh
scripts/build.sh
scripts/bundle.sh example/App.tsx
scripts/run.sh build/bundles/example.hbc --size 400x720
```

To run your own screen, point `bundle.sh` at a file that exports a component by default. It may
live anywhere. `react` and `react-native` come from this repository; other packages are found in
your app's `node_modules` or here. There is no hot reload, so bundle again after a change.

Everything is built into `./build`, or `$RNRUNE_BUILD`.

## What works

`View`, `Text`, `Pressable`, `ScrollView`, `FlatList`, plain `TextInput` (controlled value,
`maxLength`, focus and blur, multi-line, `secureTextEntry`, `editable`, `autoFocus`,
`onSubmitEditing`, `onKeyPress`, `selection` and `onSelectionChange`), dead keys, Wayland input
methods (as for Chinese or Japanese), screen reader labels, hints, roles, states, hidden content
and activation, Tab to a `Pressable` and Return or Space to press it, and copying to the
clipboard with React Native's `Clipboard.setString`. The JavaScript is React Native's iOS flavour.

## What does not work yet

- macOS and Windows.
- Screen readers are tested only with a stand-in on Linux, not with Orca. Custom
  `accessibilityActions`, `accessibilityLabelledBy`, `accessibilityValue` ranges and modal views
  are not passed on, and live regions are untested.
- A `Pressable` reached with the keyboard gets no `onFocus` or `onBlur`.
- No images, animation, multiple windows, or hot reload.
- No native modules, so no Expo modules and no libraries with their own native code.
- Span backgrounds are not drawn, and only one shadow layer is.

## How it is put together

| Folder | What it does |
| --- | --- |
| `host/` | React Native, the event queue, the mounted view tree, scrolling, touch and text events |
| `rune/` | The drawing library: draws the tree with Rune and reports input |
| `null/` | A drawing library that draws nothing, to test the host alone |
| `js/` | The bundler configuration |
| `cmake/` | Builds React Native's C++ core and Hermes |

The host and a drawing library talk through the small C interface in
[`host/backend.h`](host/backend.h).

## Tests

```sh
scripts/build.sh && python3 test/smoke.py
```

It reloads the example with the null library, then opens a window in a private headless `sway`,
clicks and types, checks what React saw, and reads the screen as a screen reader does. It needs
`sway`, `grim`, `wtype`, `dbus`, `at-spi2-core` and the system Python's PyGObject.

## Licence

[MIT](LICENSE). Third-party code is listed in [NOTICE](NOTICE). A program you ship from this also
contains React Native, Hermes, Rune, folly, Boost and other libraries and fonts, whose notices you
must include; nothing collects them for you yet.
