#pragma once
// Hover motion for a glyph a widget paints itself rather than holds as a button icon (each tab
// of UnderlineTabBar): iconMotion.json's hold or settle, one clock per slot, drawn by pixmap().
// Browser twin: css/animations/icon/hover.css over a `.oi-tab` button. Q_OBJECT-free.
#include "iconMotion.hpp"

#include <QHash>
#include <QIcon>
#include <QPixmap>
#include <QPointer>
#include <QWidget>

namespace stencil::gui {

  class PaintedIconMotion : public QObject {
   public:
    explicit PaintedIconMotion(QWidget* host);

    // The slot under the pointer (-1: none). A settle plays once per hover, a hold eases back on leave.
    void hover(int slot, const QString& glyph, bool enabled);

    // At rest a skin with its own glyph states (creed) ignores `color`: `mode` and `state` pick its art.
    QPixmap pixmap(int slot, const QString& glyph, const QColor& color, int size, QIcon::Mode mode = QIcon::Normal,
                   QIcon::State state = QIcon::Off) const;

    bool posed(int slot) const { return tracks.value(slot).elapsed > 0; }

   private:
    struct Track {
      QString glyph;
      const IconMotionSpec* spec = nullptr;
      QVariantAnimation* anim = nullptr;
      double elapsed = 0;
    };

    void run(int slot, double target);
    void leave(int slot);

    QPointer<QWidget> host;
    QHash<int, Track> tracks;
    int current = -1;
    mutable QHash<QString, QPixmap> frames;   // this frame's rasters by colour+size; cleared per step
  };

}  // namespace stencil::gui
