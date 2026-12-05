#pragma once
// The retrowave skin's neon without a QGraphicsEffect (browser css/retrowave/ box-shadows): one application-wide paint
// filter. A tile's fill, inset light and tube are drawn under its own paint; a frame's or a window's inset light and
// tube over its own paint and under its children; each tube's outer light by its parent, under the siblings; and the
// editor's ground is the night sky under its faint 48px grid. Every light is a cached 9-slice (glow.hpp).
#include "faces.hpp"
#include "lamps.hpp"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVector>
#include <QWidget>

class QPaintEvent;

namespace stencil::support {

  class RetrowaveFrames : public QObject {
   public:
    explicit RetrowaveFrames(QObject* parent);
    ~RetrowaveFrames() override;

    static WidgetKind kindOf(const QWidget* w);
    // `w`'s state now: the pointer, the press, the focus, its role and how lit the lamps have it.
    RwState stateOf(const QWidget* w, WidgetKind kind) const;
    // `w` and the light round it redrawn: its own rect and its parent's ring.
    void repaintTube(QWidget* w) const;
    RetrowaveLamps& lampsRef() { return *lamps; }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    void paintTile(QWidget* w);
    bool paintOver(QWidget* w, QPaintEvent* e, WidgetKind kind);
    void paintRings(QPainter& p, QWidget* w, const QRect& dirty) const;
    bool wantsOver(QWidget* w, WidgetKind kind) const;
    // The children a host lights (tubes and glowing words it is the ring host of), kept until a widget under it is added,
    // removed, re-parented, restyled or re-roled, then rebuilt on the next paint: a host no longer walks its tree per frame.
    const QVector<QPointer<QWidget>>& litUnder(QWidget* host) const;
    void dropLit(const QWidget* w);

    RetrowaveLamps* lamps = nullptr;
    QSet<QObject*> inside;   // widgets whose own paint is running under ours
    struct Lit {
      QPointer<QWidget> host;   // null once the host is gone: its address may come back as another widget
      QVector<QPointer<QWidget>> kids;
    };
    mutable QHash<const QWidget*, Lit> lit;
  };

  // The filter the retrowave look installed, or null while the skin is off (support/retrowave/look.cpp).
  RetrowaveFrames* retrowaveFrames();

}  // namespace stencil::support
