#pragma once
// The app style, wrapped so tooltips wake at the browser's pace (controlTooltip.js SHOW_DELAY_MS)
// whichever base style is installed — Fusion at boot, Windows under the webcore skin — and so a
// QMainWindow places its docks in one pass: the app slides them itself (app/chrome/windowMotion.hpp).
#include "../look/lookDress.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QApplication>
#include <QLatin1String>
#include <QMainWindow>
#include <QMenu>
#include <QProxyStyle>
#include <QStyleOption>
#include <QString>
#include <QStyleFactory>

namespace stencil::support {

  class SnappyTooltipStyle : public QProxyStyle {
   public:
    using QProxyStyle::QProxyStyle;
    int styleHint(StyleHint hint, const QStyleOption* opt = nullptr,
                  const QWidget* w = nullptr,
                  QStyleHintReturn* ret = nullptr) const override {
      if (hint == SH_ToolTip_WakeUpDelay) return 200;   // ms
      if (hint == SH_ToolTip_FallAsleepDelay) return 0;
      // Qt's own dock glide: a zero-length one per relayout still repainted every separator a beat late.
      if (hint == SH_Widget_Animation_Duration && w && qobject_cast<const QMainWindow*>(w->parentWidget())) return 0;
      return QProxyStyle::styleHint(hint, opt, w, ret);
    }
    // A menu draws the browser's 16px .ctx-icon but sizes its text column off a plain option (Qt adds 4): the browser's
    // 16 + 8px gap on every platform, where Fusion's dpi-scaled 16 left 20 on a Mac and 25 offscreen.
    int pixelMetric(PixelMetric m, const QStyleOption* opt = nullptr, const QWidget* w = nullptr) const override {
      if (m == PM_SmallIconSize && qobject_cast<const QMenu*>(w)) return qstyleoption_cast<const QStyleOptionMenuItem*>(opt) ? 16 : 20;
      // The floating chat is its sheets' card edge to edge (#chat-panel): no see-through frame of Qt's round it.
      if (m == PM_DockWidgetFrameWidth && w && w->objectName() == QLatin1String("llmChatDock")) return 0;
      return QProxyStyle::pixelMetric(m, opt, w);
    }
    // A session skin may draw a control's glyph for a state Qt does not know (SkinLookStrategy::drawItemPixmap).
    void drawItemPixmap(QPainter* p, const QRect& r, int align, const QPixmap& pm) const override {
      if (!skinLook().drawItemPixmap(p, r, align, pm)) QProxyStyle::drawItemPixmap(p, r, align, pm);
    }
  };

  // The factory key the look wears; a stylesheet hides the style behind its own private class.
  inline QString& installedStyleKey() { return lookSlot<BaseStyle>().name; }

  // False when the factory has no style of that key; the look keeps what it wears.
  inline bool installAppStyle(const char* key) {
    if (!QStyleFactory::keys().contains(QLatin1String(key), Qt::CaseInsensitive)) return false;
    detail::dressState().makeStyle = [](const QString& name) -> QStyle* {
      QStyle* base = QStyleFactory::create(name);
      return base ? new SnappyTooltipStyle(base) : nullptr;
    };
    installedStyleKey() = QLatin1String(key);
    dressStyles();
    return true;
  }

}  // namespace stencil::support
