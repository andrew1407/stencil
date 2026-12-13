// The CSS contracts as one table over the same file-blind inventory tests/pins/css.json pins: every rule
// index.html can wear, keyed "<at-rule prelude>|<selector>", a repeat merged last-wins as the cascade would.
// The pin proves nothing changed; a contract row says which declarations must hold (or must not appear)
// whatever re-pin comes, and why. A row, all keys but `why` and `sel` optional:
//   { why, at: '' | '@media (…)', sel, has: { prop: 'value' | /regex/ },
//     lacks: ['prop' | /prop regex/ | [/prop regex/, /value regex/]] (no such declaration),
//     absent: true (no such rule at all), same: { sel, props: [...] } (these props equal another rule's),
//     values: /regex/ (no declaration value matches),
//     after: sel (its first rule comes after every rule of `sel` in cascade order: the override wins at equal
//       specificity), cmp: { prop, op: '>' | '<' | '=' | '>=' | '<=', sel?, at?, value?, plus?, only? } (numerically,
//       against another rule's same property, plus `plus`, or a number; `only: /regex/` skips a rule whose value
//       is missing or does not match, for `match` rows over many rules) }
// Selector lists are written in any order: they are normalised the way the inventory keys them.
// `match: /key regex/` in place of `sel` applies the row to every rule whose key matches (at least `min`, default 1).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { inventory, normalizeSelector } from '../../../tools/repo/cssInventory.mjs';
import { appSheets } from './css.js';

let cached = null;
const live = () => (cached ??= inventory(appSheets()));
// The merged rules, with the cascade order kept beside them (non-enumerable) for `after` rows.
export const cssRules = () => {
  const { rules, order } = live();
  if (!Object.hasOwn(rules, ORDER)) Object.defineProperty(rules, ORDER, { value: order });
  return rules;
};
const ORDER = Symbol('order');

const keyOf = (at = '', sel) => `${at}|${normalizeSelector(sel)}`;
const CMP = { '>': (a, b) => a > b, '<': (a, b) => a < b, '=': (a, b) => a === b, '>=': (a, b) => a >= b, '<=': (a, b) => a <= b };
const show = (v) => (v instanceof RegExp ? String(v) : JSON.stringify(v));

// Every way the rows miss the rules, one message each naming the row's reason; [] when all hold.
export const contractProblems = (rules, rows) => rows.flatMap((row) => {
  if (row.match) {
    const keys = Object.keys(rules).filter((k) => row.match.test(k));
    if (keys.length < (row.min ?? 1)) return [`${row.match} (${row.why}): matches ${keys.length} rules, want ${row.min ?? 1}+`];
    return keys.flatMap((k) => {
      const [at, ...sel] = k.split('|');
      return contractProblems(rules, [{ ...row, match: null, at, sel: sel.join('|') }]);
    });
  }
  const key = keyOf(row.at, row.sel);
  const decls = rules[key];
  const tag = `${key} (${row.why})`;
  if (row.absent) return decls ? [`${tag}: must not exist, has ${JSON.stringify(decls)}`] : [];
  if (!decls) return [`${tag}: no such rule`];
  const out = [];
  for (const [prop, want] of Object.entries(row.has ?? {})) {
    const got = decls[prop];
    const ok = got !== undefined && (want instanceof RegExp ? want.test(got) : got === want);
    if (!ok) out.push(`${tag}: ${prop} is ${show(got)}, want ${show(want)}`);
  }
  for (const ban of row.lacks ?? []) {
    const [prop, value] = Array.isArray(ban) ? ban : [ban, null];
    const hit = Object.keys(decls).filter((p) => (prop instanceof RegExp ? prop.test(p) : p === prop)
      && (!value || value.test(decls[p])));
    if (hit.length) out.push(`${tag}: must not set ${hit.join(', ')}`);
  }
  if (row.values) {
    const hit = Object.entries(decls).filter(([, v]) => row.values.test(v)).map(([p]) => p);
    if (hit.length) out.push(`${tag}: ${hit.join(', ')} must not match ${row.values}`);
  }
  if (row.after) {
    const order = rules[ORDER] ?? [];
    const target = keyOf(row.at, row.after);
    const mine = order.indexOf(key);
    const theirs = order.lastIndexOf(target);
    if (theirs < 0) out.push(`${tag}: ${row.after} is gone`);
    else if (!(mine > theirs)) out.push(`${tag}: must come after ${row.after} (at ${mine}, it at ${theirs})`);
  }
  if (row.cmp) {
    const { prop, op, sel, at, value, plus = 0, only } = row.cmp;
    const mine = parseFloat(decls[prop]);
    const other = (sel ? parseFloat(rules[keyOf(at, sel)]?.[prop]) : value) + plus;
    const skip = only && !only.test(decls[prop] ?? '');
    if (!skip && !(Number.isFinite(mine) && Number.isFinite(other) && CMP[op](mine, other))) {
      out.push(`${tag}: ${prop} ${decls[prop]} is not ${op} ${sel ? `${sel}'s ${rules[keyOf(at, sel)]?.[prop]}` : value}`);
    }
  }
  if (row.same) {
    const other = rules[keyOf(row.same.at, row.same.sel)];
    if (!other) out.push(`${tag}: its twin ${row.same.sel} is gone`);
    else for (const prop of row.same.props) {
      if (decls[prop] === undefined || decls[prop] !== other[prop]) {
        out.push(`${tag}: ${prop} is ${show(decls[prop])}, ${row.same.sel} has ${show(other[prop])}`);
      }
    }
  }
  return out;
});

// One test per area of `areas` ({ name: rows }), each failing with every row it misses.
export const cssContractTests = (areas) => {
  for (const [area, rows] of Object.entries(areas)) {
    test(`css contract — ${area}`, () => assert.deepEqual(contractProblems(cssRules(), rows), []));
  }
};
