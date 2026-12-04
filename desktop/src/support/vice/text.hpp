#pragma once
// The vice skin's hard text shadows (browser css/vice/tokens.css --vc-drop, --vc-outline, --vc-menu-drop and
// windows.css's heading): which widget's words wear which, and the copies each stacks under the glyphs. QSS has no
// text-shadow, so support/vice/shadow.cpp paints them; the lower case is the sheets' own text-transform.
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QVector>
#include <utility>

class QWidget;

namespace stencil::support {

  enum class ViceShadow { NONE, DROP, OUTLINE, MENU, HEAD, DAY_RIM };

  // One copy of the words under them: its offset (px) and colour.
  struct ViceShadowLayer { QPointF at; QColor color; };
  // The copies in paint order, the CSS list's last first (its first shadow lies on top).
  const QVector<ViceShadowLayer>& viceShadowLayers(ViceShadow s);
  // What the widget's words wear under the skin on the face shown now (ground.css, tiles.css, windows.css, chat.css).
  ViceShadow viceShadowOf(const QWidget* w);
  // A shortcut's key as windows.css prints it: a bare heavy glyph on the menu drop, the key pink, the joiner white;
  // `px` the prose's size. The picture at `dpr` and its size in px.
  std::pair<QImage, QSize> viceKeycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor& pink);

}  // namespace stencil::support
