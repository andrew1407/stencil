#pragma once
// Palette-swap wipe: the desktop port of themeSwap() in browser/js/ui/motion.js — a
// snapshot of the old palette erased by a growing, ragged, dusty hole. Q_OBJECT-free.
#include <QColor>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QPainter>
#include <QPolygon>
#include <QRegion>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPixmap>
#include <QPointer>
#include <QList>
#include <QPointF>
#include <QVariantAnimation>
#include <QWidget>

#include "dustKit.hpp"   // support::bezierY / MoteSprites

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace stencil::support::genie { struct NeonLook; }
namespace stencil::support::genie::light { struct Buffers; }

namespace stencil::gui {

  class ThemeSwapOverlay : public QWidget {
   public:
    // The wipe's length and a wake grain's life, ms: motion.json's THEME_SWAP_MS / SWAP_DUST_LIFE_MS
    // through the qrc, the pair the browser's themeSwap.js reads (280 / 340 without it).
    static int swapMs();
    static int dustLifeMs();

    static double bezierY(double t, double x1, double y1, double x2, double y2);
    static qreal swapEase(qreal t) { return bezierY(t, 0.4, 0.25, 0.95, 1.0); }

    // cubic-bezier(0.22, 0.55, 0.3, 1), the browser's swapDustEase, sampled to the same 256
    // steps, both ends pinned: the solver leaves a hair at 0 and 1 that keeps a spent grain lit.
    static constexpr int GRAIN_STEPS = 256;
    static double grainEase(double t);
    // Q_OBJECT-free, so findChildren<T>() can't reach it — tests locate a live wipe by this name.
    static constexpr const char* OBJECT_NAME = "stencilThemeSwap";

    // The front (browser surface/themeSwap.js swapEdgePolygon ← dust/cloud.js edgeJitter). Keep the
    // numbers in step with the browser's EDGE table.
    static constexpr int EDGE_POINTS = 240;
    static constexpr double TAU = 6.28318530717958648;   // M_PI is not portable (MSVC)
    static constexpr double WATER_WAVES = 9, WATER_AMP = 0.028, WATER_RIPPLE = 17, WATER_RIPPLE_AMP = 0.008;
    static constexpr double FIRE_TONGUES = 20, FIRE_BASE = 0.05, FIRE_VARY = 0.05, FIRE_DIP = 0.012, FIRE_JAG = 0.006;
    static double edgeJitter(support::ParticleStyle s, int k, int points = EDGE_POINTS);
    static double edgeDipOf(support::ParticleStyle s);
    static double edgeBaseOf(support::ParticleStyle s) { return 1 + edgeDipOf(s) + 0.012; }

    static double edgeRadiusAt(int k, double e, double full, support::ParticleStyle s = support::ParticleStyle::DUST);

    // Dust in the wake (browser dust/swapDust.js swapDustSpecs — keep in step). Always just INSIDE
    // the clip: the browser renders through the clip, so motes are never seen ahead of the front.
    static constexpr int DUST_MOTES = 4500;
    // Never at the very ends: at t=0 the ring is a point, and the last ones need their whole life.
    static constexpr double DUST_MIN_T = 0.06;
    static constexpr double DUST_MAX_T = 0.94;
    // Flares over the first 18% of a grain's life (browser dust/swapDust.js SWAP_DUST_FLARE).
    static constexpr double GRAIN_FLARE = 0.18;

    static double dustNoise(int a, int b);

    // One mote at wipe-time `ms`, derived from its index alone; false while unlit, burnt
    // out, or off screen (16px margin). Pure — themeSwapEase.headless.cpp pins it.
    struct DustMote {
      double x, y, size, alpha;
      bool accent;   // every fourth grain wears the shade (browser parity)
      double life;   // how far through its life (0..1) — the style's progress…
      double w;      // …its own hash (browser swapDustSpecs `w`)…
      double len;    // …the length of its throw, for dustKit.hpp styleFrame…
      double heading;   // …and the way it flies, for its shape
    };
    static bool dustMoteAt(int i, double ms, const QPointF& origin, double full,
                           const QSizeF& bounds, DustMote* out,
                           support::ParticleStyle s = support::ParticleStyle::DUST);

    void seedDust(const QColor& accent, const QColor& shade = QColor(), bool dark = false);

    static ThemeSwapOverlay* capture(QWidget* host, QPoint origin = QPoint(-1, -1));
    // `owner` first (its entry null when nothing was worth photographing), then every inner window it has
    // open (its dialogs, a floated dock), so the new palette floods those too, as the browser's whole-page
    // transition does: each from the control used inside it, else its centre. Particle modes seed the wake
    // from the palette being erased; start() each after the restyle.
    static QList<QPointer<ThemeSwapOverlay>> captureWindows(QWidget* owner, QPoint origin, const QColor& accent,
                                                            const QColor& shade, bool dark, bool fromTop = false);

    // Plays the motion in force NOW, the one the restyle landed on (a skin's look changes it; browser
    // themeSwapPlay.js `mode`); under None the flood is dropped unplayed.
    void start();
    // The hole per interface animation (browser motion/surface/themeSwapShape.js): Transition's band from
    // the left edge, Sliding's genie silhouette out of the control (down from the top for an accent), Neon's opening
    // lit from the left edge (browser motion/genie/neonSwap.js), the particle modes' ragged ring.
    enum class Shape { RING, WIPE, GENIE, NEON };
    Shape wipeShape() const { return shape; }
    bool wakes() const { return dust; }

    ~ThemeSwapOverlay() override;

   protected:
    void paintEvent(QPaintEvent*) override;

   private:
    ThemeSwapOverlay(QWidget* host, const QPixmap& snap);
    void setOpaque(bool on);

    QPixmap snap;
    // The window in its NEW palette, taken as the wipe starts: the hole shows it, so the overlay is opaque and the
    // widgets under it skip a repaint a frame (~5 ms at 2x). Dropped when the wipe lands, the wake over the live window.
    QPixmap fresh;
    // See-through over a moving sky: the hole last painted (repaints go to the strip it grew by) and whether the sky is
    // held to it (GroundBeat::reveal), so the window under the photograph never repaints a frame.
    QRegion shownHole;
    const QWidget* veiled = nullptr;
    QPoint origin{-1, -1};   // host coords; -1 = fall back to the centre
    double full = 0.0;       // the radius that reaches the furthest corner (start())
    double timeMs = 0.0;     // the shared clock: wipe over [0, swapMs()], wake beyond it
    QElapsedTimer clock;     // …read off this wall clock (start())
    support::MoteSprites sprites;   // the wake's grains, drawn once each and blitted
    bool dust = false;       // armed by seedDust — without it the overlay is the old wipe
    QColor dustAccent;       // the departing accent…
    QColor dustShade;        // …and its shade: the wake's palette
    bool dustDark = false;   // …from the theme it is erasing, which two tints follow
    // Read from the landing motion (land()), so a 'slide' swap still cuts its style's edge.
    support::ParticleStyle style = support::particleStyle();
    Shape shape = Shape::RING;
    void land();
    bool fromTop = false;   // an accent change: Sliding pours it down from the top, a theme change out of its control
    int wipeMs() const;
    QRegion holeAt(double t, const QPoint& c) const;
    // Neon's beams, traced frame and lightning seam over the window, in the NEW accent.
    void paintNeonFront(QPainter& p, const QPointF& c, double t) const;
    std::shared_ptr<support::genie::light::Buffers> neonBuffers;   // the light's own (genie/neonFrame.hpp), from start()
    std::shared_ptr<const support::genie::NeonLook> neonLook;     // the NEW accent's light, made once at start()
  };

}  // namespace stencil::gui
