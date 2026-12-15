#include "frames.hpp"
#include "../skin/framedLook.hpp"

#include "lift.hpp"
#include "studio.hpp"
#include "../focusRing/rings.hpp"
#include "../icon/iconSet.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../motionPrefs.hpp"
#include "../skin/skinMetrics.hpp"
#include "../skin/widgetKind.hpp"
#include "../vsync/FramePulse.hpp"

#include <QLabel>
#include <QAbstractButton>
#include <QComboBox>
#include <QDockWidget>
#include <QActionEvent>
#include <QFocusEvent>
#include <QMainWindow>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>

#include <algorithm>

namespace stencil::support {

  namespace {
    // The light's frame, ms: its sweep is a band hundreds of px soft, so 30 frames read smooth where every refresh repainted the floor.
    constexpr qint64 LIGHT_FRAME_MS = 33;
    qint64 lightMs() { return motionReduced() ? 0 : FramePulse::now() / LIGHT_FRAME_MS * LIGHT_FRAME_MS; }

    bool isControl(const QWidget* w) { return qobject_cast<const QAbstractButton*>(w) || qobject_cast<const QComboBox*>(w); }
    // A ground's open floor: its sheets (the toolbar box, the canvas, the points panel) hide the light under them but
    // for a few levels, and every child over them would repaint with it.
    QRegion openFloor(QWidget* g) {
      if (isSkyShell(g)) return shellGaps(g, g->rect());
      QRegion open = QRegion(g->rect()) - wrapperBox(g);
      for (const QWidget* c : g->findChildren<QWidget*>()) {
        if (!c->isVisible()) continue;
        if (isPointsPanel(c)) open -= frameBoxOf(c).translated(c->mapTo(g, QPoint(0, 0)));
        else if (isNamed(c, {"canvasViewport"}) && !c->property("fsView").toBool()) open -= QRect(c->mapTo(g, QPoint(0, 0)), c->size());
      }
      return open;
    }
    // windows.css: the hovered row's ink reaches its .ic. Qt draws that row's glyph in its Active mode, which a hovered
    // bare button shares, so the row's glyph is swapped for the paint alone, its ActionChanged swallowed (`hushed`).
    class HotGlyph {
     public:
      HotGlyph(QMenu* menu, QPointer<QAction>& hushed) : hushed(hushed) {
        QAction* a = menu->activeAction();
        const QColor hot = skinLook().hotRowGlyph();
        gui::IconRequest req;
        if (!a || !hot.isValid() || !gui::iconRequestForKey(a->icon().cacheKey(), &req) || req.color == hot) return;
        act = hushed = a;
        rest = a->icon();
        const QSignalBlocker block(a);
        a->setIcon(gui::themedIcon(req.name, hot, req.size, req.dpr, req.gap));
      }
      ~HotGlyph() {
        if (!act) return;
        const QSignalBlocker block(act);
        act->setIcon(rest);
        hushed = nullptr;
      }
      HotGlyph(const HotGlyph&) = delete;
      HotGlyph& operator=(const HotGlyph&) = delete;

     private:
      QPointer<QAction>& hushed;
      QPointer<QAction> act;
      QIcon rest;
    };

    // A lift rides an ordinary window or a floating dock (the chat), never a menu, a tip or a popup of its own.
    bool liftable(const QWidget* window) {
      const Qt::WindowType type = window->windowType();
      return type == Qt::Window || type == Qt::Dialog || (type == Qt::Tool && qobject_cast<const QDockWidget*>(window));
    }
  }  // namespace

  FeelStencilFrames::FeelStencilFrames(QObject* parent)
      : QObject(parent), grounds(this, {[this] { return isBeatDue(); }, &openFloor, [this] { lastBeat = -1; }}) {}

  FeelStencilFrames::~FeelStencilFrames() {
    sky.settle();
    for (const QPointer<FeelStencilLift>& layer : std::as_const(liftLayers)) delete layer.data();
  }

  FeelStencilLift* FeelStencilFrames::liftOf(QWidget* window) {
    for (auto it = liftLayers.begin(); it != liftLayers.end();) it = it.value() ? std::next(it) : liftLayers.erase(it);
    QPointer<FeelStencilLift>& layer = liftLayers[window];
    if (!layer) layer = new FeelStencilLift(window);
    return layer;
  }

  bool FeelStencilFrames::eventFilter(QObject* o, QEvent* e) {
    if (e->type() == QEvent::ActionChanged && hushed && static_cast<QActionEvent*>(e)->action() == hushed) return true;
    if (!o->isWidgetType() || inside.contains(o)) return false;
    auto* w = static_cast<QWidget*>(o);
    switch (e->type()) {
      case QEvent::Paint: {
        auto* pe = static_cast<QPaintEvent*>(e);
        if (isGround(w) || isSkyShell(w) || isPointsPanel(w)) return paintOver(w, pe);
        if (auto* menu = qobject_cast<QMenu*>(w)) {
          const QRect row = hotMenuRow(menu);
          if (row.isEmpty()) return false;
          const HotGlyph glyph(menu, hushed);
          return paintShadowed(w, pe, feelStencilOnTileShadow(), row);
        }
        if (!qobject_cast<QLabel*>(w)) {   // a label is a section's pivot on its shadow; anything else a control or nothing
          if (!isControl(w)) return false;
          onTile(w, e);
          if (auto* b = qobject_cast<QAbstractButton*>(w)) glyphs.wear(b);
        }
        const QVector<TextShadow> words = feelStencilWordShadow(w);
        return !words.isEmpty() && paintShadowed(w, pe, words);
      }
      case QEvent::Enter: case QEvent::Leave: case QEvent::EnabledChange: case QEvent::Hide:
        if (isControl(w)) onTile(w, e);
        return false;
      case QEvent::FocusIn: case QEvent::FocusOut:
        onFocus(w, static_cast<QFocusEvent*>(e));
        return false;
      case QEvent::Move: case QEvent::Resize:
        if (const auto layer = liftLayers.value(w)) layer->setGeometry(w->rect());
        if (const auto layer = liftLayers.value(w->window()); layer && layer->ring() == w) layer->update();
        return false;
      case QEvent::DynamicPropertyChange:
        if (isGround(w)) applySkinMetrics(w);
        return false;
      default: return false;
    }
  }

  void FeelStencilFrames::onTile(QWidget* w, QEvent* e) {
    QWidget* window = w->window();
    if (FeelStencilLift::grabbing() || !liftable(window)) return;
    if (e->type() == QEvent::Paint) {
      if (const auto layer = liftLayers.value(window)) layer->tileChanged(w);
      else if (FeelStencilLift::isChosen(w) && FeelStencilLift::isTile(w))   // a chosen tile in a window no pointer crossed yet
        QMetaObject::invokeMethod(this, [this, tile = QPointer<QWidget>(w)] { if (tile) liftOf(tile->window())->tileChanged(tile); },
                                  Qt::QueuedConnection);
      return;
    }
    FeelStencilLift* layer = liftOf(window);
    if (e->type() == QEvent::Enter && FeelStencilLift::isTile(w)) layer->setHot(w);
    else if (layer->hot() == w) layer->setHot(nullptr);
  }

  // :focus-visible (support/focusRing/rings.hpp): a text field on any focus, the rest on the keyboard's alone.
  void FeelStencilFrames::onFocus(QWidget* w, QFocusEvent* e) {
    if (!isRingable(w) || qobject_cast<FeelStencilLift*>(w)) return;
    QWidget* holder = ringHolder(w);
    QWidget* window = holder->window();
    const RingMove move = ringMoveOf(holder, e);
    const auto layer = liftLayers.value(window);
    if (move == RingMove::SHOW) liftOf(window)->setRing(holder);
    else if (move == RingMove::CLEAR && layer && (e->type() == QEvent::FocusIn || layer->ring() == holder)) layer->setRing(nullptr);
  }

  // The widget's own paint, let through this filter, its words on their shadow.
  bool FeelStencilFrames::paintShadowed(QWidget* w, QPaintEvent* e, const QVector<TextShadow>& shadows, const QRect& within) {
    return paintInside(inside, w, [&] { return paintWithTextShadow(w, e, shadows, within); });
  }

  bool FeelStencilFrames::paintOver(QWidget* w, QPaintEvent* e) {
    paintOwnFirst(inside, w, e);
    QPainter p(w);
    const FlTokens& t = feelStencilTokensNow();
    if (isGround(w) || isSkyShell(w)) {
      const qint64 ms = lastBeat >= 0 ? lastBeat : lightMs();   // the beat on screen: no seam
      sky.paintOn(p, w, skyArea(w), quint64(t.dark), ms, e->rect(), [&] { paintFeelStencilSky(p, skyArea(w), e->rect(), t, ms); });
      if (isGround(w)) paintFeelStencilSheet(p, wrapperBox(w), t);
      if (!motionReduced()) grounds.track(w);
    } else {
      paintFeelStencilSheet(p, frameBoxOf(w), t);
    }
    return true;
  }

  // The light's own frame: the worker paints the next sky on the tick after a repaint, off its way, and the grounds
  // repaint as its beat comes. The sky reads only the face.
  bool FeelStencilFrames::isBeatDue() {
    const auto ask = [this](qint64 beat) {
      const FlTokens t = feelStencilTokensNow();
      sky.renderAhead(quint64(t.dark), beat, [t](QPainter& p, const QRect& area, qint64 ms) { paintFeelStencilSky(p, area, area, t, ms); });
    };
    const qint64 beat = lightMs();
    if (const qint64 landed = sky.takeLanded(beat, beat - 2 * LIGHT_FRAME_MS); landed >= 0) return lastBeat = landed, true;
    if (beat == lastBeat) return ask(lastBeat + LIGHT_FRAME_MS), false;
    if (!sky.hasWindow() || beat == 0) return lastBeat = beat, true;
    ask(beat);
    return false;
  }

}  // namespace stencil::support
