// Standalone C99 unit test suite for CMermaid.
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmermaid.h"

static int g_failures = 0;

static void fail_at(const char *file, int line, const char *expr, const char *msg) {
  g_failures++;
  fprintf(stderr, "FAIL %s:%d: %s%s%s\n", file, line, expr, msg[0] ? " — " : "", msg);
}

#define CHECK(cond) do { if (!(cond)) fail_at(__FILE__, __LINE__, #cond, ""); } while (0)
#define CHECK_MSG(cond, msg) do { if (!(cond)) fail_at(__FILE__, __LINE__, #cond, (msg)); } while (0)
#define CHECK_EQ_INT(a, b) do { \
  long long va_ = (long long)(a), vb_ = (long long)(b); \
  if (va_ != vb_) { \
    char message_[80]; \
    snprintf(message_, sizeof message_, "%lld != %lld", va_, vb_); \
    fail_at(__FILE__, __LINE__, #a " == " #b, message_); \
  } \
} while (0)
#define CHECK_NEAR(a, b, eps) do { \
  float va_ = (float)(a), vb_ = (float)(b); \
  if (!isfinite(va_) || !isfinite(vb_) || fabsf(va_ - vb_) > (eps)) { \
    char message_[80]; \
    snprintf(message_, sizeof message_, "%g vs %g", (double)va_, (double)vb_); \
    fail_at(__FILE__, __LINE__, #a " ~= " #b, message_); \
  } \
} while (0)

/* Keep every fixture alive until its test finishes. */
static MMDrawList *fixtures[64];
static size_t fixture_count;
static MMDrawList *layout_bytes(const char *src, int32_t len, const MMOptions *opts) {
  MMDrawList *dl = mm_layout(src, len, opts);
  if (fixture_count == sizeof fixtures / sizeof *fixtures) abort();
  fixtures[fixture_count++] = dl;
  return dl;
}
static MMDrawList *layout(const char *src, const MMOptions *opts) {
  return layout_bytes(src, (int32_t)strlen(src), opts);
}
static void release_fixtures(void) {
  while (fixture_count) mm_drawlist_free(fixtures[--fixture_count]);
}

typedef struct { float x, y, w, h; } Box;
static float max_x(Box b) { return b.x + b.w; }
static float max_y(Box b) { return b.y + b.h; }
static float cx(Box b) { return b.x + b.w * 0.5f; }
static float cy(Box b) { return b.y + b.h * 0.5f; }
static bool intersects(Box a, Box b) {
  return a.x < max_x(b) && b.x < max_x(a) && a.y < max_y(b) && b.y < max_y(a);
}
static bool contains(Box a, Box b) {
  const float tol = 0.05f;
  return b.x >= a.x - tol && b.y >= a.y - tol && max_x(b) <= max_x(a) + tol && max_y(b) <= max_y(a) + tol;
}
static bool text_equals(const MMDrawList *dl, MMCommand c, const char *label) {
  const char *t = mm_drawlist_text(dl);
  size_t len = strlen(label);
  return c.text_len == len && (!len || (t && memcmp(t + c.text_off, label, len) == 0));
}
static Box cmd_box(const MMDrawList *dl, const MMCommand c) {
  if (c.point_count == 0) return (Box){c.x, c.y, c.w, c.h};
  const MMPoint *pts = mm_drawlist_points(dl);
  float minx = pts[c.point_off].x, maxx = minx;
  float miny = pts[c.point_off].y, maxy = miny;
  for (uint32_t i = 1; i < c.point_count; i++) {
    const MMPoint p = pts[c.point_off + i];
    if (p.x < minx) minx = p.x;
    if (p.x > maxx) maxx = p.x;
    if (p.y < miny) miny = p.y;
    if (p.y > maxy) maxy = p.y;
  }
  return (Box){minx, miny, maxx - minx, maxy - miny};
}

static bool is_node_fill(const MMCommand c) {
  return (c.role == MM_ROLE_NODE_FILL || c.role == MM_ROLE_ACCENT_FILL) && c.op != MM_OP_TEXT;
}

static bool is_node_text(const MMCommand c) {
  return (c.role == MM_ROLE_NODE_TEXT || c.role == MM_ROLE_ACCENT_TEXT) && c.op == MM_OP_TEXT;
}

typedef struct {
  MMCommand fill, label;
  Box frame;
  MMCommand cmds[8];
  size_t count;
} NodeInfo;

static bool find_node(const MMDrawList *dl, const char *label, NodeInfo *out) {
  const MMCommand *cmds = mm_drawlist_commands(dl);
  int32_t n = mm_drawlist_command_count(dl);
  bool in_node = false;
  NodeInfo cur = {0};
  for (int32_t i = 0; i < n; i++) {
    MMCommand c = cmds[i];
    if (is_node_fill(c)) {
      in_node = true;
      cur = (NodeInfo){0};
      cur.fill = c;
      cur.frame = cmd_box(dl, c);
    }
    if (in_node) {
      if (cur.count >= sizeof cur.cmds / sizeof *cur.cmds) return false;
      cur.cmds[cur.count++] = c;
      if (is_node_text(c)) {
        cur.label = c;
        if (text_equals(dl, c, label)) {
          *out = cur;
          return true;
        }
        in_node = false;
      }
    }
  }
  return false;
}

static bool drawlists_equal(const MMDrawList *a, const MMDrawList *b) {
  if (mm_drawlist_status(a) != mm_drawlist_status(b)) return false;
  if (mm_drawlist_node_count(a) != mm_drawlist_node_count(b)) return false;
  if (mm_drawlist_edge_count(a) != mm_drawlist_edge_count(b)) return false;
  MMRect ba = mm_drawlist_bounds(a), bb = mm_drawlist_bounds(b);
  if (memcmp(&ba, &bb, sizeof(MMRect)) != 0) return false;
  int32_t ca = mm_drawlist_command_count(a), cb = mm_drawlist_command_count(b);
  if (ca != cb) return false;
  if (ca > 0 && memcmp(mm_drawlist_commands(a), mm_drawlist_commands(b),
                            (size_t)ca * sizeof(MMCommand)) != 0) {
    return false;
  }
  int32_t pa = mm_drawlist_point_count(a), pb = mm_drawlist_point_count(b);
  if (pa != pb) return false;
  if (pa > 0 && memcmp(mm_drawlist_points(a), mm_drawlist_points(b),
                            (size_t)pa * sizeof(MMPoint)) != 0) {
    return false;
  }
  int32_t ta = mm_drawlist_text_len(a), tb = mm_drawlist_text_len(b);
  if (ta != tb) return false;
  if (ta > 0 && memcmp(mm_drawlist_text(a), mm_drawlist_text(b), (size_t)ta) != 0) {
    return false;
  }
  return true;
}

static void check_invariants(const MMDrawList *dl) {
  CHECK_EQ_INT(mm_drawlist_status(dl), MM_STATUS_OK);
  MMRect b = mm_drawlist_bounds(dl);
  CHECK(b.x == 0.0f && b.y == 0.0f);
  CHECK(isfinite(b.w) && isfinite(b.h) && b.w >= 0.0f && b.h >= 0.0f);
  int32_t cmd_count = mm_drawlist_command_count(dl);
  int32_t pt_count = mm_drawlist_point_count(dl);
  int32_t txt_len = mm_drawlist_text_len(dl);
  const MMCommand *cmds = mm_drawlist_commands(dl);
  const MMPoint *pts = mm_drawlist_points(dl);
  CHECK(cmd_count >= 1);
  CHECK(cmds != NULL);
  CHECK_EQ_INT(cmds[0].op, MM_OP_FILL_ROUNDED_RECT);
  CHECK_EQ_INT(cmds[0].role, MM_ROLE_SURFACE);
  for (int32_t i = 0; i < cmd_count; i++) {
    const MMCommand c = cmds[i];
    CHECK(isfinite(c.x) && isfinite(c.y) && isfinite(c.w) && isfinite(c.h));
    CHECK(isfinite(c.radius) && isfinite(c.line_width) && isfinite(c.font_size));
    CHECK(c.w >= 0.0f && c.h >= 0.0f && c.radius >= 0.0f && c.line_width >= 0.0f && c.font_size >= 0.0f);
    CHECK((int64_t)c.point_off + (int64_t)c.point_count <= (int64_t)pt_count);
    CHECK((int64_t)c.text_off + (int64_t)c.text_len <= (int64_t)txt_len);
    for (uint32_t j = 0; j < c.point_count; j++) {
      const MMPoint p = pts[c.point_off + j];
      CHECK(isfinite(p.x) && isfinite(p.y));
      CHECK(p.x >= -0.05f && p.y >= -0.05f && p.x <= b.w + 0.05f && p.y <= b.h + 0.05f);
    }
    if (c.point_count == 0) {
      CHECK(c.x >= -0.05f && c.y >= -0.05f && c.x + c.w <= b.w + 0.05f && c.y + c.h <= b.h + 0.05f);
    }
    if (c.op == MM_OP_STROKE_CUBIC) {
      CHECK(c.point_count >= 4 && (c.point_count - 1) % 3 == 0);
    }
  }
}

static void test_directions_td_tb_graph_default(void) {
  MMDrawList *td = layout("flowchart TD\nA --> B --> C", NULL);
  MMDrawList *tb = layout("graph TB\nA --> B --> C", NULL);
  MMDrawList *gr = layout("graph TD\nA --> B --> C", NULL);
  MMDrawList *def = layout("flowchart\nA --> B --> C", NULL);
  check_invariants(td);
  CHECK(drawlists_equal(td, tb));
  CHECK(drawlists_equal(td, gr));
  CHECK(drawlists_equal(td, def));
  NodeInfo a, b, c;
  CHECK(find_node(td, "A", &a) && find_node(td, "B", &b) && find_node(td, "C", &c));
  CHECK(max_y(a.frame) < b.frame.y);
  CHECK(max_y(b.frame) < c.frame.y);
  CHECK_NEAR(cx(a.frame), cx(c.frame), 1.0f);
}

static void test_directions_bt_lr_rl(void) {
  MMDrawList *bt = layout("flowchart BT\nA --> B", NULL);
  check_invariants(bt);
  NodeInfo a, b;
  CHECK(find_node(bt, "A", &a) && find_node(bt, "B", &b));
  CHECK(a.frame.y > max_y(b.frame));

  MMDrawList *lr = layout("graph LR\nA --> B --> C", NULL);
  check_invariants(lr);
  NodeInfo c;
  CHECK(find_node(lr, "A", &a) && find_node(lr, "B", &b) && find_node(lr, "C", &c));
  CHECK(max_x(a.frame) < b.frame.x);
  CHECK(max_x(b.frame) < c.frame.x);
  CHECK_NEAR(cy(a.frame), cy(c.frame), 1.0f);
  CHECK(mm_drawlist_bounds(lr).w > mm_drawlist_bounds(lr).h);

  MMDrawList *rl = layout("flowchart RL\nA --> B", NULL);
  check_invariants(rl);
  CHECK(find_node(rl, "A", &a) && find_node(rl, "B", &b));
  CHECK(a.frame.x > max_x(b.frame));
}

static void test_all_node_shapes(void) {
  const char *src =
      "flowchart LR\n"
      "a[Rect] --> b(Round) --> c([Stadium]) --> d{Diamond}\n"
      "d --> e((Circle)) --> f[[Sub]] --> g[(Cylinder)] --> h{{Hexagon}}\n";
  MMDrawList *s = layout(src, NULL);
  check_invariants(s);
  CHECK_EQ_INT(mm_drawlist_node_count(s), 8);

  const char *labels[] = {"Rect", "Round", "Stadium", "Diamond", "Circle", "Sub", "Cylinder", "Hexagon"};
  for (size_t i = 0; i < sizeof labels / sizeof *labels; i++) {
    const char *lbl = labels[i];
    NodeInfo info;
    CHECK_MSG(find_node(s, lbl, &info), lbl);
    Box lbox = {info.label.x, info.label.y, info.label.w, info.label.h};
    CHECK_MSG(contains(info.frame, lbox), lbl);
  }
  NodeInfo info;
  CHECK(find_node(s, "Rect", &info));
  CHECK_EQ_INT(info.fill.op, MM_OP_FILL_ROUNDED_RECT);
  float rect_r = info.fill.radius;
  CHECK(find_node(s, "Round", &info));
  CHECK(info.fill.radius > rect_r);
  CHECK(find_node(s, "Stadium", &info));
  CHECK_NEAR(info.fill.radius, info.fill.h * 0.5f, 0.05f);
  CHECK(find_node(s, "Diamond", &info));
  CHECK_EQ_INT(info.fill.op, MM_OP_FILL_POLYGON);
  CHECK_EQ_INT(info.fill.point_count, 4);
  CHECK(find_node(s, "Circle", &info));
  CHECK_EQ_INT(info.fill.op, MM_OP_FILL_ELLIPSE);
  CHECK_NEAR(info.fill.w, info.fill.h, 0.05f);
  CHECK(find_node(s, "Sub", &info));
  int rails = 0;
  for (size_t i = 0; i < info.count; i++) {
    MMCommand cmd = info.cmds[i];
    if (cmd.op == MM_OP_STROKE_POLYLINE) rails++;
  }
  CHECK_EQ_INT(rails, 2);
  CHECK(find_node(s, "Cylinder", &info));
  CHECK_EQ_INT(info.fill.op, MM_OP_FILL_POLYGON);
  CHECK(info.fill.point_count > 8);
  CHECK(find_node(s, "Hexagon", &info));
  CHECK_EQ_INT(info.fill.op, MM_OP_FILL_POLYGON);
  CHECK_EQ_INT(info.fill.point_count, 6);
}

static void test_labels_quoted_multiline_utf8(void) {
  const char *src =
      "flowchart TD\n"
      "A[\"text (with) [brackets]\"] --> B[one<br>two] --> C[three<br/>four]\n"
      "C --> D[\"five\\nsix\"] --> E[你好世界]\n";
  MMDrawList *s = layout(src, NULL);
  check_invariants(s);
  NodeInfo info;
  CHECK(find_node(s, "text (with) [brackets]", &info));
  CHECK(find_node(s, "one\ntwo", &info));
  CHECK(find_node(s, "three\nfour", &info));
  CHECK(find_node(s, "five\nsix", &info));
  CHECK(find_node(s, "你好世界", &info));
}

static void test_edge_styles_arrows_and_labels(void) {
  const char *src =
      "flowchart TD\n"
      "A -->|yes| B\n"
      "A -.->|maybe| C\n"
      "B ==>|strong| D\n"
      "C <-->|both| D\n"
      "A -- inline --> E\n"
      "D --- F\n";
  MMDrawList *s = layout(src, NULL);
  check_invariants(s);
  CHECK_EQ_INT(mm_drawlist_edge_count(s), 6);

  int solid = 0, dashed = 0, thick = 0, arrows = 0;
  size_t edge_label_count = 0;
  const MMCommand *cmds = mm_drawlist_commands(s);
  for (int32_t i = 0; i < mm_drawlist_command_count(s); i++) {
    const MMCommand c = cmds[i];
    if (c.op == MM_OP_STROKE_CUBIC && c.role == MM_ROLE_EDGE_STROKE) {
      if (c.stroke_style == MM_STROKE_SOLID) solid++;
      if (c.stroke_style == MM_STROKE_DASHED) dashed++;
      if (c.stroke_style == MM_STROKE_THICK) thick++;
    } else if (c.op == MM_OP_FILL_POLYGON && c.role == MM_ROLE_EDGE_ARROW) {
      arrows++;
    } else if (c.op == MM_OP_TEXT && c.role == MM_ROLE_EDGE_LABEL_TEXT) {
      edge_label_count++;
    }
  }
  CHECK(solid >= 3);
  CHECK_EQ_INT(dashed, 1);
  CHECK_EQ_INT(thick, 1);
  CHECK_EQ_INT(arrows, 6);  // yes(1)+maybe(1)+strong(1)+both(2)+inline(1)+plain(0)
  CHECK_EQ_INT(edge_label_count, 5);
}

static void test_chains_fanout_and_invisible_edges(void) {
  MMDrawList *s = layout("flowchart TD\nA & B --> C & D\nA ~~~ E\n", NULL);
  check_invariants(s);
  CHECK_EQ_INT(mm_drawlist_node_count(s), 5);
  CHECK_EQ_INT(mm_drawlist_edge_count(s), 5);
  int curves = 0;
  const MMCommand *cmds = mm_drawlist_commands(s);
  for (int32_t i = 0; i < mm_drawlist_command_count(s); i++) {
    if (cmds[i].op == MM_OP_STROKE_CUBIC && cmds[i].role == MM_ROLE_EDGE_STROKE) curves++;
  }
  CHECK_EQ_INT(curves, 4);  // invisible edge emits no stroke
}

static void test_subgraphs_nested_and_cross_edges(void) {
  const char *src =
      "flowchart TD\n"
      "subgraph outer [Outer System]\n"
      "  subgraph inner [Inner Tier]\n"
      "    A[API] --> B[Worker]\n"
      "  end\n"
      "  C[Queue] --> B\n"
      "end\n"
      "D[Client] --> inner\n"
      "outer --> E[Archive]\n";
  MMDrawList *s = layout(src, NULL);
  check_invariants(s);
  int sg_fills = 0, sg_titles = 0;
  Box node_boxes[16];
  size_t box_count = 0;
  const MMCommand *cmds = mm_drawlist_commands(s);
  for (int32_t i = 0; i < mm_drawlist_command_count(s); i++) {
    if (cmds[i].role == MM_ROLE_SUBGRAPH_FILL && cmds[i].op == MM_OP_FILL_ROUNDED_RECT) sg_fills++;
    if (cmds[i].role == MM_ROLE_SUBGRAPH_TITLE && cmds[i].op == MM_OP_TEXT) sg_titles++;
    if (is_node_fill(cmds[i])) { if (box_count < 16) node_boxes[box_count++] = cmd_box(s, cmds[i]); else CHECK(false); }
  }
  CHECK_EQ_INT(sg_fills, 2);
  CHECK_EQ_INT(sg_titles, 2);
  CHECK_EQ_INT(box_count, 5);
  for (size_t i = 0; i < box_count; i++) {
    for (size_t j = i + 1; j < box_count; j++) {
      CHECK(!intersects(node_boxes[i], node_boxes[j]));
    }
  }
}

static void test_empty_subgraph_referenced_by_edge(void) {
  MMDrawList *s = layout("flowchart TD\nsubgraph emptyBox [Empty Box]\nend\nA --> emptyBox\n", NULL);
  check_invariants(s);
  NodeInfo n;
  CHECK(find_node(s, "Empty Box", &n));
}

static void test_styling_classes_and_accent_roles(void) {
  const char *src =
      "flowchart TD\n"
      "A[Normal] --> B[Hot]:::hot --> C[Styled]\n"
      "D{Decide}\n"
      "classDef hot fill:#f96\n"
      "style C fill:#0f0\n";
  MMDrawList *s = layout(src, NULL);
  check_invariants(s);
  NodeInfo a, b, c, d;
  CHECK(find_node(s, "Normal", &a));
  CHECK(find_node(s, "Hot", &b));
  CHECK(find_node(s, "Styled", &c));
  CHECK(find_node(s, "Decide", &d));
  CHECK_EQ_INT(a.fill.role, MM_ROLE_NODE_FILL);
  CHECK_EQ_INT(b.fill.role, MM_ROLE_ACCENT_FILL);
  CHECK_EQ_INT(c.fill.role, MM_ROLE_ACCENT_FILL);
  CHECK_EQ_INT(d.fill.role, MM_ROLE_ACCENT_FILL);
}

static void test_cycles_and_self_loops(void) {
  MMDrawList *s = layout("flowchart TD\nA --> B --> C --> A\nB -->|loop| B\n", NULL);
  check_invariants(s);
  CHECK_EQ_INT(mm_drawlist_node_count(s), 3);
  CHECK_EQ_INT(mm_drawlist_edge_count(s), 4);
  int curves = 0, labels = 0;
  const MMCommand *cmds = mm_drawlist_commands(s);
  for (int32_t i = 0; i < mm_drawlist_command_count(s); i++) {
    if (cmds[i].op == MM_OP_STROKE_CUBIC && cmds[i].role == MM_ROLE_EDGE_STROKE) curves++;
    if (cmds[i].op == MM_OP_TEXT && cmds[i].role == MM_ROLE_EDGE_LABEL_TEXT) labels++;
  }
  CHECK_EQ_INT(curves, 4);
  CHECK_EQ_INT(labels, 1);
}

static void test_unsupported_diagram_kinds(void) {
  const char *kinds[] = {"sequenceDiagram", "classDiagram", "erDiagram", "gantt", "stateDiagram-v2", "pie"};
  for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
    const char *kind = kinds[i];
    char src[64];
    snprintf(src, sizeof src, "%s\n  content\n", kind);
    MMDrawList *s = layout(src, NULL);
    CHECK_EQ_INT(mm_drawlist_status(s), MM_STATUS_UNSUPPORTED_DIAGRAM);
    CHECK_MSG(strcmp(mm_drawlist_unsupported_kind(s), kind) == 0, kind);
    CHECK(mm_drawlist_error(s)[0] != '\0');
  }
}

static void test_malformed_and_hostile_inputs(void) {
  const char *bad[] = {
      "",
      "   \n\t\n",
      "notadiagram\nA --> B",
      "flowchart XX\nA --> B",
      "flowchart TD\nsubgraph s\nA --> B",
      "flowchart TD\nend",
      "flowchart TD\nA[unterminated",
      "flowchart TD\nA[\"unterminated quote]",
      "flowchart TD\nA -->",
      "flowchart TD\nA --|unterminated",
      "flowchart TD\nA -- label\n",
      "flowchart TD\nA::: --> B",
      "flowchart TD\nclass A",
  };
  for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
    const char *src = bad[i];
    MMDrawList *s = layout(src, NULL);
    CHECK_MSG(mm_drawlist_status(s) == MM_STATUS_PARSE_ERROR, src);
    CHECK(mm_drawlist_error(s)[0] != '\0');
  }
  // Embedded NUL bytes must not crash or hang.
  const char nul_src[] = "flowchart TD\nA\0--> B";
  MMDrawList *s_nul = layout_bytes(nul_src, (int32_t)sizeof(nul_src) - 1, NULL);
  CHECK(mm_drawlist_status(s_nul) == MM_STATUS_OK ||
        mm_drawlist_status(s_nul) == MM_STATUS_PARSE_ERROR);
}

static void test_input_size_and_count_limits(void) {
  // > 1 MiB source rejected.
  size_t huge_len = (1u << 20) + 16;
  char *huge = malloc(huge_len);
  if (!huge) abort();
  memset(huge, ' ', huge_len);
  memcpy(huge, "flowchart TD\n", strlen("flowchart TD\n"));
  MMDrawList *s_huge = layout_bytes(huge, (int32_t)huge_len, NULL);
  free(huge);
  CHECK_EQ_INT(mm_drawlist_status(s_huge), MM_STATUS_PARSE_ERROR);

  char *source = malloc(huge_len);
  if (!source) abort();
  size_t len = (size_t)snprintf(source, huge_len, "flowchart TD\n");
  for (int i = 0; i <= 5005; i++)
    len += (size_t)snprintf(source + len, huge_len - len, "n%d\n", i);
  CHECK_EQ_INT(mm_drawlist_status(layout(source, NULL)), MM_STATUS_PARSE_ERROR);

  len = (size_t)snprintf(source, huge_len, "flowchart TD\n");
  for (int i = 0; i <= 1002; i++)
    len += (size_t)snprintf(source + len, huge_len - len, "subgraph s%d\nn0\nend\n", i);
  CHECK_EQ_INT(mm_drawlist_status(layout(source, NULL)), MM_STATUS_PARSE_ERROR);

  len = (size_t)snprintf(source, huge_len, "flowchart TD\n");
  for (int i = 0; i <= 20005; i++)
    len += (size_t)snprintf(source + len, huge_len - len, "a --> b\n");
  CHECK_EQ_INT(mm_drawlist_status(layout(source, NULL)), MM_STATUS_PARSE_ERROR);
  free(source);
}

typedef struct { int calls; float force_w, force_h; } MeasureState;

static int32_t custom_measure(void *ctx, const char *text, int32_t len, float font, float width, float *ow, float *oh) {
  (void)text; (void)len; (void)font; (void)width;
  MeasureState *st = (MeasureState *)ctx;
  st->calls++;
  *ow = st->force_w;
  *oh = st->force_h;
  return 1;
}

static void test_custom_measure_callback_and_nonfinite_guard(void) {
  MeasureState st = {0, 120.0f, 40.0f};
  MMOptions opts = {0};
  opts.measure = custom_measure;
  opts.measure_ctx = &st;
  MMDrawList *custom = layout("flowchart TD\nA[hi]", &opts);
  check_invariants(custom);
  CHECK(st.calls >= 1);
  NodeInfo n;
  CHECK(find_node(custom, "hi", &n));
  CHECK(n.frame.w >= 120.0f);
  CHECK(n.frame.h >= 40.0f);

  // NaN / negative measurements must fall back cleanly to finite built-in sizes.
  MeasureState nan_st = {0, NAN, -5.0f};
  opts.measure_ctx = &nan_st;
  MMDrawList *fallback = layout("flowchart TD\nA[hi]", &opts);
  check_invariants(fallback);
  CHECK(nan_st.calls >= 1);
}

static void test_options_defaults_and_clamping(void) {
  MMOptions zero = {0};
  MMDrawList *a = layout("flowchart TD\nA --> B", NULL);
  MMDrawList *b = layout("flowchart TD\nA --> B", &zero);
  CHECK(drawlists_equal(a, b));

  MMOptions wild = {0};
  wild.font_size = INFINITY;
  wild.padding = -10.0f;
  wild.rank_gap = 1e9f;
  wild.node_gap = 1e9f;
  MMDrawList *c = layout("flowchart TD\nA --> B", &wild);
  check_invariants(c);
}

static void test_determinism_byte_exact(void) {
  const char *src =
      "---\ntitle: demo\n---\n"
      "flowchart LR\n"
      "%% comment ignored\n"
      "subgraph s1 [Group]\n"
      "  A[One] -->|e1| B{Two}; B -.-> C((Three))\n"
      "end\n"
      "C ==> A\n";
  MMDrawList *r1 = layout(src, NULL);
  MMDrawList *r2 = layout(src, NULL);
  check_invariants(r1);
  CHECK(drawlists_equal(r1, r2));
}

static void test_bounds_and_arena_invariants(void) {
  MMDrawList *s = layout("flowchart TD\nsubgraph g [Title]\nA[First] -->|lab| B[Second]\nB --> B\nend\n", NULL);
  check_invariants(s);
  CHECK_EQ_INT(mm_drawlist_node_count(s), 2);
  CHECK_EQ_INT(mm_drawlist_edge_count(s), 2);
}

static void test_c99_header_and_null_safety(void) {
  MMDrawList *n1 = layout_bytes(NULL, 0, NULL);
  CHECK_EQ_INT(mm_drawlist_status(n1), MM_STATUS_PARSE_ERROR);
  MMDrawList *n2 = layout_bytes("flowchart TD\nA", -5, NULL);
  CHECK_EQ_INT(mm_drawlist_status(n2), MM_STATUS_PARSE_ERROR);
  CHECK_EQ_INT(mm_drawlist_status(NULL), MM_STATUS_PARSE_ERROR);
  CHECK(strcmp(mm_drawlist_error(NULL), "") == 0);
  CHECK(strcmp(mm_drawlist_unsupported_kind(NULL), "") == 0);
  CHECK_EQ_INT(mm_drawlist_command_count(NULL), 0);
  CHECK_EQ_INT(mm_drawlist_point_count(NULL), 0);
  CHECK_EQ_INT(mm_drawlist_text_len(NULL), 0);
  CHECK_EQ_INT(mm_drawlist_node_count(NULL), 0);
  CHECK_EQ_INT(mm_drawlist_edge_count(NULL), 0);
  CHECK(mm_drawlist_commands(NULL) == NULL);
  CHECK(mm_drawlist_points(NULL) == NULL);
  CHECK(mm_drawlist_text(NULL) == NULL);
  mm_drawlist_free(NULL);
}

static void test_orthogonal_routing(void) {
  const char *directions[] = {"TD", "BT", "LR", "RL"};
  for (size_t d = 0; d < sizeof directions / sizeof *directions; d++) {
    char source[256];
    snprintf(source, sizeof source, "flowchart %s\nA --> B & C\nB --> D\nC -->|label| D\nD --> A", directions[d]);
    MMDrawList *original = layout(source, NULL);
    MMDrawList *curved = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_CURVED);
    MMDrawList *ortho = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_ORTHOGONAL);
    MMDrawList *again = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_ORTHOGONAL);
    CHECK(drawlists_equal(original, curved));
    CHECK(drawlists_equal(ortho, again));
    CHECK(!drawlists_equal(curved, ortho));
    check_invariants(ortho);
    const MMCommand *cmds = mm_drawlist_commands(ortho);
    const MMPoint *points = mm_drawlist_points(ortho);
    int edges = 0;
    for (int i = 0; i < mm_drawlist_command_count(ortho); i++) {
      const MMCommand c = cmds[i];
      if (c.role != MM_ROLE_EDGE_STROKE || c.op != MM_OP_STROKE_CUBIC) continue;
      edges++;
      const MMPoint *p = points + c.point_off;
      for (uint32_t j = 0; j + 3 < c.point_count; j += 3) {
        CHECK(fabsf(p[j].x - p[j + 1].x) < 0.01f || fabsf(p[j].y - p[j + 1].y) < 0.01f);
        CHECK(fabsf(p[j + 2].x - p[j + 3].x) < 0.01f || fabsf(p[j + 2].y - p[j + 3].y) < 0.01f);
      }
    }
    CHECK_EQ_INT(edges, 5);
    mm_drawlist_free(curved);
    mm_drawlist_free(ortho);
    mm_drawlist_free(again);
  }
}

static void test_compound_routing(void) {
  const char *directions[] = {"TD", "BT", "LR", "RL"};
  for (size_t d = 0; d < sizeof directions / sizeof *directions; d++) {
    char source[512];
    snprintf(source, sizeof source,
             "flowchart %s\nsubgraph Shared\nA[Read]\nB[Write]\nend\n"
             "A --> C --> D --> E --> F --> B\nB --> G", directions[d]);
    MMDrawList *flat = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_ORTHOGONAL);
    MMDrawList *compact = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_COMPOUND);
    MMDrawList *again = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_COMPOUND);
    MMDrawList *curved = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_COMPOUND_CURVED);
    MMDrawList *balanced = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_COMPOUND_BALANCED);
    check_invariants(compact);
    check_invariants(curved);
    check_invariants(balanced);
    CHECK(drawlists_equal(compact, again));
    CHECK_EQ_INT(mm_drawlist_node_count(compact), 7);
    CHECK_EQ_INT(mm_drawlist_edge_count(compact), 6);
    Box before = {0}, after = {0}, curved_box = {0}, balanced_box = {0};
    const MMCommand *cmds = mm_drawlist_commands(flat);
    for (int i = 0; i < mm_drawlist_command_count(flat); i++) {
      if (cmds[i].role == MM_ROLE_SUBGRAPH_FILL) before = cmd_box(flat, cmds[i]);
    }
    cmds = mm_drawlist_commands(compact);
    int edges = 0;
    for (int i = 0; i < mm_drawlist_command_count(compact); i++) {
      if (cmds[i].role == MM_ROLE_SUBGRAPH_FILL) after = cmd_box(compact, cmds[i]);
      if (cmds[i].role == MM_ROLE_EDGE_STROKE && cmds[i].op == MM_OP_STROKE_CUBIC) edges++;
    }
    CHECK_EQ_INT(edges, 6);
    CHECK(d < 2 ? after.h < before.h / 2 : after.w < before.w / 2);
    cmds = mm_drawlist_commands(curved);
    for (int i = 0; i < mm_drawlist_command_count(curved); i++) {
      if (cmds[i].role == MM_ROLE_SUBGRAPH_FILL) curved_box = cmd_box(curved, cmds[i]);
    }
    CHECK_NEAR(after.w, curved_box.w, 0.01f);
    CHECK_NEAR(after.h, curved_box.h, 0.01f);
    cmds = mm_drawlist_commands(balanced);
    for (int i = 0; i < mm_drawlist_command_count(balanced); i++) {
      if (cmds[i].role == MM_ROLE_SUBGRAPH_FILL) balanced_box = cmd_box(balanced, cmds[i]);
    }
    CHECK(d < 2 ? balanced_box.h < before.h / 2 : balanced_box.w < before.w / 2);
    NodeInfo a, b;
    CHECK(find_node(compact, "Read", &a) && find_node(compact, "Write", &b));
    CHECK(contains(after, a.frame) && contains(after, b.frame));
    CHECK(!intersects(a.frame, b.frame));
    mm_drawlist_free(flat);
    mm_drawlist_free(compact);
    mm_drawlist_free(again);
    mm_drawlist_free(curved);
    mm_drawlist_free(balanced);
  }
  const char *nested = "flowchart TD\nsubgraph Outer\nsubgraph Inner\nA --> B\nend\nB --> C\nend\nC --> D --> A\n";
  MMDrawList *compact = mm_layout_with_routing(nested, (int32_t)strlen(nested), NULL, MM_ROUTING_COMPOUND);
  check_invariants(compact);
  CHECK_EQ_INT(mm_drawlist_node_count(compact), 4);
  CHECK_EQ_INT(mm_drawlist_edge_count(compact), 4);
  mm_drawlist_free(compact);
  const char *cluster_edge = "flowchart TD\nA --> Group\nsubgraph Group\nB --> C\nend\nGroup --> D\n";
  compact = mm_layout_with_routing(cluster_edge, (int32_t)strlen(cluster_edge), NULL, MM_ROUTING_COMPOUND);
  check_invariants(compact);
  CHECK_EQ_INT(mm_drawlist_node_count(compact), 4);
  CHECK_EQ_INT(mm_drawlist_edge_count(compact), 3);
  int arrows = 0;
  const MMCommand *cmds = mm_drawlist_commands(compact);
  for (int i = 0; i < mm_drawlist_command_count(compact); i++) {
    if (cmds[i].role == MM_ROLE_EDGE_ARROW) arrows++;
  }
  CHECK_EQ_INT(arrows, 3);
  mm_drawlist_free(compact);
}

static void test_compound_spine_and_feedback(void) {
  const char *source = "flowchart TD\nStart --> Collect\nsubgraph Group\n"
      "A[One]\nB[Two]\nC[Three]\nend\nCollect --> Group\nGroup --> Process\n"
      "Process --> Gate{Decision}\nGate --> Work & Skip & Stop\n"
      "Work --> Review --> Result -->|feedback| Start\nSkip --> Save --> Start\n";
  MMDrawList *dl = mm_layout_with_routing(source, (int32_t)strlen(source), NULL, MM_ROUTING_COMPOUND);
  check_invariants(dl);
  NodeInfo start, collect, process, gate, work, review, result;
  CHECK(find_node(dl, "Start", &start) && find_node(dl, "Collect", &collect));
  CHECK(find_node(dl, "Process", &process) && find_node(dl, "Decision", &gate));
  CHECK(find_node(dl, "Work", &work) && find_node(dl, "Review", &review) && find_node(dl, "Result", &result));
  CHECK_NEAR(cx(start.frame), cx(collect.frame), 0.01f);
  CHECK_NEAR(cx(collect.frame), cx(process.frame), 0.01f);
  CHECK_NEAR(cx(process.frame), cx(gate.frame), 0.01f);
  CHECK_NEAR(cx(work.frame), cx(review.frame), 0.01f);
  CHECK_NEAR(cx(review.frame), cx(result.frame), 0.01f);
  const MMCommand *cmds = mm_drawlist_commands(dl);
  const MMPoint *points = mm_drawlist_points(dl);
  int feedback_count = 0;
  float lane = 0;
  for (int i = 0; i < mm_drawlist_command_count(dl); i++) {
    MMCommand c = cmds[i];
    if (c.role == MM_ROLE_SUBGRAPH_FILL) CHECK_NEAR(cx(cmd_box(dl, c)), cx(collect.frame), 0.01f);
    if (c.role != MM_ROLE_EDGE_STROKE || c.op != MM_OP_STROKE_CUBIC) continue;
    const MMPoint *p = points + c.point_off;
    if (p[0].y <= p[c.point_count - 1].y) continue;
    CHECK(c.point_count <= 28);
    float longest = 0, x = 0;
    for (uint32_t j = 0; j + 3 < c.point_count; j += 3) {
      float dy = fabsf(p[j + 3].y - p[j].y);
      if (fabsf(p[j + 3].x - p[j].x) < 0.01f && dy > longest) {
        longest = dy;
        x = p[j].x;
      }
    }
    CHECK(longest > 100);
    if (feedback_count) CHECK_NEAR(x, lane, 0.01f);
    lane = x;
    feedback_count++;
  }
  CHECK_EQ_INT(feedback_count, 2);
  mm_drawlist_free(dl);
}

static void test_compound_presentation_modes(void) {
  const char *source = "flowchart TD\nStart --> A & B & C\nA --> Continue --> Finish\nB --> Stop\nC --> Stop\n";
  int32_t len = (int32_t)strlen(source);
  MMDrawList *compact = mm_layout_with_routing(source, len, NULL, MM_ROUTING_COMPOUND);
  MMDrawList *balanced = mm_layout_with_routing(source, len, NULL, MM_ROUTING_COMPOUND_BALANCED);
  MMDrawList *curved = mm_layout_with_routing(source, len, NULL, MM_ROUTING_COMPOUND_CURVED);
  check_invariants(compact);
  check_invariants(balanced);
  check_invariants(curved);
  NodeInfo ca, cf, ba, bb, bc, bf;
  CHECK(find_node(compact, "A", &ca) && find_node(compact, "Finish", &cf));
  CHECK(find_node(balanced, "A", &ba) && find_node(balanced, "Finish", &bf));
  CHECK(find_node(balanced, "B", &bb) && find_node(balanced, "C", &bc));
  CHECK(cx(ba.frame) < cx(bb.frame) && cx(bb.frame) < cx(bc.frame));
  float compact_offset = fabsf(cx(ca.frame) - cx(cf.frame));
  float balanced_offset = fabsf(cx(ba.frame) - cx(bf.frame));
  CHECK(compact_offset < 3);
  CHECK(balanced_offset > compact_offset + 10);
  const MMCommand *cmds = mm_drawlist_commands(balanced);
  const MMPoint *points = mm_drawlist_points(balanced);
  int square_edges = 0;
  for (int i = 0; i < mm_drawlist_command_count(balanced); i++) {
    MMCommand c = cmds[i];
    if (c.role != MM_ROLE_EDGE_STROKE) continue;
    CHECK_EQ_INT(c.op, MM_OP_STROKE_POLYLINE);
    square_edges++;
    for (uint32_t j = 1; j < c.point_count; j++) {
      MMPoint a = points[c.point_off + j - 1], b = points[c.point_off + j];
      CHECK(fabsf(a.x - b.x) < 0.01f || fabsf(a.y - b.y) < 0.01f);
    }
  }
  CHECK_EQ_INT(square_edges, 7);
  cmds = mm_drawlist_commands(curved);
  points = mm_drawlist_points(curved);
  bool smooth_bend = false;
  for (int i = 0; i < mm_drawlist_command_count(curved); i++) {
    MMCommand c = cmds[i];
    if (c.role != MM_ROLE_EDGE_STROKE || c.op != MM_OP_STROKE_CUBIC) continue;
    for (uint32_t j = 3; j < c.point_count; j += 3) {
      MMPoint a = points[c.point_off + j - 3], b = points[c.point_off + j];
      if (fabsf(a.x - b.x) > 8 && fabsf(a.y - b.y) > 8) smooth_bend = true;
    }
  }
  CHECK(smooth_bend);
  mm_drawlist_free(compact);
  mm_drawlist_free(balanced);
  mm_drawlist_free(curved);
}

typedef struct {
  const char *name;
  void (*fn)(void);
} TestEntry;

static const TestEntry kTests[] = {
    {"directions_td_tb_graph_default", test_directions_td_tb_graph_default},
    {"directions_bt_lr_rl", test_directions_bt_lr_rl},
    {"all_node_shapes", test_all_node_shapes},
    {"labels_quoted_multiline_utf8", test_labels_quoted_multiline_utf8},
    {"edge_styles_arrows_and_labels", test_edge_styles_arrows_and_labels},
    {"chains_fanout_and_invisible_edges", test_chains_fanout_and_invisible_edges},
    {"subgraphs_nested_and_cross_edges", test_subgraphs_nested_and_cross_edges},
    {"empty_subgraph_referenced_by_edge", test_empty_subgraph_referenced_by_edge},
    {"styling_classes_and_accent_roles", test_styling_classes_and_accent_roles},
    {"cycles_and_self_loops", test_cycles_and_self_loops},
    {"unsupported_diagram_kinds", test_unsupported_diagram_kinds},
    {"malformed_and_hostile_inputs", test_malformed_and_hostile_inputs},
    {"input_size_and_count_limits", test_input_size_and_count_limits},
    {"custom_measure_callback_and_nonfinite_guard", test_custom_measure_callback_and_nonfinite_guard},
    {"options_defaults_and_clamping", test_options_defaults_and_clamping},
    {"determinism_byte_exact", test_determinism_byte_exact},
    {"bounds_and_arena_invariants", test_bounds_and_arena_invariants},
    {"c99_header_and_null_safety", test_c99_header_and_null_safety},
    {"orthogonal_routing", test_orthogonal_routing},
    {"compound_routing", test_compound_routing},
    {"compound_spine_and_feedback", test_compound_spine_and_feedback},
    {"compound_presentation_modes", test_compound_presentation_modes},
};



int main(int argc, char **argv) {
  const char *filter = argc > 1 ? argv[1] : NULL;
  int ran = 0;
  for (size_t i = 0; i < sizeof kTests / sizeof *kTests; i++) {
    TestEntry t = kTests[i];
    if (filter && strcmp(filter, t.name) != 0) continue;
    int before = g_failures;
    t.fn();
    release_fixtures();
    ran++;
    if (g_failures == before) {
      printf("PASS %s\n", t.name);
    }
  }
  if (ran == 0) {
    fprintf(stderr, "No test matched '%s'\n", filter ? filter : "");
    return 2;
  }
  printf("%d/%d tests passed (%d failure(s))\n", ran - (g_failures > 0 ? 1 : 0), ran, g_failures);
  return g_failures == 0 ? 0 : 1;
}
