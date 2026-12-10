#include "rings.hpp"

#include <QAbstractSpinBox>
#include <QComboBox>
#include <QFocusEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QTextEdit>

namespace stencil::support {

  namespace {
    class RingLayer : public QWidget {
     public:
      RingLayer(QWidget* window, const FocusRings::StyleOf& style) : QWidget(window), style(style) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setObjectName(QStringLiteral("focusRingLayer"));
        setGeometry(window->rect());
        show();
      }
      void setRing(QWidget* w) {
        if (ringed == w) return;
        if (ringed) update(reach(ringed));
        ringed = w;
        if (w) { raise(); update(reach(w)); }
      }
      QWidget* ring() const { return ringed.data(); }
      void setLit(QWidget* w) {
        if (lit == w) return;
        if (lit) update(reach(lit));
        lit = w;
        if (w) { raise(); update(reach(w)); }
      }
      QWidget* litFrame() const { return lit.data(); }
      void setHovered(QWidget* w, const CssShadow& glow) {
        if (hovered) update(reach(hovered));
        hovered = w, hoverGlow = glow;
        if (w) { raise(); update(reach(w)); }
      }
      QWidget* hoveredKey() const { return hovered.data(); }
      void refresh() { update(); }

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        if (lit && lit->isVisible() && lit->window() == window()) glowOf(p, lit, style(lit));
        if (hovered && hovered->isVisible() && hovered->isEnabled() && hovered->window() == window())
          paintCssShadow(p, QRectF(hovered->mapTo(window(), QPoint(0, 0)), hovered->size()), hoverGlow);
        if (!ringed || !ringed->isVisible() || ringed->window() != window()) return;
        const RingStyle s = style(ringed);
        if (ringed != lit) glowOf(p, ringed, s);
        if (s.width <= 0) return;
        const QRectF box(ringed->mapTo(window(), QPoint(0, 0)), ringed->size());
        const QRectF outer = box.adjusted(-s.offset - s.width, -s.offset - s.width, s.offset + s.width, s.offset + s.width);
        const QRectF inner = box.adjusted(-s.offset, -s.offset, s.offset, s.offset);
        QPainterPath band;
        band.setFillRule(Qt::OddEvenFill);
        const double r = s.radius > 0 ? s.radius + s.offset : 0;
        band.addRoundedRect(outer, r > 0 ? r + s.width : 0, r > 0 ? r + s.width : 0);
        band.addRoundedRect(inner, r, r);
        p.setRenderHint(QPainter::Antialiasing, r > 0);
        p.fillPath(band, s.color);
      }

     private:
      void glowOf(QPainter& p, const QWidget* w, const RingStyle& s) {
        if (s.glow.color.alpha() > 0) paintCssShadow(p, QRectF(w->mapTo(window(), QPoint(0, 0)), w->size()), s.glow);
      }
      // A glow's blur reaches its own length past the box (css-backgrounds: the blur is twice sigma).
      QRect reach(const QWidget* w) const { return QRect(w->mapTo(window(), QPoint(0, 0)), w->size()).adjusted(-16, -16, 16, 16); }

      FocusRings::StyleOf style;
      QPointer<QWidget> ringed, lit, hovered;
      CssShadow hoverGlow;
    };
  }  // namespace

  bool isTextField(const QWidget* w) {
    if (const auto* c = qobject_cast<const QComboBox*>(w)) return c->isEditable();
    return qobject_cast<const QLineEdit*>(w) || qobject_cast<const QTextEdit*>(w) || qobject_cast<const QPlainTextEdit*>(w) ||
           qobject_cast<const QAbstractSpinBox*>(w);
  }

  QWidget* ringHolder(QWidget* w) {
    for (QWidget* p = w->parentWidget(); p && !p->isWindow(); p = p->parentWidget())
      if (qobject_cast<QAbstractSpinBox*>(p) || qobject_cast<QComboBox*>(p)) return p;
    return w;
  }

  RingMove ringMoveOf(const QWidget* w, const QFocusEvent* e) {
    const Qt::FocusReason why = e->reason();
    if (why == Qt::ActiveWindowFocusReason || why == Qt::PopupFocusReason) return RingMove::KEEP;
    if (e->type() == QEvent::FocusOut) return RingMove::CLEAR;
    // QDialog's show hands its first control a Tab focus it never took (no hasFocus yet): an opening, not a key.
    const bool keys = (why == Qt::TabFocusReason || why == Qt::BacktabFocusReason || why == Qt::ShortcutFocusReason) && w->hasFocus();
    return keys || isTextField(w) ? RingMove::SHOW : RingMove::CLEAR;
  }

  bool isRingable(const QWidget* w) {
    const Qt::WindowType type = w->window()->windowType();
    return (type == Qt::Window || type == Qt::Dialog) && !w->isWindow() && !w->testAttribute(Qt::WA_TransparentForMouseEvents) &&
           !w->inherits("stencil::gui::CanvasWidget") && !w->property(FRAME_LIT_PROPERTY).toBool();
  }

  FocusRings::FocusRings(QObject* parent, StyleOf style) : QObject(parent), style(std::move(style)) {}

  FocusRings::~FocusRings() {
    for (const QPointer<QWidget>& layer : std::as_const(layers)) delete layer.data();
  }

  void FocusRings::onFocus(QWidget* w, QFocusEvent* e) {
    if (!isRingable(w)) return;
    for (auto it = layers.begin(); it != layers.end();) it = it.value() ? std::next(it) : layers.erase(it);
    QWidget* holder = ringHolder(w);
    QWidget* window = holder->window();
    const RingMove move = ringMoveOf(holder, e);
    auto* layer = static_cast<RingLayer*>(layers.value(window).data());
    if (move == RingMove::SHOW) {
      if (!layer) layers.insert(window, layer = new RingLayer(window, style));
      layer->setRing(holder);
    } else if (move == RingMove::CLEAR && layer && (e->type() == QEvent::FocusIn || layer->ring() == holder)) {
      layer->setRing(nullptr);
    }
  }

  void FocusRings::onGeometry(QWidget* w) {
    if (const QPointer<QWidget> own = layers.value(w)) own->setGeometry(w->rect());
    if (w->isWindow()) return;
    if (auto* layer = static_cast<RingLayer*>(layers.value(w->window()).data()); layer && (layer->ring() == w || layer->litFrame() == w || layer->hoveredKey() == w))
      layer->refresh();
  }

  void FocusRings::setLit(QWidget* w, bool on) {
    QWidget* window = w->window();
    auto* layer = static_cast<RingLayer*>(layers.value(window).data());
    if (on && !layer) layers.insert(window, layer = new RingLayer(window, style));
    if (layer && (on || layer->litFrame() == w)) layer->setLit(on ? w : nullptr);
  }

  void FocusRings::setHovered(QWidget* w, bool on, const CssShadow& glow) {
    if (!isRingable(w)) return;
    QWidget* window = w->window();
    auto* layer = static_cast<RingLayer*>(layers.value(window).data());
    if (on && !layer) layers.insert(window, layer = new RingLayer(window, style));
    if (layer && (on || layer->hoveredKey() == w)) layer->setHovered(on ? w : nullptr, glow);
  }

  QWidget* FocusRings::ringOf(QWidget* window) const {
    const auto* layer = static_cast<const RingLayer*>(layers.value(window).data());
    return layer ? layer->ring() : nullptr;
  }

  int FocusRings::layerCount() const {
    int n = 0;
    for (const QPointer<QWidget>& layer : layers) n += !layer.isNull();
    return n;
  }

}  // namespace stencil::support
