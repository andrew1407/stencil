#pragma once
// A widget's own paint, its words given the vice skin's hard shadows (support/vice/text.hpp): the widget renders
// into an image through a paint engine that forwards every call and lays the shadow copies under each run of text,
// and the image lands on the device the paint was bound for. Nothing blurs; the pixels are one buffer kept between paints.
#include "text.hpp"

class QPaintEvent;
class QWidget;

namespace stencil::support {

  // True when the widget was painted here; false where it must paint as it is (a painter shared by an effect, or no
  // device to land on), and it then does.
  bool paintWithViceShadow(QWidget* w, QPaintEvent* e, ViceShadow kind);

}  // namespace stencil::support
