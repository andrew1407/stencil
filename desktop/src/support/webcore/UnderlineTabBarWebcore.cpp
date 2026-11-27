// UnderlineTabBar under the webcore skin: a raised bevel per tab, open at the bottom, the picked one
// lighter and 2px taller. Browser twin: css/webcore .oi-tab.
#include "../control/UnderlineTabBar.hpp"
#include "../skinPrefs.hpp"
#include "iconMotionPainted.hpp"

namespace stencil::gui {

  void UnderlineTabBar::paintSkinTabs(QPainter& p) {
    const support::SkinBevel b = support::skinBevel();
    QFont f = tabFont();
    f.setPixelSize(12);
    for (int i = 0; i < count(); ++i) {
      const bool on = i == currentIndex();
      f.setBold(on);   // only the picked tab is bold (browser css/webcore .oi-tab.is-active)
      p.setFont(f);
      const QRect r = tabRect(i).adjusted(0, on ? 0 : 2, -2, 0);
      const QColor ink = isTabEnabled(i) ? b.ink : greyed(b.ink, b.face);
      if (isTabEnabled(i)) {   // a greyed tab is its words alone: no raised face behind them
        p.fillRect(r, on ? b.light : b.face);
        p.fillRect(QRect(r.left(), r.top(), r.width(), 2), b.hilight);
        p.fillRect(QRect(r.left(), r.top(), 2, r.height()), b.hilight);
        p.fillRect(QRect(r.right() - 1, r.top(), 2, r.height()), b.dark);
      }
      int x = r.x() + PAD_X;
      if (!glyphs.value(i).isEmpty()) {
        p.drawPixmap(x, r.y() + (r.height() - GLYPH) / 2, glyphMotion->pixmap(i, glyphs.value(i), ink, GLYPH));
        x += GLYPH + GAP;
      }
      p.setPen(ink);
      p.drawText(QRect(x, r.y(), r.right() - x, r.height()), Qt::AlignLeft | Qt::AlignVCenter, tabText(i));
    }
    p.fillRect(QRect(0, height() - 1, width(), 1), b.shadow);
  }

}  // namespace stencil::gui
