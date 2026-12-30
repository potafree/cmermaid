// Deterministic 120-node & 600-node flowchart layout benchmark for CMermaid.
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "cmermaid.h"

typedef struct { char *data; size_t len, cap; } Source;

static void append(Source *source, const char *format, ...) {
  va_list args, copy;
  va_start(args, format);
  va_copy(copy, args);
  int n = vsnprintf(NULL, 0, format, copy);
  va_end(copy);
  if (n < 0 || (size_t)n >= SIZE_MAX - source->len) abort();
  size_t need = source->len + (size_t)n + 1;
  if (need > source->cap) {
    char *data = realloc(source->data, need);
    if (!data) abort();
    source->data = data;
    source->cap = need;
  }
  vsnprintf(source->data + source->len, source->cap - source->len, format, args);
  va_end(args);
  source->len += (size_t)n;
}

static Source make_flowchart(int count) {
  static const char *const kOpen[] = {"[", "(", "{", "([", "[[", "[(", "{{", "(("};
  static const char *const kClose[] = {"]", ")", "}", "])", "]]", ")]", "}}", "))"};
  Source text = {0};
  append(&text, "flowchart TD\n");
  const int group_size = 20;
  for (int group = 0; group < count; group += group_size) {
    bool open = (group / group_size) % 3 != 2;
    if (open) append(&text, "subgraph g%d [Stage %d]\n", group, group / group_size);
    int end = group + group_size < count ? group + group_size : count;
    for (int i = group; i < end; i++) {
      int s = i % 8;
      append(&text, "  n%d%sStep %d handles input%s\n", i, kOpen[s], i, kClose[s]);
    }
    if (open) append(&text, "end\n");
  }
  for (int i = 0; i < count; i++) {
    if (i + 1 < count && i % 20 != 19) append(&text, "n%d --> n%d\n", i, i + 1);
    if (i + 3 < count && i % 4 == 0 && i % 20 <= 16) append(&text, "n%d -->|path %d| n%d\n", i, i, i + 3);
    if (i + 21 < count && i % 6 == 0 && (i + 21) % 20 < 8) append(&text, "n%d -.-> n%d\n", i, i + 21);
    if (i % 20 == 19) append(&text, "n%d ==>|retry| n%d\n", i, i - 6);
  }
  append(&text, "classDef hot fill:#f96\nclass n3,n7 hot\n");
  return text;
}

static double now_ms(void) {
#if defined(CLOCK_MONOTONIC)
  struct timespec now;
  if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) abort();
  return (double)now.tv_sec * 1000.0 + (double)now.tv_nsec / 1000000.0;
#elif defined(TIME_UTC)
  struct timespec now;
  if (!timespec_get(&now, TIME_UTC)) abort();
  return (double)now.tv_sec * 1000.0 + (double)now.tv_nsec / 1000000.0;
#else
  return (double)clock() * 1000.0 / CLOCKS_PER_SEC;
#endif
}
static int compare_samples(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return (x > y) - (x < y);
}

static int run_bench(int nodes, int runs) {
  Source src = make_flowchart(nodes);
  MMDrawList *warm = mm_layout(src.data, (int32_t)src.len, NULL);
  if (mm_drawlist_status(warm) != MM_STATUS_OK) {
    fprintf(stderr, "FAIL: %d-node fixture failed: %s\n", nodes, mm_drawlist_error(warm));
    mm_drawlist_free(warm);
    free(src.data);
    return 1;
  }
  int32_t node_count = mm_drawlist_node_count(warm);
  int32_t edge_count = mm_drawlist_edge_count(warm);
  int32_t cmd_count = mm_drawlist_command_count(warm);
  int32_t pt_count = mm_drawlist_point_count(warm);
  mm_drawlist_free(warm);

  double samples[51];
  if (runs <= 0 || runs > 51) abort();
  for (int i = 0; i < runs; i++) {
    double t0 = now_ms();
    MMDrawList *dl = mm_layout(src.data, (int32_t)src.len, NULL);
    double t1 = now_ms();
    if (mm_drawlist_status(dl) != MM_STATUS_OK) {
      fprintf(stderr, "FAIL: run %d failed\n", i);
      mm_drawlist_free(dl);
      free(src.data);
      return 1;
    }
    mm_drawlist_free(dl);
    samples[i] = t1 - t0;
  }
  free(src.data);
  qsort(samples, (size_t)runs, sizeof *samples, compare_samples);
  double median = samples[(size_t)runs / 2];
  size_t p95_idx = (size_t)ceil(0.95 * runs) - 1;
  if (p95_idx >= (size_t)runs) p95_idx = (size_t)runs - 1;
  printf("bench nodes=%d edges=%d commands=%d points=%d runs=%d median_ms=%.4f p95_ms=%.4f\n",
         node_count, edge_count, cmd_count, pt_count, runs, median, samples[p95_idx]);
  return 0;
}
int main(void) {
  int rc = run_bench(120, 51);
  rc |= run_bench(600, 31);
  return rc;
}
