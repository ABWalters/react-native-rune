// The networking library (net/) as the host sees it. Keep in step with net/src/ffi.rs.
#pragma once

#include <stddef.h>
#include <stdint.h>

extern "C" {

struct rnnet_pair {
  const char *name, *value;
};

// A form field: `text`, or the file at `uri`; the other is null.
struct rnnet_part {
  const char *name;
  const rnnet_pair *headers;
  size_t header_count;
  const char *text;
  size_t text_len;
  const char *uri;
};

struct rnnet_request {
  const char *method, *url;
  const rnnet_pair *headers;
  size_t header_count;
  // At most one of `body`, `base64` and `parts` is set.
  const uint8_t *body;
  size_t body_len;
  const char *base64;
  const rnnet_part *parts;
  size_t part_count;
  uint32_t timeout_ms;  // 0: none
  bool incremental;
};

enum rnnet_kind { RNNET_RESPONSE, RNNET_BODY, RNNET_DONE };
enum rnnet_outcome { RNNET_FINISHED, RNNET_TIMED_OUT, RNNET_CANCELLED };

struct rnnet_event {
  int32_t kind;
  uint32_t status;  // RESPONSE: the HTTP status. DONE: an rnnet_outcome.
  const rnnet_pair *headers;
  size_t header_count;
  const uint8_t *data;  // BODY: bytes. DONE: the error's text, empty if there was none.
  size_t len;
  int64_t received, total;  // BODY; total is -1 if the server did not say
};

// Called on the networking thread, for the last time with RNNET_DONE. Pointers last for the call.
typedef void (*rnnet_callback)(void *context, const rnnet_event *event);

uint64_t rnnet_send(const rnnet_request *request, rnnet_callback callback, void *context);
void rnnet_cancel(uint64_t id);
}
