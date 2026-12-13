// The host's shared set as the server's ProjectRecords: one version counter per project for
// the life of the pairing, the layout and file bytes, and every accepted write handed to the
// `backing` that persists it locally. Desktop twin: desktop/src/net/pair/host/PairHostStore.cpp.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { Emitter } from '../../../core/emitter.js';
import { sha256 } from '../../../core/sha256.js';
import { randomChars, hexOf } from '../../../core/randomId.js';
import { imageTooLarge } from '../../../core/image/decodeLimit.js';

const VARIANT = /^variant[1-8]$/;
export const isFileKind = (k) => k === 'original' || k === 'result' || k === 'video' || k === 'chat' || VARIANT.test(k);
export const isFilestoreOnlyKind = (k) => k === 'video' || k === 'chat' || VARIANT.test(k);

const PATCH_FIELDS = ['name', 'color', 'description', 'keywords', 'blankColor', 'expiresAt'];
const CREATE_FIELDS = ['name', 'source', 'resource', 'color', 'description', 'keywords', 'blankColor',
  'hasImage', 'imageW', 'imageH', 'expiresAt'];
// §6: a record's side, an integer 0..caps.maxRecordSide.
export const isRecordSide = (v, max = PAIR.caps.maxRecordSide) => Number.isInteger(v) && v >= 0 && v <= max;
const text = (v) => typeof v === 'string';
// §6: each field's type as the server decodes it; a null field is an absent one.
const FIELD_OK = { name: text, source: text, resource: text, color: text, description: text, blankColor: text,
  keywords: (v) => Array.isArray(v) && v.every(text), hasImage: (v) => typeof v === 'boolean',
  imageW: isRecordSide, imageH: isRecordSide, expiresAt: (v) => Number.isSafeInteger(v) && v >= 0 };
const wellFormed = (v) => (text(v) ? v.toWellFormed() : Array.isArray(v) ? v.map(wellFormed) : v);
// The named `fields` of a body, or null when one has the wrong type.
const fieldsOf = (body, fields, caps) => {
  const out = {};
  for (const k of fields) {
    if (body[k] == null) continue;
    if (!FIELD_OK[k](body[k], caps.maxRecordSide)) return null;
    out[k] = wellFormed(body[k]);
  }
  return out;
};
const clone = (v) => (v == null ? v : structuredClone(v));
const utf8 = new TextEncoder();
const jsonSize = (v) => (v == null ? 0 : utf8.encode(JSON.stringify(v)).byteLength);

// The record as the wire carries it: omitempty fields dropped, as the server's encoder drops them.
const wire = (rec) => {
  const out = { ...rec };
  for (const k of ['expiresAt', 'source', 'resource', 'color', 'description', 'blankColor', 'originalHash']) {
    if (!out[k]) delete out[k];
  }
  if (!out.keywords?.length) delete out.keywords;
  if (!out.blank) delete out.blank;
  if (!out.hasResult) delete out.hasResult;
  delete out.layout;
  return out;
};

export const sha256Hex = async (bytes) => hexOf(await sha256(bytes));

// A stored blank's own size, read from its PNG header (§6a): never a size only a guest named.
const pngSize = (b) => {
  if (!(b instanceof Uint8Array) || b.byteLength < 24 || b[12] !== 0x49 || b[13] !== 0x48) return null;
  const v = new DataView(b.buffer, b.byteOffset, 24);
  const w = v.getUint32(16), h = v.getUint32(20);
  return w > 0 && h > 0 && !imageTooLarge(w, h) ? { w, h } : null;
};

export class PairHostStore {
  #entries = new Map();   // id -> { record, layout, files: Map(kind -> { bytes, ext }) }
  #bus = new Emitter();
  #backing; #now; #newId; #caps;
  // What guests' writes hold, by `id\nslot` (`json` = record + layout, else a file kind): a
  // rewrite swaps its own charge, and the host's own write clears it.
  #charges = new Map();
  #charged = 0;
  #guestMade = new Set();   // ids guests created: each holds one of caps.maxGuestProjects until unshared

  constructor({ backing = {}, now = Date.now, newId, caps } = {}) {
    this.#backing = backing;
    this.#now = now;
    this.#newId = newId ?? (() => 'pp' + randomChars(10));
    this.#caps = { ...PAIR.caps, ...caps };
  }

  get chargedBytes() { return this.#charged; }
  get caps() { return this.#caps; }

  // A record must ride one `event` (§4): past `maxRecordBytes` the write is refused, never sent.
  #tooLarge(rec) { return jsonSize(wire(rec)) > this.#caps.maxRecordBytes; }
  #fits(id, slot, n) { return this.#charged - (this.#charges.get(`${id}\n${slot}`) ?? 0) + n <= this.#caps.maxGuestBytes; }
  #charge(id, slot, n) {
    const key = `${id}\n${slot}`;
    this.#charged += n - (this.#charges.get(key) ?? 0);
    if (n) this.#charges.set(key, n); else this.#charges.delete(key);
  }

  onEvent(cb) { return this.#bus.on('event', cb); }
  #announce(event, rec) { this.#bus.emit('event', { type: 'project-event', event, project: wire(rec) }); }

  get ids() { return [...this.#entries.keys()]; }
  has(id) { return this.#entries.has(id); }

  // An id already shared keeps its entry: one version counter per project for the pairing's life (§1).
  // A record past `maxRecordBytes` could ride no event, so it is refused — null, nothing shared (§6).
  share({ record, layout = null, files = {} }) {
    if (this.#entries.has(record.id)) return wire(this.#entries.get(record.id).record);
    const files2 = new Map(Object.entries(files).map(([k, f]) => [k, { bytes: f.bytes, ext: f.ext || 'png' }]));
    const rec = { version: 0, hasImage: false, imageW: 0, imageH: 0, ...clone(record) };
    rec.blank = !!rec.blankColor;
    rec.hasResult = rec.hasResult || files2.has('result');
    if (this.#tooLarge(rec)) return null;
    this.#entries.set(rec.id, { record: rec, layout: clone(layout), files: files2 });
    return wire(rec);
  }

  unshare(id) {
    if (!this.#entries.delete(id)) return false;
    this.#guestMade.delete(id);
    for (const key of [...this.#charges.keys()]) if (key.startsWith(`${id}\n`)) this.#charge(...key.split('\n'), 0);
    this.#announce('deleted', { id });
    return true;
  }

  list() {
    return [...this.#entries.values()].map((e) => wire(e.record))
      .sort((a, b) => (b.updatedAt || 0) - (a.updatedAt || 0));
  }

  get(id) {
    const e = this.#entries.get(id);
    return e ? { project: wire(e.record), layout: clone(e.layout) } : null;
  }
  // The record alone: a name, a version or an etag is read without copying the layout.
  project(id) {
    const e = this.#entries.get(id);
    return e ? wire(e.record) : null;
  }

  version(id) { return this.#entries.get(id)?.record.version ?? -1; }

  // `guest` charges the write to the guests' caps; 'full' when it would pass one, 'bad' for a field
  // of the wrong type or a record over `maxRecordBytes`.
  create(body, { guest = false } = {}) {
    const now = this.#now();
    const fields = fieldsOf(body, CREATE_FIELDS, this.#caps);
    if (!fields) return { error: 'bad' };
    const rec = { id: this.#newId(), createdAt: now, updatedAt: now, version: 0, hasImage: false, imageW: 0, imageH: 0, ...fields };
    if (!rec.name) rec.name = 'Untitled';
    rec.blank = !!rec.blankColor;
    if (this.#tooLarge(rec)) return { error: 'bad' };
    if (guest) {
      const size = jsonSize(rec) + jsonSize(body.layout);
      if (this.#guestMade.size >= this.#caps.maxGuestProjects || !this.#fits(rec.id, 'json', size)) return { error: 'full' };
      this.#guestMade.add(rec.id);
      this.#charge(rec.id, 'json', size);
    }
    this.#entries.set(rec.id, { record: rec, layout: clone(body.layout ?? null), files: new Map() });
    this.#backing.created?.(wire(rec), clone(body.layout ?? null));
    this.#announce('created', rec);
    return { record: wire(rec) };
  }

  // 'conflict' unless `patch.version` is the current one; patches only the fields it names.
  update(id, patch, { guest = false } = {}) {
    const e = this.#entries.get(id);
    if (!e) return { error: 'notFound' };
    if ((patch.version ?? 0) !== e.record.version) return { error: 'conflict' };
    const fields = fieldsOf(patch, PATCH_FIELDS, this.#caps);
    if (!fields) return { error: 'bad' };
    const record = { ...e.record, ...fields };
    // A photo takes no colour from a guest: the field would mark it a blank, and the guest's next
    // colour would then have the host redraw the photo as a solid page (§6a).
    if (guest && e.record.hasImage && !e.record.blankColor) delete record.blankColor;
    if (this.#tooLarge(record)) return { error: 'bad' };
    // A guest's new colour on a stored blank: the host redraws the picture, as the guest may not (§6a).
    const recolour = guest && !!e.record.blankColor && e.record.hasImage && !!record.blankColor && record.blankColor !== e.record.blankColor;
    const layout = patch.layout !== undefined && patch.layout !== null ? clone(patch.layout) : e.layout;
    const size = guest ? jsonSize(record) + jsonSize(layout) : 0;
    if (guest && !this.#fits(id, 'json', size)) return { error: 'full' };
    this.#charge(id, 'json', size);
    e.record = record;
    e.layout = layout;
    e.record.blank = !!e.record.blankColor;
    this.#bump(e);
    this.#backing.updated?.(wire(e.record), clone(e.layout));
    this.#announce('updated', e.record);
    const own = recolour ? pngSize(e.files.get('original')?.bytes) : null;
    if (own) this.#backing.blankRecoloured?.({ ...wire(e.record), imageW: own.w, imageH: own.h }, (bytes, w, h) => this.putFile(id, 'original', bytes, { ext: 'png', w, h }));
    return { record: wire(e.record) };
  }

  #bump(e) {
    e.record.version += 1;
    e.record.updatedAt = Math.max(this.#now(), (e.record.updatedAt || 0) + 1);
  }

  async putFile(id, kind, bytes, { ext = 'png', w = 0, h = 0, guest = false } = {}) {
    const e = this.#entries.get(id);
    if (!e) return { error: 'notFound' };
    if (guest && !this.#fits(id, kind, bytes.byteLength)) return { error: 'full' };
    const hash = kind === 'original' ? await sha256Hex(bytes) : '';
    if (this.#entries.get(id) !== e) return { error: 'notFound' };
    // Re-asked after the hash: another upload may have stored the first picture meanwhile (§6a).
    if (guest && kind === 'original' && e.files.has('original')) return { error: 'forbidden' };
    if (guest && !this.#fits(id, kind, bytes.byteLength)) return { error: 'full' };
    this.#charge(id, kind, guest ? bytes.byteLength : 0);
    e.files.set(kind, { bytes, ext });
    if (kind === 'original') Object.assign(e.record, { hasImage: true, imageW: w, imageH: h, originalHash: hash });
    if (kind === 'result') e.record.hasResult = true;
    this.#bump(e);
    this.#backing.fileWritten?.(wire(e.record), kind, bytes, ext);
    this.#announce('updated', e.record);
    const out = { path: `projects/${id}/${kind}.${ext}`, w, h };
    if (hash) out.originalHash = hash;
    return { written: out };
  }

  getFile(id, kind) {
    const e = this.#entries.get(id);
    if (!e) return { error: 'notFound' };
    const f = e.files.get(kind);
    return f ? { file: f } : { error: 'noFile' };
  }

  deleteFile(id, kind) {
    const e = this.#entries.get(id);
    if (!e) return { error: 'notFound' };
    this.#charge(id, kind, 0);
    e.files.delete(kind);
    return {};
  }
}
