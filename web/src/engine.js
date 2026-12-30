// SPDX-License-Identifier: MPL-2.0
const font = 'system-ui, Segoe UI, sans-serif';
const context = document.createElement('canvas').getContext('2d');
const decoder = new TextDecoder();
const encoder = new TextEncoder();
const namespace = 'http://www.w3.org/2000/svg';

export const palettes = {
  light: ['#ffffff','#f8fafc','#cbd5e1','#475569','#eef3fa','#8fa3be','#1f2e43','#e2f2eb','#70a68f','#214c3a','#66758a','#66758a','#ffffff','#475569'],
  dark: ['#202124','#292d33','#505968','#b8c2d1','#303a4a','#8296b0','#e6edf7','#2d463b','#80b39a','#d8f0e3','#a0aec0','#a0aec0','#202124','#c2ccda'],
};
const stylePalettes = {
  neutral: {
    light: ['#ffffff','#f8fafc','#d1d5db','#4b5563','#f3f4f6','#a1a1aa','#27272a','#e4e4e7','#71717a','#27272a','#71717a','#71717a','#ffffff','#52525b'],
    dark: ['#202124','#292a2e','#48494f','#c4c4cc','#303136','#898b95','#f1f1f3','#41434a','#a2a3ad','#f1f1f3','#a2a3ad','#a2a3ad','#202124','#c4c4cc'],
  },
  sage: {
    light: ['#ffffff','#f6faf7','#c5d6c9','#47634f','#eaf3ec','#88aa91','#274b34','#d4ebdc','#67a17a','#205333','#6b8373','#6b8373','#ffffff','#47634f'],
    dark: ['#202124','#29332d','#46594c','#a7bab0','#293b31','#789987','#dce9df','#304d3a','#7fb68e','#d5f2dc','#94a79b','#94a79b','#202124','#c6d5ca'],
  },
  lavender: {
    light: ['#ffffff','#faf8fc','#d9cde6','#605375','#f0eafa','#b3a1cf','#403250','#e5d9f4','#9478bf','#523773','#84739a','#84739a','#ffffff','#605375'],
    dark: ['#202124','#302b38','#51465f','#c8badb','#393345','#9886b5','#eee5fa','#4b3a61','#b39bd4','#efe3ff','#b3a2c8','#b3a2c8','#202124','#c8badb'],
  },
};
export function diagramPalette(theme, style = 'blue') {
  return (stylePalettes[style] || palettes)[theme];
}

function wrap(text, size, limit) {
  context.font = '500 ' + size + 'px ' + font;
  const lines = [];
  const width = value => context.measureText(value).width;
  for (const paragraph of text.split('\n')) {
    if (limit <= 0) {
      lines.push(paragraph);
      continue;
    }
    let line = '';
    let lastSpace = -1;
    for (const char of paragraph) {
      if (limit > 0 && line && width(line + char) > limit) {
        if (lastSpace >= 0 && char !== ' ') {
          lines.push(line.slice(0, lastSpace));
          line = line.slice(lastSpace + 1);
        } else {
          lines.push(line);
          line = '';
        }
        lastSpace = line.lastIndexOf(' ');
        if (!line && char === ' ') continue;
      }
      if (char === ' ') lastSpace = line.length;
      line += char;
    }
    lines.push(line);
  }
  return { lines, width: lines.reduce((max, line) => Math.max(max, width(line)), 0), height: lines.length * size * 1.3 };
}

export async function createEngine() {
  const url = import.meta.env.BASE_URL + 'wasm/cmermaid.js';
  const { default: load } = await import(/* @vite-ignore */ url);
  const measurements = new Map();
  const module = await load({
    measureLabel(pointer, length, size, limit, outWidth, outHeight) {
      const value = decoder.decode(module.HEAPU8.subarray(pointer, pointer + length));
      const measured = wrap(value, size, limit);
      const key = JSON.stringify([value, size]);
      const variants = measurements.get(key) || [];
      variants.push(measured);
      measurements.set(key, variants);
      module.HEAPF32[outWidth / 4] = measured.width;
      module.HEAPF32[outHeight / 4] = measured.height;
      return measured.lines.length;
    },
  });

  return function layout(source, routing = 'compact') {
    measurements.clear();
    const bytes = encoder.encode(source);
    if (bytes.length > 1024 * 1024) throw new Error('Source exceeds the 1 MiB limit.');
    const pointer = module._malloc(bytes.length + 1);
    const bounds = module._malloc(16);
    let list = 0;
    try {
      module.HEAPU8.set(bytes, pointer);
      module.HEAPU8[pointer + bytes.length] = 0;
      list = module._mm_web_layout(pointer, bytes.length, routing === 'curved' ? 0 : routing === 'orthogonal' ? 1 : 2);
      if (module._mm_drawlist_status(list) !== 0) {
        throw new Error(module.UTF8ToString(module._mm_drawlist_error(list)) || 'Unsupported diagram.');
      }
      module._mm_web_bounds(list, bounds);
      const memory = new DataView(module.HEAPU8.buffer);
      const f = address => memory.getFloat32(address, true);
      const u = address => memory.getUint32(address, true);
      const start = module._mm_drawlist_commands(list);
      const points = module._mm_drawlist_points(list);
      const text = module._mm_drawlist_text(list);
      const commands = [];
      for (let i = 0; i < module._mm_drawlist_command_count(list); i++) {
        const p = start + i * 60;
        const command = {
          op: u(p), role: u(p + 4), style: u(p + 8), align: u(p + 12),
          x: f(p + 16), y: f(p + 20), w: f(p + 24), h: f(p + 28),
          radius: f(p + 32), stroke: f(p + 36), size: f(p + 40), points: [],
        };
        for (let j = 0; j < u(p + 48); j++) {
          const q = points + (u(p + 44) + j) * 8;
          command.points.push([f(q), f(q + 4)]);
        }
        if (command.op === 8) {
          const offset = text + u(p + 52);
          const value = decoder.decode(module.HEAPU8.subarray(offset, offset + u(p + 56)));
          const variants = measurements.get(JSON.stringify([value, command.size])) || [];
          const match = variants.find(item => Math.abs(item.width - command.w) < 0.1 && Math.abs(item.height - command.h) < 0.1);
          command.lines = (match || wrap(value, command.size, command.w + 0.1)).lines;
        }
        commands.push(command);
      }
      return {
        width: Math.max(1, f(bounds + 8)), height: Math.max(1, f(bounds + 12)),
        nodes: module._mm_drawlist_node_count(list), edges: module._mm_drawlist_edge_count(list),
        commands,
      };
    } finally {
      if (list) module._mm_drawlist_free(list);
      module._free(pointer);
      module._free(bounds);
    }
  };
}

function element(tag, attributes = {}) {
  const node = document.createElementNS(namespace, tag);
  for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
  return node;
}

export function renderSvg(diagram, theme, routing = 'compact', style = 'blue') {
  const colors = diagramPalette(theme, style);
  const { width, height } = diagram;
  const svg = element('svg', { width, height, viewBox: '0 0 ' + width + ' ' + height, role: 'img', 'aria-label': 'Flowchart', 'font-family': font, 'font-weight': 500 });
  for (const c of diagram.commands) {
    if (c.role === 0) continue;
    const color = colors[c.role];
    const fill = [0, 2, 4].includes(c.op);
    const paint = fill ? { fill: color } : {
      fill: 'none', stroke: color, 'stroke-width': c.stroke,
      'stroke-linecap': 'round', 'stroke-linejoin': routing === 'orthogonal' && c.role === 10 ? 'miter' : 'round',
      ...(c.style === 1 ? { 'stroke-dasharray': '4 4' } : {}),
    };
    let node;
    if (c.op === 0 || c.op === 1) {
      node = element('rect', { x: c.x, y: c.y, width: c.w, height: c.h, rx: c.radius, ...paint });
    } else if (c.op === 4 || c.op === 5) {
      node = element('ellipse', { cx: c.x + c.w / 2, cy: c.y + c.h / 2, rx: c.w / 2, ry: c.h / 2, ...paint });
    } else if ([2, 3, 6].includes(c.op)) {
      node = element(c.op === 6 ? 'polyline' : 'polygon', { points: c.points.map(point => point.join(',')).join(' '), ...paint });
    } else if (c.op === 7 && c.points.length) {
      let path = 'M ' + c.points[0].join(' ');
      for (let i = 1; i + 2 < c.points.length; i += 3) path += ' C ' + c.points.slice(i, i + 3).map(p => p.join(' ')).join(' ');
      node = element('path', { d: path, ...paint });
    } else if (c.op === 8) {
      const x = c.x + (c.align === 0 ? c.w / 2 : c.align === 2 ? c.w : 0);
      const y = c.y + (c.h - c.lines.length * c.size * 1.3) / 2 + c.size * 0.98;
      node = element('text', { fill: color, 'font-size': c.size, 'text-anchor': ['middle','start','end'][c.align], 'xml:space': 'preserve' });
      c.lines.forEach((line, i) => {
        const span = element('tspan', { x, y: y + i * c.size * 1.3 });
        span.textContent = line;
        node.append(span);
      });
    }
    if (node) svg.append(node);
  }
  return svg;
}

export function compareSvg(left, right, theme) {
  const columns = [Math.max(left.width, 170), Math.max(right.width, 170)];
  const gap = 36;
  const header = 40;
  const width = columns[0] + columns[1] + gap;
  const height = Math.max(left.height, right.height) + header;
  const svg = element('svg', { width, height, viewBox: `0 0 ${width} ${height}`, role: 'img', 'aria-label': 'Flowchart comparison', 'font-family': font });
  const ink = theme === 'dark' ? '#c2ccda' : '#475569';
  svg.append(element('line', { x1: columns[0] + gap / 2, x2: columns[0] + gap / 2, y1: 0, y2: height, stroke: palettes[theme][2], 'stroke-dasharray': '3 5' }));
  [left, right].forEach((item, index) => {
    const column = columns[index];
    const x = index ? columns[0] + gap : 0;
    const label = element('text', { x: x + column / 2, y: 20, fill: ink, 'font-size': 12, 'font-weight': 600, 'text-anchor': 'middle' });
    label.textContent = item.label;
    item.svg.setAttribute('x', x + (column - item.width) / 2);
    item.svg.setAttribute('y', header);
    svg.append(label, item.svg);
  });
  return { svg, width, height };
}
