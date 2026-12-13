#pragma once
#include <QRectF>
#include <functional>

class QColor;
class QPainter;
class QString;
class QVariantAnimation;
class QWidget;

// The empty canvas's "＋ Blank image" card (browser .idle-create-btn): its paint, and its motion —
// the hover blend, the glyph settle, the glass sweep and the arrival when a picture leaves, each a
// QVariantAnimation on the host, which repaints on every tick and wears the hover's cursor.
namespace stencil::gui {

  struct Palette;

  class IdleCard {
   public:
    explicit IdleCard(QWidget* host) : host(host) {}

    // The page fill and the card on it; `dark` and `accentKey` are the host's look.
    void paint(QPainter& p, const Palette& pal, bool dark, const QString& accentKey);
    void setHover(bool on);
    // At rest at once: a hover from before the picture came must not light the card it leaves.
    void dropHover();
    // The card arrives in the interface's motion: gathered from particles, slid up (Neon glowing as it lands) or
    // grown about its centre (browser ui/motion/control/idleArrival.js). At rest at once under motion off.
    void arrive();
    // No arrival is owed: in sight whenever the editor is next empty.
    void rest();
    // Held out of sight now and arriving a turn later, if still shown and `stillEmpty()`: the clear that emptied
    // the editor may hide it under its dust first, and then it arrives as it shows.
    void arriveSoon(const std::function<bool()>& stillEmpty);
    // Widget space, as last painted: the RESTING rect, never the lifted one.
    const QRectF& cardRect() const { return cardBox; }

    bool hidden = false;   // off while the clear's dust falls (.canvas-clearing)
    bool armed = false;    // pressed on the card: a release still over it fires, as a button's click

   private:
    enum class Arrival { GROW, SLIDE, NEON, GATHER };
    bool gather();   // the particle arrival; false where no cloud can play
    void playEnter(int ms);
    // The arrival's flight over the card about to be painted at `box`; Neon's light is painted over it after.
    void wearArrival(QPainter& p, const QRectF& box) const;
    void paintArrivalLight(QPainter& p, const QRectF& box, const QColor& accent) const;

    QWidget* host;
    Arrival arrival = Arrival::GROW;
    QRectF cardBox;
    bool hover = false;
    double hoverT = 0.0;   // hover blend 0..1, over 0.2s as the browser transitions it
    QVariantAnimation* hoverAnim = nullptr;
    double enterT = 1.0;   // the arrival when a picture leaves; 1 = resting
    QVariantAnimation* enterAnim = nullptr;
    double shimmerT = -1.0;
    QVariantAnimation* shimmerAnim = nullptr;
    // Stroked by hand in IdleCard.cpp (the app-wide watcher knows only QAbstractButtons, and
    // Qt6::Svg would follow it into every headless target): iconMotion.json `image`. -1 = rest.
    double glyphMs = -1.0;
    QVariantAnimation* glyphAnim = nullptr;
  };

}  // namespace stencil::gui
