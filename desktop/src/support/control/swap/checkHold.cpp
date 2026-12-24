#include "checkHold.hpp"

#include <QEvent>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QTimer>

namespace stencil::gui {

  namespace {
    constexpr int GRACE_MS = 400;   // a flight whose frames never came (a hidden window) still lets go
  }

  CheckHold::CheckHold(QCheckBox* box, QWidget* fx, int ms) : QObject(fx), box(box), fx(fx) {
    box->installEventFilter(this);
    box->update();
    QTimer::singleShot(ms + GRACE_MS, this, &QObject::deleteLater);
  }

  CheckHold::~CheckHold() {
    if (box) box->update();
  }

  bool CheckHold::eventFilter(QObject* o, QEvent* e) {
    if (e->type() != QEvent::Paint || o != box || !box->isChecked() || !fx->isVisible()) return QObject::eventFilter(o, e);
    QStyleOptionButton opt;
    opt.initFrom(box);
    opt.text = box->text();
    opt.icon = box->icon();
    opt.iconSize = box->iconSize();
    opt.state |= QStyle::State_Off;
    QStylePainter p(box);
    p.drawControl(QStyle::CE_CheckBox, opt);
    return true;
  }

}  // namespace stencil::gui
