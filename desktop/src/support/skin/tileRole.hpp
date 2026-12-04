#pragma once
// A tile's roles as the session skins read them off the widget (retrowave/frames.cpp, vice/frames.cpp; browser
// tiles.css .active and .danger): chosen by a check, a press, the drawing switch or a dock placement; a danger.
#include <QAbstractButton>
#include <QVariant>

namespace stencil::support {

  inline bool isTileChosen(const QWidget* w) {
    const auto* b = qobject_cast<const QAbstractButton*>(w);
    return (b && (b->isChecked() || b->isDown())) || w->property("drawToggle").toString() == QLatin1String("on") ||
           w->property("placementActive").toBool();
  }

  inline bool isTileDanger(const QWidget* w) {
    return w->property("dangerCta").toBool() || w->property("toolFill").toString() == QLatin1String("danger") ||
           w->objectName() == QLatin1String("dangerButton");
  }

}  // namespace stencil::support
