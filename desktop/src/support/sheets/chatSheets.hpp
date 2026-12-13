#pragma once
// The chat surfaces' per-widget style sheets (dock, compact composer, cards, toasts), built from
// the live palette. Browser twin: browser/css/components/chat/panel.css.
#include <QColor>
#include <QString>

#include "../theme/theme.hpp"   // Palette
#include "../skin/skinSheet.hpp"
#include "solidBorders.hpp"   // solidSheet, which every per-widget sheet goes through

namespace stencil::support {

  // The dock's own chrome under the stock skin (a skin brings qss/webcore/chat.qss instead).
  QString chatDockSheet(const gui::Palette& pal);
  // Keyed on the whole sheet: a card's own local QSS shifts its wrapped label's height.
  QString chatCardStyleSheet(const gui::Palette& pal, bool swapped);
  QString chatMenuPanelSheet();
  QString chatDropCueSheet(const QColor& accent, const QColor& fill);
  QString chatDropCueTextSheet(const QColor& accent);
  QString chatHeaderTitleSheet(const QColor& text);
  QString chatJumpButtonSheet(const gui::Palette& pal);
  QString chatStatusDotSheet(const QString& color);
  QString chatSuggestChipSheet(const gui::Palette& pal);
  QString chatThumbPreviewSheet(const gui::Palette& pal);
  inline QString thumbPreviewRules(const QColor& ground, const QColor& rule, const QColor& caption, int radius) {
    return QStringLiteral("#chatThumbPreviewCard{background:%1;border:1px solid %2;border-radius:%4px;}"
                          "QLabel#chatThumbPreviewCap{color:%3;font-size:12px;background:transparent;}")
        .arg(skinRgba(ground), skinRgba(rule), skinRgba(caption)).arg(radius);
  }
  // A queued attachment's chip: its ground, rule and ink, and its thumbnail's rule (invalid = the chip's).
  inline QString attachChipRules(const QColor& ground, const QColor& rule, const QColor& ink, const QColor& thumbRule) {
    return QStringLiteral("#chatAttachChip{background:%1;border:1px solid %2;border-radius:12px;}"
                          "#chatAttachChip QLabel{color:%3;font-size:12px;background:transparent;}"
                          "QLabel#chatAttachThumb{border:1px solid %4;border-radius:6px;}"
                          "QToolButton#chatAttachRemove{padding:0;}")
        .arg(skinRgba(ground), skinRgba(rule), skinRgba(ink), skinRgba(thumbRule.isValid() ? thumbRule : rule));
  }
  QString chatAttachChipSheet(const gui::Palette& pal);
  // `restOpacity` 0..1, baked into the resting chip and border.
  QString chatRowMenuButtonSheet(const QColor& chip, const QColor& border, double restOpacity);
  QString chatPlacementActiveSheet(const QColor& chip);
  QString chatToastSheet(const QString& edge);

}  // namespace stencil::support
