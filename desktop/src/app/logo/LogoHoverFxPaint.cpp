#include "LogoHoverFx.hpp"
#include "../../support/LruCache.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/retrowave/glow.hpp"
#include "../../support/retrowave/tokens.hpp"
#include "../../support/vice/inks.hpp"

#include <QPainter>
#include <QRadialGradient>
#include <QToolButton>
#include <QVariantAnimation>
#include <cmath>

namespace stencil::gui {

  namespace {
    bool neonSkin() { return support::skinTraits().hasLitMark; }
    bool easedMark() { return neonSkin() || support::skinTraits().markBreathMs > 0; }   // its hover eased in, not snapped

    // The mark's silhouette in one colour: the source of logoHover.css's still drop-shadow.
    QPixmap tinted(const QPixmap& pm, const QColor& c) {
      QPixmap out(pm.size());
      out.setDevicePixelRatio(pm.devicePixelRatio());
      out.fill(Qt::transparent);
      QPainter p(&out);
      p.drawPixmap(0, 0, pm);
      p.setCompositionMode(QPainter::CompositionMode_SourceIn);
      p.fillRect(out.rect(), c);
      return out;
    }

    // drop-shadow(0 0 4px accent 70%): the silhouette stamped on rings out to 4px, fading outward.
    void paintEdgeGlow(QPainter& p, const QPixmap& pm, const QRectF& at, const QColor& accent) {
      const QPixmap ink = tinted(pm, accent);
      constexpr int STEPS = 16;
      for (const auto& [radius, alpha] : {std::pair{1.0, 0.16}, {2.2, 0.1}, {3.4, 0.06}, {4.6, 0.035}}) {
        p.setOpacity(alpha);
        for (int i = 0; i < STEPS; ++i) {
          const qreal a = 2.0 * M_PI * i / STEPS;
          p.drawPixmap(at.translated(radius * std::cos(a), radius * std::sin(a)), ink, QRectF(ink.rect()));
        }
      }
      p.setOpacity(1.0);
    }

    // backdrop.css's hovered mark: drop-shadow(0 0 2px core), then 7px and 16px of the neon, each round the last. Drawn
    // once fully lit at `full` size; `rise` (0–1, its 0.2s transition) lays it at that strength, grown to `at`.
    void paintNeonGlow(QPainter& p, const QPixmap& pm, const QRectF& at, const QSizeF& full, const support::RetrowaveTokens& t,
                       double rise) {
      static gui::LruCache<size_t, QImage> kept(4);
      const qreal dpr = pm.devicePixelRatio(), k = full.width() / (pm.width() / dpr);
      const int pad = support::rwReach(32);   // a drop-shadow's length is its sigma, a box-shadow's twice it
      const size_t id = qHashMulti(0, pm.cacheKey(), full.width(), dpr, t.a.rgba(), t.core.rgba());
      const QImage* glow = kept.find(id);
      if (!glow) {
        QImage lit((pm.size() / dpr * k + QSize(2 * pad, 2 * pad)) * dpr, QImage::Format_ARGB32_Premultiplied);
        lit.fill(Qt::transparent);
        {
          QPainter lp(&lit);
          lp.setRenderHint(QPainter::SmoothPixmapTransform);
          lp.drawPixmap(QRectF(QPointF(pad, pad) * dpr, QSizeF(pm.size()) * k), pm, QRectF(pm.rect()));
        }
        for (const auto& [blur, color] : {std::pair{2.0, t.core}, {7.0, t.a}, {16.0, t.a}}) {
          QImage shade = lit;
          QPainter sp(&shade);
          sp.setCompositionMode(QPainter::CompositionMode_SourceIn);
          sp.fillRect(shade.rect(), color);
          sp.end();
          support::rwBlur(shade, blur * dpr);
          QPainter(&shade).drawImage(0, 0, lit);   // the shadow is under what it rings
          lit = shade;
        }
        lit.setDevicePixelRatio(dpr);
        glow = &kept.insert(id, lit);
      }
      if (rise >= 1) { p.drawImage(at.topLeft() - QPointF(pad, pad), *glow); return; }
      const qreal s = at.width() / full.width();
      p.save();
      p.setOpacity(rise);
      p.drawImage(QRectF(at.topLeft() - QPointF(pad, pad) * s, QSizeF(glow->size()) / dpr * s), *glow);
      p.restore();
    }
  }  // namespace

  // STENCIL_NO_ANIM is the one opt-out besides the skin (motionPrefs.hpp motionReduced).
  bool LogoHoverFx::stillHover() {
    return support::skinTraits().isLogoStill || !qEnvironmentVariableIsEmpty("STENCIL_NO_ANIM");
  }

  void LogoHoverFx::paintEvent(QPaintEvent*) {
    if (pm.isNull()) return;
    const bool anim = active();   // hovering: pulse/glow/rays; at rest: just the mark
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QPointF c = QRectF(rect()).center();   // == the button's icon centre
    const QColor accent = this->accent();
    const QSizeF mark(logo->iconSize());        // logical px; pixmap carries the dpr
    if (support::skinLook().paintMarkHover(p, pm, c, mark, rise, this->beat)) return;
    // The main mark loops under every motion mode; only the webcore skin stills it to a grow and a glow.
    const bool still = stillHover();
    const qreal beat = anim && !still ? this->beat : 0.0;
    const qreal lift = 2.0 * beat;               // translateY(-2px) at the peak
    // Still, the mark grows by its skin's share (aqua magnifies like a Dock icon, browser css/aqua/chrome.css).
    const bool neon = support::skinTraits().hasLitMark && rise > 0.001;   // eased in and out, not held to the hover
    const qreal grow = neon ? 1.0 + (support::skinTraits().logoHoverScale - 1.0) * rise : support::skinTraits().logoHoverScale;
    const qreal scale = (anim || neon) && still ? grow : 1.0 + 0.12 * beat;
    const QPointF mc(c.x(), c.y() - lift);       // the levitating mark's centre
    const QSizeF s(mark.width() * scale, mark.height() * scale);
    const QRectF at(mc.x() - s.width() / 2, mc.y() - s.height() / 2, s.width(), s.height());
    const QSizeF full = rise >= 1 ? at.size() : mark * support::skinTraits().logoHoverScale;   // the glow's size, fully lit
    if (neon) paintNeonGlow(p, pm, at, full, support::retrowaveTokensNow(), rise);
    else if (anim && still && support::skinTraits().hasLogoGlow) paintEdgeGlow(p, pm, at, support::skinLook().markGlow(accent));
    // Accent glow, radial falloff — the CSS drop-shadow halo on the pulse's beat.
    if (anim && !still) {
      const qreal r = mark.width() * 0.5 * scale + 2.0 + 5.0 * this->beat;
      QRadialGradient g(mc, r);
      QColor g0 = accent; g0.setAlphaF(0.25 + 0.55 * this->beat);
      QColor g1 = accent; g1.setAlphaF(0.0);
      g.setColorAt(0.0, g0);
      g.setColorAt(0.55, g0);   // solid to the mark's edge, then fall off
      g.setColorAt(1.0, g1);
      p.setPen(Qt::NoPen);
      p.setBrush(g);
      p.drawEllipse(mc, r, r);
    }
    // 8 spokes, two strokes each (soft halo + bright core) standing in for the CSS conic gradient.
    if (anim && !still) {
      const qreal alpha = 0.14 + 0.26 * this->beat;
      const qreal r1 = mark.width() * 0.5 + 3.0;
      const qreal r2 = r1 + 3.5;
      QColor soft = accent;   soft.setAlphaF(alpha * 0.45);
      QColor bright = accent; bright.setAlphaF(alpha);
      for (int i = 0; i < 8; ++i) {
        const qreal a = qDegreesToRadians(angle + i * 45.0);
        const QPointF dir(std::cos(a), std::sin(a));
        p.setPen(QPen(soft, 3.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c + dir * r1, c + dir * r2);
        p.setPen(QPen(bright, 1.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c + dir * r1, c + dir * r2);
      }
    }
    // The mark itself — the button's icon is blanked while the loop runs.
    p.drawPixmap(at, pm, QRectF(pm.rect()));
    if (!neon) return;
    const support::RetrowaveTokens& t = support::retrowaveTokensNow();
    const double u = at.width() / 64;   // the tube frame burns bright: 1.5 to 2.4 wide, its pink to 45% neon over the core
    static const QColor TUBE_PINK("#ff4fd8");
    p.setPen(QPen(support::rwMix(support::rwMix(t.a, 0.45, t.core), rise, TUBE_PINK), (1.5 + 0.9 * rise) * u));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(at.x() + 2.75 * u, at.y() + 2.75 * u, 58.5 * u, 58.5 * u), 12.25 * u, 12.25 * u);
  }

  void LogoHoverFx::start() {
    // The webcore skin keeps the hover's grow and edge glow, painted once: no loop, no rays.
    if (active()) return;
    beat = 0.0;   // every hover begins at the loop's rest pose
    pm = makePixmap();
    blankButtonIcon();
    syncGeometry();
    raise();
    if (box && box->isVisible()) stackUnder(box);   // the glow never paints over the popover
    show();
    hovering = true;
    setProperty("fxActive", true);
    if (easedMark()) riseTo(1.0);
    const int breathMs = support::motionReduced() ? 0 : support::skinTraits().markBreathMs;
    if (stillHover()) { if (breathMs > 0) support::startTuned(pulse, breathMs); else beat = 0.5; update(); return; }
    support::startTuned(pulse, PULSE_MS);
    support::startTuned(spin, SPIN_MS);
  }

  void LogoHoverFx::stop() {
    if (!active()) return;
    hovering = false;
    pulse->stop();
    spin->stop();
    setProperty("fxActive", false);
    riseTo(0.0);
    showStatic();   // keep painting the resting mark (the button icon stays blanked)
  }

  // From where the light stands now, as a CSS transition turns back mid-way; at once with motion off.
  void LogoHoverFx::riseTo(qreal to) {
    riseAnim->stop();
    const bool lit = easedMark();
    if (!lit || support::motionReduced()) {
      rise = lit ? to : 0.0;
      update();
      return;
    }
    riseAnim->setStartValue(rise);
    riseAnim->setEndValue(to);
    riseAnim->setDuration(std::max(1, int((support::skinTraits().markRiseMs ? support::skinTraits().markRiseMs : RISE_MS) * std::abs(to - rise))));
    riseAnim->start();
  }

  // The resting mark, never at the mercy of QToolButton's icon rendering.
  void LogoHoverFx::showStatic() {
    if (!logo || !logo->isVisible()) { hide(); return; }
    beat = 0.0;
    pm = makePixmap();
    blankButtonIcon();
    syncGeometry();
    raise();
    show();
    update();
  }

  void LogoHoverFx::blankButtonIcon() {
    QPixmap b(logo->iconSize());
    b.fill(Qt::transparent);
    logo->setIcon(QIcon(b));
  }

  void LogoHoverFx::syncGeometry() {
    const QPoint tl = logo->mapTo(parentWidget(), QPoint(0, 0));
    const int m = neonSkin() ? NEON_MARGIN : easedMark() ? GLOW_MARGIN : MARGIN;
    setGeometry(QRect(tl, logo->size()).adjusted(-m, -m, m, m));
    // Fullscreen's edge reveal SLIDES the toolbars' height, so the logo is clipped without a Hide event. Its ancestors
    // decide, never visibleRegion(): a theme wipe over the window emptied that and hid the mark for good (user report).
    QRect seen(logo->mapTo(logo->window(), QPoint(0, 0)), logo->size());
    for (QWidget* up = logo->parentWidget(); up && up != logo->window(); up = up->parentWidget())
      seen &= QRect(up->mapTo(up->window(), QPoint(0, 0)), up->size());
    if (seen.isEmpty()) hide();
  }
}  // namespace stencil::gui

