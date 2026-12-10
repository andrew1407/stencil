#pragma once
// The browser's .oi-tab strip (components.css). Everything is painted — the hover pill
// fade and the underline SLIDE are moves QSS cannot express on a QTabBar. Q_OBJECT-free.
#include "iconSet.hpp"
#include "modalReveal.hpp"   // support::motionReduced()
#include "ShimmerOverlay.hpp"   // the app-wide hover sweep, per tab
#include "../retrowave/tabs/partLights.hpp"

#include <QEasingCurve>
#include <QHash>
#include <QHoverEvent>
#include <QLayout>
#include <QPainter>
#include <QTabBar>
#include <QTabWidget>
#include <QVariantAnimation>

#include <algorithm>

namespace stencil::gui {

  class PaintedIconMotion;

  class UnderlineTabBar : public QTabBar, public support::RwLitParts {
   public:
    // Browser .oi-tab: padding 8px 16px, 14px glyphs (15 at Qt's optical size), 6px gap, 2px underline.
    static constexpr int PAD_X = 16;
    static constexpr int PAD_Y = 8;
    static constexpr int GLYPH = 15;
    static constexpr int GAP = 6;
    static constexpr int UNDERLINE = 2;
    static constexpr int HOVER_MS = 150;
    static constexpr int SLIDE_MS = 220;
    // Retrowave (tiles.css .oi-tabs / .oi-tab): each tab a 1.5px tube 8px apart, the row 10px over its rule, and room
    // above the tubes for the open one's light.
    static constexpr int RW_GAP = 8;
    static constexpr int RW_BELOW = 10;
    static constexpr int RW_TOP = 8;

    explicit UnderlineTabBar(QWidget* parent = nullptr);

    void setTabGlyph(int i, const QString& name);
    // Retrowave's open and hovered tabs, each one's tube box: their light is painted by the strip's host.
    QVector<support::RwPartLight> rwPartLights() const override;

    // The words' font: 13px at 500 (browser .oi-tab), or the skin's family, spacing and weight.
    QFont tabFont() const;

   protected:
    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override { return tabSizeHint(index); }

    void showEvent(QShowEvent* e) override;

    void resizeEvent(QResizeEvent* e) override;

    bool event(QEvent* e) override;

    void paintEvent(QPaintEvent*) override;

   private:

    void paintSkinTabs(QPainter& p);
    void paintAquaTabs(QPainter& p);
    void paintRetrowaveTabs(QPainter& p);
    QRect rwBox(int i) const;
    void relight();   // the host repaints the light round the strip

    static QColor mix(const QColor& a, const QColor& b, double u);
    // A greyed tab's words and glyph, no face behind them (browser .oi-tab:disabled: the muted text at
    // 40% over the ground), opaque so a glyph tints with it.
    static QColor greyed(const QColor& muted, const QColor& ground) { return mix(ground, muted, 0.4); }

    QRectF underlineRect(int i) const;

    void setHovered(int idx);

    void animateHover(int i, double to);

    QHash<int, QString> glyphs;
    QHash<int, double> hoverVal;
    QHash<int, QVariantAnimation*> hoverAnims;
    QVariantAnimation* slide = nullptr;
    ShimmerOverlay* sweep = nullptr;   // the hovered tab's glass sweep
    PaintedIconMotion* glyphMotion = nullptr;   // the hovered tab's glyph mimes, as a button's does
    QRectF underline;
    int hoverIdx = -1;
    int pointedIdx = -2;        // the tab under the pointer, greyed or not (-1 the slack, -2 none seen yet)
    bool pointedDead = false;   // …and whether it was greyed
  };

  // QTabWidget::setTabBar is protected: this installs the strip before any tab is added.
  struct UnderlineTabWidget : QTabWidget {
    explicit UnderlineTabWidget(QWidget* parent) : QTabWidget(parent) { setTabBar(new UnderlineTabBar(this)); }
    void setTabGlyph(int i, const QString& name) { static_cast<UnderlineTabBar*>(tabBar())->setTabGlyph(i, name); }
  };

}  // namespace stencil::gui

namespace stencil::support {

  // The height a tab page asks at `width`: its wrapped words measured there, else its size hint.
  inline int tabPageHeight(QWidget* page, int width) {
    const QLayout* l = page->layout();
    return l && l->hasHeightForWidth() && width > 0 ? l->totalHeightForWidth(width) : page->sizeHint().height();
  }

  // A QTabWidget is as tall as its TALLEST page: pinned to the page on show, a short tab carries no
  // empty rows.
  inline void hugTabPage(QTabWidget* tabs) {
    QWidget* page = tabs ? tabs->currentWidget() : nullptr;
    if (!page) return;
    int tallest = 0;   // QTabWidget::sizeHint() asks every page, not just the one on show
    for (int i = 0; i < tabs->count(); i++) tallest = std::max(tallest, tabs->widget(i)->sizeHint().height());
    const int chrome = tabs->sizeHint().height() - tallest;   // tab bar + pane frame
    const int width = page->isVisible() ? page->width() : 0;   // the stack's pages share one width
    tabs->setFixedHeight(chrome + tabPageHeight(page, width));
  }

}  // namespace stencil::support
