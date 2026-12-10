#include "tileRows.hpp"

#include "../skin/SkinLookStrategy.hpp"
#include "../theme/theme.hpp"
#include "../feelstencil/inks.hpp"

#include <QApplication>
#include <QPainter>
#include <QWidget>

namespace stencil::support {

  namespace {
    QColor rowColor(const QModelIndex& index) {
      const QString key = index.data(Qt::UserRole).toString();
      return key.startsWith(QLatin1Char('#')) ? QColor(key) : stencil::gui::accentPrimary(key);
    }
  }  // namespace

  void AccentTileDelegate::paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const bool lit = option.state & (QStyle::State_Selected | QStyle::State_MouseOver);
    const QColor hue = rowColor(index);
    if (!skinTraits().hasTileSwatch) {
      QStyledItemDelegate::paint(p, option, index);
      return;
    }
    if (!lit || !hue.isValid()) {   // a resting row: its words alone, no chip nor its slot
      QStyleOptionViewItem bare(option);
      initStyleOption(&bare, index);
      bare.features &= ~QStyleOptionViewItem::HasDecoration;
      bare.icon = QIcon();
      bare.decorationSize = QSize(0, 0);
      const QWidget* w = bare.widget;
      (w ? w->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &bare, p, w);
      return;
    }
    if (option.state & QStyle::State_MouseOver) {   // in focus: the shine in its far corner, clear of the words
      QLinearGradient g(QPointF(option.rect.topRight()), QPointF(option.rect.bottomLeft()));
      g.setColorAt(0, flShine(hue));
      g.setColorAt(0.32, hue);
      p->fillRect(option.rect, g);
    } else {
      p->fillRect(option.rect, hue);
    }
    p->setPen(QColor(0, 0, 0, 56));   // windows.css outline: 1px solid rgba(0, 0, 0, .22)
    p->drawRect(QRectF(option.rect).adjusted(0.5, 0.5, -0.5, -0.5));
    QStyleOptionViewItem plain(option);
    initStyleOption(&plain, index);
    plain.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus);
    plain.features &= ~QStyleOptionViewItem::HasDecoration;
    plain.icon = QIcon();
    plain.decorationSize = QSize(0, 0);
    QStyle* style = plain.widget ? plain.widget->style() : QApplication::style();
    const QRect text = style->subElementRect(QStyle::SE_ItemViewItemText, &plain, plain.widget);
    p->setPen(stencil::gui::onAccentInk(hue));
    p->setFont(plain.font);
    p->drawText(text, int(plain.displayAlignment), plain.fontMetrics.elidedText(plain.text, Qt::ElideRight, text.width()));
  }

  QString accentRowTileSheet() {
    QString sheet;
    for (const stencil::gui::AccentPreset& a : stencil::gui::accentPresets()) {
      const QColor hue(a.hex);
      sheet += QStringLiteral("QDialog#accentPopover QPushButton#accentRow-%1[lit=\"true\"] { background: qlineargradient(x1:1, y1:0, "
                              "x2:0, y2:1, stop:0 %4, stop:0.32 %2, stop:1 %2); color: %3; border-color: rgba(0, 0, 0, 0.22); border-left-color: %2; }\n")
                   .arg(a.key, hue.name(), stencil::gui::onAccentInk(hue).name(), flShine(hue).name());
    }
    return sheet;
  }

}  // namespace stencil::support
