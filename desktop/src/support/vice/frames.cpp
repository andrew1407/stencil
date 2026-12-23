#include "frames.hpp"
#include "../skin/framedLook.hpp"

#include "paint.hpp"
#include "outerBar.hpp"
#include "shadow.hpp"
#include "../skin/widgetKind.hpp"
#include "../drag/iconDrag.hpp"
#include "../skin/tileRole.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QHeaderView>
#include <QLayout>
#include <QPointer>
#include <QScrollBar>
#include <QTableView>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWindow>
#include "../sheets/solidBorders.hpp"

namespace stencil::support {

  namespace {
    // windows.css: the shell's content past its rim, over the layout's own margins.
    const QMargins WINDOW_INSET(8, 6, 4, 14);
    // ground.css: the points card padded past its slant, cut-t+6 / lean-r+8 / cut-b+6 / lean-l+8, over its own 12/10/12/8;
    // its right side also holds the tables' bar, 6px off them and 8px wide (outerBar.cpp).
    const QMargins PANEL_TITLE_INSET(12, 6, 5, 0), PANEL_CARD_INSET(12, 0, 19, 26);
    const QMargins CHAT_TITLE_INSET(12, 8, 5, 0);   // chat.css #chat-panel padding over .chat-header's 5px 8px
    constexpr char HEAD_CLEARED[] = "vcHeadCleared";
    constexpr char WORN_MARGINS[] = "vcWornMargins";   // a layout's margins with the skin's inset on: its own once they differ
    constexpr char SHEER[] = "vcSheer";   // set where the skin made a popup window translucent, to give it back
    constexpr char SHEER_BARE[] = "vcSheerBare";   // WA_NoSystemBackground as the window had it before

    bool isWindowShell(const QWidget* w) { return isNamed(w, {"modalShell"}); }
    bool isConsoleScreen(const QWidget* w) { return isNamed(w, {"consoleBox"}); }
    bool isChatWindow(const QWidget* w) { return isNamed(w, {"llmChatDock"}); }

    // windows.css: a menu's slate (97%) and the help box (88%) let the window under them through.
    bool isSheerPopup(const QWidget* w) {
      return w->isWindow() && (qobject_cast<const QMenu*>(w) || w->inherits("QComboBoxPrivateContainer") ||
                               w->inherits("QTipLabel") || isNamed(w, {"stencilAppTooltip"}));
    }

    // A hidden window's native surface is dropped so its next show takes the new format: before the attribute goes,
    // or the surface keeps its alpha. Translucency also sets WA_NoSystemBackground, which Qt never clears itself.
    void makeSheer(QWidget* w, bool on) {
      if (on == w->property(SHEER).toBool() || (on && w->testAttribute(Qt::WA_TranslucentBackground))) return;
      const bool isUnmapped = !w->isVisible() && w->windowHandle();
      if (on) {
        w->setProperty(SHEER_BARE, w->testAttribute(Qt::WA_NoSystemBackground) ? QVariant(true) : QVariant());
        w->setAttribute(Qt::WA_TranslucentBackground, true);
        if (isUnmapped) w->windowHandle()->destroy();
      } else {
        if (isUnmapped) w->windowHandle()->destroy();
        w->setAttribute(Qt::WA_TranslucentBackground, false);
        w->setAttribute(Qt::WA_NoSystemBackground, w->property(SHEER_BARE).toBool());
        w->setProperty(SHEER_BARE, QVariant());
      }
      w->setProperty(SHEER, on ? QVariant(true) : QVariant());
    }

    // The points and lines tables: their bar stands outside them (outerBar.cpp); other tables keep their own.
    bool isCoordTable(const QWidget* w) { return qobject_cast<const QTableView*>(w) && isNamed(w, {"pointsTable", "linesList"}); }

    QMargins insetOf(const QWidget* w) {
      return isWindowShell(w) ? WINDOW_INSET : isNamed(w, {"selPanelTitle"}) ? PANEL_TITLE_INSET
             : isNamed(w, {"selPanelCard"}) ? PANEL_CARD_INSET : isNamed(w, {"chatTitleBar"}) ? CHAT_TITLE_INSET : QMargins();
    }

    ViceTileState stateOf(const QWidget* w) {
      ViceTileState s;
      s.disabled = !w->isEnabled();
      s.hover = w->underMouse() && !s.disabled;
      s.active = isTileChosen(w);
      s.primary = w->property("primaryCta").toBool() || w->property("successCta").toBool() ||
                  (w->property("accentCta").toBool() && !w->property("dismissCta").toBool() && !isNamed(w, {"chatConfigureCta"}));
      s.danger = isTileDanger(w);
      s.whole = w->property(DROP_TARGET_PROPERTY).toBool();
      return s;
    }
  }  // namespace

  // The shared rule leaves a control with a sheet of its own, and the table's bin, to draw themselves; under vice the
  // draw face's pair (its sheet is padding alone) and the bin are tiles too (tiles.css .del-pt-btn).
  bool isViceTile(const QWidget* w) {
    if (!w || isNamed(w, {"modalClosePill"}) || w->property("kwChipX").toBool()) return false;   // tiles.css .kw-chip-x: a bare glyph
    if (isNamed(w, {"drawFaceBtn", "pointDelBtn"}) && qobject_cast<const QAbstractButton*>(w)) return true;
    return widgetKindOf(w) == WidgetKind::TILE;
  }

  bool isViceChosenUnchecked(const QWidget* w) {
    const auto* b = qobject_cast<const QAbstractButton*>(w);
    return isViceTile(w) && b && !b->isChecked() && b->isEnabled() && stateOf(w).active;
  }

  ViceFrames::ViceFrames(QObject* parent) : QObject(parent), shadows(new ViceShadowCache(this)) {
    for (QWidget* w : QApplication::allWidgets()) {
      if (!isWornHere(w)) continue;
      insetWindow(w, true);
      if (auto* head = qobject_cast<QHeaderView*>(w)) clearHead(head, true);
      if (isCoordTable(w)) viceOuterBar(static_cast<QTableView*>(w), true);
      if (isSheerPopup(w)) makeSheer(w, true);
    }
  }

  ViceFrames::~ViceFrames() {
    QList<QPointer<QWidget>> all;   // putting a table's bar back deletes the outer one: a later entry may be gone
    for (QWidget* w : QApplication::allWidgets()) if (isWornHere(w)) all.append(w);
    for (QWidget* w : all) {
      if (!w) continue;
      if (w->property(WORN_MARGINS).isValid()) insetWindow(w, false);
      if (auto* head = qobject_cast<QHeaderView*>(w)) clearHead(head, false);
      if (isCoordTable(w)) viceOuterBar(static_cast<QTableView*>(w), false);
      if (w->property(SHEER).toBool()) makeSheer(w, false);
    }
  }

  // The inset is a delta over whatever the layout holds: margins its owner has set since are plain ones again.
  void ViceFrames::insetWindow(QWidget* w, bool on) {
    QLayout* layout = w->layout();
    const QMargins inset = insetOf(w);
    if (!layout || (on && inset.isNull())) return;
    const QVariant worn = w->property(WORN_MARGINS);
    const QMargins now = layout->contentsMargins();
    const bool wears = worn.isValid() && worn.value<QMargins>() == now;
    if (on && !wears) {
      layout->setContentsMargins(now + inset);
      w->setProperty(WORN_MARGINS, QVariant::fromValue(now + inset));
    } else if (!on && worn.isValid()) {
      if (wears) layout->setContentsMargins(now - inset);
      w->setProperty(WORN_MARGINS, QVariant());
    }
  }

  // A table's scrollbar runs down its body, under its head as the browser's sticky header leaves it.
  void ViceFrames::clearHead(QHeaderView* head, bool on) {
    auto* view = qobject_cast<QTableView*>(head->parentWidget());
    if (!view || isCoordTable(view) || head->orientation() != Qt::Horizontal || view->horizontalHeader() != head) return;
    QScrollBar* bar = view->verticalScrollBar();
    if (!on && !bar->property(HEAD_CLEARED).toBool()) return;
    const QString sheet = on && head->isVisible() ? QStringLiteral("QScrollBar:vertical{margin-top:%1px;}").arg(head->height()) : QString();
    if (const QString solid = stencil::support::solidSheet(sheet); bar->styleSheet() != solid) bar->setStyleSheet(solid);
    bar->setProperty(HEAD_CLEARED, on ? QVariant(true) : QVariant());
  }

  bool ViceFrames::eventFilter(QObject* o, QEvent* e) {
    if (!o->isWidgetType() || inside.contains(o)) return false;
    auto* w = static_cast<QWidget*>(o);
    shadows->seen(e);
    switch (e->type()) {
      case QEvent::Paint: {
        auto* pe = static_cast<QPaintEvent*>(e);
        if (isViceTile(w)) paintTile(w);
        // A sheer window paints no sheet background: the help box's band is laid here (windows.css rgba(8,8,10,.88)).
        if (w->property(SHEER).toBool() && !qobject_cast<QMenu*>(w) && !w->inherits("QComboBoxPrivateContainer"))
          QPainter(w).fillRect(w->rect(), VC_TIP_BAND);
        if (isGround(w) || isPointsPanel(w) || isWindowShell(w) || isConsoleScreen(w) || isChatWindow(w)) return paintOver(w, pe);
        const ViceShadow kind = shadows->of(w);
        if (kind == ViceShadow::NONE) return false;
        return paintInside(inside, w, [&] { return paintWithViceShadow(w, pe, kind); });
      }
      case QEvent::Enter: case QEvent::Leave: case QEvent::EnabledChange:
      case QEvent::MouseButtonPress: case QEvent::MouseButtonRelease:
        if (isViceTile(w) || isNamed(w, {"modalClosePill"})) w->update();
        return false;
      case QEvent::Show:
        insetWindow(w, true);
        if (auto* head = qobject_cast<QHeaderView*>(w)) clearHead(head, true);
        if (isCoordTable(w)) viceOuterBar(static_cast<QTableView*>(w), true);
        return false;
      case QEvent::Resize:
        if (auto* head = qobject_cast<QHeaderView*>(w)) clearHead(head, true);
        return false;
      case QEvent::LayoutRequest:
        if (w->property(WORN_MARGINS).isValid()) insetWindow(w, true);
        return false;
      case QEvent::Polish:
        if (isSheerPopup(w)) makeSheer(w, true);
        return false;
      default: return false;
    }
  }

  void ViceFrames::paintTile(QWidget* w) {
    QPainter p(w);
    paintViceTile(p, QRectF(w->rect()), stateOf(w), viceTokensNow());
  }

  // The widget's own paint first, then its card or rim, under its children.
  bool ViceFrames::paintOver(QWidget* w, QPaintEvent* e) {
    paintOwnFirst(inside, w, e);
    QPainter p(w);
    p.setClipRegion(e->region());
    if (isGround(w)) {
      const QRect box = wrapperBox(w);
      if (!box.isEmpty()) paintViceCard(p, viceCardPath(QRectF(box), /*dropsRight=*/true));
    } else if (isPointsPanel(w)) {
      paintViceCard(p, viceCardPath(QRectF(frameBoxOf(w)), /*dropsRight=*/false));
    } else if (isConsoleScreen(w)) {   // windows.css: border 16px solid --vc-c64-ink, inside the 3px black edge
      QPainterPath ring;
      ring.addRect(QRectF(w->rect()).adjusted(3, 3, -3, -3));
      ring.addRect(QRectF(w->rect()).adjusted(19, 19, -19, -19));
      p.fillPath(ring, QColor(VC_C64_INK));
    } else {
      if (isChatWindow(w)) p.fillRect(w->rect(), QBrush(viceCardTile(/*deep=*/true)));   // windows.css: the window card
      paintViceRim(p, QRectF(w->rect()));
    }
    return true;
  }

}  // namespace stencil::support
