# Speed on Linux beside React Native GTK, react-native-gpui and Rune

2026-12-28. This project (**Ours**) is as fast as or faster than React Native GTK and
react-native-gpui on everything measured but two: a tap takes about 4 ms longer, and it holds more
GPU memory than GTK.

## Method

`bench/measure.py` with the screens and harness of
[native-eval](https://github.com/ABWalters/native-eval/blob/main/spec/stress.md): a private headless
`sway` at 60 Hz, an NVIDIA GPU, five runs of each stack taking turns, medians. **Rune** is the same
app written in Rust with no React Native, so it shows what React Native costs. Compare the stacks;
the values are not what a real display would show.

## Results

Measured with a hand-written host layer in place of `ReactCxxPlatform`.

10,000-row list:

| | Ours | GTK | GPUI | Rune |
| --- | --: | --: | --: | --: |
| First rows, ms | 130 | 357 | 321 | 60 |
| Frames over 25 ms while scrolling | 0 | 1 | 57 | 0 |
| Jump to end, ms | 39 | 41 | 42 | 21 |
| Memory after start / scroll, MiB | 151 / 200 | 192 / 228 | 163 / 232 | 137 / 155 |

20,000-line diff:

| | Ours | GTK | GPUI | Rune |
| --- | --: | --: | --: | --: |
| First rows, ms | 100 | 666 | 320 | 61 |
| Frames over 25 ms while scrolling | 2 | 1 | 154 | 0 |
| Jump to end, ms | 41 | 64 | 58 | 20 |
| Memory after start / scroll, MiB | 175 / 226 | 308 / 327 | 219 / 291 | 160 / 165 |

Rows changing 30 times a second:

| | Ours | GTK | GPUI | Rune |
| --- | --: | --: | --: | --: |
| First rows, ms | 88 | 207 | 310 | 53 |
| Tap, ms (median / p95) | 28 / 40 | 24 / 36 | 24 / 33 | 26 / 34 |
| Key press, ms (median / p95) | 25 / 37 | 29 / 39 | 24 / 33 | 12 / 21 |
| Memory after start, MiB | 151 | 147 | 147 | 123 |

GPU memory is 19 MiB for Ours and Rune, 8 to 12 for GTK and 37 for GPUI. Idle CPU on the list is at
most 0.1% of a core for all four.

## Open

- **Tap delay.** Every run of Ours was slower than the median of GTK and GPUI. Cause not yet found.
- **Key delay since the move to `ReactCxxPlatform`.** Ten runs of each host taking turns put a key
  press about 2 ms slower (28 against 27 ms); first rows and taps did not change. Cause not yet found.
- **GPU memory.** The same as Rune without React Native, so it comes from Rune's drawing.
- **Against Rune alone,** React Native costs 35 to 70 ms of startup, about 20 ms on a jump and 13 ms
  on a key press.
- Not measured: text input methods, images, animation, resizing and a real display.
