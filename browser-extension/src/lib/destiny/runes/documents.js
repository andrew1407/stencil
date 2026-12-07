// The destiny emblems of files and projects, as part lists lib/destiny/rules.js paints in silver.
// Urns, pages, boards, folders, layers, flags and pins; each hook its own class.
// Browser twin: js/ui/destiny/runes/documents.js, the whole file (tests/portParity.test.js).
import { blade, bar, diamond, plate, frame, page, poly, arrowHead, gear, holeDiamond } from './shapes.js';

const part = (s, more = {}) => ({ s, ...more });
const all = (...lists) => lists.flat();

const tray = () => all(blade([3, 14], [3, 20.5], 2.4, 0.3, 0), bar([3, 20.5], [21, 20.5], 2.4), blade([21, 20.5], [21, 14], 2.4, 0, 0.3),
  diamond(3, 20.5, 1.8), diamond(21, 20.5, 1.8));
const down = (x, y0, y1, head = 6.5) => all(bar([x, y0], [x, y1 - head * 0.6], 2.6), arrowHead([x, y1], 90, head, head * 1.25));
const up = (x, y0, y1, head = 6.5) => all(bar([x, y0], [x, y1 + head * 0.6], 2.6), arrowHead([x, y1], -90, head, head * 1.25));
const lines = (cls, ys, x0 = 8, x1 = 16) => ys.map((y, i) => part(blade([x0, y], [i === ys.length - 1 && ys.length > 2 ? 13.5 : x1, y], 1.7, 0.1, 0.3), { cls }));
const board = () => frame(4, 4, 16, 18, 2.1, 2.5);
const clip = () => part(plate(8, 1.6, 8, 4.6, 1.3), { cls: 'ic-clip' });
const ruler = () => {
  const ticks = [0.2, 0.35, 0.5, 0.65, 0.8].map((t, i) => {
    const x = 8 + 13 * t, y = 3 + 13 * t, len = i % 2 ? 2.2 : 3.4;
    return [[x - 0.2, y + 0.2], [x - 0.71 * len, y + 0.71 * len]];
  });
  return [part(poly([2.5, 8.5], [8.5, 2.5], [21.5, 15.5], [15.5, 21.5]), { k: ticks })];
};

export const DOCUMENT_RUNES = Object.freeze({
  trash: [
    part(all(blade([2.5, 6], [21.5, 6], 2.3, 0.12, 0.12), poly([9, 5], [10, 2], [14, 2], [15, 5])), { cls: 'ic-lid' }),
    part(poly([4.8, 8.3], [19.2, 8.3], [17.4, 22], [6.6, 22]), { k: [[[9.8, 11], [10.3, 19]], [[14.2, 11], [13.7, 19]]] }),
  ],
  'project-delete': [
    part(all(blade([1.8, 11.4], [8.2, 14.6], 1.6, 0.15, 0), blade([8.2, 14.6], [14.6, 11.4], 1.6, 0, 0.15))),
    part(all(blade([1.8, 8.5], [8.2, 11.7], 1.6, 0.15, 0), blade([8.2, 11.7], [14.6, 8.5], 1.6, 0, 0.15))),
    part(all(diamond(8.2, 5.3, 6.7, 3.3), holeDiamond(8.2, 5.3, 4.1, 1.7)), { cls: 'ic-layer-top' }),
    part(all(blade([14.25, 14.84], [22.23, 14.84], 1.6, 0.12, 0.12), poly([16.98, 14.4], [17.4, 13.08], [19.08, 13.08], [19.5, 14.4])), { cls: 'ic-lid' }),
    part(poly([15.22, 15.85], [21.26, 15.85], [20.51, 21.88], [15.97, 21.88])),
  ],
  download: [part(tray()), part(down(12, 2, 16.5), { cls: 'ic-arrow' })],
  upload: [part(tray()), part(up(12, 16, 2), { cls: 'ic-arrow' })],
  copy: [part(frame(2, 2, 13, 13, 2, 2.2), { cls: 'ic-back' }), part(frame(9, 9, 13, 13, 2, 2.2), { cls: 'ic-front' })],
  duplicate: [
    part(frame(2, 2, 13, 13, 2, 2.2), { cls: 'ic-back' }),
    part(frame(9, 9, 13, 13, 2, 2.2)),
    part(blade([15.5, 12], [15.5, 19], 1.9, 0.3, 0.3), { cls: 'ic-plus' }),
    part(blade([12, 15.5], [19, 15.5], 1.9, 0.3, 0.3), { cls: 'ic-plus' }),
  ],
  clipboard: [part(board()), clip()],
  paste: [part(board()), clip(), part(down(12, 9, 18, 5), { cls: 'ic-arrow' })],
  save: [part(all(poly([3, 3], [16.5, 3], [21, 7.5], [21, 21], [3, 21]),
    [{ p: [[5.2, 10.5], [18.8, 10.5], [18.8, 18.8], [5.2, 18.8]], hole: true }], plate(7.5, 3.6, 7, 4.4, 0.8), plate(7.2, 12.6, 9.6, 6.2, 1)))],
  'file-text': [part(page(4, 2, 20, 22)), ...lines('ic-textline', [13, 17])],
  description: [part(page(4, 2, 20, 22)), ...lines('ic-text', [12, 15.5, 19])],
  'file-down': [part(page(4, 2, 20, 22)), part(down(12, 9.5, 19, 5), { cls: 'ic-arrow' })],
  'file-up': [part(page(4, 2, 20, 22)), part(up(12, 19.5, 10, 5), { cls: 'ic-arrow' })],
  folder: [part(all(poly([2, 4.5], [9, 4.5], [11.2, 7.2], [22, 7.2], [22, 20], [2, 20]),
    [{ p: [[4.2, 9.6], [19.8, 9.6], [19.8, 17.8], [4.2, 17.8]], hole: true }], diamond(12, 13.7, 1.6)))],
  layers: [
    part(all(blade([2, 16.5], [12, 21.5], 2.2, 0.15, 0), blade([12, 21.5], [22, 16.5], 2.2, 0, 0.15)), { cls: 'ic-layer-bot' }),
    part(all(blade([2, 12], [12, 17], 2.2, 0.15, 0), blade([12, 17], [22, 12], 2.2, 0, 0.15)), { cls: 'ic-layer-mid' }),
    part(all(diamond(12, 7, 10.5, 5.2), holeDiamond(12, 7, 6.4, 2.6)), { cls: 'ic-layer-top' }),
  ],
  keywords: [4.5, 12, 19.5].map((y) => part(all(diamond(4.5, y, 2), blade([8.5, y], [21.5, y], 1.9, 0, 0.3)), { cls: 'ic-row' })),
  script: [part(board()), clip(), part(gear(16.6, 17.6, 3.6, 6), { cls: 'ic-cog' })],
  calendar: [
    part(all(frame(3, 4, 18, 18, 2, 2.5), bar([3, 10], [21, 10], 2), diamond(12, 15.5, 2))),
    part(all(blade([8, 1.2], [8, 7], 2.2, 0.3, 0), blade([16, 1.2], [16, 7], 2.2, 0.3, 0)), { cls: 'ic-rings' }),
  ],
  image: [
    part(frame(2.5, 2.5, 19, 19, 2.1, 2.5)),
    part(poly([4.8, 19.2], [11, 11.5], [14, 15], [16.5, 12], [19.2, 15.6], [19.2, 19.2]), { cls: 'ic-ridge' }),
    part(diamond(8.5, 8.2, 2.3), { cls: 'ic-orb' }),
  ],
  ruler: ruler(),
  pin: [part(all(poly([8, 2], [16, 2], [14.8, 6], [16, 10.5], [19.5, 15.5], [4.5, 15.5], [8, 10.5], [9.2, 6]),
    blade([12, 15.5], [12, 23], 1.9, 0, 0.6)), { k: [[[12, 4], [12, 13.5]]] })],
  flag: [
    part(blade([4.5, 1.5], [4.5, 23], 2, 0.12, 0.1)),
    part(poly([5.5, 3], [21, 4.5], [16, 9], [21, 13.5], [5.5, 14.5]), { cls: 'ic-cloth' }),
  ],
});
