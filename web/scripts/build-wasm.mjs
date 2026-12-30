// SPDX-License-Identifier: MPL-2.0
import { spawnSync } from 'node:child_process';
import { mkdirSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../../', import.meta.url));
const output = 'web/public/wasm';
mkdirSync(new URL('../public/wasm/', import.meta.url), { recursive: true });

const exports = [
  'malloc', 'free', 'mm_web_layout', 'mm_web_bounds',
  'mm_drawlist_status', 'mm_drawlist_error', 'mm_drawlist_unsupported_kind',
  'mm_drawlist_command_count', 'mm_drawlist_commands', 'mm_drawlist_points',
  'mm_drawlist_text', 'mm_drawlist_node_count', 'mm_drawlist_edge_count',
  'mm_drawlist_free',
].map(name => '_' + name).join(',');

const args = [
  '-std=c99', '-O3', '-Iinclude',
  'src/mermaid_api.c', 'src/mermaid_parser.c', 'src/mermaid_layout.c',
  'src/mermaid_emit.c', 'web/bridge.c',
  '--no-entry', '-sMODULARIZE=1', '-sEXPORT_ES6=1',
  '-sALLOW_MEMORY_GROWTH=1', '-sENVIRONMENT=web',
  '-sEXPORTED_FUNCTIONS=' + exports,
  '-sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPU8,HEAPF32',
  '-o', output + '/cmermaid.js',
];
const result = spawnSync(process.env.EMCC || 'emcc', args, {
  cwd: root, stdio: 'inherit', shell: process.platform === 'win32',
});
if (result.error || result.status !== 0) {
  console.error('WebAssembly build failed. Activate Emscripten SDK first.');
  process.exit(result.status || 1);
}
