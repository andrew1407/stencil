#include "UnderlineTabBar.hpp"
#include "../skinPrefs.hpp"
#include "tipContent.hpp"
#include "iconMotionPainted.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../cssShadow/label.hpp"

namespace stencil::gui {

  UnderlineTabBar::UnderlineTabBar(QWidget* parent) : QTabBar(parent) {
    setDrawBase(false);
    setExpanding(false);
    setElideMode(Qt::ElideNone);
    setUsesScrollButtons(false);
    setFocusPolicy(Qt::NoFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);
    // Browser tabs are <button>s and wear the shared shimmer; here the sweep runs per
    // hovered TAB over the strip's own overlay (external-band mode).
    sweep = new ShimmerOverlay(this, nullptr, /*externalBands=*/true);
    glyphMotion = new PaintedIconMotion(this);
    slide = new QVariantAnimation(this);
    slide->setDuration(SLIDE_MS);
    slide->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { underline = v.toRectF(); update(); });
    QObject::connect(this, &QTabBar::currentChanged, this, [this](int idx) {
      relight();
      const QRectF to = underlineRect(idx);
      // First selection, a hidden bar, reduced motion: land.
      slide->stop();
      if (underline.isNull() || !isVisible() || support::motionReduced()) { underline = to; update(); return; }
      slide->setStartValue(underline);
      slide->setEndValue(to);
      slide->setDuration(support::motionMs(SLIDE_MS));
      slide->start();
    });
  }

  // Named, so every state repaints it in ITS colour (browser currentColor tinting).
  void UnderlineTabBar::setTabGlyph(int i, const QString& name) {
    glyphs.insert(i, name);
    update();
  }

  QSize UnderlineTabBar::tabSizeHint(int index) const {
    const QFontMetrics fm(tabFont());
    int w = PAD_X * 2 + fm.horizontalAdvance(tabText(index));
    if (!glyphs.value(index).isEmpty()) w += GLYPH + GAP;
    const int h = PAD_Y * 2 + std::max(fm.height(), int(GLYPH)) + UNDERLINE;
    if (support::skinLook().tabLook() == support::SkinLookStrategy::TabLook::NEON) return QSize(w + 3 + RW_GAP, h - UNDERLINE + 3 + RW_TOP + RW_BELOW + 1);
    return QSize(w, h);
  }

  void UnderlineTabBar::showEvent(QShowEvent* e) {
    QTabBar::showEvent(e);
    if (slide->state() != QAbstractAnimation::Running) underline = underlineRect(currentIndex());
  }

  void UnderlineTabBar::resizeEvent(QResizeEvent* e) {
    QTabBar::resizeEvent(e);
    if (slide->state() != QAbstractAnimation::Running) underline = underlineRect(currentIndex());
  }

  bool UnderlineTabBar::event(QEvent* e) {
    switch (e->type()) {
      case QEvent::HoverEnter: case QEvent::HoverMove:
        setHovered(tabAt(static_cast<QHoverEvent*>(e)->position().toPoint()));
        break;
      case QEvent::HoverLeave:
      case QEvent::Leave:   // also the one support::dropStaleHovers sends when the window slid away
        setHovered(-1);
        break;
      default: break;
    }
    return QTabBar::event(e);
  }

  void UnderlineTabBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    switch (support::skinLook().tabLook()) {
      case support::SkinLookStrategy::TabLook::BEVEL: return paintSkinTabs(p);
      case support::SkinLookStrategy::TabLook::GLASS: return paintAquaTabs(p);
      case support::SkinLookStrategy::TabLook::NEON: return paintRetrowaveTabs(p);
      case support::SkinLookStrategy::TabLook::UNDERLINE: break;
    }
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor muted = palette().color(QPalette::Mid);
    const QColor accent = palette().color(QPalette::Highlight);
    // Link carries the accent-2 hover shade (buildQPalette); the ink is the on-accent white.
    const QColor accent2 = palette().color(QPalette::Link);
    const auto ink = support::skinLook().tabInks();
    p.setFont(tabFont());
    for (int i = 0; i < count(); ++i) {
      const QRect r = tabRect(i);
      const double u = isTabEnabled(i) ? hoverVal.value(i, 0.0) : 0.0;
      if (ink && i == currentIndex()) {
        QLinearGradient wash(0, r.bottom() + 1, 0, r.top());
        wash.setColorAt(0, ink->wash), wash.setColorAt(1, Qt::transparent);
        p.fillRect(r, wash);
      }
      if (u > 0.001 && !ink) {
        QColor pill = accent2;
        pill.setAlphaF(u);
        p.setPen(Qt::NoPen);
        p.setBrush(pill);
        p.drawRoundedRect(QRectF(r), 4, 4);
      }
      const QColor rest = ink ? ink->idle : muted, chosen = ink ? ink->chosen : accent;
      const QColor base = !isTabEnabled(i) ? greyed(rest, palette().color(QPalette::Window)) : i == currentIndex() ? chosen : rest;
      const QColor c = mix(base, ink ? ink->hover : QColor(Qt::white), u);
      int x = r.x() + PAD_X;
      const int contentH = r.height() - UNDERLINE;
      const QString glyph = glyphs.value(i);
      if (!glyph.isEmpty()) {
        const int gy = r.y() + (contentH - GLYPH) / 2;
        // Cross-fade the two endpoint rasters (themedIcon caches each colour forever); a skin's own art keeps the
        // chosen tab's glyph in its words' colour as its On state (creed windows.css, user report).
        const QIcon::Mode mode = isTabEnabled(i) ? QIcon::Normal : QIcon::Disabled;
        p.drawPixmap(x, gy, glyphMotion->pixmap(i, glyph, base, GLYPH, mode, i == currentIndex() ? QIcon::On : QIcon::Off));
        if (u > 0.001) {
          p.setOpacity(u);
          p.drawPixmap(x, gy, glyphMotion->pixmap(i, glyph, ink ? ink->hoverGlyph : QColor(Qt::white), GLYPH));
          p.setOpacity(1.0);
        }
        x += GLYPH + GAP;
      }
      const QRect words(x, r.y(), r.right() - x + 1, contentH);
      if (const double lit = i == currentIndex() ? 1.0 : u; ink && lit > 0.001 && isTabEnabled(i) && !ink->litWords.isEmpty()) {
        p.setOpacity(lit);   // tiles.css .oi-tab:hover, .is-active: the words' own text-shadow, eased in with the hover
        support::drawTextShadow(p, words, Qt::AlignLeft | Qt::AlignVCenter, tabText(i), ink->litWords);
        p.setOpacity(1.0);
      }
      p.setPen(c);
      p.drawText(words, Qt::AlignLeft | Qt::AlignVCenter, tabText(i));
    }
    // Rounded tips: the browser's underline is a border-bottom on a 4px-radius button.
    const QRectF u = slide->state() == QAbstractAnimation::Running
                         ? underline
                         : underlineRect(currentIndex());
    if (!u.isNull()) {
      p.setPen(Qt::NoPen);
      p.setBrush(ink ? ink->line : accent);
      p.drawRoundedRect(u, ink ? 0 : 1, ink ? 0 : 1);
    }
  }

  QFont UnderlineTabBar::tabFont() const {
    QFont f = font();
    f.setPixelSize(13);            // browser .oi-tab: 13px, weight 500
    f.setWeight(QFont::Medium);
    if (const auto ink = support::skinLook().tabInks()) {
      if (!ink->families.isEmpty()) f.setFamilies(ink->families);
      if (ink->spacingEm > 0) f.setLetterSpacing(QFont::AbsoluteSpacing, 13 * ink->spacingEm);
      if (ink->weight > 0) f.setWeight(QFont::Weight(ink->weight));
    }
    return f;
  }

  QColor UnderlineTabBar::mix(const QColor& a, const QColor& b, double u) {
    const auto ch = [u](int x, int y) { return int(std::lround(x + (y - x) * u)); };
    return QColor(ch(a.red(), b.red()), ch(a.green(), b.green()), ch(a.blue(), b.blue()), ch(a.alpha(), b.alpha()));   // a skin's inks are translucent
  }

  // Browser border-bottom: the underline spans the WHOLE tab, padding included.
  QRectF UnderlineTabBar::underlineRect(int i) const {
    if (i < 0 || i >= count()) return QRectF();
    const QRect r = tabRect(i);
    return QRectF(r.x(), height() - UNDERLINE, r.width(), UNDERLINE);
  }

  // One eased clock per tab, towards hovered (1) or rest (0).
  // The tab's tip rides the strip's own, the one the app's tooltip reads; a greyed tab never lights.
  void UnderlineTabBar::setHovered(int idx) {
    const QString tip = idx >= 0 ? tabToolTip(idx) : QString();
    // Shown already: as given, or rendered rich from it (PLAIN_TIP_PROPERTY its plain source; never the slack's
    // ''). A tab's tip may change under a resting pointer, so this one is asked on every move.
    const bool tipShown = toolTip() == tip
        || (!tip.isEmpty() && !toolTip().isEmpty() && property(PLAIN_TIP_PROPERTY).toString() == tip);
    if (!tipShown) setToolTip(tip);
    const bool dead = idx >= 0 && !isTabEnabled(idx);
    if (idx == pointedIdx && dead == pointedDead) return;
    pointedIdx = idx;
    pointedDead = dead;
    glyphMotion->hover(idx, glyphs.value(idx), !dead);   // a greyed tab holds still
    // Browser .oi-tab: the hand over a tab only, never the bar's slack; not-allowed over a greyed one.
    if (dead) setCursor(Qt::ForbiddenCursor);
    else if (idx >= 0) setCursor(Qt::PointingHandCursor);
    else unsetCursor();
    const int lit = dead ? -1 : idx;
    if (lit == hoverIdx) return;
    animateHover(hoverIdx, 0.0);
    hoverIdx = lit;
    animateHover(hoverIdx, 1.0);
    if (lit >= 0 && support::skinTraits().hasTabSweep) sweep->sweepBand(tabRect(lit)); else sweep->cancel();   // no glass on a tube
  }

  void UnderlineTabBar::animateHover(int i, double to) {
    if (i < 0) return;
    if (support::motionReduced()) {
      hoverVal[i] = to;
      update();
      relight();
      return;
    }
    QVariantAnimation*& a = hoverAnims[i];
    if (!a) {
      a = new QVariantAnimation(this);
      a->setDuration(HOVER_MS);
      a->setEasingCurve(QEasingCurve::OutCubic);
      QObject::connect(a, &QVariantAnimation::valueChanged, this,
                       [this, i](const QVariant& v) {
                         hoverVal[i] = v.toDouble();
                         update();
                         relight();
                       });
    }
    a->stop();
    a->setStartValue(hoverVal.value(i, 0.0));
    a->setEndValue(to);
    a->setDuration(support::motionMs(HOVER_MS));
    a->start();
  }

}  // namespace stencil::gui
