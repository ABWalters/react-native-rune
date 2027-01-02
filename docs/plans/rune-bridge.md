# Plan: a React Native bridge for Rune

Goal: write an app once in React Native and run it with no browser, with the same interface on
Linux, macOS and Windows. Free to use in commercial apps (MIT).

**Linux (Wayland) comes first.** The target there is full capability, and speed and design at least
as good as [react-native-gtk4](https://github.com/curiosity26/react-native-gtk4) and
[react-native-gpui](https://github.com/streetwriters/react-native-gpui). macOS and Windows keep
building; nothing more is planned for them until Linux is done.

It is real React Native (Hermes, Fabric, Yoga) with a drawing library behind a small C interface.

## Done

- [x] Own project: the host and the Rune backend, with a build, checks and notices.
- [x] Text input: password masking, `TextInput` behaviour, input methods, dead keys and screen
  readers.
- [x] The host and Rune build and start on macOS and Windows.

## Next

- [x] 1. **Measure** ([results](../research/linux-speed.md)). The long list, long diff and busy
  screens of [native-eval](https://github.com/ABWalters/native-eval/blob/main/STRESS.md), plus
  startup, memory and idle CPU, for this project, GTK and GPUI on one machine in one session.
  Open: a tap takes about 4 ms longer than on GTK and GPUI.
- [ ] 2. **Host foundation.**
  - [x] Run on React Native's own C++ host layer (`ReactCxxPlatform`) in place of a hand-written
    one: JavaScript thread, timers, scheduler and module lookup.
  - [x] Metro with fast refresh, and reload from it.
  - [ ] A public interface for add-on native components and modules. Components work as an
    experiment (`rune/sdk`). Before it is stable, after images and animation: typed props generated
    from the spec, and modules.
- [ ] 3. **Core capability.**
  - [x] Images: bundled files and `data:` URLs, resize modes, tint and load events.
  - [x] Networking: `fetch` and `XMLHttpRequest` over HTTP and HTTPS, and images from the network.
    Open: `Blob`, cookies and `wss:`.
  - [x] Animation: `Animated` with either driver, `requestAnimationFrame` at 60 Hz, and
    `transform`. Open: `LayoutAnimation`.
  - [x] `Modal`, `Switch`, `ActivityIndicator`, and `Linking` for opening URLs.
  - [x] Text styles: decoration lines, span backgrounds, text shadow, `selectable` and
    `ellipsizeMode`.
  - [x] Hover and keyboard events (with Escape closing a `Modal`), dark mode and `Alert`.
- [ ] 4. **Libraries.** Reanimated, Gesture Handler, navigation, SVG and storage.
- [ ] 5. **Desktop.** Several windows, menus, file dialogs, notifications, drag and drop.
- [ ] 6. **Ship.** A setup command and Linux packages.

## Bar for speed

On each measurement of phase 1 this project is no worse than the better of GTK and GPUI, within the
spread between runs. A miss is fixed or recorded with its cause. Speed is measured again after each
phase.

## Design targets

| Area | Target | Now |
| --- | --- | --- |
| Threads | JavaScript off the drawing thread | Met |
| Tree changes | Cost follows what changed, not what is mounted | Not measured: Rune elements are rebuilt for each frame |
| Host layer | React Native's own | Met |
| Extensions | Native components and modules without editing the host | Components, experimental |
| Development | Edit and see it in the running app | Met: fast refresh from Metro |

Rune is pre-release, so an update of the pinned revision can break the backend.
