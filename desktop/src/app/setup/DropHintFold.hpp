#pragma once
// The drop hint's fold: shown only on an empty editor and only whole (at most two lines at its width), else its slot
// closes to nothing, gap and all, and the canvas grows into it. Browser twin: js/ui/canvas/dropHintFit.js and
// css/layout/canvas/frame.css .drop-hint (opacity 220ms, the box and its margin-top 300ms ease).

#include "vsync/FramePulse.hpp"

#include <QElapsedTimer>
#include <QObject>
#include <functional>

class QLabel;
class QWidget;

namespace stencil::gui {

  class DropHintFold : public QObject {
   public:
    static constexpr int MAX_LINES = 2;   // dropHintFit.js HINT_MAX_LINES

    // `hint` stands alone in `slot`; `text` is its words; `hasImage` says whether a picture is open.
    DropHintFold(QWidget* hint, QLabel* text, QWidget* slot, std::function<bool()> hasImage);
    void refresh();   // re-measures, then folds or unfolds toward what the editor and the width call for
    bool fits() const;   // the words take at most MAX_LINES lines at the slot's width

   protected:
    bool eventFilter(QObject* watched, QEvent* e) override;

   private:
    int textWidth() const;
    int naturalHeight() const;
    void step();
    void apply(double box, double fade);

    QWidget* hint;
    QLabel* text;
    QWidget* slot;
    std::function<bool()> hasImage;
    support::FrameTicker tick{this, [this] { step(); }};
    QElapsedTimer clock;
    int room = 0;        // px, the hint whole at the last width it fit
    bool want = true;
    bool wasOpen = false;   // whether a picture was open at the last refresh
    double box = 1, fade = 1;               // 0 folded … 1 whole
    double boxFrom = 1, fadeFrom = 1;       // where the running fold started
  };

}  // namespace stencil::gui
