#pragma once
// Where a pour's picture is taken and where it lands: a surface as the window shows it, a widget's global box and
// the middle of a window edge. Shared by the panel, bar and chat pours (DockChromePour.cpp, ChatDockHostPour.cpp).
#include <QPixmap>
#include <QRect>
#include <QWidget>

#include <algorithm>
#include <array>

namespace stencil::gui {

  // `surface` as the window shows it: its own grab() paints its palette's base, not the grey drawn behind it.
  inline QPixmap windowShot(QWidget& win, const QWidget* surface) {
    return win.grab(QRect(surface->mapTo(&win, QPoint(0, 0)), surface->size()));
  }
  // Where `w` stands (GLOBAL), shown or not: a hidden toggle is placed before it shows.
  inline QRect globalRectOf(const QWidget* w) {
    if (!w || w->width() <= 0 || !w->parentWidget()) return QRect();
    return QRect(w->parentWidget()->mapToGlobal(w->pos()), w->size());
  }
  // The four edges in one order, the key of the tables below; an unknown area reads as the right edge.
  inline constexpr std::array<Qt::DockWidgetArea, 4> EDGES{Qt::TopDockWidgetArea, Qt::BottomDockWidgetArea,
                                                           Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea};
  inline int edgeIndex(Qt::DockWidgetArea edge) {
    const auto it = std::find(EDGES.begin(), EDGES.end(), edge);
    return it == EDGES.end() ? 3 : static_cast<int>(it - EDGES.begin());
  }
  using EdgeMid = QPoint (*)(const QRect&);
  inline constexpr EdgeMid EDGE_MIDS[] = {[](const QRect& r) { return QPoint(r.center().x(), r.top()); },
                                          [](const QRect& r) { return QPoint(r.center().x(), r.bottom()); },
                                          [](const QRect& r) { return QPoint(r.left(), r.center().y()); },
                                          [](const QRect& r) { return QPoint(r.right(), r.center().y()); }};
  // A point at the middle of `edge` of `at` (GLOBAL), for a toggle folded out of sight.
  inline QRect edgePoint(const QRect& at, Qt::DockWidgetArea edge) {
    QRect p(0, 0, 24, 24);
    p.moveCenter(EDGE_MIDS[edgeIndex(edge)](at));
    return p;
  }
  // A 24×2 strip just past the edge at `v` along it, so the picture flows straight out through it, never up a corner.
  using EdgeStrip = QRect (*)(const QRect&, int);
  inline constexpr EdgeStrip EDGE_STRIPS[] = {[](const QRect& r, int v) { return QRect(v - 12, r.top() - 2, 24, 2); },
                                              [](const QRect& r, int v) { return QRect(v - 12, r.bottom() + 1, 24, 2); },
                                              [](const QRect& r, int v) { return QRect(r.left() - 2, v - 12, 2, 24); },
                                              [](const QRect& r, int v) { return QRect(r.right() + 1, v - 12, 2, 24); }};
  // That strip where `c` (GLOBAL) crosses `edge` of `at`: fullscreen's reveals pour from the pointer, the top strip at
  // its x and a side list at its y, kept 12 px in from the corners (browser fullscreen/panels.js edgeHome).
  inline QRect edgeStripAt(const QRect& at, Qt::DockWidgetArea edge, const QPoint& c) {
    const int k = edgeIndex(edge);
    const bool isAcross = k < 2;
    const int lo = isAcross ? at.left() + 12 : at.top() + 12, hi = isAcross ? at.right() - 12 : at.bottom() - 12;
    return EDGE_STRIPS[k](at, std::clamp(isAcross ? c.x() : c.y(), lo, std::max(lo, hi)));
  }

}  // namespace stencil::gui
