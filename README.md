# react-native-rune

Run a React Native app as a native desktop window, drawn by
[Rune](https://github.com/anomalyco/rune), with no browser. It runs real React Native (Hermes,
Fabric and Yoga) and uses Rune only to draw and to take input.

**Status: early. Use it on Linux (Wayland).** On macOS and Windows it builds and starts, and
nothing more is tested. The goal is the same interface on all three; see
[the plan](docs/plans/rune-bridge.md). Rune is pre-release, and this project pins one revision of
it.

## Try it

You need Clang, CMake 3.25+, Node 22+ and Rust (via rustup). Ninja is used when installed. The
first build downloads and compiles React Native's C++ core and Hermes.

- Linux: also ICU headers, `libxkbcommon` and `libwayland-client`.
- macOS: the Xcode command line tools.
- Windows: Visual Studio 2022 with its C++ tools and Clang, Ninja, and Git. Run the commands in Git
  Bash started from an "x64 Native Tools" prompt.

```sh
scripts/build.sh
scripts/bundle.sh example/App.tsx
scripts/run.sh build/bundles/example.hbc --size 400x720
```

To run your own screen, point `bundle.sh` at a file that exports a component by default. It may
live anywhere. `react` and `react-native` come from this repository; other packages are found in
your app's `node_modules` or here.

While working on a screen, run it from Metro instead, and saved changes show in the running app
(fast refresh keeps component state):

```sh
scripts/dev.sh example/App.tsx --size 400x720
```

Metro listens on this machine only, on port 8081 or `$RNRUNE_METRO_PORT`. Only Linux is tested.
Errors are printed to the terminal; there is no in-app error screen.

Files an app `require`s are written to `assets/` beside the bundle and go with it.

Everything is built into `./build`, or `$RNRUNE_BUILD`.

## What works

`View`, `Text`, `Pressable`, `ScrollView`, `FlatList`, `Image` (bundled files, `data:`, `http:` and
`https:` URLs; resize modes, `tintColor` and load events), `fetch` and `XMLHttpRequest` over HTTP
and HTTPS (system certificates and proxy variables), plain `TextInput` (controlled value,
`maxLength`, focus and blur, multi-line, `secureTextEntry`, `editable`, `autoFocus`,
`onSubmitEditing`, `onKeyPress`, `selection` and `onSelectionChange`), dead keys, Wayland input
methods (as for Chinese or Japanese), screen reader labels, hints, roles, states, hidden content
and activation, Tab to a `Pressable` and Return or Space to press it, and copying to the
clipboard with React Native's `Clipboard.setString`. The JavaScript is React Native's iOS flavour.

## What does not work yet

- On macOS and Windows, only building, starting and reloading are tested. Nobody has looked at
  the window there, or tried input or screen readers.
- Screen readers are tested only with a stand-in on Linux, not with Orca. Custom
  `accessibilityActions`, `accessibilityLabelledBy`, `accessibilityValue` ranges and modal views
  are not passed on, and live regions are untested.
- A `Pressable` reached with the keyboard gets no `onFocus` or `onBlur`.
- Of the pointer events, only `onPointerEnter` and `onPointerLeave` fire, and so `onHoverIn` and
  `onHoverOut`. Their events carry no position.
- `Appearance` and `useColorScheme` follow the desktop, but the window behind the app stays white,
  and `Appearance.setColorScheme` does not change the window's decorations.
- `Alert` is drawn inside the window, always in the light look. Buttons' `isPreferred`, and
  `cancelable` and `onDismiss` in the options, are not used; Escape presses the cancel button if
  there is one. `Alert.prompt` does not ask for text.
- `LayoutAnimation` does nothing: changes happen at once.
- Animations and `requestAnimationFrame` run at 60 Hz on every screen: Rune tells apps neither
  the screen's refresh rate nor when it refreshes.
- With no GPU (software rendering, as in some virtual machines), scale, rotation and text shadows
  are not drawn: Rune's CPU renderer leaves them out. Set `RUNE_CPU_FIRST=0` to draw with the GPU
  stack.
- 3D transforms (`rotateX`, `rotateY`, `perspective`) are flattened, and `backfaceVisibility` is
  ignored. A scaled or rotated view's touch coordinates and measurements ignore the scale and
  rotation.
- No multiple windows. A `Modal` covers the app's window and appears without animation. Escape
  calls its `onRequestClose`.
- `Linking` opens URLs with the desktop's program for them. An app is not told of links opened
  from outside, and on macOS and Windows `canOpenURL` only knows of `http`, `https` and `mailto`.
- `Image.getSize`, `prefetch`, `defaultSource`, `blurRadius` and `capInsets` do nothing or fail,
  and a source's `headers` are not sent. Images are tested on Linux only. An `Image` inside `Text`
  does not show.
- No native modules of your own, so no Expo modules and no existing libraries with native code.
  Components can be added in Rust (below).
- Networking has no `Blob`, cookies or upload and download progress events, and cannot fetch
  `data:` or `file:` URLs. `response.url` is the address asked for, not where redirects led.
  WebSockets work without TLS only: `wss:` does not. A redirect between this machine and
  another keeps the first address's choice about the proxy. Networking is tested on Linux only.
- A view draws only one shadow layer. Text takes its shadow from its first span. Custom fonts
  are not loaded, and `onPress` on a span inside `Text` does nothing.

## Add-on components (experimental)

A package can add a native component, drawn with Rune in Rust. **This interface can change in any
way.** [`test/addon`](test/addon) is a whole example. A package has:

- a `codegenNativeComponent` spec in TypeScript, imported straight from its file;
- a Rust crate that implements `Component` from [`rn-rune-sdk`](rune/sdk/src/lib.rs), with a
  `pub fn register()`;
- `"rnrune": { "crate": "<folder of the crate>" }` in its `package.json`.

An app lists the package in the `dependencies` of the `package.json` beside its `App.tsx`.
`scripts/dev.sh` then builds the drawing library with it. For a bundle:

```sh
scripts/bundle.sh App.tsx app.hbc
RNRUNE_LIBRARY=$(scripts/addons.sh App.tsx) scripts/run.sh app.hbc
```

Limits: props reach Rust as untyped JSON, there are no custom measurement or frame callbacks, no
modules, and each build with add-ons replaces the last one.

## How it is put together

| Folder | What it does |
| --- | --- |
| `host/` | What `ReactCxxPlatform`, React Native's host layer, needs from a platform: components, modules, the mounted view tree, scrolling, touch and text events |
| `rune/` | The drawing library: draws the tree with Rune and reports input |
| `null/` | A drawing library that draws nothing, to test the host alone |
| `net/` | HTTP and HTTPS, in Rust, for the host and the drawing library |
| `js/` | The bundler configuration and what goes ahead of the app |
| `cmake/` | Builds React Native's C++ core, its C++ host layer and Hermes |

The host and a drawing library talk through the small C interface in
[`host/backend.h`](host/backend.h).

## Tests

```sh
scripts/build.sh && python3 test/smoke.py
```

It reloads the example with the null library, then opens a window in a private headless `sway`,
clicks and types, checks what React saw, and reads the screen as a screen reader does. It needs
`sway`, `grim`, `wtype`, `dbus`, `at-spi2-core` and the system Python's PyGObject.

On macOS and Windows, `python3 test/start.py` (`python` on Windows) checks that a built tree starts
and reloads. It tries the Rune library, which opens a window, only in CI.

## Measuring

`bench/` runs the stress screens of [native-eval](https://github.com/ABWalters/native-eval) on this
project, beside React Native GTK, react-native-gpui and Rune alone. Build the other stacks there.

```sh
export NATIVE_EVAL=<checkout of native-eval>
for s in list diff busy; do bench/stack.sh build x $s; done
bench/measure.py ours react-native gpui rune
```

It needs what `test/smoke.py` needs, and measures in a private headless `sway`.

## Licence

[MIT](LICENSE). Third-party code is listed in [NOTICE](NOTICE). A program you ship from this also
contains React Native, Hermes, Rune, folly, Boost and other libraries and fonts, whose notices you
must include; nothing collects them for you yet.
