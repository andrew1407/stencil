// UnderlineTabBar under the retrowave skin: tabs read as tabs, every usable one lit in the neon; under the pointer a
// softly glowing tube, the open one a rounded neon tube all round it, a tab that cannot be used faded, and the row's
// rule a faint tube. Browser twin: css/retrowave/tiles.css .oi-tabs / .oi-tab.
#include "../../control/UnderlineTabBar.hpp"
#include "../faces.hpp"
#include "../../skinPrefs.hpp"
#include "iconMotionPainted.hpp"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

namespace stencil::gui {

  namespace {
    using support::rwAlpha;
    using support::RwShadow;

    // A word's text-shadow: drawn in `glow`, blurred by `blur` (CSS px), under the word; kept, as a hover repaints it.
    void glowWord(QPainter& p, const QRectF& at, const QString& word, const QFont& f, const QColor& glow, double blur) {
      const qreal dpr = std::max<qreal>(1, p.device() ? p.device()->devicePixelRatio() : 1);
      const int pad = support::rwReach(blur);
      const auto ink = [&](QPainter& ip, const QColor& c) {
        ip.setFont(f);
        ip.setPen(c);
        ip.drawText(QRectF(pad, pad, at.width(), at.height()), Qt::AlignLeft | Qt::AlignVCenter, word);
      };
      const QPixmap lit = support::rwInkGlow(qHashMulti(2, word, f), at.size().toSize(), pad, dpr, {{blur, glow}}, ink);
      p.drawPixmap(at.topLeft() - QPointF(pad, pad), lit);
    }
  }  // namespace

  void UnderlineTabBar::paintRetrowaveTabs(QPainter& p) {
    const support::RetrowaveTokens& t = support::retrowaveTokensNow();
    const double k = t.glowBase;
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(rwAlpha(t.a, 0.35), 1));
    p.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));
    QFont f = tabFont();
    p.setFont(f);
    const QFontMetrics fm(f);
    for (int i = 0; i < count(); ++i) {
      const bool usable = isTabEnabled(i), open = usable && i == currentIndex();
      const double u = usable && !open ? hoverVal.value(i, 0.0) : 0.0;
      const QRect box = rwBox(i);
      QPainterPath tube;
      tube.addRoundedRect(QRectF(box).adjusted(0.75, 0.75, -0.75, -0.75), 10, 10);
      if (open) {   // the outer light is the host's (rwPartLights)
        p.fillPath(tube, support::rwMix(t.a, 0.16, t.tile));
        support::paintShadows(p, box, 10, {{12 * k, rwAlpha(t.a, 0.35), true}});
        p.setPen(QPen(rwAlpha(t.core, 0.6), 0.5));
        p.drawRoundedRect(QRectF(box).adjusted(-0.25, -0.25, 0.25, 0.25), 10.25, 10.25);
        p.setPen(QPen(t.a, 1.5));
        p.drawPath(tube);
      } else if (u > 0.001) {   // the hover at full strength under the fade: one kept light, not one per eased step
        p.setOpacity(u);
        p.fillPath(tube, rwAlpha(t.a, 0.1));
        support::paintShadows(p, box, 10, {{8 * k, rwAlpha(t.a, 0.2), true}});
        p.setPen(QPen(rwAlpha(t.a, 0.6), 1.5));
        p.drawPath(tube);
        p.setOpacity(1.0);
      }
      const QColor ink = !usable ? rwAlpha(t.muted, 0.45) : (open || u > 0.5) ? t.ink : t.a;
      const QString glyph = glyphs.value(i);
      const int lead = glyph.isEmpty() ? 0 : GLYPH + GAP;
      const qreal x = box.center().x() - (lead + fm.horizontalAdvance(tabText(i))) / 2.0;
      const QRectF word(x + lead, box.top(), box.right() - x - lead, box.height());
      if (usable && t.glowBase >= 1) glowWord(p, word, tabText(i), f, rwAlpha(t.a, open || u > 0.5 ? 1.0 : 0.7), open ? 12 : 6);
      if (!glyph.isEmpty()) {
        p.setOpacity(usable ? 1.0 : 0.5);
        p.drawPixmap(QPointF(x, box.center().y() - GLYPH / 2.0), glyphMotion->pixmap(i, glyph, open ? t.a : usable ? ink : t.muted, GLYPH));
        p.setOpacity(1.0);
      }
      p.setPen(ink);
      p.drawText(word, Qt::AlignLeft | Qt::AlignVCenter, tabText(i));
    }
  }

  QRect UnderlineTabBar::rwBox(int i) const {
    const QRect r = tabRect(i);
    return QRect(r.x(), r.y() + RW_TOP, r.width() - RW_GAP, r.height() - RW_TOP - RW_BELOW - 1);
  }

  QVector<support::RwPartLight> UnderlineTabBar::rwPartLights() const {
    QVector<support::RwPartLight> out;
    if (!support::isRetrowave()) return out;
    for (int i = 0; i < count(); ++i) {
      const bool open = isTabEnabled(i) && i == currentIndex();
      const double u = isTabEnabled(i) && !open ? hoverVal.value(i, 0.0) : 0.0;
      if (open || u > 0.001) out.push_back({rwBox(i), u, open});
    }
    return out;
  }

  void UnderlineTabBar::relight() {
    if (support::isRetrowave() && parentWidget()) parentWidget()->update(geometry().adjusted(-40, -40, 40, 40));
  }

}  // namespace stencil::gui
