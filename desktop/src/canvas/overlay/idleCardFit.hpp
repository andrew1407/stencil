#pragma once
// How much of the "＋ Blank image" card a view of `shown` size takes: whole, its words alone, or none — never a
// squeezed or clipped one. Browser twin: css/components/blankImage.css, its two @container steps.
#include <QSizeF>
#include <QtGlobal>

namespace stencil::gui {

  enum class IdleCardStage { WHOLE, COMPACT, NONE };

  struct IdleCardFit {
    IdleCardStage stage;
    int iconPx;          // 0 = no picture over the words
    qreal gap, padX, padY;
  };

  // Past 176×125 the whole card (~144×93) keeps 16px clear; past 140×52 the compact one (~120×34) keeps 8px.
  inline constexpr qreal IDLE_WHOLE_MIN_W = 176, IDLE_WHOLE_MIN_H = 125;
  inline constexpr qreal IDLE_COMPACT_MIN_W = 140, IDLE_COMPACT_MIN_H = 52;

  inline IdleCardFit idleCardFit(const QSizeF& shown) {
    if (shown.width() > IDLE_WHOLE_MIN_W && shown.height() > IDLE_WHOLE_MIN_H) return {IdleCardStage::WHOLE, 32, 6, 26, 16};
    if (shown.width() > IDLE_COMPACT_MIN_W && shown.height() > IDLE_COMPACT_MIN_H) return {IdleCardStage::COMPACT, 0, 0, 14, 6};
    return {IdleCardStage::NONE, 0, 0, 0, 0};
  }

}  // namespace stencil::gui
