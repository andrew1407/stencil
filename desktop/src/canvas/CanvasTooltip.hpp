#pragma once
#include "tooltip/tipTable.hpp"

#include <QDeadlineTimer>
#include <QFrame>
#include <QPoint>
#include <QString>

class QVariantAnimation;

// Floating, frameless tooltip shown over the canvas on hover. Port of browser/js/ui/tip/tooltip.js: it paints the
// browser's table (tooltip/tipTable.hpp) in the skin's look and places itself by the cursor, flipping to stay on
// screen. What to show (cursor coords / nearest point / a line's points) is HoverTip's, as tooltip.js applyHover.
namespace stencil::gui {

  class CanvasTooltip : public QFrame {
    Q_OBJECT
   public:
    explicit CanvasTooltip(QWidget* parent = nullptr);

    // Replace the table shown. No body rows -> dust/fade out and hide.
    void setTable(const TipTable& table);
    // The body rows `frame`'s header and hint leave room for on the screen under the pointer: a caller
    // with thousands of rows formats only these (setTable trims the same way).
    qsizetype rowsRoom(const TipTable& frame) const;
    // Re-read the skin's look (a theme or skin change) and repaint.
    void restyle();
    const TipTable& shownTable() const { return table; }
    const TipLayout& tableLayout() const { return lay; }
    const TipLook& tableLook() const { return look; }

    // Show near a global cursor position, flipping to stay on screen (port of
    // tooltip.js position(): offset +15, flip when overflowing, clamp to >= 10).
    void showAt(const QPoint& globalCursor);

    // The animated hide, in the current motion mode (browser tooltip.js hide()); idempotent. A bare
    // QWidget::hide() skips it, so every hover path that retires the tip calls this.
    void dismiss() { hideTip(); }

   protected:
    void paintEvent(QPaintEvent*) override;

   private:
    static int roomPx();   // the height a box may take on the screen under the pointer
    void relayout();
    // Fade/dust out then hide (idempotent). The way back in lives in showAt().
    void hideTip();
    // Fly the tip's own motes out of / back into the point it appeared at. Measured in the top-level
    // window's coords so escapeHost can carry the cloud past it. False -> the caller plain-fades.
    bool dust(bool shouldGather);

    TipTable table;
    TipLook look;
    TipLayout lay;
    QVariantAnimation* fade = nullptr;
    QPoint lastCursor;      // where the dust flies out of / back into
    bool closing = false;   // fade is mid fade-OUT; its finished handler should hide()
    QDeadlineTimer moveHold{0};   // moves are refused until its entrance lands where it aimed
  };

}
