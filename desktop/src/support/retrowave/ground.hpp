#pragma once
// The editor's ground under the retrowave skin (browser css/retrowave/backdrop.css): the night sky under its faint
// grid, and the .controls-wrapper — the header bar and the toolbar in one framed box, night at 85%, the controls in a
// night panel of their own (.controls). The two bars, transparent and padded by qss/retrowave/chrome.qss, draw no tube.
#include "faces.hpp"

#include <QPainter>
#include <QRect>
#include <QWidget>

#include <algorithm>
#include <functional>
#include <initializer_list>

class QPainter;
class QWidget;

namespace stencil::support {

  // `w`'s objectName is one of `names`.
  inline bool rwNamed(const QWidget* w, std::initializer_list<const char*> names) {
    const QString n = w->objectName();
    return std::any_of(names.begin(), names.end(), [&n](const char* x) { return n == QLatin1String(x); });
  }
  // The editor's ground: the inner QMainWindow, a plain widget (app/setup/WindowAssembly.cpp groundedEditor).
  bool isGround(const QWidget* w);
  // Where `child`'s light may fall in `host`: inside every scroller's viewport between them, as overflow clips a
  // box-shadow (user report: a control scrolled out of a list lit the footer); any other box lets it spill.
  QRect seenIn(const QWidget* child, const QWidget* host);

  // What `w` is under the skin: a tile, a field, a frame, a window, or nothing it lights (frames.cpp kindOf).
  // Lit only under the pointer (the project name's chips, a keyword chip): kept by its host, asked again as it paints.
  // `w`'s parts' outer light (tiles.css .oi-tab: the open one 12px and 28px of the neon in a thin core ring, a hovered
  // one 12px), `w` standing at `at` in the painter's widget; false when `w` hands none.
  bool paintPartLights(QPainter& p, const QWidget* w, const QPoint& at, const RetrowaveTokens& t);
  bool rwHasPartLights(const QWidget* w);
  // A frame's or window's 1.5px tube, its top edge in the deeper shade when the face has one.
  void rwStrokeTube(QPainter& p, const QRect& r, const RwFace& f);
  bool rwIsRowList(const QWidget* w);
  void paintRowLight(QPainter& p, const QWidget* w, const RetrowaveTokens& t);
  bool paintCardGlow(QPainter& p, const QWidget* w, const QRect& box, const RetrowaveTokens& t);
  void paintCrt(QPainter& p, const QWidget* w, const RetrowaveTokens& t);
  bool rwLitOnHover(const QWidget* w);
  RwKind rwKindOf(const QWidget* w);
  // The box a framed widget's tube runs round, in its own coordinates: the selection panel's title and card together
  // (the dock's stretch under them is bare page), any other widget its rect.
  QRect rwFrameBox(const QWidget* w);

  inline constexpr int RW_WRAP_GAP = 12;   // px under the box before the image line (.controls-wrapper margin-bottom)

  // The header bar or the toolbar, outside fullscreen (where each hangs over the canvas in its own tube).
  bool isWrapperPart(const QWidget* w);
  // The box in `ground`'s coordinates: the shown bars' union less the gap below; empty with neither shown.
  QRect wrapperBox(const QWidget* ground);
  // The box's light, its night, the controls' panel and its tube, lit as its bars are: `onOf(bar)` is a bar's --rw-on,
  // so a flicker on either dims the whole box.
  void paintWrapper(QPainter& p, const QWidget* ground, const RetrowaveTokens& t, const std::function<double(const QWidget*)>& onOf);
  // The night sky over `area`, its grid in the accent every 48 px, painted only within `clip`.
  void paintRetrowaveSky(QPainter& p, const QRect& area, const QRect& clip, const RetrowaveTokens& t);

}  // namespace stencil::support
