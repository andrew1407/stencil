#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "ThemePainter.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "../../support/theme/faceSwap.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "ProjectTitleController.hpp"
#include "theme.hpp"
#include "../../support/skinPrefs.hpp"
#include <QComboBox>
#include <QLabel>
#include <QScrollArea>

#include <QButtonGroup>
#include <QCheckBox>
#include <QDir>
#include "../../support/sheets/solidBorders.hpp"

// MainWindow's theming: the toolbar button fills and the menu-hosted controls.

namespace stencil::gui {

  // The only place the danger red appears. Must run again once the toolbars exist.
  void ThemePainter::styleDangerToolButtons() {
    for (QToolButton* b : w.findChildren<QToolButton*>()) {
      QAction* a = b->defaultAction();
      if (!a) continue;
      // Only tagged section buttons take a fill; a toggle stays a bordered ghost, as in the browser.
      const QVariant sect = b->property("toolSection");
      if (!sect.isValid()) continue;
      // The Start/Stop toggle opts out: its accent says which state it is in. Both actions restore
      // its face, since either enable re-copies a glyph.
      if (b == hooks.tools->startDrawBtn) {
        b->setProperty("toolFill", QString());
        if (!b->property("fillSync").toBool()) {
          b->setProperty("fillSync", true);
          // A repaint, not a transition: the state change comes through refreshActions and must
          // not be pre-empted.
          for (QAction* state : {hooks.acts->startDraw, hooks.acts->stopDraw})
            QObject::connect(state, &QAction::changed, b, [b] { repaintFace(b); });
        }
        syncDrawToggleFace(hooks.canvas() && hooks.canvas()->getIsDrawing(), false);
        b->style()->unpolish(b);
        b->style()->polish(b);
        b->update();
        continue;
      }
      // No fill for a checkable toggle, where the accent means "on" (browser #chat-btn .active);
      // everything that acts on press takes the fill. Fullscreen is filled in both states.
      const bool alwaysFilled = (a == hooks.acts->fullscreen);
      const QString fill = (a->isCheckable() && !alwaysFilled)
                               ? QString()
                               : (hooks.tools->dangerIcons.contains(a) ? QStringLiteral("danger")
                                                           : QStringLiteral("accent"));
      b->setProperty("toolFill", fill);
      // Every unfilled toggle is the bordered ghost, whichever cluster holds it (browser #chat-btn).
      b->setProperty("toolGhostBox", fill.isEmpty());
      const auto paint = [this, a, b] {
        const auto name = hooks.painted->iconNames.constFind(a);
        if (name != hooks.painted->iconNames.constEnd()) {
          const QColor ink = hooks.toolButtonIconColor(a, hooks.painted->iconColor, b);
          const QIcon ring = support::skinLook().toolIcon(name.value(), hooks.tools->dangerIcons.contains(a), TOOL_ICON, b->devicePixelRatioF());
          b->setIcon(ring.isNull() ? themedIcon(name.value(), ink, TOOL_ICON) : ring);
        }
        // The compound [toolFill="danger"]:disabled selector needs a re-polish on every enabled
        // flip, or a disabled Clear keeps its red.
        b->style()->unpolish(b);
        b->style()->polish(b);
      };
      paint();
      // A QToolButton re-copies its action's icon on every ActionChanged, before changed() is
      // emitted, so repainting from the signal lands last.
      if (!b->property("fillSync").toBool()) {
        b->setProperty("fillSync", true);
        QObject::connect(a, &QAction::changed, b, paint);
      }
      b->update();
    }
  }

  // Menu-hosted checkboxes/radios take the theme text colour, not the accent; glyphs are cached in the
  // window's own temp dir keyed by hex, so a switch never serves a stale QSS image.
  void ThemePainter::restyleContextToggles(const QColor& textColor) {
    if (!glyphDir) glyphDir = std::make_unique<QTemporaryDir>();
    if (!glyphDir->isValid()) return;
    const QString hex = textColor.name().mid(1);  // "rrggbb"
    const QString checkPath = glyphDir->filePath("ctx-check-" + hex + ".png");
    const QString dotPath = glyphDir->filePath("ctx-dot-" + hex + ".png");
    if (!QFileInfo::exists(checkPath))
      themedIcon("check", textColor, 12).pixmap(12, 12).save(checkPath, "PNG");
    if (!QFileInfo::exists(dotPath)) {
      QPixmap dot(12, 12);
      dot.fill(Qt::transparent);
      {
        QPainter p(&dot);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(textColor);
        p.drawEllipse(3, 3, 6, 6);
      }  // painter destroyed before save
      dot.save(dotPath, "PNG");
    }
    const QString css = support::contextToggleSheet(textColor, checkPath, dotPath);
    QList<QWidget*> toggles = {hooks.ctxMenu->tooltipEnableCheck, hooks.ctxMenu->ttPageCheck, hooks.ctxMenu->ttScreenCheck,
                               hooks.ctxMenu->ttCoordsCheck, hooks.ctxMenu->allowFormulas};
    if (hooks.ctxMenu->filterButtons)
      for (QAbstractButton* b : hooks.ctxMenu->filterButtons->buttons()) toggles.append(b);
    for (QWidget* toggle : toggles)
      if (toggle) toggle->setStyleSheet(stencil::support::solidSheet(css));
  }
  // The applyTheme part a settings change can move with the palette standing: the chips, the fit pair's
  // ink, the hint and the drop hint (their keys), the canvas ground and the overlays' places.
  void ThemePainter::restyleSettingsLook(const Palette& pal, const QColor& iconCol) {
    // The fit pair's glyphs are inked from the palette's Text (motionIcons.cpp reink); a neon skin lights them as its icons.
    for (QComboBox* c : {hooks.tools->pageFit, hooks.tools->pageAnchor})
      if (c) { QPalette cp = c->palette(); cp.setColor(QPalette::Text, support::skinTraits().hasNeonGlyphs ? iconCol : pal.inputText); c->setPalette(cp); }
    // The colour chips' palette frame (updateColorSwatch) is re-issued after the snapshot like
    // every other themed control.
    if (hooks.tools->lineColorBtn) hooks.updateColorSwatch(hooks.tools->lineColorBtn, hooks.tools->lineColorValue);
    if (hooks.tools->pointColorBtn) hooks.updateColorSwatch(hooks.tools->pointColorBtn, hooks.styleControls->effectiveDefaultPointColor());
    if (hooks.tools->filterColorBtn) hooks.updateColorSwatch(hooks.tools->filterColorBtn, hooks.tools->filterColorValue);
    if (hooks.nameBar->blankColorBtn && hooks.nameBar->blankColorBtn->isVisible()) {
      const QColor blank(hooks.projectHost->docSource.blankColor);
      hooks.updateColorSwatch(hooks.nameBar->blankColorBtn, blank.isValid() ? blank : QColor(Qt::white));
    }
    if (hooks.tools->statusHint) hooks.tools->statusHint->setStyleSheet(stencil::support::solidSheet(support::statusHintSheet()));   // a skin lights it its own way
    hooks.positionOverlayArrows();   // re-tint the Controls-pill chevron + the panel re-open tab
    sizeViewToggles();
    QPalette vp;
    vp.setColor(QPalette::Window, pal.bgCanvas);
    hooks.scroll()->viewport()->setAutoFillBackground(!support::skinTraits().isGroundSeeThrough);
    if (hooks.canvas()) hooks.canvas()->setAutoFillBackground(!support::skinTraits().isGroundSeeThrough);   // QScrollArea::setWidget filled it
    hooks.scroll()->viewport()->setPalette(vp);
    // The drop hint's bulb and keycaps are pictures holding literal colours, so the whole line is rebuilt.
    refreshDropHint();
    restyleImageSizeInfo();
    hooks.projectTitle()->applyProjectNameStyle(false);
  }

  // A toolbar glyph takes its ground's on-colour (theme.hpp onAccentInk, or white on danger red).
  QColor MainWindow::toolButtonIconColor(QAction* act, const QColor& normal, const QToolButton* b) const {
    if (support::skinTraits().hasGlassToggles)   // glass carries the ink, a lit toggle's gel its own (qss/aqua/chrome.qss)
      return act && act->isChecked() && act->isEnabled() ? support::skinGlass().onGel : normal;
    if (support::skinTraits().hasNeonGlyphs)
      return tools.dangerIcons.contains(act) ? themePalette(resolveDark(settings.themeMode), settings.accentColor).danger : normal;
    if (!b)
      for (const QToolButton* each : findChildren<QToolButton*>())
        if (each->defaultAction() == act) { b = each; break; }
    if (b && b->defaultAction() == act) {
      const QString fill = b->property("toolFill").toString();
      // A ghost toggle takes the accent's ink only while it is ON (qss/app/toolButtons.qss toolGhostBox:checked).
      const bool litGhost = b->property("toolGhostBox").toBool() && act->isChecked() && act->isEnabled();
      if (fill == QLatin1String("danger")) return QColor(Qt::white);
      if (!fill.isEmpty() || litGhost) return themePalette(resolveDark(settings.themeMode), settings.accentColor).onAccent;
    }
    return tools.dangerIcons.contains(act) ? QColor(Qt::white) : normal;
  }

}  // namespace stencil::gui

