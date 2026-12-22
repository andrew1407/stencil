#pragma once
// The feelstencil skin's ground, sheets and lifted tiles without a QGraphicsEffect (browser css/feelstencil/ground.css,
// tiles.css): one application-wide paint filter. The editor's ground is the grey studio (studio.hpp), its light redrawn on
// the one frame clock while shown and motion runs; the toolbar box and the points panel are square sheets in a rule on
// their host; each window carries one FeelStencilLift (lift.hpp) for the tile in focus; a tile's glyph and words wear
// the tile's ink and shadow (onTile.hpp).
#include "onTile.hpp"
#include "../vsync/GroundBeat.hpp"
#include "../vsync/SkyLayer.hpp"

#include <QHash>
#include <QObject>
#include <QAction>
#include <QPointer>
#include <QSet>

class QFocusEvent;
class QPaintEvent;
class QWidget;

namespace stencil::support {

  class FeelStencilLift;

  class FeelStencilFrames : public QObject {
   public:
    explicit FeelStencilFrames(QObject* parent);
    ~FeelStencilFrames() override;

    int groundCount() const { return grounds.count(); }
    bool isMoving() const { return grounds.isMoving(); }
    int liftCount() const { return int(liftLayers.size()); }
    int wornGlyphs() const { return glyphs.wornCount(); }
    // Blocks until the light's render in flight has landed, so the next beat paints it.
    void settleSky() { sky.settle(); }
    // The layer over `window`, made on first ask.
    FeelStencilLift* liftOf(QWidget* window);

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    bool paintOver(QWidget* w, QPaintEvent* e);
    bool paintShadowed(QWidget* w, QPaintEvent* e, const QVector<TextShadow>& shadows, const QRect& within = QRect());
    bool isBeatDue();
    void onTile(QWidget* w, QEvent* e);
    void onFocus(QWidget* w, QFocusEvent* e);

    QSet<QObject*> inside;   // painting through the filter's own send: let through
    QPointer<QAction> hushed;   // the hovered row's action while its glyph is swapped for a paint
    QHash<QWidget*, QPointer<FeelStencilLift>> liftLayers;   // one a window; a closed window takes its layer along
    qint64 lastBeat = -1;   // the light's frame the grounds last repainted for
    SkyLayer sky;   // the light's sky, painted off the GUI thread a beat ahead of its repaint
    GroundBeat grounds;
    FeelStencilTileGlyphs glyphs;   // given back as the filter goes
  };

  FeelStencilFrames* feelStencilFrames();

}  // namespace stencil::support
