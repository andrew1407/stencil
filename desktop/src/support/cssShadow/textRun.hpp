#pragma once
// A widget's own paint with a CSS text-shadow under every run of its words: the widget renders into an image through
// a paint engine that forwards every call and lays the shadow copies, blurred where the css blurs them (a Gaussian of
// sigma blur / 2, each run's copy cached), under each run; the image lands on the device the paint was bound for.
#include <QColor>
#include <QPointF>
#include <QRect>
#include <QVector>

class QMenu;
class QPaintEvent;
class QWidget;

namespace stencil::support {

  // One copy of the words under them: its offset and blur (px) and its colour.
  struct TextShadow { QPointF at; double blur = 0; QColor color; };

  // True when the widget was painted here, `layers` in paint order (the CSS list's last first); false where it must
  // paint as it is (a painter shared by an effect, or no device to land on), and it then does. Given `within` (widget
  // px), only a run starting inside it takes the copies: one row of a menu.
  bool paintWithTextShadow(QWidget* w, QPaintEvent* e, const QVector<TextShadow>& layers, const QRect& within = QRect());
  // The menu row under the pointer, whose words a skin's hover shadows (windows.css [role="menuitem"]:hover); empty
  // over a separator, a dead row or a row of widgets.
  QRect hotMenuRow(const QMenu* menu);
  // The blurred runs kept, for a test.
  int textShadowCacheSize();

}  // namespace stencil::support
