#pragma once
// A widget's own paint, its words given the vice skin's hard shadows (support/vice/text.hpp): the shared text-shadow
// engine (support/cssShadow/textRun.hpp) renders it into an image and lays the copies under each run of text, none of
// them blurred.
#include "text.hpp"

class QPaintEvent;
class QWidget;

namespace stencil::support {

  // True when the widget was painted here; false where it must paint as it is (a painter shared by an effect, or no
  // device to land on), and it then does.
  bool paintWithViceShadow(QWidget* w, QPaintEvent* e, ViceShadow kind);

}  // namespace stencil::support
