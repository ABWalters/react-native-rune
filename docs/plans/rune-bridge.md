# Plan: a React Native bridge for Rune

Goal: write an app once in React Native and run it on Linux, macOS and Windows with the same
interface and no browser. Free to use in commercial apps (MIT).

The starting point is the Rune backend of the host in
[native-eval](https://github.com/ABWalters/native-eval/tree/main/experiments/rn-host): real React
Native (Hermes, Fabric, Yoga) with a drawing library behind a small C interface. It runs on Linux
only.

## Phases

- [ ] 1. Own project: bring over the host and the Rune backend, with a build, checks and notices.
- [ ] 2. Text input: password masking, the remaining `TextInput` behaviour, input methods, dead
  keys and screen readers. This is the biggest risk, so prove it first.
- [ ] 3. Early proof that the host and Rune build and start on macOS and Windows.
- [ ] 4. Images, animation, multiple windows and common libraries (Reanimated, Gesture Handler,
  navigation).
- [ ] 5. A setup command and installers for all three desktops.

Rune is pre-release, so an update of the pinned revision can break the backend.
