// A ```stencil fence in Markdown: the injection grammar that colours it in the editor, and the
// markdown-it plugin plus stylesheet that colour it in the built-in preview.
import test from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';

import { FENCE_LANGUAGES, extendMarkdownIt, highlightScript, isStencilFence } from '../src/lib/markdownFence.js';
import { DEFAULTS, FAMILY_TYPE } from '../src/lib/vocab/colorFamilies.js';
import { LANGUAGE_ID, SCOPE_NAME } from '../src/lib/ids.js';
import { installVscodeStub, makeVscode } from './helpers/vscodeStub.js';

const here = (rel) => new URL(rel, import.meta.url);
const read = (rel) => readFileSync(here(rel), 'utf8');
const manifest = JSON.parse(read('../package.json'));
const contributed = manifest.contributes.grammars.find((g) => g.injectTo?.includes('text.html.markdown'));
const grammar = JSON.parse(read(`../${contributed.path}`));
const css = read(`../${manifest.contributes['markdown.previewStyles'][0]}`);

// Oniguruma's \G (where the last match ended) has no JS form, so it never matches here; `^` does.
const toJs = (pattern) => new RegExp(pattern.replaceAll('\\G', '(?!)').replace(/\(\?i:/g, '(?:'), 'i');

test('the fence grammar is injected into Markdown and embeds source.stc as the script language', () => {
  assert.equal(grammar.scopeName, contributed.scopeName);
  assert.equal(contributed.language, undefined, 'an injection belongs to no language of its own');
  assert.match(grammar.injectionSelector, /text\.html\.markdown/);
  assert.deepEqual(contributed.embeddedLanguages, { 'meta.embedded.block.stc': LANGUAGE_ID });
  const fence = grammar.repository['fenced-stc'];
  const [body] = fence.patterns;
  assert.equal(body.contentName, 'meta.embedded.block.stc');
  assert.deepEqual(body.patterns, [{ include: SCOPE_NAME }]);
});

test('the grammar opens on the same fence words the preview colours, and closes on its fence', () => {
  const fence = grammar.repository['fenced-stc'];
  const begin = toJs(fence.begin);
  for (const word of FENCE_LANGUAGES) {
    assert.match(`\`\`\`${word}`, begin, word);
    assert.match(`~~~${word} title="x"`, begin, `${word} with attributes`);
  }
  assert.match('  ````STC', begin, 'case and a longer fence are a fence');
  for (const other of ['```js', '```stencils', '```stcjs', '``stencil', '```pystc'])
    assert.doesNotMatch(other, begin, other);
  const opened = '```stencil'.match(begin);
  const end = new RegExp(toJs(fence.end).source.replace('\\2', opened[2]).replace('\\3', opened[3]));
  assert.match('```', end);
  assert.doesNotMatch('```stencil', end, 'a new opener is not a close');
  assert.doesNotThrow(() => toJs(fence.patterns[0].while));
});

test('the fence words are the info string\'s first word, case ignored', () => {
  assert.ok(isStencilFence('stencil'));
  assert.ok(isStencilFence('  STC {.class}'));
  assert.ok(isStencilFence('stencil-script title="crop"'));
  for (const info of ['', undefined, 'js', 'stcjs', 'stencils', 'pystc']) assert.ok(!isStencilFence(info), String(info));
});

test('the preview colours every word by the statement it sits in, as the editor does', () => {
  const html = highlightScript('@source shots/*.png:\n  @filter sepia\n  @crop x1=10%\n  @save out.png');
  assert.match(html, /<span class="stc-macro">@source<\/span> <span class="stc-string">shots\/\*\.png<\/span>:/);
  assert.match(html, /<span class="stc-enumMember">sepia<\/span>/);
  assert.match(html, /<span class="stc-variable">x1<\/span>=<span class="stc-number">10<\/span><span class="stc-operator">%<\/span>/);
  assert.match(html, /<span class="stc-function">@save<\/span>/);
  assert.equal(html.split('\n').length, 4, 'one output line per source line');
});

test('the preview escapes every byte of markup, in a word and between words', () => {
  const html = highlightScript('# <script>alert(1)</script>\n@stencil "a&b" <i>');
  assert.ok(!/<(script|i)>/.test(html), html);
  assert.match(html, /&lt;script&gt;/);
  assert.match(html, /&quot;a&amp;b&quot;/);
  assert.equal(highlightScript('<b>&'), '&lt;b&gt;&amp;');
});

test('the text survives highlighting unchanged, multi-byte words included', () => {
  const source = '@source café/ü.png:\n\t@use line red dashed  # ✓ ok\n@save «x».png\n';
  const plain = highlightScript(source).replace(/<[^>]+>/g, '')
    .replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&quot;/g, '"').replace(/&#39;/g, "'").replace(/&amp;/g, '&');
  assert.equal(plain, source);
  assert.match(highlightScript(source), /<span class="stc-string">café\/ü\.png<\/span>/);
});

// markdown-it's own fence rule: highlight output not starting <pre is wrapped, attrs kept.
const makeMd = () => {
  const fence = (tokens, idx, options) => {
    const { info, content } = tokens[idx];
    const body = options.highlight?.(content, info, '') || content;
    return `<pre><code class="language-${info}">${body}</code></pre>`;
  };
  return { options: { highlight: () => 'HOST' }, renderer: { rules: { fence } } };
};
const render = (md, info, content) => md.renderer.rules.fence([{ info, content }], 0, md.options, {}, null);

test('the plugin colours a stencil fence and hands every other fence to the host untouched', () => {
  const md = makeMd();
  assert.equal(extendMarkdownIt(md), md, 'a markdown-it plugin returns the instance');
  assert.match(render(md, 'stencil', '@crop 10%'), /^<pre><code class="language-stencil"><span class="stc-keyword">@crop<\/span>/);
  assert.equal(render(md, 'js', 'x'), '<pre><code class="language-js">HOST</code></pre>');
  md.options.highlight = () => 'LATER';
  assert.match(render(md, 'stc', '@crop 10%'), /stc-keyword/, 'a highlighter set afterwards does not win');
  assert.deepEqual(extendMarkdownIt({ renderer: { rules: {} } }).renderer.rules, {}, 'no fence rule, nothing wrapped');
});

test('the manifest contributes the preview plugin and a stylesheet that ships', () => {
  assert.equal(manifest.contributes['markdown.markdownItPlugins'], true);
  const [style] = manifest.contributes['markdown.previewStyles'];
  assert.ok(existsSync(here(`../${style}`)), style);
  assert.ok(!read('../.vscodeignore').split('\n').some((l) => l.startsWith('media')), 'media/ ships');
});

const colorOf = (selector) => {
  const at = css.split('\n').find((l) => l.startsWith(`${selector} {`));
  return at && /color: (#[0-9a-f]+);/.exec(at)[1];
};
const LIGHT = ':is(.vscode-light, .vscode-high-contrast-light)';

test('the stylesheet colours every semantic token type, dark and light', async () => {
  const host = installVscodeStub(makeVscode().vscode);
  try {
    const { TOKEN_TYPES } = await host.import('semanticTokens.js');
    for (const type of TOKEN_TYPES) {
      assert.ok(colorOf(`.stc-${type}`), `.stc-${type} has no dark colour`);
      assert.ok(colorOf(`${LIGHT} .stc-${type}`), `.stc-${type} has no light colour`);
    }
  } finally {
    host.restore();
  }
});

test('the families the editor paints itself have the same colour in the preview', () => {
  for (const [family, color] of Object.entries(DEFAULTS.dark))
    assert.equal(colorOf(`.stc-${FAMILY_TYPE[family]}`), color, `dark ${family}`);
  for (const [family, color] of Object.entries(DEFAULTS.light))
    assert.equal(colorOf(`${LIGHT} .stc-${FAMILY_TYPE[family]}`), color, `light ${family}`);
});
