#pragma once

#include <QPixmap>
#include <QPointer>
#include <QWidget>
#include <functional>

class QTimer;
class QToolButton;
class QVariantAnimation;

namespace stencil::gui {

  // Logo hover fx (browser css/animations/logoHover.css logoPulse / logoRaysSpin / logoRaysShimmer): a mouse-through overlay child
  // of the WINDOW paints in a margin around the logo so the toolbar never reflows. Runs ONLY while hovered.
  class LogoHoverFx : public QWidget {
    Q_OBJECT
   public:
    static constexpr int MARGIN = 10;   // paint room around the button (ring + glow)
    static constexpr int NEON_MARGIN = 50;   // the retrowave mark's 16px drop-shadow, a 16px sigma
    static constexpr int GLOW_MARGIN = 24;   // a breathing mark's 12px drop-shadow (3 sigma) past its grow
    static constexpr int PULSE_MS = 1200;   // one breath per loop (browser logoPulse)
    static constexpr int SPIN_MS = 8000;    // one ray revolution (browser logoRaysSpin)
    static constexpr int RISE_MS = 200;     // retrowave's hover transition (backdrop.css .app-logo)
    LogoHoverFx(QToolButton* logo, std::function<QPixmap()> makePixmap,
                std::function<QColor()> accent);

    // The accent can cycle mid-animation: refresh the art and re-blank the button.
    void themeChanged();
    // Stand down while something covers the header (the logo stage), then paint the mark again.
    void standDown(bool on);
    bool active() const;
    // The accent popover counts as hovering the logo (browser: the menu lives inside .app-logo-wrap); a short grace covers the anchor gap.
    void holdWhile(QWidget* box);

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;
    void paintEvent(QPaintEvent*) override;

   private:
    static bool stillHover();
    void start();
    void stop();
    void showStatic();   // paint the resting mark (no animation), button icon blanked
    void blankButtonIcon();
    void syncGeometry();
    void watchAncestors();   // the widgets between the button and the window, whose moves carry it
    void leaveSoon();
    bool hoveredAnywhere() const;

    QToolButton* logo;
    std::function<QPixmap()> makePixmap;
    std::function<QColor()> accent;
    QVariantAnimation* pulse = nullptr;
    QVariantAnimation* spin = nullptr;
    QPointer<QWidget> box;           // the open accent popover's in-window box, if any
    QList<QPointer<QWidget>> ancestors;
    QTimer* grace = nullptr;         // deferred stop across the logo → popover crossing
    QPixmap pm;      // the mark at the CURRENT accent (cached per hover / theme change)
    qreal beat = 0.0;
    qreal angle = 0.0;
    QVariantAnimation* riseAnim = nullptr;   // the lit hover's ease-out in and back out (retrowave 0.2s, vice 0.18s)
    qreal rise = 0.0;
    void riseTo(qreal to);
    bool hovering = false;   // true from start() to stop(), whether or not the loop runs
  };

  inline LogoHoverFx* asLogoFx(QWidget* w) { return static_cast<LogoHoverFx*>(w); }

}  // namespace stencil::gui
