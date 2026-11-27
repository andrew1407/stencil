#pragma once
// One row that forms out of, and falls into, a cloud of its own, sliding its own height open
// and shut. Desktop twin of browser/js/ui/motion/dust/row.js.
#include "../motion/DisintegrateOverlay.hpp"
#include "chipClocks.hpp"

#include <functional>

class QPixmap;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  inline constexpr int CHIP_CELL_PX = 2;

  // A cloud over `w`, raised in `host`'s coordinates so it survives the row moving under it.
  DisintegrateOverlay* chipCloud(QWidget* host, QWidget* w, const QPixmap& shot,
                                 DisintegrateOverlay::Sweep sweep);

  // Sliding / Transition fly no cloud: `shot` slides out of `w`'s left edge or grows from 0.78 over `host`,
  // veiling `w` until it lands; null in any other mode. Browser twin: row.js modeFlight.
  QWidget* modeFlight(QWidget* host, QWidget* w, const QPixmap& shot, bool show, int ms);

  // A picture's flight between `origin` (the control that loaded it) and `w` over `host`: poured or grown,
  // veiling `w` until it lands. Its length in ms, 0 in any other mode. Browser twin: openImage/previewGenie.js.
  int mediaFlight(QWidget* host, QWidget* w, const QPixmap& shot, bool show, QWidget* origin);

  // `row` eased between 0 and `full` px (-1 = its hint) on `anim` (made on first use, owned by `owner`), held `holdMs`
  // first (a pour leaving its slot open); `started` runs with the end state laid out, for the window to ease along.
  void slideRowHeight(QObject* owner, QWidget* row, QVariantAnimation*& anim, bool show, int full = -1, int holdMs = 0,
                      std::function<void()> started = {});
  // Set on a slide whose start was held: the window's ease began before it, so it keeps no pace with that.
  inline constexpr const char* SLIDE_HELD_PROPERTY = "stencilSlideHeld";

}  // namespace stencil::gui
