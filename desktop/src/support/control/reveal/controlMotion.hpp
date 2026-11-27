#pragma once
// A control that keeps its room (a pairing window band's Disconnect) coming and going on the motion mode: it forms
// out of or crumbles into its cloud; Sliding pours it through its view's right edge, the side it stands on, and
// Transition slides it from there. Browser twin: js/ui/pair/motion.js showControl.
class QPixmap;
class QRect;
class QWidget;

namespace stencil::gui {

  class DisintegrateOverlay;

  // A dust row's cloud (support/dust/rowDust.hpp) over `host` at `at`, host-local; `pace` > 1 is quicker.
  DisintegrateOverlay* rowDustCloud(QWidget* host, const QPixmap& shot, const QRect& at, bool gather, double pace = 1.0);

  // Shown or hidden with its room kept; `animate` false, or a view not on show, snaps. False when already so.
  // `view` is what it pours through and its cloud stays inside: null = its window, which a popover is not.
  bool showControl(QWidget* control, bool show, bool animate = true, QWidget* view = nullptr);

}  // namespace stencil::gui
