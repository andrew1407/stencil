#include "StyleControls.hpp"
#include "ContextMenuParts.hpp"
#include "ToolbarControls.hpp"
#include "fileStore.hpp"
#include <QActionGroup>
#include <QComboBox>
#include "CanvasWidget.hpp"

// Line style, filter/tint and colour-swatch appliers — the shared apply paths behind the
// toolbar controls and their context-menu twins.

namespace stencil::gui {

  // Mirrors the browser change handlers (drawingApp.js:155-178). Defaults only — never the
  // selection.
  QColor StyleControls::effectiveDefaultPointColor() const {
    const QColor c(hooks.settings->defaultPointColor);
    return (!hooks.settings->defaultPointColor.isEmpty() && c.isValid()) ? c : hooks.tools->lineColorValue;
  }

  void StyleControls::onLineStyleControlChanged() {
    hooks.canvas()->setDefaults(hooks.settings->defaultColor, hooks.settings->defaultThickness,
                         hooks.settings->defaultPointSize, hooks.settings->defaultStyle,
                         hooks.settings->defaultPointColor);
    hooks.persistSettings();
  }

  // One apply path for toolbar + context-menu twins. Setting an exclusive QAction's checked state
  // emits toggled(), not triggered(), so no re-entry. Transient view state, not persisted.
  void StyleControls::setCompareModeUi(const QString& mode) {
    hooks.canvas()->setCompareMode(mode);
    if (hooks.tools->compareCombo) {
      const int idx = hooks.tools->compareCombo->findData(mode);
      if (idx >= 0 && idx != hooks.tools->compareCombo->currentIndex()) {
        QSignalBlocker b(hooks.tools->compareCombo);
        hooks.tools->compareCombo->setCurrentIndex(idx);
      }
    }
    if (hooks.ctxMenu->compareGroup) {
      for (QAction* a : hooks.ctxMenu->compareGroup->actions())
        if (a->data().toString() == mode) { a->setChecked(true); break; }
    }
    hooks.refreshActions();   // read-only view gates the editing actions + their shortcuts
  }

  void StyleControls::applyLineStyle(const QString& style) {
    hooks.settings->defaultStyle = style;
    if (hooks.tools->lineStyle) {  // sync toolbar combo by canonical data value
      const int idx = hooks.tools->lineStyle->findData(style);
      if (idx >= 0) {
        QSignalBlocker b(hooks.tools->lineStyle);
        hooks.tools->lineStyle->setCurrentIndex(idx);
      }
    }
    if (hooks.ctxMenu->lineStyleGroup) {  // sync context-menu radio group
      for (QAction* a : hooks.ctxMenu->lineStyleGroup->actions())
        if (a->data().toString() == style) { a->setChecked(true); break; }
    }
    onLineStyleControlChanged();
  }
}  // namespace stencil::gui
