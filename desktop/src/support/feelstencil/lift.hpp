#pragma once
// The feelstencil tile in focus (browser css/feelstencil/tiles.css): under the pointer a black shadow, a small square
// tile grown 1.1x; chosen (.active, .primary) its white frame in a dark glow, grown 1.05x; each eased out over 160 ms; and the keyboard's 2px
// outline. Qt has no box-shadow, transform or outline, so one mouse-transparent layer over each window paints them.
#include "ease.hpp"

#include <QHash>
#include <QPointer>
#include <QWidget>

class QAbstractButton;

namespace stencil::support {

  class FrameTicker;

  class FeelStencilLift : public QWidget {
    Q_OBJECT

   public:
    explicit FeelStencilLift(QWidget* window);

    void setHot(QWidget* tile);
    // A tile repainted: the layer follows it, unless this layer's own repaint asked for it.
    void tileChanged(QWidget* tile);
    // The widget the keyboard focused (Tab, Backtab, a shortcut), outlined; null clears it.
    void setRing(QWidget* w);
    QWidget* hot() const { return hotTile.data(); }
    QWidget* ring() const { return ringed.data(); }
    int liftedCount() const { return int(lifts.size()); }
    // How far a tile stands lifted (framed or hovered) now, 0–1, after the ease-out; hoverOf the pointer's part alone.
    double liftOf(const QWidget* tile) const;
    double hoverOf(const QWidget* tile) const;
    // A lifted tile's rect in the layer, grown by its rim, shadow and outline: what a repaint covers.
    QRect reach(const QWidget* tile) const;

    // A control the skin faces as a tile: a button or a closed selector, never a caption's box, a swatch or a menu row.
    static bool isTile(const QWidget* w);
    // …faced as one whether or not it is shown or enabled.
    static bool isTileFace(const QWidget* w);
    // Chosen: on, the primary key, or the drawing toggle on; it holds its lift while it stays so.
    static bool isChosen(const QWidget* w);
    // A small square tile grows in focus; a wide one (a dropdown, a worded key) only glows.
    static bool isSmallTile(const QWidget* w);
    static bool grabbing();

   protected:
    void paintEvent(QPaintEvent*) override;

   private:
    struct Lift { FlEase frame, hover; };   // the chosen frame; the pointer's shadow and grow

    void step();
    void dirty(const QWidget* w);
    void adopt(QWidget* tile);
    void forget(QObject* tile);   // a tile destroyed while lifted
    bool isOnTop(const QWidget* w) const;
    void paintTile(QPainter& p, QWidget* tile, double frame, double hover) const;
    void paintRing(QPainter& p) const;

    QPointer<QWidget> hotTile, ringed;
    QHash<QWidget*, Lift> lifts;   // each tile's lift, keyed while it eases or holds; pruned when it settles at 0 or dies
    FrameTicker* ticker = nullptr;
    qint64 lastMs = -1;
    bool pending = false;   // an update this layer asked for is still to paint
  };

}  // namespace stencil::support
