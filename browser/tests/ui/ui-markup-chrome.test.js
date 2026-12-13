// Toolbar chrome: the logo ray wrap, the pinned status row's glyph, the selection separators and the no-native-title
// sweep (the row, ring, menu and Deselect CSS: tests/ui/cssContracts/markup.test.js). Split from ui-markup.test.js.
import { test } from 'node:test';
import assert from 'node:assert';

import { layout } from '../../js/ui/layout.js';
import { createStubElement, installDom } from '../helpers/dom.js';

// A stub DOM for one test: every id resolves to a fresh element, kept for the assertions.
const withDom = async (run) => {
    const doc = installDom({ autoCreateById: true }, {
        window: { addEventListener() {}, dispatchEvent() {}, innerWidth: 1280, innerHeight: 800 },
    });
    try { return await run(doc); } finally { doc.restore(); }
};

const markup = layout();
const count = (needle) => markup.split(needle).length - 1;

// The logo's hover rays live on ::before of .app-logo-wrap because SVG elements host no
// pseudo-elements, so the wrap must exist once and enclose the .app-logo svg.
test('the app logo sits inside its ray-layer wrap, with the accent menu beside it', () => {
    assert.strictEqual(count('class="app-logo-wrap"'), 1, 'one .app-logo-wrap');
    assert.strictEqual(count('class="app-logo"'), 1, 'one .app-logo');
    const wrapAt = markup.indexOf('class="app-logo-wrap"');
    const logoAt = markup.indexOf('class="app-logo"', wrapAt);
    const menuAt = markup.indexOf('class="accent-dd-menu logo-accent-menu"', wrapAt);
    const closeAt = markup.indexOf('</span>', wrapAt);
    assert.ok(wrapAt !== -1 && logoAt !== -1 && menuAt !== -1 && closeAt !== -1,
        'wrap, logo, accent menu and closing tag present');
    assert.ok(wrapAt < logoAt && logoAt < menuAt && menuAt < closeAt,
        '.app-logo and .logo-accent-menu are children of .app-logo-wrap');
    // Starts hidden and empty (picker.js fills it lazily on first open).
    const menuTag = markup.slice(menuAt, markup.indexOf('>', menuAt));
    assert.ok(menuTag.includes('hidden'), 'the accent menu ships hidden');
});

// The incognito tag is passive decor: both states are the identical box, pinned in CSS, so
// toggling it moves no pixel (user report on the desktop's equivalent label).
test('the status row is the same box with the incognito tag and without it', async () => {
    // The flex row, its 27px floor, the locked tag and the block glyph: tests/ui/cssContracts/markup.test.js.
    // 13px inside a 20px line box: it cannot exceed what is reserved for it.
    const glyph = await withDom(async () => {
        const { updateInfo } = await import('../../js/ui/projects/window/projectTitle.js');
        const info = createStubElement('span');
        document.getElementById = (id) => (id === 'image-info' ? info : null);
        updateInfo({ image: null, activeIsBlank: () => false, storage: { incognito: true } });
        return /<svg[^>]*width="(\d+)" height="(\d+)"/.exec(info.__infoParts.tag.innerHTML);
    });
    assert.ok(glyph && Number(glyph[1]) < 20 && Number(glyph[2]) < 20,
        `the glyph (${glyph?.[1]}px) must fit the line box`);
    // …and nothing compensates by resizing the canvas (a markup.test.js row too).
});

// The selected-line bar is parted into header | colours | geometry | fill | actions by
// hairlines in its own amber; the fill group's separator comes and goes with the group.
test('the bar separators part it in four, and the fill one follows its group', async () => {
    const { StencilSelectionPanel, showSelectionPanel } = await import('../../js/ui/panel/selectionPanel.js');
    const inner = StencilSelectionPanel.inner();
    assert.equal((inner.match(/class="sel-sep"/g) || []).length, 4, 'four separators');
    // The fill group's own one is identified, starts hidden, and is toggled with the group.
    assert.match(inner, /id="sel-fill-sep"[^>]*style="display:none;"/);
    const shown = await withDom((doc) => {
        const [group, sep] = ['sel-fill-group', 'sel-fill-sep'].map((id) => doc.getElementById(id));
        group.style.display = sep.style.display = 'none';
        const app = { pointSize: 4, syncFsSelectionPanel() {}, renderLinesList() {} };
        const states = [];
        for (const locked of [true, false]) {
            showSelectionPanel(app, { color: '#ff0000', thickness: 2, locked, points: [] });
            states.push([group.style.display, sep.style.display]);
        }
        return states;
    });
    // …through the same reveal the group itself uses: the separator never shows or hides alone.
    assert.deepEqual(shown, [['flex', 'block'], ['none', 'none']], 'shown with the group, and hidden with it');
    // Deselect wears the bar's own amber token: tests/ui/cssContracts/markup.test.js.
});

// No control in the app or the extension carries a native `title`, in markup or from code
// (user report: the mic showed both); text is data-title, composed text data-tip.
test('no native title attribute anywhere — the custom tooltip is the only tooltip', async () => {
  const { readFileSync, readdirSync, statSync } = await import('node:fs');
  const { join } = await import('node:path');
  const walk = (dir, out = []) => {
    for (const f of readdirSync(dir)) {
      const p = join(dir, f);
      if (statSync(p).isDirectory()) walk(p, out);
      else if (/\.(js|html)$/.test(f)) out.push(p);
    }
    return out;
  };
  const roots = [new URL('../../js', import.meta.url).pathname, new URL('../../../browser-extension/src', import.meta.url).pathname];
  const offenders = [];
  for (const file of roots.flatMap((r) => walk(r))) {
    const src = readFileSync(file, 'utf8');
    if (/[\s\n]title="/.test(src)) offenders.push(`${file}: title="`);
    // DOM setters and attribute writes; document.title (the tab) and parseTip's result object are not tooltips.
    for (const m of src.matchAll(/(?<![\w.])([A-Za-z_$][\w$]*)\.title = |setAttribute\('title'/g)) {
      if (m[1] === 'document' || m[1] === 'tip') continue;
      offenders.push(`${file}: ${m[0].trim()}`);
    }
  }
  assert.deepEqual(offenders, []);
});

test('the custom tooltip shows data-tip / data-title, and never the native title', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const shown = await withDom(async (doc) => {
    const { initTooltips } = await import('../../js/ui/tip/controlTooltip.js');
    initTooltips();
    // closest() matches a list of bare [attr] selectors, the way the tooltip asks.
    const control = (attrs) => {
      const el = createStubElement('button', { isConnected: true });
      for (const [k, v] of Object.entries(attrs)) el.setAttribute(k, v);
      el.dataset = Object.fromEntries(Object.entries(attrs).filter(([k]) => k.startsWith('data-'))
        .map(([k, v]) => [k.slice(5), v]));
      el.closest = (sel) => (sel.split(',').some((s) => el.hasAttribute(s.trim().slice(1, -1))) ? el : null);
      return el;
    };
    const hover = (el) => {
      doc.dispatch('pointerover', { target: el, clientX: 5, clientY: 5 });
      t.mock.timers.tick(5000);
      const tip = doc.body.children.find((c) => c.id === 'app-tooltip');
      const text = tip?.classList.contains('visible') ? tip.innerHTML : '';
      doc.dispatch('pointerdown', {});
      return text;
    };
    return [{ title: 'native' }, { 'data-title': 'Titled' }, { 'data-tip': 'Tipped', title: 'native' }].map((a) => hover(control(a)));
  });
  assert.equal(shown[0], '', 'a native title alone shows nothing');
  assert.match(shown[1], /Titled/, 'data-title is shown');
  assert.match(shown[2], /Tipped/, 'data-tip is shown');
  assert.doesNotMatch(shown.join(''), /native/, 'the native text never reaches the tooltip');
});
