#include "widgetKind.hpp"
#include "SkinLookStrategy.hpp"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QToolBar>

#include <algorithm>

namespace stencil::support {

  namespace {
    const QToolBar* shownPart(const QWidget* ground, const char* name) {
      const auto* bar = ground->findChild<QToolBar*>(QLatin1String(name), Qt::FindDirectChildrenOnly);
      return bar && bar->isVisible() && isWrapperPart(bar) ? bar : nullptr;
    }
  }  // namespace

  bool isCapsTitle(const QWidget* w) { return qobject_cast<const QLabel*>(w) && isNamed(w, {"modalTitle", "chatHeaderTitle"}); }

  bool isGround(const QWidget* w) { return !w->isWindow() && qobject_cast<const QMainWindow*>(w); }

  bool isWrapperPart(const QWidget* w) {
    const QString n = w->objectName();
    return (n == QLatin1String("headerToolbar") || n == QLatin1String("mainToolbar")) && !w->property("fsBar").toBool();
  }

  WrapperParts wrapperParts(const QWidget* ground) { return {shownPart(ground, "headerToolbar"), shownPart(ground, "mainToolbar")}; }

  QRect wrapperBoxOf(const WrapperParts& parts) {
    QRect box;
    for (const QToolBar* bar : {parts.header, parts.controls})
      if (bar) box |= bar->geometry();
    // The gap under the box is the controls' bottom pad, trimmed only as far as the sliding row reaches past the
    // header: folded away, the header's own pad is the box's, and the bottom glides between the two (no jump).
    if (box.isEmpty() || !parts.controls) return box;
    const int past = parts.header ? parts.controls->geometry().bottom() - parts.header->geometry().bottom() : WRAP_GAP;
    return box.adjusted(0, 0, 0, -std::clamp(past, 0, WRAP_GAP));
  }

  void clipToWrapperBox(QWidget* bar) {
    if (!skinTraits().isWrapperClipped || !isWrapperPart(bar) || bar->objectName() != QLatin1String("mainToolbar")) return;
    QWidget* ground = bar->parentWidget();
    if (!ground || !isGround(ground)) return;
    if (ground->layout()) ground->layout()->activate();   // the box from this frame's geometry, not the last one's
    const QRect in = wrapperBox(ground).intersected(bar->geometry()).translated(-bar->pos());
    bar->setMask(in.isEmpty() ? QRect(-1, -1, 1, 1) : in);   // an empty region would clear the mask
  }

  bool isInsetTile(const QWidget* w) {   // tiles.css :not(.app-modal-close, .kw-chip-x)
    return widgetKindOf(w) == WidgetKind::TILE && !isNamed(w, {"modalClosePill"}) && !w->property("kwChip").toBool();
  }

  bool isLitOnHover(const QWidget* w) {
    return w->property("nameAffordance").toBool() || w->property("kwChip").toBool() || w->objectName() == QLatin1String("modalClosePill");
  }

  WidgetKind widgetKindOf(const QWidget* w) {
    // A compact menu's sheet leaves the tube to the light; the canvas tip lights itself (canvas/tooltip/tipLook.hpp).
    if (w && isNamed(w, {"canvasTooltip"})) return WidgetKind::NONE;
    if (w && qobject_cast<const QMenu*>(w)) return WidgetKind::WINDOW;
    if (!w || !w->styleSheet().isEmpty()) return WidgetKind::NONE;   // a control with a sheet of its own draws itself
    if (isNamed(w, {"mainToolbar", "headerToolbar", "canvasViewport", "coordStatus", "dropHintBar"}) ||
        isPointsPanel(w))   // backdrop.css .coordinates-panel: its tabs inside its tube
      return WidgetKind::FRAME;
    if (isNamed(w, {"modalShell", "searchComboPopup", "stencilAppTooltip", "accentPopover"})) return WidgetKind::WINDOW;
    if (auto* box = qobject_cast<const QComboBox*>(w)) return box->isEditable() ? WidgetKind::FIELD : WidgetKind::TILE;
    if (qobject_cast<const QAbstractSpinBox*>(w) || qobject_cast<const QPlainTextEdit*>(w) || qobject_cast<const QTextEdit*>(w))
      return WidgetKind::FIELD;
    if (qobject_cast<const QLineEdit*>(w)) {
      const QWidget* up = w->parentWidget();
      return up && (qobject_cast<const QAbstractSpinBox*>(up) || qobject_cast<const QComboBox*>(up)) ? WidgetKind::NONE : WidgetKind::FIELD;
    }
    if (w->property("kwChip").toBool()) return w->underMouse() ? WidgetKind::TILE : WidgetKind::NONE;   // glow.css .kw-chip:hover
    const auto* button = qobject_cast<const QAbstractButton*>(w);
    if (!button || !(w->inherits("QToolButton") || w->inherits("QPushButton") || isNamed(w, {"formulaPill"}))) return WidgetKind::NONE;
    const QWidget* up = w->parentWidget();
    if (up && (up->inherits("QTabBar") || up->inherits("QAbstractScrollArea") || up->inherits("QCalendarWidget"))) return WidgetKind::NONE;
    if (isNamed(w, {"modalClosePill"})) return w->underMouse() ? WidgetKind::TILE : WidgetKind::NONE;   // a hairline pill, lit hovered
    if (isNamed(w, {"pointDelBtn", "qt_toolbar_ext_button", "tlGlyph"})) return WidgetKind::NONE;   // tlGlyph: a board key's picture
    if (w->objectName().startsWith(QLatin1String("accentRow-"))) return WidgetKind::NONE;   // a menu row, not a tile
    if (w->property("nameAffordance").toBool())   // tiles.css .name-edit-btn: a tile while shown, unlit while painted out
      return w->property("stencilPaintedOut").toBool() ? WidgetKind::NONE : WidgetKind::TILE;
    if (isLitOnHover(w) && !w->underMouse()) return WidgetKind::NONE;
    return WidgetKind::TILE;
  }

  QRect frameBoxOf(const QWidget* w) {
    if (!isPointsPanel(w)) return w->rect();
    QRect box;
    for (const char* name : {"selPanelTitle", "selPanelCard"})
      if (const auto* part = w->findChild<QWidget*>(QLatin1String(name)); part && part->isVisible())
        box |= QRect(part->mapTo(w, QPoint(0, 0)), part->size());
    return box.isEmpty() ? w->rect() : box;
  }

}  // namespace stencil::support
