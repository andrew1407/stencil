// The Markdown preview's colours for a ```stencil fence: the parser copies' lexer and the
// semantic-token classes, rendered as `stc-<type>` spans that media/markdownPreview.css paints.
// A markdown-it plugin, so no `vscode` here; the editor's own fences keep their highlighter.
import { lexScript } from './parserHost.js';
import { sourceLines, unitSpan } from './spans.js';
import { classify } from './vocab/tokenClassify.js';

const FENCE_LANGUAGES = Object.freeze(['stencil', 'stc', 'stencil-script']);

// The info string's first word, as markdown-it reads a fence's language.
const fenceLanguage = (info) => String(info ?? '').trim().split(/[\s{]/, 1)[0].toLowerCase();
const isStencilFence = (info) => FENCE_LANGUAGES.includes(fenceLanguage(info));

const ESCAPES = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };
const escapeHtml = (text) => text.replace(/[&<>"']/g, (c) => ESCAPES[c]);

// Each line's classified [start, end, type] runs, in UTF-16 units; an overlap is dropped.
const runsByLine = (tokens, lines) => {
  const types = classify(tokens);
  const runs = lines.map(() => []);
  tokens.forEach((token, i) => {
    if (!types[i] || !(token.len > 0)) return;
    const { line, start, end } = unitSpan(lines, token);
    const row = runs[line];
    const text = lines[line];
    if (!row || start >= text.length) return;
    const last = row[row.length - 1];
    if (last && start < last[1]) return;
    row.push([start, Math.min(end, text.length), types[i]]);
  });
  return runs;
};

const highlightScript = (code) => {
  const text = String(code ?? '');
  const lines = sourceLines(text);
  const runs = runsByLine(lexScript(text).tokens ?? [], lines);
  return lines.map((line, i) => {
    let html = '', at = 0;
    for (const [start, end, type] of runs[i]) {
      html += `${escapeHtml(line.slice(at, start))}<span class="stc-${type}">${escapeHtml(line.slice(start, end))}</span>`;
      at = end;
    }
    return html + escapeHtml(line.slice(at));
  }).join('\n');
};

// Wraps the fence rule rather than options.highlight, so a highlighter the host sets after the
// plugins ran cannot take a stencil fence back; every other fence goes through untouched.
const extendMarkdownIt = (md) => {
  const fence = md.renderer.rules.fence;
  if (typeof fence !== 'function') return md;
  md.renderer.rules.fence = (tokens, idx, options, env, self) => {
    if (!isStencilFence(tokens[idx]?.info)) return fence(tokens, idx, options, env, self);
    return fence(tokens, idx, { ...options, highlight: highlightScript }, env, self);
  };
  return md;
};

export { FENCE_LANGUAGES, extendMarkdownIt, highlightScript, isStencilFence };
