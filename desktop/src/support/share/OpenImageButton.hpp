#pragma once
#include <QToolButton>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QIcon>
#include <QFontMetrics>
#include <QPainter>
#include <QPixmap>

#include "../skin/SkinLookStrategy.hpp"

// The empty-state "Open Image" button (browser #load-image-btn), painting icon + label
// itself: the stock ToolButtonTextBesideIcon slot cramped the glyph. Q_OBJECT-free.
namespace stencil::gui {

  class OpenImageButton : public QToolButton {
   public:
    explicit OpenImageButton(QWidget* parent = nullptr) : QToolButton(parent) {}

    QSize sizeHint() const override {
      const QFontMetrics fm(font());
      const int iw = iconSize().width();
      const int tw = fm.horizontalAdvance(text());
      return QSize(PAD_X * 2 + iw + GAP + tw,
                   qMax(iconSize().height(), fm.height()) + PAD_Y * 2);
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void paintEvent(QPaintEvent*) override {
      QStyleOptionToolButton opt;
      initStyleOption(&opt);
      QStylePainter sp(this);
      // Label stripped so the base does not lay the icon+text out with its own spacing.
      QStyleOptionToolButton bg = opt;
      bg.text.clear();
      bg.icon = QIcon();
      bg.iconSize = QSize(0, 0);
      sp.drawComplexControl(QStyle::CC_ToolButton, bg);

      const QFontMetrics fm(font());
      const int iw = iconSize().width(), ih = iconSize().height();
      const int tw = fm.horizontalAdvance(text());
      const qreal groupW = iw + GAP + tw;
      const qreal x0 = (width() - groupW) / 2.0;   // icon + label centred as ONE group
      const qreal cy = height() / 2.0;
      const QRect iconRect(qRound(x0), qRound(cy - ih / 2.0), iw, ih);
      const QIcon::Mode mode = !isEnabled() ? QIcon::Disabled
                             : (opt.state & QStyle::State_MouseOver ? QIcon::Active : QIcon::Normal);
      const QColor hot = support::skinLook().hotControlGlyph();
      if (hot.isValid() && mode != QIcon::Disabled) {   // tiles.css: the glyph in the label's ink, the skin's gold hovered
        QPixmap pm = icon().pixmap(iconSize(), devicePixelRatioF());
        QPainter tint(&pm);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(QRect(QPoint(), pm.size()), mode == QIcon::Active ? hot : opt.palette.buttonText().color());
        tint.end();
        sp.drawPixmap(iconRect, pm);
      } else {
        icon().paint(&sp, iconRect, Qt::AlignCenter, mode, QIcon::Off);
      }
      // Always accent-filled: `QToolButton[toolFill="accent"] { color: … }` put the ink in the palette.
      sp.setPen(opt.palette.buttonText().color());
      sp.setFont(font());
      sp.drawText(QRectF(x0 + iw + GAP, 0, tw, height()),
                  Qt::AlignLeft | Qt::AlignVCenter, text());
    }

   private:
    // The browser's #load-image-btn padding, 12px / 8px (css/layout/icons.css).
    static constexpr int PAD_X = 12;
    static constexpr int PAD_Y = 8;
    static constexpr int GAP = 11;    // icon → label (stock reserve was ~4px; +7, as asked)
  };

}  // namespace stencil::gui
