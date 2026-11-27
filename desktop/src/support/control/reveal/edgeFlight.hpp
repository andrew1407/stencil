// A list row's leave and arrival at its list's left edge: Sliding pours the row's picture into (or out of)
// a strip there along the genie's funnel, Transition slides it; the viewport clips both.
// Browser twin: js/ui/projects/list/rowMotion.js (leftHome, rowLeave, rowArrive).
#pragma once

#include <QPixmap>
#include <QRect>
#include <QWidget>

#include <functional>

namespace stencil::gui {

  // How long the picture flies, ms before the speed: Sliding's list pour, else the row clock; `pace` > 1 is quicker.
  int edgeFlightMs(double pace = 1.0);

  // A pour's picture of `w`: as its window paints it, on the window's own ground. Its own grab() filled the
  // palette's window colour, darker than a dialog's, and poured as a slab.
  QPixmap edgeShot(QWidget* w);

  // Rows leaving `w`'s window move what stands below them for `ms` (a pour, a held slot, its slide); a pour
  // arriving there waits them out, or it lands where its row stood before they moved it (user report).
  void noteLeaving(QWidget* w, int ms);
  // Runs `fn` once nothing is leaving `w`'s window, at once when nothing is; it gives up waiting after 2s.
  void whenSettled(QWidget* w, std::function<void()> fn);

  // `r` is `view`-local; `edge` is the side of `view` it pours through (a list row's left, a band control's right).
  // False, with nothing shown, outside Sliding and Transition.
  bool edgeAway(QWidget* view, const QPixmap& shot, const QRect& r, double pace = 1.0, Qt::Edge edge = Qt::LeftEdge);
  bool edgeIn(QWidget* view, const QPixmap& shot, const QRect& r, std::function<void()> landed, double pace = 1.0,
              Qt::Edge edge = Qt::LeftEdge);

}  // namespace stencil::gui
