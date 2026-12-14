#include "zoomKeys.hpp"
#include "../../support/control/textFocus.hpp"

#include <QApplication>
#include <QKeyEvent>
#include <QWidget>
#include <algorithm>
#include <array>

// The zoom keys over the zoom press. Browser twin: browser/js/ui/bindings/keys/zoomKeys.js.

namespace stencil::gui {

  namespace {
    constexpr std::array<int, 4> MODIFIER_KEYS{Qt::Key_Alt, Qt::Key_Shift, Qt::Key_Control, Qt::Key_Meta};

    bool isModifierKey(int key) { return std::find(MODIFIER_KEYS.begin(), MODIFIER_KEYS.end(), key) != MODIFIER_KEYS.end(); }

    // The remappable zoom ids, checked in order; a big one yields to the selection's flip.
    struct Binding {
      QString id;
      int sign;
      bool isBig;
    };
    const std::array<Binding, 4>& bindings() {
      static const std::array<Binding, 4> table{{{QStringLiteral("zoomInBig"), +1, true},
                                                 {QStringLiteral("zoomOutBig"), -1, true},
                                                 {QStringLiteral("zoomIn"), +1, false},
                                                 {QStringLiteral("zoomOut"), -1, false}}};
      return table;
    }
  }  // namespace

  ZoomKeys::ZoomKeys(QObject* parent, ZoomView view, Hooks hooks, std::function<qint64()> clock)
      : QObject(parent), hooks(std::move(hooks)), zoom(new ZoomPress(this, std::move(view), std::move(clock))) {
    setObjectName(QStringLiteral("stencilZoomKeys"));
    qApp->installEventFilter(this);
  }

  ZoomKeys::~ZoomKeys() { qApp->removeEventFilter(this); }

  bool ZoomKeys::ours(QObject* obj) const {
    auto* w = qobject_cast<QWidget*>(obj);
    QWidget* win = hooks.window ? hooks.window() : nullptr;
    return w && win && w->window() == win;
  }

  ZoomKeys::Match ZoomKeys::match(const QKeyEvent* e) const {
    const Qt::KeyboardModifiers mods = e->modifiers();
    if (!(mods & Qt::AltModifier) || (mods & (Qt::ControlModifier | Qt::MetaModifier))) return {};
    if (!hooks.enabled || !hooks.enabled() || support::isTextEntry(QApplication::focusWidget())) return {};
    const int key = e->key();
    const bool big = mods & Qt::ShiftModifier;
    // Alt+= / Alt+− and the numpad's + / −, fixed so no remap takes them away (browser keyboard.js).
    if (key == Qt::Key_Equal || key == Qt::Key_Plus) return {+1, big};
    if (key == Qt::Key_Minus || key == Qt::Key_Underscore) return {-1, big};
    if (!hooks.bound) return {};
    const QKeySequence typed(QKeyCombination(mods & ~Qt::KeypadModifier, Qt::Key(key)));
    const bool bigYields = hooks.bigYields && hooks.bigYields();
    const auto& all = bindings();
    const auto hit = std::find_if(all.begin(), all.end(), [&](const Binding& b) {
      return !(b.isBig && bigYields) && typed == hooks.bound(b.id);
    });
    return hit == all.end() ? Match{} : Match{hit->sign, hit->isBig};
  }

  void ZoomKeys::end() {
    if (!heldKey) return;
    heldKey = 0;
    zoom->release();
  }

  bool ZoomKeys::eventFilter(QObject* obj, QEvent* ev) {
    switch (ev->type()) {
      case QEvent::ShortcutOverride:
      case QEvent::KeyPress: {
        if (!ours(obj)) return false;
        auto* e = static_cast<QKeyEvent*>(ev);
        const Match m = match(e);
        if (!m.sign) return false;
        e->accept();   // an accepted override keeps the action's shortcut from firing: the press owns the key
        if (ev->type() == QEvent::KeyPress && !e->isAutoRepeat()) {
          heldKey = e->key();
          zoom->press(m.sign, pressKind(m.big));
        }
        return true;
      }
      case QEvent::KeyRelease: {
        auto* e = static_cast<QKeyEvent*>(ev);
        if (heldKey && !e->isAutoRepeat() && (e->key() == heldKey || isModifierKey(e->key()))) end();
        return false;
      }
      case QEvent::WindowDeactivate:
      case QEvent::FocusOut:
        if (heldKey && obj == (hooks.window ? hooks.window() : nullptr)) end();
        return false;
      case QEvent::ApplicationDeactivate:
        end();
        return false;
      default:
        return false;
    }
  }

}  // namespace stencil::gui
