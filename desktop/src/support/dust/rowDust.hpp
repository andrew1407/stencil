#pragma once
// A row arriving and leaving on the keyword-chip recipe (chipDust.hpp): it forms out of, or falls
// into, its cloud while its height slides open or shut, and Sliding / Transition fly the row itself.
// Browser twins: motion/dust/row.js makeDustRow, motion/enterLeave.js leaveThenRemove.
#include "../easeWindowHeight.hpp"
#include "../control/reveal/controlMotion.hpp"   // a band control's showControl, beside its rows'

#include <functional>

class QObject;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  // showDustRow connects step, done and the mover's pace once, on a row's first slide: a later call's are not heard.
  struct RowDust {
    bool quiet = false;                          // straight into its state, nothing played
    std::function<bool()> stale;                 // a queued arrival the caller has moved past
    std::function<QVariantAnimation*()> mover;   // another clock that moves the row (the window's ease)
    std::function<void()> step;                  // each slide frame (showDustRow's own clock only)
    std::function<void()> done;                  // the slide's end, the row in its final state
    int flightMs = support::WINDOW_RESIZE_MS;    // Sliding / Transition
    int full = -1;                               // px the row is open; -1 = its size hint
    bool chip = false;                           // the keyword chip's fine cloud, not a Projects row's
    bool ownShot = false;                        // pictured as the row alone draws it (Open Image's crop rows)
    bool holdSlot = true;                        // a pour keeps the slot open until home; false folds beside an arrival
    double pace = 1.0;                           // > 1 quicker: the cloud, the held slot, an edge flight (not the height slide)
  };

  // On a leaving row: the ms its slot stays held before it folds (0 = folds at once).
  inline constexpr const char* ROW_HOLD_MS_PROPERTY = "stencilRowHoldMs";

  // `row` forms and slides open, or falls and slides shut, on `slide` (made on first use, owned by `owner`).
  void dustRow(QObject* owner, QWidget* row, QVariantAnimation*& slide, bool arriving, const RowDust& how = {});

  // The same on a clock of the row's own, heading only where it is not headed already, and quiet while
  // its parent is not on show (a window being built). True when the heading changed.
  bool showDustRow(QWidget* row, bool show, RowDust how = {});

  // Leaves as showDustRow does, then is deleted.
  void removeDustRow(QWidget* row, RowDust how = {});

}  // namespace stencil::gui
