// SPDX-License-Identifier: MPL-2.0
import './style.css';
import { createEngine, renderSvg, compareSvg, diagramPalette } from './engine.js';
import { renderReference } from './reference.js';

const examples = {
  'Release workflow': 'flowchart TD\n    A([Start]) --> B[Draft changes]\n    B --> C{Review passed?}\n    C -->|Yes| D[Build & test]\n    C -->|No| E[Revise draft]\n    E --> B\n    D --> F([Deploy]):::accent\n    classDef accent fill:#acd9b7',
  'Service architecture': 'flowchart LR\n    A([Client]) --> B[API gateway]\n    subgraph Services\n        B --> C[Auth]\n        B --> D[Application]\n    end\n    D --> E[(Database)]\n    D -.-> F[Cache]',
  'Node shapes': 'flowchart TD\n    A[Rectangle] --> B(Rounded)\n    B --> C{Decision}\n    C --> D((Circle)) & E[(Database)]\n    D --> F[[Subroutine]]\n    E --> G{{Hexagon}}',
  'Branch and merge': 'flowchart TD\n    A([Request]) --> B[Validate input]\n    B --> C{Authorized?}\n    C -->|Yes| D[Read cache]\n    C -->|No| E[Reject]\n    D --> F{Cache hit?}\n    F -->|Yes| H[Return response]:::accent\n    F -->|No| G[(Read database)]\n    G --> H\n    E --> I([End])\n    H --> I\n    classDef accent fill:#acd9b7',
  'Compound subgraph': 'flowchart TD\n    A([Start]) --> B{Select path}\n    B --> C[Prepare]\n    B --> D[Validate]\n    subgraph Shared services\n        X[Read settings]\n        Y[Write result]\n    end\n    C --> X\n    X --> E[Process request]\n    D --> E\n    E --> F[Check output]\n    F --> G[Publish]\n    G --> Y\n    Y --> H([Done])',
};
const app = document.querySelector('#app');
app.innerHTML = `
<header class="topbar">
  <div class="brand"><span class="brand-mark" aria-hidden="true">◇</span><div><strong>cmermaid</strong><span class="brand-divider">/</span><span class="studio">studio</span></div></div>
  <div class="top-actions"><span class="engine-badge"><span></span><span id="engine-label">WASM engine</span></span><button id="theme" title="Toggle diagram theme" aria-label="Toggle diagram theme">☾ <span>Dark</span></button><a href="https://github.com/potafree/cmermaid" target="_blank" rel="noopener noreferrer">GitHub ↗</a></div>
</header>
<main>
  <section class="intro"><div><h1>Diagram workspace</h1><p>Write Mermaid flowcharts and preview them instantly.</p></div><div class="examples"><label for="example">Examples</label><select id="example"><option value="">Load an example</option>${Object.keys(examples).map(name => '<option>' + name + '</option>').join('')}</select></div></section>
  <section class="workspace">
    <article class="panel source-panel">
      <div class="panel-head"><div><span class="panel-icon">〈/〉</span><h2>Source</h2></div><button id="copy">Copy code</button></div>
      <div class="file-tab"><span class="file-dot"></span> diagram.mmd <span class="file-type">Mermaid</span></div>
      <div class="editor-wrap"><pre id="lines" aria-hidden="true"></pre><textarea id="source" aria-label="Mermaid source" autocomplete="off" autocapitalize="off" spellcheck="false" wrap="off"></textarea></div>
      <div class="editor-bottom"><span id="position">Ln 1, Col 1</span><span id="source-info">UTF-8</span></div>
    </article>
    <article class="panel preview-panel">
      <div class="panel-head"><div><span class="panel-icon">◈</span><h2>Preview</h2></div><div class="exports"><select id="style" aria-label="Diagram color style" title="Color style"><option value="blue">Blue</option><option value="neutral">Neutral</option><option value="sage">Sage</option><option value="lavender">Lavender</option></select><button id="svg" disabled>↓ SVG</button><button id="png" class="primary" disabled>↓ PNG</button></div></div>
      <div class="preview-tools"><label class="mode-label" for="mode">Layout</label><select id="mode" aria-label="Diagram layout"><option value="compact">CMermaid · Compact</option><option value="orthogonal">CMermaid · Balanced orthogonal</option><option value="curved">CMermaid · Classic curves</option><option value="dagre">Mermaid · Dagre</option><option value="elk">Mermaid · ELK</option><option value="compare-original">Compare · Classic vs compact</option><option value="compare-flat">Compare · Balanced vs compact</option><option value="compare-dagre">Compare · Compact vs Dagre</option><option value="compare-elk">Compare · Compact vs ELK</option></select><div class="view-controls"><button id="minus" title="Zoom out" aria-label="Zoom out">−</button><button id="zoom" title="Reset zoom">100%</button><button id="plus" title="Zoom in" aria-label="Zoom in">+</button><span class="tool-divider"></span><button id="fit" title="Fit diagram">Fit ↗</button></div></div>
      <div id="viewport" class="viewport"><div id="diagram" class="diagram"></div><div id="error" role="alert" hidden></div><div class="canvas-hint">Drag to pan · Scroll to zoom</div></div>
      <div class="preview-bottom"><span id="status" role="status">Starting engine…</span><span id="stats">Waiting for diagram</span><span id="timing"></span></div>
    </article>
  </section>
  <footer><span>CMermaid flowchart renderer <span class="dot">·</span> Runs locally in your browser</span><a href="https://github.com/potafree/cmermaid#supported-syntax" target="_blank" rel="noopener noreferrer">Supported syntax ↗</a></footer>
</main>
`;

const $ = id => document.getElementById(id);
const source = $('source'), viewport = $('viewport'), stage = $('diagram');
let layout, diagram, svg, theme = 'light', zoom = 1, pan = { x: 0, y: 0 }, timer, revision = 0;
let dragging = null;
try { source.value = localStorage.getItem('cmermaid-source') ?? examples['Release workflow']; } catch { source.value = examples['Release workflow']; }

function updateEditor() {
  $('lines').textContent = source.value.split('\n').map((_, i) => i + 1).join('\n');
  $('lines').scrollTop = source.scrollTop;
  const before = source.value.slice(0, source.selectionStart).split('\n');
  $('position').textContent = 'Ln ' + before.length + ', Col ' + (before.at(-1).length + 1);
  $('source-info').textContent = source.value.split('\n').length + ' lines · UTF-8';
}
function updateView() {
  stage.style.transform = 'translate(-50%, -50%) translate(' + pan.x + 'px,' + pan.y + 'px) scale(' + zoom + ')';
  $('zoom').textContent = Math.round(zoom * 100) + '%';
}
function fit() {
  if (!diagram) return;
  zoom = Math.min(1.55, Math.max(0.01, Math.min((viewport.clientWidth - 64) / diagram.width, (viewport.clientHeight - 72) / diagram.height)));
  pan = { x: 0, y: 0 };
  updateView();
}
function redraw(result) {
  diagram = result;
  svg = result.svg;
  stage.replaceChildren(svg);
  stage.style.width = diagram.width + 'px';
  stage.style.height = diagram.height + 'px';
}
function status(message, state) {
  $('status').textContent = message;
  $('status').dataset.state = state;
}
function nativeDiagram(value, routing) {
  const data = layout(value, routing);
  const label = routing === 'curved' ? 'Classic curves' : routing === 'orthogonal' ? 'Balanced orthogonal' : 'Compact';
  return { ...data, svg: renderSvg(data, theme, routing, $('style').value), label: 'CMermaid · ' + label };
}
async function render(resetView = false) {
  if (!layout) return;
  const id = ++revision;
  const value = source.value;
  const mode = $('mode').value;
  const referenceMode = mode.includes('dagre') || mode.includes('elk');
  $('engine-label').textContent = referenceMode ? (mode.startsWith('compare-') ? 'WASM + JS' : 'JS reference') : 'WASM engine';
  const start = performance.now();
  if (mode.includes('dagre') || mode.includes('elk')) {
    status('Rendering…', 'loading');
    $('svg').disabled = $('png').disabled = true;
  }
  try {
    const first = !diagram;
    let result;
    let stats = '';
    if (mode === 'curved' || mode === 'orthogonal' || mode === 'compact') {
      result = nativeDiagram(value, mode);
      stats = result.nodes + ' nodes · ' + result.edges + ' edges';
    } else if (mode === 'compare-original' || mode === 'compare-flat') {
      const original = nativeDiagram(value, mode === 'compare-original' ? 'curved' : 'orthogonal');
      const modern = nativeDiagram(value, 'compact');
      result = compareSvg(original, modern, theme);
      stats = modern.nodes + ' nodes · ' + modern.edges + ' edges';
    } else {
      const compare = mode.startsWith('compare-');
      const engine = mode.endsWith('elk') ? 'elk' : 'dagre';
      const modern = compare ? nativeDiagram(value, 'compact') : null;
      const reference = await renderReference(value, theme, engine, $('style').value);
      if (id !== revision) return;
      reference.label = engine === 'elk' ? 'Mermaid · ELK' : 'Mermaid · Dagre';
      result = compare ? compareSvg(modern, reference, theme) : reference;
      stats = compare ? modern.nodes + ' nodes · ' + modern.edges + ' edges' : reference.label;
    }
    if (id !== revision) return;
    redraw(result);
    $('error').hidden = true;
    status('Rendered', 'ok');
    $('stats').textContent = stats;
    $('timing').textContent = (performance.now() - start).toFixed(1) + ' ms';
    $('svg').disabled = $('png').disabled = false;
    if (first || resetView) fit();
  } catch (error) {
    if (id !== revision) return;
    diagram = svg = null;
    stage.replaceChildren();
    status('Render error', 'error');
    $('error').textContent = error.message;
    $('error').hidden = false;
    $('stats').textContent = 'Check your Mermaid source';
    $('timing').textContent = '';
    $('svg').disabled = $('png').disabled = true;
  }
}
function changed() {
  revision++;
  updateEditor();
  try { localStorage.setItem('cmermaid-source', source.value); } catch {}
  clearTimeout(timer);
  timer = setTimeout(() => render(), 150);
}
source.addEventListener('input', changed);
for (const event of ['click', 'keyup', 'select', 'scroll']) source.addEventListener(event, updateEditor);
source.addEventListener('keydown', event => {
  if (event.key === 'Tab') {
    event.preventDefault();
    source.setRangeText('    ', source.selectionStart, source.selectionEnd, 'end');
    changed();
  }
});
$('example').addEventListener('change', event => {
  if (!event.target.value) return;
  source.value = examples[event.target.value];
  changed();
  clearTimeout(timer);
  render(true);
  event.target.value = '';
});
$('copy').onclick = async () => {
  try {
    await navigator.clipboard.writeText(source.value);
    $('copy').textContent = 'Copied!';
  } catch {
    source.select();
    $('copy').textContent = 'Select & copy';
  }
  setTimeout(() => $('copy').textContent = 'Copy code', 1200);
};
$('theme').onclick = () => {
  theme = theme === 'light' ? 'dark' : 'light';
  document.documentElement.dataset.theme = theme;
  $('theme').textContent = theme === 'light' ? '☾ Dark' : '☀ Light';
  clearTimeout(timer);
  render();
};
$('mode').addEventListener('change', () => {
  clearTimeout(timer);
  render(true);
});
$('style').addEventListener('change', () => {
  clearTimeout(timer);
  render();
});
function scale(factor, x = 0, y = 0) {
  const next = Math.min(5, Math.max(0.01, zoom * factor));
  const ratio = next / zoom;
  pan.x = x - (x - pan.x) * ratio;
  pan.y = y - (y - pan.y) * ratio;
  zoom = next;
  updateView();
}
$('minus').onclick = () => scale(1 / 1.2);
$('plus').onclick = () => scale(1.2);
$('fit').onclick = fit;
$('zoom').onclick = () => { zoom = 1; pan = { x: 0, y: 0 }; updateView(); };
viewport.addEventListener('wheel', event => {
  event.preventDefault();
  const box = viewport.getBoundingClientRect();
  scale(Math.exp(-event.deltaY * 0.0015), event.clientX - box.left - box.width / 2, event.clientY - box.top - box.height / 2);
}, { passive: false });
viewport.addEventListener('pointerdown', event => {
  if (event.button !== 0) return;
  dragging = { x: event.clientX - pan.x, y: event.clientY - pan.y };
  viewport.setPointerCapture(event.pointerId);
  viewport.classList.add('dragging');
});
viewport.addEventListener('pointermove', event => {
  if (!dragging) return;
  pan = { x: event.clientX - dragging.x, y: event.clientY - dragging.y };
  updateView();
});
for (const event of ['pointerup', 'pointercancel', 'lostpointercapture']) viewport.addEventListener(event, () => { dragging = null; viewport.classList.remove('dragging'); });
function download(blob, name) {
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url; link.download = name; link.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
function svgBlob() {
  const copy = svg.cloneNode(true);
  const background = document.createElementNS('http://www.w3.org/2000/svg', 'rect');
  background.setAttribute('width', diagram.width);
  background.setAttribute('height', diagram.height);
  background.setAttribute('fill', diagramPalette(theme, $('style').value)[0]);
  copy.prepend(background);
  return new Blob([new XMLSerializer().serializeToString(copy)], { type: 'image/svg+xml;charset=utf-8' });
}
$('svg').onclick = () => { if (svg) download(svgBlob(), 'diagram.svg'); };
$('png').onclick = async () => {
  if (!svg) return;
  const width = diagram.width, height = diagram.height;
  const url = URL.createObjectURL(svgBlob());
  try {
    const image = new Image();
    image.src = url;
    await image.decode();
    const canvas = document.createElement('canvas');
    const factor = Math.min(2, 8192 / Math.max(width, height), Math.sqrt(16000000 / (width * height)));
    canvas.width = Math.max(1, Math.ceil(width * factor));
    canvas.height = Math.max(1, Math.ceil(height * factor));
    canvas.getContext('2d').drawImage(image, 0, 0, canvas.width, canvas.height);
    const blob = await new Promise(resolve => canvas.toBlob(resolve, 'image/png'));
    if (!blob) throw new Error('PNG export failed.');
    download(blob, 'diagram.png');
  } catch (error) { status(error.message, 'error'); }
  finally { URL.revokeObjectURL(url); }
};
updateEditor();
createEngine().then(engine => { layout = engine; render(); }).catch(error => {
  status('Engine unavailable', 'error');
  $('error').textContent = 'Could not load the WebAssembly engine. ' + error.message;
  $('error').hidden = false;
});
