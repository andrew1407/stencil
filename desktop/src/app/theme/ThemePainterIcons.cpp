#include "MainWindow.hpp"
#include "ThemePainter.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "iconMotion.hpp"
#include "iconSet.hpp"
#include "skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "theme.hpp"
#include "../../support/control/swap/controlSwap.hpp"

#include <QPainter>
#include <QPixmap>

// MainWindow theming: applyTheme() and the icon restyling passes.

namespace stencil::gui {

  namespace {
    // A menu row's check box (browser .ctx-check: 15px beside 16px glyphs, so size - 2 here), the
    // tick inside it when on.
    QIcon menuCheckBox(bool on, const QColor& ink, int size) {
      QIcon out;
      for (const qreal dpr : {1.0, 2.0})
        for (const bool hot : {false, true}) {
          QPixmap pm(QSize(size, size) * dpr);
          pm.setDevicePixelRatio(dpr);
          pm.fill(Qt::transparent);
          QPainter p(&pm);
          p.setRenderHint(QPainter::Antialiasing, true);
          const double side = size - 2;
          const QRectF box((size - side) / 2.0, (size - side) / 2.0, side, side);
          if (!support::skinLook().paintCheckBox(p, box, on, hot)) {
            p.setPen(QPen(ink, 1.25));
            p.drawRoundedRect(box.adjusted(0.6, 0.6, -0.6, -0.6), 3.5, 3.5);
            if (on) ctl::paintCheckTick(p, box, ctl::menuTickArt(ink));
          }
          // A highlighted row asks for Active or Selected; Qt's generated ones washed the box in the highlight.
          for (const QIcon::Mode m : hot ? std::initializer_list<QIcon::Mode>{QIcon::Active, QIcon::Selected} : std::initializer_list<QIcon::Mode>{QIcon::Normal})
            for (const QIcon::State st : {QIcon::Off, QIcon::On}) out.addPixmap(pm, m, st);
        }
      return out;
    }
  }  // namespace

  // Glyph names mirror browser/js/ui/toolbar/toolbar.js. Null-guarded.
  namespace {
    // A glass or neon skin's chips wear its own glyph colour (tiles.css: every .ic in the control's neon).
    QColor chipInk(const QColor& skinGlyph, const QColor& onAccent) {
      return support::skinTraits().hasGlassToggles || support::skinTraits().hasNeonGlyphs ? skinGlyph : onAccent;
    }
  }  // namespace

  void ThemePainter::setActionIcon(QAction* a, const char* name, const QColor& ink, bool danger) {
    if (!a) return;
    a->setIcon(themedIcon(QString::fromLatin1(name), ink, TOOL_ICON));
    hooks.painted->iconNames.insert(a, QString::fromLatin1(name));
    // Destructive actions carry the neutral menu glyph (browser: .ctx-icon is --text-muted);
    // dangerIcons drives the button fill.
    if (danger) hooks.tools->dangerIcons.insert(a);
    else hooks.tools->dangerIcons.remove(a);
  }

  void ThemePainter::styleActionIcons(bool dark, const QColor& iconColor) {
    hooks.painted->iconColor = iconColor;
    styleEditActionIcons(iconColor);
    styleViewActionIcons(dark, iconColor);
    // Toolbuttons without a QAction. The ✓/✗ take the same accent-filled chip as the ✎/🎨 they
    // replace; a QIcon is the only way in.
    const QColor affordanceInk = chipInk(iconColor, themePalette(dark, hooks.settings->accentColor).onAccent);
    const auto affordanceIcon = [&](const char* glyph) {
      // A plain themedIcon, not a composed pixmap: the icon-motion filter finds it by QIcon::cacheKey.
      return themedIcon(glyph, affordanceInk, NAME_CHIP_GLYPH);
    };
    if (hooks.nameBar->edit) hooks.nameBar->edit->setIcon(affordanceIcon("pencil"));
    if (hooks.nameBar->colorBtn) hooks.nameBar->colorBtn->setIcon(affordanceIcon("palette"));
    if (hooks.nameBar->copyBtn) hooks.nameBar->copyBtn->setIcon(affordanceIcon("copy"));
    if (hooks.nameBar->accept) hooks.nameBar->accept->setIcon(affordanceIcon("check"));
    if (hooks.nameBar->cancel) hooks.nameBar->cancel->setIcon(affordanceIcon("x"));
    // blankColorBtn's icon is a live swatch; the Draw toggles repaint through their face
    // (support/theme/faceSwap.hpp).
    syncDrawModeFace(hooks.canvas() && hooks.canvas()->getDrawMode() == CanvasWidget::DrawMode::RECT, false);
    styleDangerToolButtons();          // filled-red trash buttons (browser .danger parity)
    restyleContextToggles(iconColor);  // theme-text (not accent) checkbox/radio indicators
  }

  void ThemePainter::styleEditActionIcons(const QColor& iconColor) {
    const auto set = [&](QAction* a, const char* name) { setActionIcon(a, name, iconColor); };
    const auto setDanger = [&](QAction* a, const char* name) { setActionIcon(a, name, iconColor, true); };
    set(hooks.acts->open, "image");
    set(hooks.acts->openAnother, "external");
    set(hooks.acts->links, "link");
    set(hooks.acts->description, "description");
    set(hooks.acts->keywords, "keywords");
    set(hooks.acts->connect, "server"), set(hooks.acts->pair, "peers");
    set(hooks.acts->openIn, "monitor");
    set(hooks.acts->copyProject, "duplicate");
    set(hooks.acts->crop, "crop");
    set(hooks.acts->rotateLeft, "rotate-ccw");
    set(hooks.acts->rotateRight, "rotate-cw");
    set(hooks.acts->flipImage, "flip-horizontal");
    set(hooks.acts->cycleFilter, "image");
    set(hooks.acts->cycleFilterPrev, "image");
    set(hooks.acts->startDraw, "play");
    set(hooks.acts->stopDraw, "stop");
    set(hooks.acts->newLine, "plus");
    set(hooks.acts->undo, "undo");
    setDanger(hooks.acts->clearAll, "eraser");
    set(hooks.acts->downloadJson, "file-down");
    set(hooks.acts->copyLayout, "clipboard");
    set(hooks.acts->uploadJson, "file-up");
    set(hooks.acts->console, "terminal");
    set(hooks.acts->script, "script");
    set(hooks.acts->redo, "redo");
    set(hooks.acts->deleteLast, "minus");
    setDanger(hooks.acts->deleteLine, "trash");
    set(hooks.acts->deletePoint, "x");
    set(hooks.acts->deselect, "x");
    set(hooks.acts->zoomIn, "plus");
    set(hooks.acts->zoomOut, "minus");
    set(hooks.acts->fit, "fit");
    // The row's icon is its check box (browser .ctx-check): empty when off, the tick inside when on,
    // in the menu's text colour. Webcore keeps its pixel QMenu::indicator tick.
    for (QAction* a : {hooks.acts->showPoints, hooks.acts->showLines}) {
      if (!a) continue;
      const auto tick = [this, a] {
        if (ActionIconMotionRunner* r = icm::runnerOfAction(a)) delete r;
        a->setIcon(support::skinTraits().hasMenuCheckIcons ? menuCheckBox(a->isChecked(), hooks.painted->iconColor, TOOL_ICON)
                                                           : QIcon());
      };
      tick();
      if (!a->property("tickSync").toBool()) {
        a->setProperty("tickSync", true);
        QObject::connect(a, &QAction::toggled, &w, tick);
      }
    }
  }

  void ThemePainter::styleViewActionIcons(bool dark, const QColor& iconColor) {
    const auto set = [&](QAction* a, const char* name) { setActionIcon(a, name, iconColor); };
    const auto setDanger = [&](QAction* a, const char* name) { setActionIcon(a, name, iconColor, true); };
    set(hooks.acts->panel, hooks.acts->panel && hooks.acts->panel->isChecked() ? "chevron-right" : "chevron-left");
    set(hooks.acts->toolbars, "chevron-up");   // top-menu (toolbars) show/hide, View menu only
    set(hooks.acts->chat, "sparkle");          // AI Assistant chat dock (browser sparkle parity)
    // Each toggle's hover moves the way the click will (iconMotion.json maximize / minimize;
    // browser: fullscreen/layer.js).
    set(hooks.acts->fullscreen, hooks.fullscreen->state.active ? "minimize" : "maximize");
    set(hooks.acts->fullscreenWindow, hooks.fullscreen->state.active && hooks.fullscreen->state.inWindow ? "minimize" : "monitor");
    set(hooks.acts->tooltip, "message");
    set(hooks.acts->allowFormulas, "function");
    for (QAction* u : {hooks.units->unitCm, hooks.units->unitMm, hooks.units->unitIn}) set(u, "ruler");
    // Always the mask glyph, but REGISTERED like the rest: the ghost toggle's ink flips to
    // on-accent when it lights up, and only a named glyph is repainted for that.
    set(hooks.acts->incognito, "incognito");
    set(hooks.acts->settings, "palette");
    set(hooks.acts->accent, "palette");   // Settings section: the accent/visuals popover
    set(hooks.acts->projects, "layers");          // browser projects-btn glyph (layers, not folder)
    set(hooks.acts->newProject, "file-text");
    set(hooks.acts->saveProject, "save");
    set(hooks.acts->saveProjectFile, "save");     // Projects toolbar: Download Project (.stencil)
    set(hooks.acts->openProjectFile, "folder");   // Projects toolbar: Open Project (.stencil)
    set(hooks.acts->stencilLiveSync, "refresh-cw");  // Projects toolbar: live sync to file
    // The two destructive ones keep the danger tint; a plain set() here would repaint them neutral.
    setDanger(hooks.acts->deleteProjectFile, "project-delete");
    setDanger(hooks.acts->clearProject, "trash");
    set(hooks.acts->closeProject, "x");           // closes, removes nothing: no danger tint
    set(hooks.acts->saveSession, "clipboard");
    set(hooks.acts->pasteLayout, "paste");
    // Always the "Current" glyph, whichever variant they perform (browser: export/optionsMenu.js
    // VARIANT_ICONS).
    set(hooks.acts->saveImage, "download");        // browser save-image glyph (download)
    set(hooks.acts->copyImage, "copy");
    set(hooks.acts->saveImageCurrentRow, "download");   // "Current"'s own row — same glyph as the primary
    set(hooks.acts->copyImageCurrentRow, "copy");
    // Split siblings and fixed variants each get their own glyph (browser: contextMenu.js copyImg-
    // sub/dlImg-sub).
    set(hooks.acts->saveImageSplit, "compare");
    set(hooks.acts->copyImageSplit, "compare");
    set(hooks.acts->copyImageTint, "palette");
    set(hooks.acts->saveImageOriginal, "image");
    set(hooks.acts->saveImageTint, "palette");
    set(hooks.acts->copyImageOriginal, "image");
    set(hooks.acts->shareImage, "share");
    set(hooks.acts->pasteImage, "paste");
    // Browser pair: the gear opens Shortcuts, the question mark opens Help (browser/js/ui/toolbar/toolbar.js).
    set(hooks.acts->info, "help");
    set(hooks.acts->shortcuts, "gear");
    set(hooks.acts->quit, "power"), set(hooks.acts->closeWindow, "x");
    set(hooks.ctxMenu->drawLineNow, "line");
    set(hooks.ctxMenu->drawRectNow, "rect");
    // Shows the destination scheme. Through `set`, not setIcon: only a registered glyph gets the
    // white-on-fill pass.
    set(hooks.acts->theme, dark ? "sun" : "moon");
  }

}  // namespace stencil::gui
