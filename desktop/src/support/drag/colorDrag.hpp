#pragma once
// Dragging one colour swatch onto another copies its colour: past the press slop a chip of the colour
// rides beside the pointer, every swatch it can land on glows (the one under it brighter), and the one
// it is released on takes it through its own pick path. Browser twin: browser/js/ui/drag/colorDrag.js
// over colorDragSwatches.js.
#include <QColor>
#include <functional>
#include <utility>

class QAbstractButton;
class QTableWidget;
class QWidget;

namespace stencil::support {

  // Set true on a control painted out but keeping its slot (the browser's `visibility: hidden`):
  // no drop lands on what the user cannot see.
  inline constexpr char PAINTED_OUT_PROPERTY[] = "stencilPaintedOut";

  struct ColorSwatch {
    ColorSwatch() = default;
    ColorSwatch(std::function<QColor()> reader, std::function<void(const QColor&)> applier,
                bool withAlpha = false, std::function<bool()> isEnabled = {})
        : read(std::move(reader)), apply(std::move(applier)), alpha(withAlpha), enabled(std::move(isEnabled)) {}

    std::function<QColor()> read;               // the colour it shows; invalid when it has none
    std::function<void(const QColor&)> apply;   // its own pick path, as a picked colour lands
    bool alpha = false;                         // carries an alpha byte (a well with its opacity box)
    std::function<bool()> enabled;              // empty: always
    // Hovered by a dragged colour: it shows `preview`'s colour as a drop would land it, the picture too
    // where it changes the picture; `unpreview` takes that back exactly. Empty: the swatch only glows.
    std::function<void(const QColor&)> preview;
    std::function<void()> unpreview;
  };

  // What `target` takes from `source`: its RGBA when both carry alpha, else its RGB over the target's
  // own alpha; invalid when the source shows none (alpha 0 shows none), even where the target already shows it.
  QColor colorToApply(const ColorSwatch& source, const ColorSwatch& target);

  // A whole area a chip's colour lands on besides the swatches (the toolbar's line colour onto every line):
  // lit at the start only while `wanted` holds; over it `show` previews and `hide` takes that back exactly,
  // and released there `apply` runs once. No `area`: no such target.
  struct ColorArea {
    std::function<QWidget*()> area;
    std::function<bool()> wanted;
    std::function<void()> show, hide, apply;
  };

  // A target any dragged colour lands on besides the swatches (the Lines table's "Line" title): lit at a
  // drag's start while `wanted` holds for the colour; over it `show` previews, `hide` takes that back exactly.
  struct ColorZone {
    std::function<bool(const QColor&)> wanted;
    std::function<void(const QColor&)> show;
    std::function<void()> hide;
    std::function<void(const QColor&)> apply;
  };
  void installColorZone(QWidget* zone, ColorZone z);

  void installColorDrag(QAbstractButton* chip, ColorSwatch swatch, ColorArea area = {});
  // Told of every colour drag's life (browser html.color-dragging): `on(true)` as it lifts, before its targets are
  // read, `on(false)` as it ends however it ends; dropped with `owner`.
  void watchColorDrags(QObject* owner, std::function<void(bool)> on);
  // A chip installed elsewhere gains its hover preview or its extra area later, from the owner that has them.
  void setColorPreview(QWidget* chip, std::function<void(const QColor&)> preview, std::function<void()> unpreview);
  void setColorArea(QWidget* chip, ColorArea area);
  // A table whose cells hold swatches: `at` answers a cell's (no `read` where it holds none), and
  // the cell's own widget is what glows; `areaAt` is the extra area of a drag from that cell.
  void installColorDragCells(QTableWidget* table, std::function<ColorSwatch(int row, int column)> at,
                             std::function<ColorArea(int row, int column)> areaAt = {});

}  // namespace stencil::support
