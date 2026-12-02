#pragma once
// WA_OpaquePaintEvent that survives the app stylesheet: QStyleSheetStyle::polish clears it on a widget a rule draws
// without an opaque background, at its first show and every restyle, and Qt then repainted the whole window under a
// full-window cover on every frame of a flight. No browser twin: the compositor layers a page.
#include <QEvent>
#include <QVariant>
#include <QWidget>

namespace stencil::support {

  namespace detail {
    inline constexpr const char* OPAQUE_PAINT_PROPERTY = "stencilOpaquePaint";

    // Puts the attribute back after a polish: Show follows the first one, StyleChange every restyle's.
    class OpaquePaintKeeper : public QObject {
     public:
      using QObject::QObject;
     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() == QEvent::Show || e->type() == QEvent::StyleChange) {
          auto* w = static_cast<QWidget*>(o);
          w->setAttribute(Qt::WA_OpaquePaintEvent, w->property(OPAQUE_PAINT_PROPERTY).toBool());
        }
        return false;
      }
    };
  }  // namespace detail

  // `w` paints every pixel of itself (`on`), so Qt paints nothing under it; held through the stylesheet's polish.
  inline void setOpaquePaint(QWidget* w, bool on) {
    if (!w->property(detail::OPAQUE_PAINT_PROPERTY).isValid()) w->installEventFilter(new detail::OpaquePaintKeeper(w));
    w->setProperty(detail::OPAQUE_PAINT_PROPERTY, on);
    w->setAttribute(Qt::WA_OpaquePaintEvent, on);
  }

}  // namespace stencil::support
