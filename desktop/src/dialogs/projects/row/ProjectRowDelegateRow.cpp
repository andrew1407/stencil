#include "ProjectRowDelegate.hpp"

#include "../../../support/skinPrefs.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"

#include <QApplication>
#include <QFontMetrics>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <algorithm>

namespace stencil::gui {

  namespace {
    // Stacked column (browser row layout): name / meta / origin, from `colLeft`, `colWidth` wide. Answers the name's rect.
    QRect paintRowText(QPainter* p, const QStyleOptionViewItem& o, const QModelIndex& idx, const RowLook& look,
                       int colLeft, int colWidth) {
      const QRect rect = o.rect;
      const bool temp = look.temp, skin = look.skin;
      const QString name = idx.data(Qt::UserRole + 3).toString();
      const QString nameStr = name.isEmpty() ? o.text : name;
      QString meta = idx.data(META_ROLE).toString();
      const QColor def = o.palette.color(QPalette::Text);
      QColor nameCol = idx.data(Qt::UserRole + 4).value<QColor>();
      // A skin's unset name is its ink (browser --project-name-fg), the plain grey only outside one.
      if (!nameCol.isValid() || skin || (support::skin() != support::Skin::DEFAULT && nameCol == UNSET_NAME_GREY)) nameCol = def;
      // Browser .project-name / .project-sub sizes (14 / 12 px), not the app font.
      QFont nameF(o.font);
      nameF.setBold(true);
      nameF.setPixelSize(14);
      QFont metaF(o.font);
      metaF.setPixelSize(12);
      const QFontMetrics nfm(nameF), mfm(metaF);
      // More air under the name: the inline editor otherwise sat on the "Created …" line.
      constexpr int LINE_GAP = 6;
      // Centred on the lines this row actually draws — the temporary row has no origin line.
      int totalH = nfm.height();
      if (!meta.isEmpty()) totalH += LINE_GAP + mfm.height();
      if (!temp) totalH += LINE_GAP + mfm.height();
      int y = rect.top() + (rect.height() - totalH) / 2;
      p->save();
      p->setFont(nameF);
      p->setPen(nameCol);
      p->drawText(QRect(colLeft, y, colWidth, nfm.height()),
                  Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                  nfm.elidedText(nameStr, Qt::ElideRight, colWidth));
      const int nameW = std::min(nfm.horizontalAdvance(nameStr), colWidth);
      const QRect nameRect(colLeft, y, nameW, nfm.height());
      y += nfm.height() + LINE_GAP;
      if (!meta.isEmpty()) {
        p->setFont(metaF);
        p->setPen(o.palette.color(QPalette::PlaceholderText));
        p->drawText(QRect(colLeft, y, colWidth, mfm.height()),
                    Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                    mfm.elidedText(meta, Qt::ElideRight, colWidth));
        y += mfm.height() + LINE_GAP;
      }
      // The temporary row has no origin line, and no "⋯" either.
      if (!temp) paintRowOrigin(p, look, idx.data(Qt::UserRole + 1).toString(), metaF, QRect(colLeft, y, colWidth, mfm.height()), def);
      p->restore();
      return nameRect;
    }
  }  // namespace

  void ProjectRowDelegate::paintRow(QPainter* p, const QStyleOptionViewItem& opt,
                                    const QModelIndex& idx) const {
    const QStyleOptionViewItem& o = opt;
    const bool realRow = !idx.data(Qt::UserRole).isNull();
    const bool temp = idx.data(TEMP_ROLE).toBool();
    QStyle* st = o.widget ? o.widget->style() : QApplication::style();
    if (!realRow && !temp) {
      QStyledItemDelegate::paint(p, o, idx);
      return;
    }
    // State_Selected is cleared: the style repaints a selected item's ICON in QIcon::Selected mode
    // (blended with the highlight), which washed a white thumbnail lilac. The fill is already transparent.
    QStyleOptionViewItem bg(o);
    bg.text.clear();
    bg.state &= ~QStyle::State_Selected;
    st->drawControl(QStyle::CE_ItemViewItem, &bg, p, o.widget);

    const RowLook look{!idx.data(Qt::UserRole + 1).toString().isEmpty(), idx.data(Qt::UserRole + 6).toBool(),
                       idx.data(ACTIVE_ROLE).toBool(), temp, support::skinTraits().hasBevelChrome,
                       idx.data(PAIRED_ROLE).toString(),
                       // Highlight = accent, Link = the accent-2 shade (--text-key) — theme.cpp buildQPalette.
                       o.palette.color(QPalette::Highlight)};
    paintRowBorder(p, opt.rect, o.palette, look);

    // Stacked column (browser row layout): name / meta / origin.
    const QRect base = st->subElementRect(QStyle::SE_ItemViewItemText, &o, o.widget);
    const int colLeft = base.left() + THUMB_TEXT_GAP;
    const int colWidth = kebabZone(opt.rect).left() - 8 - colLeft;
    if (colWidth > 20) {
      const QRect nameRect = paintRowText(p, o, idx, look, colLeft, colWidth);
      nameRects[idx.row()] = nameRect;
      if (temp) return;
    }

    // Browser "…" more-actions button: reacts to ITS OWN hover only, then a band of glass sweeps across it.
    paintProjectKebab(p, kebabChip(opt.rect), idx.row() == kebabRow, look.skin, look.accent, o.palette.color(QPalette::Text));
  }

}  // namespace stencil::gui
