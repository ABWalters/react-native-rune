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
- [ ] 2. **Host foundation.** Run on React Native's own C++ host layer (`ReactCxxPlatform`), as
  GTK does, in place of our hand-written one. It brings timers, reload, Metro with fast refresh and
  the module system. Add-on native components and modules get a public interface.
- [ ] 3. **Core capability.** Images, animation, the remaining core components (`Modal`, `Switch`,
  `ActivityIndicator`), text styles, hover and keyboard events, networking, dark mode, `Alert` and
  `Linking`.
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
| Tree changes | Cost follows what changed, not what is mounted | Not measured: the diff runs on the drawing thread, and Rune elements are rebuilt for each frame |
| Host layer | React Native's own | Hand-written |
| Extensions | Native components and modules without editing the host | None |
| Development | Edit and see it in the running app | Bundle and restart |

Rune is pre-release, so an update of the pinned revision can break the backend.
