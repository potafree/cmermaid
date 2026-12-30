/* SPDX-License-Identifier: MPL-2.0 */
#include "cmermaid.h"
#include <emscripten.h>
#include <stddef.h>

/* Keep the JavaScript drawlist reader in sync with the C99 ABI. */
typedef char WebCommandABI[(sizeof(MMCommand) == 60 &&
                            offsetof(MMCommand, point_off) == 44) ? 1 : -1];
typedef char WebPointABI[sizeof(MMPoint) == 8 ? 1 : -1];

EM_JS(int, web_measure, (const char *text, int len, float size, float max_width,
                        float *width, float *height), {
  return Module.measureLabel(text, len, size, max_width, width, height);
});

static int32_t measure(void *ctx, const char *text, int32_t len, float size,
                       float max_width, float *width, float *height) {
  (void)ctx;
  return web_measure(text, len, size, max_width, width, height);
}

EMSCRIPTEN_KEEPALIVE MMDrawList *mm_web_layout(const char *source, int32_t len, int32_t routing) {
  MMOptions options = {0};
  options.measure = measure;
  if (routing == MM_ROUTING_COMPOUND) {
    options.node_padding_x = 16;
    options.node_padding_y = 10;
    options.rank_gap = 48;
    options.node_gap = 30;
    options.padding = 16;
  } else if (routing == MM_ROUTING_ORTHOGONAL) {
    options.node_padding_x = 20;
    options.node_padding_y = 13;
    options.rank_gap = 64;
    options.node_gap = 42;
    options.padding = 24;
  } else {
    options.node_padding_x = 16;
    options.node_padding_y = 11;
    options.rank_gap = 56;
    options.node_gap = 36;
    options.padding = 16;
  }
  /* The playground's three presentation styles share compound layout.
   * Keep the flat routing API available to existing native callers. */
  MMRouting mode = routing == MM_ROUTING_CURVED ? MM_ROUTING_COMPOUND_CURVED :
                   routing == MM_ROUTING_ORTHOGONAL ? MM_ROUTING_COMPOUND_BALANCED : MM_ROUTING_COMPOUND;
  return mm_layout_with_routing(source, len, &options, mode);
}

EMSCRIPTEN_KEEPALIVE void mm_web_bounds(const MMDrawList *list, MMRect *out) {
  *out = mm_drawlist_bounds(list);
}
