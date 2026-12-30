// SPDX-License-Identifier: MPL-2.0
import { diagramPalette } from './engine.js';

let queue = Promise.resolve();
let nextId = 0;
let elkRegistered = false;

export function renderReference(source, theme, engine, style = 'blue') {
  const result = queue.catch(() => {}).then(async () => {
    const { default: mermaid } = await import('mermaid');
    if (engine === 'elk' && !elkRegistered) {
      const { default: layouts } = await import('@mermaid-js/layout-elk');
      mermaid.registerLayoutLoaders(layouts);
      elkRegistered = true;
    }
    const colors = diagramPalette(theme, style);
    mermaid.initialize({
      startOnLoad: false,
      securityLevel: 'strict',
      suppressErrorRendering: true,
      secure: [...new Set([...mermaid.mermaidAPI.getConfig().secure, 'layout', 'theme', 'themeVariables', 'htmlLabels', 'flowchart'])],
      layout: engine,
      theme: 'base',
      themeVariables: {
        background: colors[0],
        primaryColor: colors[4],
        primaryTextColor: colors[6],
        primaryBorderColor: colors[5],
        lineColor: colors[10],
        clusterBkg: colors[1],
        clusterBorder: colors[2],
        edgeLabelBackground: colors[12],
        fontFamily: 'system-ui, Segoe UI, sans-serif',
        fontSize: '14px',
      },
      htmlLabels: false,
      flowchart: {
        htmlLabels: false,
        nodeSpacing: 42,
        rankSpacing: 64,
        curve: engine === 'elk' ? 'rounded' : 'basis',
        useMaxWidth: false,
      },
    });
    const normalized = source.replace(/^(\s*)flowchart-elk\b/m, '$1flowchart');
    const { svg: markup } = await mermaid.render('reference-' + ++nextId, normalized);
    const documentSvg = new DOMParser().parseFromString(markup, 'image/svg+xml');
    const svg = document.importNode(documentSvg.documentElement, true);
    const bounds = svg.getAttribute('viewBox')?.trim().split(/[ ,]+/).map(Number);
    if (svg.localName !== 'svg' || bounds?.length !== 4 || !bounds.every(Number.isFinite) || bounds[2] <= 0 || bounds[3] <= 0) {
      throw new Error('Reference renderer returned an invalid SVG.');
    }
    const [, , width, height] = bounds;
    svg.setAttribute('width', width);
    svg.setAttribute('height', height);
    svg.style.removeProperty('max-width');
    return { svg, width, height };
  });
  queue = result;
  return result;
}
