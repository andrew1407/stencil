#pragma once
// An accent list's rows as tiles of their own colour (browser css/feelstencil/windows.css .accent-dd-opt[data-row-ink]):
// under a skin with tile swatches the row under the pointer and the chosen one fill with the row's colour in its
// contrast ink, and no row carries a chip; every row under another skin is the list's own.
#include <QStyledItemDelegate>

namespace stencil::support {

  // A row's colour comes from its Qt::UserRole data: a preset key or a custom #hex.
  class AccentTileDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  };

  // The preset rows of the logo's accent popover (QPushButton#accentRow-<key>[lit]) in their own colour and ink.
  QString accentRowTileSheet();

}  // namespace stencil::support
