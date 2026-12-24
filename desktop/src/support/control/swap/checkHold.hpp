#pragma once
// While a tick is on its way in, its box still shows the empty state: the particles or the light bring the tick, never
// lie over one already there (user report). Held by the overlay that plays, given back when it goes.
#include <QCheckBox>
#include <QObject>
#include <QPointer>
#include <QWidget>

namespace stencil::gui {

  class CheckHold : public QObject {
   public:
    // Holds `box` empty while `fx` is up, `ms` (its flight) and a grace at the longest.
    CheckHold(QCheckBox* box, QWidget* fx, int ms);
    ~CheckHold() override;

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    QPointer<QCheckBox> box;
    QWidget* fx;   // the parent
  };

}  // namespace stencil::gui
