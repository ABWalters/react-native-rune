/* The interface between the React Native host (C++) and a drawing library: librn_rune or librn_null. A library exports the rn_backend_* functions below.
 *
 * Numbers are int32 in 1/64 point, stored in uint32 words. Colours are 0xAARRGGBB, 0 is none.
 * Strings are (offset, length) into the UTF-8 blob that comes with the words.
 *
 * Threads: rn_backend_run owns the calling thread, the "drawing thread", and every callback runs on
 * it. wake, measure and frames may be called from any thread; apply, clipboard and quit only from the
 * drawing thread, inside a callback.
 */
#ifndef RN_BACKEND_H
#define RN_BACKEND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RN_UNIT 64

/* apply() gets a stream of ops: [opcode, total words including these two, arguments...]. */
enum {
  RN_CREATE = 1, /* tag, kind */
  RN_DELETE = 2, /* tag */
  RN_INSERT = 3, /* parent, tag, index */
  RN_REMOVE = 4, /* parent, tag, index */
  RN_NODE = 5,   /* tag, then RN_NODE_WORDS of box properties */
  RN_TEXT = 6,   /* tag, then a text block */
  RN_INPUT = 7,  /* tag, then RN_INPUT_WORDS */
  RN_SCROLL = 8, /* tag, x, y: how far the node's children are scrolled */
  RN_ROOT = 9,   /* tag: the node that fills the window */
  RN_FOCUS = 10, /* tag, 0 or 1 */
  RN_CLEAR = 11, /* forget every node */
  RN_A11Y = 12,  /* tag, flags (RN_A11Y_*), then offset and length of each of role (React
                  * Native's name), label, hint and value. Replaces what was said before. */
  RN_ADDON = 13,   /* tag, then offset and length of the component's name and its props as JSON */
  RN_COMMAND = 14, /* tag, then offset and length of the command's name and its arguments as JSON */
  RN_IMAGE = 15,   /* tag, offset and length of the source's URI, resize mode (RN_RESIZE_*), 0 or 1
                    * for a tint, the tint, the source's scale, then how far in from the box's left,
                    * top, right and bottom the image is drawn */
  RN_TRANSFORM = 16, /* tag, then the matrix a, b, c, d (in 1/65536) and tx, ty, applied about the
                      * box's centre: (x, y) -> (a x + c y + tx, b x + d y + ty). Sent after
                      * RN_NODE, which forgets it. */
};

enum { RN_KIND_VIEW = 0, RN_KIND_TEXT = 1, RN_KIND_SCROLL = 2, RN_KIND_INPUT = 3, RN_KIND_ADDON = 4, RN_KIND_IMAGE = 5,
       RN_KIND_MODAL = 6 }; /* drawn over the window, after everything that is not a modal */
/* React Native's ImageResizeMode. */
enum { RN_RESIZE_COVER, RN_RESIZE_CONTAIN, RN_RESIZE_STRETCH, RN_RESIZE_CENTER, RN_RESIZE_REPEAT };

enum {
  RN_A11Y_HIDDEN = 1,     /* leave the node and its children out */
  RN_A11Y_ACCESSIBLE = 2, /* one element, which a screen reader can activate */
  RN_A11Y_DISABLED = 4,
  RN_A11Y_BUSY = 8,
  RN_A11Y_SELECTED = 16,
  RN_A11Y_UNSELECTED = 32,
  RN_A11Y_EXPANDED = 64,
  RN_A11Y_COLLAPSED = 128,
  RN_A11Y_CHECKED = 256,
  RN_A11Y_UNCHECKED = 512,
  RN_A11Y_MIXED = 1024,
  RN_A11Y_POLITE = 2048, /* announce changes */
  RN_A11Y_ASSERTIVE = 4096,
};

/* RN_NODE: x, y (relative to the parent), width, height, flags, background, opacity (0..1000),
 * radius top-left, top-right, bottom-right, bottom-left, border width left, top, right, bottom,
 * border colour left, top, right, bottom, shadow colour, shadow dx, dy, blur radius. */
enum { RN_NODE_WORDS = 23 };
enum {
  RN_CLIP = 1,          /* clip children to the box */
  RN_POINTER_NONE = 2,  /* neither the node nor its children take the pointer */
  RN_POINTER_BOX_NONE = 4, /* children do, the node itself does not */
  RN_POINTER_BOX_ONLY = 8, /* the node does, its children do not */
  RN_HIDDEN = 16,
  RN_HOVER = 32, /* React listens for the pointer entering or leaving */
};

/* A text block: align (0 left, 1 centre, 2 right), line limit (0 none), ellipsize (0 clip,
 * 1 tail, 2 head, 3 middle), inset left, top, right, bottom, run count, selectable (0 or 1), then
 * per run RN_RUN_WORDS: colour,
 * background, size, line height (0: the font's), letter spacing, weight (100..900),
 * family (0 sans, 1 monospace), style (1 italic, 2 underline, 4 strike-through), offset, length,
 * line colour, shadow colour (0: none), shadow offset x, y, shadow radius. */
enum { RN_TEXT_HEADER_WORDS = 9, RN_RUN_WORDS = 15 };

/* RN_INPUT: value offset, length, placeholder offset, length, placeholder colour, colour, size,
 * weight, family, flags (RN_INPUT_*), inset left, top, right, bottom,
 * value serial: the library replaces what the field holds when this changes, and only then.
 * Then the selection React asked for: start, end (byte offsets), and how often it has asked
 * (0: never). */
enum { RN_INPUT_WORDS = 18 };
enum {
  RN_INPUT_MULTILINE = 1,
  RN_INPUT_EDITABLE = 2,
  RN_INPUT_SECURE = 4,   /* show the value masked */
  RN_INPUT_SUBMITS = 8,  /* Enter calls submit */
  RN_INPUT_BLURS = 16,   /* and then the field loses the keyboard */
  RN_INPUT_AUTOFOCUS = 32,
};

typedef struct rn_callbacks {
  void *ctx;
  /* The window has its size. Also sent when it changes. */
  void (*resize)(void *ctx, int32_t width, int32_t height, float scale);
  /* rn_backend_wake was called. */
  void (*wake)(void *ctx);
  /* phase: 0 down, 1 up, 2 cancel, 3 move. x, y: the pointer. tag: the topmost node under the pointer that takes it. */
  void (*pointer)(void *ctx, int32_t phase, int32_t tag, int32_t x, int32_t y);
  /* dx, dy: how far the content should move, positive towards the end of the list. */
  void (*wheel)(void *ctx, int32_t x, int32_t y, int32_t dx, int32_t dy);
  /* The text of a field changed by the user. */
  void (*text)(void *ctx, int32_t tag, const uint8_t *utf8, uint32_t len);
  void (*focus)(void *ctx, int32_t tag, int32_t focused);
  void (*closed)(void *ctx);
  /* Enter in a field whose flags have RN_INPUT_SUBMITS. */
  void (*submit)(void *ctx, int32_t tag);
  /* A screen reader activates a node. Returns 0 if React has no handler for that, and the library
   * then taps the node. */
  int32_t (*activate)(void *ctx, int32_t tag);
  /* A key pressed in a field, before it acts: "Enter", "Backspace" or the text it types. */
  void (*key)(void *ctx, int32_t tag, const uint8_t *utf8, uint32_t len);
  /* A field's caret or selection moved. start <= end, byte offsets into its text. */
  void (*selection)(void *ctx, int32_t tag, uint32_t start, uint32_t end);
  /* An add-on component calls its `on<Name>` prop. */
  void (*event)(void *ctx, int32_t tag, const uint8_t *name, uint32_t name_len,
                const uint8_t *json, uint32_t json_len);
  /* A new frame of the screen, after rn_backend_frames(1). */
  void (*frame)(void *ctx);
  /* The desktop's colour scheme. Sent at the start and when it changes. */
  void (*scheme)(void *ctx, int32_t dark);
  /* The user chose the button at `index` of an alert. */
  void (*alert)(void *ctx, int32_t id, int32_t index);
} rn_callbacks;

/* Opens a window of width x height points and runs until quit. Returns 0 on success. */
int rn_backend_run(const rn_callbacks *callbacks, uint32_t width, uint32_t height,
                   const uint8_t *title, uint32_t title_len);
void rn_backend_wake(void);
/* While on, frame is called once for each frame the screen shows. */
void rn_backend_frames(int32_t on);
/* One batch of changes. The library draws after it. */
void rn_backend_apply(const uint32_t *words, uint32_t nwords, const uint8_t *blob, uint32_t blob_len);
/* The size of a text block laid out in max_width (negative: unlimited). */
void rn_backend_measure(const uint32_t *block, uint32_t nwords, const uint8_t *blob,
                        uint32_t blob_len, int32_t max_width, int32_t *width, int32_t *height);
void rn_backend_clipboard(const uint8_t *utf8, uint32_t len);
/* Shows an alert: title, message, then per button its style ('n'ormal, 'c'ancel, 'd'estructive)
 * and label, each ended by a zero byte. id 0 takes every alert down. */
void rn_backend_alert(int32_t id, const uint8_t *block, uint32_t len);
void rn_backend_quit(void);
/* Optional, for a library with add-ons. register_addons is called first; components then gives
 * their names, one to a line, which stay valid. */
void rn_backend_register_addons(void);
void rn_backend_components(const uint8_t **utf8, uint32_t *len);

#ifdef __cplusplus
}
#endif
#endif
