#pragma once
#include <QColor>
#include <QString>

// Qt paints a QSS border's sides and its corners apart, so a translucent border drawn on more than one side doubles
// wherever two pieces meet: bright corners and sides broken short of them (user report). An opaque border is one whole
// ring. This pass flattens every such border colour onto what it sits on: the rule's own background (or, for a state
// rule such as `:hover` that names none, its base selector's), itself over `surface`, the skin's panel ground.
// A one-sided border (`border-bottom: …`) has no join and stays as written, as does a gradient.

namespace stencil::support {

  QString solidBorders(const QString& sheet, const QColor& surface);

  // The ground a widget's own sheet is flattened onto: the applied skin's panel colour, set with each app restyle.
  void setSheetGround(const QColor& ground);
  // A widget's own sheet made whole on that ground (the app palette's window colour before the first restyle). Every
  // QWidget::setStyleSheet goes through it; a sheet with no translucent multi-side border comes back unchanged.
  QString solidSheet(const QString& sheet);

}  // namespace stencil::support
