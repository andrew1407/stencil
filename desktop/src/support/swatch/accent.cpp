#include "accent.hpp"

#include "../playstencil/inks.hpp"

#include <QIconEngine>
#include <QPainterPath>
#include <QPixmap>

namespace stencil::support {

  namespace {
    const QRectF CHIP(1, 1, 13, 13);
    const QRectF PS_CHIP(2.5, 1.5, 11, 11);   // playstencil's chip leaves room for its drop and rim

    void plainChip(QPainter& p, const QColor& color) {
      p.setPen(QPen(QColor(0, 0, 0, 70), 1));
      p.setBrush(color);
      p.drawRoundedRect(CHIP, 3, 3);
    }

    // --ps-swatch-drop 1px 2px 3px (deeper on the dark face, softer on the pale light one), the inset top gloss, and
    // lit: a 2px white rim, a grey edge on the pale light face, and the white halo.
    void playChip(QPainter& p, const QColor& color, bool lit) {
      const PsTokens& t = playStencilTokensNow();
      const double drop = t.dark ? 0.75 : t.pale ? 0.24 : 0.38;
      p.setPen(Qt::NoPen);
      for (int i = 3; i >= 1; --i) {
        p.setBrush(QColor(0, 0, 0, int(255 * drop / (i + 1))));
        p.drawRoundedRect(PS_CHIP.translated(0.8, 1.4).adjusted(-i * 0.4, -i * 0.4, i * 0.4, i * 0.4), 2 + i * 0.4, 2 + i * 0.4);
      }
      if (lit) {
        for (int i = 3; i >= 1; --i) {
          p.setBrush(QColor(255, 255, 255, 60));
          p.drawRoundedRect(PS_CHIP.adjusted(-1.5 - i * 0.5, -1.5 - i * 0.5, 1.5 + i * 0.5, 1.5 + i * 0.5), 3 + i * 0.5, 3 + i * 0.5);
        }
        if (t.pale && !t.dark) { p.setBrush(QColor(0, 0, 0, 56)); p.drawRoundedRect(PS_CHIP.adjusted(-2.5, -2.5, 2.5, 2.5), 4.5, 4.5); }
        p.setBrush(Qt::white);
        p.drawRoundedRect(PS_CHIP.adjusted(-2, -2, 2, 2), 4, 4);
      }
      p.setBrush(color);
      p.drawRoundedRect(PS_CHIP, 2, 2);
      p.setPen(QPen(QColor(255, 255, 255, 89), 1));
      p.drawLine(QPointF(PS_CHIP.left() + 2, PS_CHIP.top() + 0.5), QPointF(PS_CHIP.right() - 2, PS_CHIP.top() + 0.5));
    }

    class SwatchEngine : public QIconEngine {
     public:
      SwatchEngine(const QColor& color, SwatchMark mark, bool lit) : color(color), mark(std::move(mark)), lit(lit) {}
      void paint(QPainter* p, const QRect& rect, QIcon::Mode mode, QIcon::State) override {
        if (swatchesHidden()) return;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.topLeft());
        p->scale(rect.width() / 16.0, rect.height() / 16.0);
        if (skinTraits().hasShiningSwatch) {
          playChip(*p, color, lit || mode == QIcon::Selected);
          p->translate(PS_CHIP.center());   // the mark rides the smaller chip
          p->scale(PS_CHIP.width() / CHIP.width(), PS_CHIP.height() / CHIP.height());
          p->translate(-CHIP.center());
        } else {
          plainChip(*p, color);
        }
        if (mark) mark(*p);
        p->restore();
      }
      QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
        return scaledPixmap(size, mode, state, 1.0);
      }
      QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
        QPixmap pm(size * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
      }
      QIconEngine* clone() const override { return new SwatchEngine(color, mark, lit); }

     private:
      QColor color;
      SwatchMark mark;
      bool lit;
    };
  }  // namespace

  QIcon accentSwatchIcon(const QColor& color, SwatchMark mark, bool lit) {
    return QIcon(new SwatchEngine(color, std::move(mark), lit));
  }

}  // namespace stencil::support
