# CMermaid

[![CI](https://github.com/potafree/cmermaid/actions/workflows/ci.yml/badge.svg)](https://github.com/potafree/cmermaid/actions/workflows/ci.yml)
[![License: MPL-2.0](https://img.shields.io/badge/License-MPL--2.0-blue.svg)](LICENSE)
[![GitHub Sponsors](https://img.shields.io/badge/Sponsor-GitHub-ea4aaa?logo=githubsponsors)](https://github.com/sponsors/chux0519)

Zero-dependency pure C99 Sugiyama Mermaid flowchart
layout engine behind a flat C99 POD drawlist ABI.

Extracted from Shinphony by Potafree LLC and licensed under the
[Mozilla Public License Version 2.0](LICENSE) (MPL-2.0).

## Features

- **Zero dependencies**: pure C99 core, plain ASCII-only C99 public header (`include/cmermaid.h`).
- **Host-agnostic ABI**: returns a flat `MMDrawList` of POD drawing commands with semantic color roles, a point arena, and a UTF-8 text arena. The host owns text measurement, fonts, colors, and rendering.
- **Zero C++ runtime**: compiles with a C99 compiler and the standard C/math libraries.
- **Hardened for untrusted input**: explicit limits on source size (`1 MiB`), nodes (`5,000`), edges (`20,000`), and subgraphs (`1,000`), plus finite-coordinate clamping.
- **Deterministic output**: byte-identical drawlists across repeated runs.
- **Routing styles**: `MM_ROUTING_COMPOUND` aligns chains with rounded orthogonal edges, `MM_ROUTING_COMPOUND_BALANCED` centers rows with square orthogonal edges, and `MM_ROUTING_COMPOUND_CURVED` uses barycentric positioning with curved edges. All three use hierarchical subgraph ranking. `MM_ROUTING_ORTHOGONAL` and `mm_layout` retain the flat layout for native callers.

## Supported Syntax

- Headers: `flowchart`, `graph`, `flowchart-elk` with directions `TD`/`TB`, `BT`, `LR`, `RL` (default `TD`).
- Shapes: rect `[...]`, rounded `(...)`, stadium `([...])`, diamond `{...}`, circle `((...))`/`(((...)))`, subroutine `[[...]]`, cylinder `[(...)]`, hexagon `{{...}}`.
- Edges: solid `-->`/`---`, dotted `-.->`, thick `==>`, bidirectional `<-->`, invisible `~~~`, chained `&` fan-out/fan-in, and inline or pipe `|label|` labels.
- Labels: quoted labels, `<br>` / `<br/>` / `<br />` and `\n` line breaks, full UTF-8.
- Subgraphs: nested `subgraph ... end`, titled subgraphs, cross-boundary edges.
- Styling hooks: `classDef`, `class`, `:::class`, `style` (maps styled nodes to semantic accent roles).
- Comments (`%% ...`) and YAML frontmatter (`--- ... ---`).
- Non-flowchart keywords (`sequenceDiagram`, `classDiagram`, `erDiagram`, `gantt`, etc.) return `MM_STATUS_UNSUPPORTED_DIAGRAM` with the detected keyword.

## C99 API Example

```c
#include <stdio.h>
#include <string.h>
#include "cmermaid.h"

int main(void) {
  const char *src = "flowchart LR\nA[Input] -->|parse| B{Valid?} --> C((OK))\n";
  MMDrawList *dl = mm_layout(src, (int32_t)strlen(src), NULL);
  if (mm_drawlist_status(dl) == MM_STATUS_OK) {
    MMRect b = mm_drawlist_bounds(dl);
    printf("nodes=%d edges=%d cmds=%d size=%.1fx%.1f\n",
           mm_drawlist_node_count(dl), mm_drawlist_edge_count(dl),
           mm_drawlist_command_count(dl), b.w, b.h);
  }
  mm_drawlist_free(dl);
  return 0;
}
```

## Integration

### CMake

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMERMAID_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/cmermaid_bench
```

To embed as a static library, add this repository with `add_subdirectory` and
link against `cmermaid::cmermaid`.

### SwiftPM

Add the package dependency in `Package.swift` and depend on the `CMermaid`
library target. Run the Swift test suite with:

```bash
swift test
```

## Benchmarks

Measured with `./build/cmermaid_bench` (`Release`, AppleClang 21.0.0, Apple Silicon):

| Fixture | Nodes | Edges | Commands | Points | Runs | Median | p95 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Small flowchart | 120 | 157 | 804 | 3,250 | 51 | 0.1380 ms | 0.1550 ms |
| Large flowchart | 600 | 789 | 4,024 | 16,290 | 31 | 0.7740 ms | 0.7900 ms |

The table records the second of three interleaved Release runs against the prior
C++17 implementation. The first C99 run measured 0.4080 ms and 1.2740 ms
median, and the third measured 0.1400 ms and 0.7790 ms median for the small
and large fixtures respectively. The pure C99 static archive measured
82,376 bytes, down 44.5% from the prior 148,400-byte C++17 archive.

## Community

See [CONTRIBUTING.md](CONTRIBUTING.md), [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md),
[SECURITY.md](SECURITY.md), and [CHANGELOG.md](CHANGELOG.md).

## License

Licensed under the [Mozilla Public License Version 2.0 (MPL-2.0)](LICENSE).
See [NOTICE](NOTICE) and [TRADEMARKS.md](TRADEMARKS.md) for attribution and
trademark terms.

### Web playground (WebAssembly)

The browser playground uses the C99 flowchart engine compiled with Emscripten,
with browser text measurement and an SVG renderer. Activate an Emscripten SDK
and install Node.js, then run:

```bash
cd web
npm ci
npm run dev
```

For a static production build, run `npm run build` in `web/`. Serve the
resulting `web/dist/` directory over HTTP. The generated JavaScript and WASM
are bundled with the static site and no server-side layout service is needed.

Use the Layout selector to compare three CMermaid presentation styles using
compound layout, Mermaid Dagre and Mermaid ELK. Compact favors straight
chains, Balanced Orthogonal centers each rank in model traversal order, and Classic Curves follows
neighbor placement with smooth curved connectors.
The color style selector is independent of layout. The reference renderers
are loaded on demand. Orthogonal routing uses the existing layout's reserved
inter-layer gaps. Compact mode aligns simple chains and subgraph ports, and
routes cross-container feedback outside the main layout. Returns to the same
destination can share a trunk. Self-loops retain curved connectors.
