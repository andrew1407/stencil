#include "litGlyphs.hpp"

#include "inks.hpp"

#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QStyleOptionButton>
#include <QStylePainter>

namespace stencil::support {

  namespace {
    // The glyph's light strokes take the ink; its dark halo stays out, or it inks into a gold blur round the glyph.
    QPixmap inked(const QPixmap& pm, const QColor& ink) {
      QImage im = pm.toImage().convertToFormat(QImage::Format_ARGB32);
      for (int y = 0; y < im.height(); ++y) {
        auto* row = reinterpret_cast<QRgb*>(im.scanLine(y));
        for (int x = 0; x < im.width(); ++x)
          row[x] = qRgba(ink.red(), ink.green(), ink.blue(), qAlpha(row[x]) * qGray(row[x]) / 255);
      }
      QPixmap out = QPixmap::fromImage(im);
      out.setDevicePixelRatio(pm.devicePixelRatio());
      return out;
    }
  }  // namespace

  // The skin's own hot art where the glyph has one (icons.cpp addCreedMarkupStates), else the glyph inked in the words' gold.
  bool paintLitButton(QPushButton* b) {
    if (!b->underMouse() || !b->isEnabled() || b->icon().isNull()) return false;
    const qreal dpr = b->devicePixelRatioF();
    const QPixmap rest = b->icon().pixmap(b->iconSize(), dpr, QIcon::Normal);
    const QPixmap hot = b->icon().pixmap(b->iconSize(), dpr, QIcon::Active);
    // A window's Close carries the label's white hot art (labelIcon); windows.css lights its glyph gold.
    const bool ownArt = b->objectName() != QLatin1String("modalClosePill") && hot.toImage() != rest.toImage();
    QStyleOptionButton opt;
    opt.initFrom(b);
    opt.features = b->isFlat() ? QStyleOptionButton::Flat : QStyleOptionButton::None;
    if (b->isDefault()) opt.features |= QStyleOptionButton::DefaultButton;
    if (b->autoDefault()) opt.features |= QStyleOptionButton::AutoDefaultButton;
    if (b->menu()) opt.features |= QStyleOptionButton::HasMenu;
    if (b->isDown()) opt.state |= QStyle::State_Sunken;
    if (b->isChecked()) opt.state |= QStyle::State_On;
    opt.text = b->text();
    opt.iconSize = b->iconSize();
    opt.icon = QIcon(ownArt ? hot : inked(rest, creedTokensNow().gold));
    QStylePainter p(b);
    p.drawControl(QStyle::CE_PushButton, opt);
    if (b->objectName() == QLatin1String("modalClosePill")) {
      // windows.css :hover's glow inside the lit rim: rgba(255, 236, 160) fading inward, a widget paints nothing outside itself.
      p.setRenderHint(QPainter::Antialiasing);
      p.setBrush(Qt::NoBrush);
      for (int i = 0; i < 3; ++i) {
        p.setPen(QPen(QColor(255, 236, 160, 56 - i * 16), 1));
        p.drawRoundedRect(QRectF(b->rect()).adjusted(2.5 + i, 2.5 + i, -2.5 - i, -2.5 - i), 4 - i * 0.8, 4 - i * 0.8);
      }
    }
    return true;
  }

}  // namespace stencil::support
