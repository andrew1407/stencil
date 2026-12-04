# Chat dock-zone corpus

Pins which edge a dragged chat docks to, for the browser (`browser/js/ui/chat/geometry.js`
`dockZoneFor`) and the desktop (`desktop/src/app/meta/dockZoneRule.hpp`).

`dockZones.json` — `band` (px from each edge of the `area`), `area` `{ w, h }`, and `cases`
`{ name, window, cursor, zone }`:

- The zones are full-length bands `band` px deep along each edge of the area, edges included.
- `window` — the dragged chat's rect `{ x, y, w, h }` in area coordinates; `null` is a drag with
  no window (the toolbar icon's), which arms by the cursor point alone.
- `zone` — `left`, `right`, `top`, `bottom`, or `null` for none. Every band the window or the
  cursor overlaps is armed; of those, the one nearest the `cursor` (0 inside it) wins, then the
  cursor's nearer edge, then the order left, right, top, bottom.
