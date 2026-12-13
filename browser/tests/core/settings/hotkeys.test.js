import { test } from 'node:test';
import assert from 'node:assert';
import { normalizeKey, parseHotkey, matchHotkey, comboFromEvent, isTypingTarget,
    isMacPlatform, platformizeCombo, formatCombo, sameCombo } from '../../../js/utils.js';

// ── The pure key helpers: [helper, args, expected] ──────────────
const HELPERS = [
    // normalizeKey strips Key/Digit prefixes, passes others.
    [normalizeKey, ['KeyA', 'a'], 'A'],
    [normalizeKey, ['Digit0', '0'], '0'],
    [normalizeKey, ['ArrowUp', 'ArrowUp'], 'ArrowUp'],
    [normalizeKey, ['', 'x'], 'x'],
    // parseHotkey parses modifiers + key.
    [parseHotkey, ['Ctrl+Shift+Z'], { ctrl: true, shift: true, alt: false, meta: false, key: 'Z' }],
    [parseHotkey, [''], null],
    [(s) => parseHotkey(s).key, ['Alt+ArrowUp'], 'ArrowUp'],
    // comboFromEvent: null for pure modifier keys, canonical Ctrl,Alt,Shift,Meta order.
    [comboFromEvent, [{ key: 'Control' }], null],
    [comboFromEvent, [{ key: 'Shift' }], null],
    [comboFromEvent, [{ key: 'Alt' }], null],
    [comboFromEvent, [{ key: 'Meta' }], null],
    [comboFromEvent, [{ key: 'ArrowUp', altKey: true, shiftKey: true, code: 'ArrowUp' }], 'Alt+Shift+ArrowUp'],
    // isTypingTarget: text fields and editables type; checkable, file, colour and button inputs do not.
    [isTypingTarget, [{ tagName: 'TEXTAREA' }], true],
    [isTypingTarget, [{ tagName: 'SELECT' }], true],
    [isTypingTarget, [{ tagName: 'INPUT', type: 'text' }], true],
    [isTypingTarget, [{ tagName: 'INPUT', type: 'checkbox' }], false],
    [isTypingTarget, [{ tagName: 'INPUT', type: 'radio' }], false],
    [isTypingTarget, [{ tagName: 'INPUT', type: 'file' }], false],
    [isTypingTarget, [{ tagName: 'INPUT', type: 'color' }], false],
    [isTypingTarget, [{ tagName: 'INPUT', type: 'button' }], false],
    [isTypingTarget, [{ tagName: 'DIV', isContentEditable: true }], true],
    [isTypingTarget, [null], false],
    // sameCombo: the same keys whatever the modifier order or key case; a missing binding matches only another.
    [sameCombo, ['Shift+Meta+Z', 'Meta+Shift+Z'], true],
    [sameCombo, ['Ctrl+Alt+Shift+C', 'Ctrl+Shift+Alt+c'], true],
    [sameCombo, ['Ctrl+Alt+C', 'Ctrl+Shift+Alt+C'], false],
    [sameCombo, ['Ctrl+C', 'Ctrl+V'], false],
    [sameCombo, [null, 'Alt+X'], false],
    [sameCombo, ['', null], true],
];
test('key helpers: normalizeKey, parseHotkey, comboFromEvent, isTypingTarget and sameCombo per row', () => {
    for (const [fn, args, want] of HELPERS) {
        assert.deepStrictEqual(fn(...args), want, `${fn.name || 'parseHotkey().key'}(${JSON.stringify(args)})`);
    }
});

// ── matchHotkey: [name, event, combo, expected] ─────────────────
const MAC_DELETE = platformizeCombo('Alt+Delete', true); // 'Alt+Backspace'
const MAC_COPY = platformizeCombo('Ctrl+C', true); // 'Meta+C'
const MAC_CMD_C = { metaKey: true, ctrlKey: false, code: 'KeyC', key: 'c' };
const F10 = { shiftKey: true, code: 'F10', key: 'F10' };
const MATCHES = [
    ['ctrlKey + code KeyC', { ctrlKey: true, code: 'KeyC', key: 'c' }, 'Ctrl+C', true],
    ['an extra modifier present', { ctrlKey: true, shiftKey: true, code: 'KeyC', key: 'c' }, 'Ctrl+C', false],
    // Function keys take Shift (the context-menu chord).
    ['Shift+F10', F10, 'Shift+F10', true],
    ['F10 without Shift', { code: 'F10', key: 'F10' }, 'Shift+F10', false],
    ['Alt+Shift+F10', { ...F10, altKey: true }, 'Shift+F10', false],
    ['case-insensitive on key', { ctrlKey: true, code: 'KeyC', key: 'C' }, 'ctrl+c', true],
    // The Mac delete-key analogue, and the canonical combo off-Mac.
    ['Mac ⌥+delete vs the platformized Alt+Backspace', { altKey: true, code: 'Backspace', key: 'Backspace' }, MAC_DELETE, true],
    ['non-Mac Alt+Delete vs the canonical combo', { altKey: true, code: 'Delete', key: 'Delete' }, 'Alt+Delete', true],
    // The Mac ⌘ bug: ⌘C matches the platformized Meta+C, and the old Ctrl+C combo does NOT match a ⌘ press.
    ['Mac ⌘C vs the platformized Meta+C', MAC_CMD_C, MAC_COPY, true],
    ['Mac ⌘C vs the unplatformized Ctrl+C', MAC_CMD_C, 'Ctrl+C', false],
];
test('matchHotkey: modifiers exact, key case-insensitive, Shift+function keys and the platformized Mac combos', () => {
    for (const [name, event, combo, want] of MATCHES) assert.strictEqual(matchHotkey(event, combo), want, name);
});

// ── Platform detection and display ──────────────────────────────
const MAC_UA = 'Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36';
const PLATFORMS = [
    ['userAgentData.platform macOS', { userAgentData: { platform: 'macOS' } }, true],
    ['navigator.platform MacIntel', { platform: 'MacIntel' }, true],
    // Some Chromium builds report platform === '' (reduced UA-CH) even on macOS —
    // the empty string must not short-circuit to a false negative…
    ['empty userAgentData.platform falls through to navigator.platform',
        { userAgentData: { platform: '' }, platform: 'MacIntel' }, true],
    ['empty userAgentData.platform falls through to the userAgent',
        { userAgentData: { platform: '' }, userAgent: MAC_UA }, true],
    // …and is still false on a non-Mac with an empty platform hint.
    ['empty userAgentData.platform on Win32', { userAgentData: { platform: '' }, platform: 'Win32' }, false],
    ['Mac userAgent string', { userAgent: MAC_UA }, true],
    ['userAgentData.platform Windows', { userAgentData: { platform: 'Windows' } }, false],
    ['navigator.platform Win32', { platform: 'Win32' }, false],
    ['navigator.platform Linux', { platform: 'Linux x86_64' }, false],
    ['Linux userAgent', { userAgent: 'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36' }, false],
    ['an empty navigator object has no Mac hints', {}, false],
    // Explicit null bypasses the globalThis.navigator default: false, no throw.
    ['null navigator', null, false],
    ['empty platform and userAgent strings', { platform: '', userAgent: '' }, false],
];

const PLATFORMIZE = [
    // Ctrl → Meta on Mac, single and multi modifier, any case of the Ctrl token.
    ['Ctrl+Z', true, 'Meta+Z'],
    ['Ctrl+Shift+Z', true, 'Meta+Shift+Z'],
    ['Ctrl+C', true, 'Meta+C'],
    ['ctrl+z', true, 'Meta+z'],
    ['CTRL+Shift+Z', true, 'Meta+Shift+Z'],
    // Alt-only / Shift-only combos stay on Mac.
    ['Alt+J', true, 'Alt+J'],
    ['Shift+ArrowUp', true, 'Shift+ArrowUp'],
    ['Alt+0', true, 'Alt+0'],
    // Delete → Backspace on Mac (the ⌫ delete key).
    ['Alt+Delete', true, 'Alt+Backspace'],
    ['Alt+Shift+Delete', true, 'Alt+Shift+Backspace'],
    // A no-op off-Mac.
    ['Ctrl+Z', false, 'Ctrl+Z'],
    ['Ctrl+Shift+Z', false, 'Ctrl+Shift+Z'],
    ['Alt+Delete', false, 'Alt+Delete'],
];

const FORMATS = [
    // Apple symbols on Mac.
    ['Meta+C', true, '⌘C'],
    ['Meta+Shift+Z', true, '⇧⌘Z'],
    ['Ctrl+Shift+Z', true, '⌃⇧Z'],
    ['Alt+J', true, '⌥J'],
    // Arrow keys on Mac.
    ['Alt+ArrowUp', true, '⌥↑'],
    ['Shift+ArrowLeft', true, '⇧←'],
    ['Meta+ArrowRight', true, '⌘→'],
    ['ArrowDown', true, '↓'],
    // ⌫/⌦ delete glyphs on Mac.
    ['Alt+Backspace', true, '⌥⌫'],
    ['Alt+Shift+Backspace', true, '⌥⇧⌫'],
    ['Alt+Delete', true, '⌥⌦'],
    // The canonical string unchanged off-Mac.
    ['Ctrl+Shift+Z', false, 'Ctrl+Shift+Z'],
    ['Alt+ArrowUp', false, 'Alt+ArrowUp'],
];

test('platform: isMacPlatform per hint, platformizeCombo Mac-only and idempotent, formatCombo glyphs on Mac only', () => {
    for (const [name, nav, mac] of PLATFORMS) assert.strictEqual(isMacPlatform(nav), mac, `isMacPlatform: ${name}`);
    for (const [combo, mac, want] of PLATFORMIZE) {
        const once = platformizeCombo(combo, mac);
        assert.strictEqual(once, want, `platformizeCombo ${combo} (mac ${mac})`);
        assert.strictEqual(platformizeCombo(once, mac), once, `platformizeCombo ${combo} (mac ${mac}) twice == once`);
    }
    for (const [combo, mac, want] of FORMATS) assert.strictEqual(formatCombo(combo, mac), want, `formatCombo ${combo} (mac ${mac})`);
});
