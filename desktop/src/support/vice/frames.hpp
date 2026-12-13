#pragma once
// The vice skin's shapes without a QGraphicsEffect (browser css/vice/ clip-paths and backgrounds): one application-wide
// paint filter. A tile's plate or bar is drawn under its own paint; the toolbar box's and the points panel's speckled
// trapezoids on their parent's ground under the children; a window's oblique black rim over its own paint.
#include <QObject>
#include <QSet>

class QHeaderView;
class QPaintEvent;
class QWidget;

namespace stencil::support {

  class ViceShadowCache;

  class ViceFrames : public QObject {
   public:
    explicit ViceFrames(QObject* parent);
    ~ViceFrames() override;

    ViceShadowCache* shadowCache() const { return shadows; }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    void paintTile(QWidget* w);
    bool paintOver(QWidget* w, QPaintEvent* e);
    // A window's content stands inside its rim (windows.css padding 8 18 22 24): its layout margins widened while
    // the skin is on, and given back as it leaves.
    void insetWindow(QWidget* w, bool on);
    void clearHead(QHeaderView* head, bool on);

    QSet<QObject*> inside;   // widgets whose own paint is running under ours
    ViceShadowCache* shadows;   // each widget's parent walk for its words' shadow, a child
  };

  // The filter the vice look installed, or null while the skin is off (support/vice/look.cpp).
  ViceFrames* viceFrames();
  // A tile's look under the skin: true for the widgets frames.cpp paints a plate or bar under.
  bool isViceTile(const QWidget* w);
  // A tile chosen by more than its check (drawing on, a dock placement): its glyph wears the chosen sheen.
  bool isViceChosenUnchecked(const QWidget* w);

}  // namespace stencil::support
