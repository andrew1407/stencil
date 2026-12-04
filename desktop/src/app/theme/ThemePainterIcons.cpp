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
#include "../../support/vice/inks.hpp"

#include <QPainter>
#include <QPixmap>

// MainWindow theming: applyTheme() and the icon restyling passes.

namespace stencil::gui {

  namespace {
    // vice/windows.css .ctx-check: a pink 1px rim on a 1px black drop; ticked, filled pink with the dark accent tick
    // (theme.css --accent-tick on a light accent, as --vc-pink always is).
    void paintViceBox(QPainter& p, const QRectF& box, bool on) {
      const support::ViceTokens& vc = support::viceTokensNow();
      const QRectF rim = box.adjusted(0.5, 0.5, -1.5, -1.5);
      p.setPen(QPen(vc.black, 1));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(rim.translated(1, 1), 3, 3);   // contextMenu.css .ctx-check radius
      p.setPen(QPen(vc.pink, 1));
      p.setBrush(on ? QBrush(vc.pink) : QBrush(Qt::NoBrush));
      p.drawRoundedRect(rim, 3, 3);
      if (!on) return;
      const QRectF t(rim.center().x() - 6, rim.center().y() - 6, 12, 12);   // the tick's 12px at the 16 grid
      const auto at = [&t](qreal x, qreal y) { return QPointF(t.left() + x * 12 / 16, t.top() + y * 12 / 16); };
      p.setPen(QPen(QColor(0x1a, 0x1a, 0x1a), 2.4 * 12 / 16, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      p.drawPolyline(QPolygonF{at(3.5, 8.5), at(6.4, 11.4), at(12.5, 4.5)});
    }

    // A menu row's check box (browser .ctx-check: 15px beside 16px glyphs, so size - 2 here), the
    // tick inside it when on.
    QIcon menuCheckBox(bool on, const QColor& ink, int size) {
      QIcon out;
      for (const qreal dpr : {1.0, 2.0}) {
        QPixmap pm(QSize(size, size) * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        const double side = size - 2;
        const QRectF box((size - side) / 2.0, (size - side) / 2.0, side, side);
        if (support::isVice()) paintViceBox(p, box, on);
        else {
          p.setPen(QPen(ink, 1.25));
          p.drawRoundedRect(box.adjusted(0.6, 0.6, -0.6, -0.6), 3.5, 3.5);
          if (on) ctl::paintCheckTick(p, box, ctl::menuTickArt(ink));
        }
        out.addPixmap(pm);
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

  void ThemePainter::styleActionIcons(bool dark, const QColor& iconColor) {
    w.painted.iconColor = iconColor;
    const int s = TOOL_ICON;
    auto set = [&](QAction* a, const char* name) {
      if (!a) return;
      a->setIcon(themedIcon(QString::fromLatin1(name), iconColor, s));
      w.painted.iconNames.insert(a, QString::fromLatin1(name));
      w.tools.dangerIcons.remove(a);
    };
    // Destructive actions carry the neutral menu glyph (browser: .ctx-icon is --text-muted);
    // dangerIcons drives the button fill.
    auto setDanger = [&](QAction* a, const char* name) {
      if (!a) return;
      a->setIcon(themedIcon(QString::fromLatin1(name), iconColor, s));
      w.painted.iconNames.insert(a, QString::fromLatin1(name));
      w.tools.dangerIcons.insert(a);
    };
    set(w.acts.open, "image");
    set(w.acts.openAnother, "external");
    set(w.acts.links, "link");
    set(w.acts.description, "description");
    set(w.acts.keywords, "keywords");
    set(w.acts.connect, "server"), set(w.acts.pair, "peers");
    set(w.acts.openIn, "monitor");
    set(w.acts.copyProject, "duplicate");
    set(w.acts.crop, "crop");
    set(w.acts.rotateLeft, "rotate-ccw");
    set(w.acts.rotateRight, "rotate-cw");
    set(w.acts.flipImage, "flip-horizontal");
    set(w.acts.cycleFilter, "image");
    set(w.acts.cycleFilterPrev, "image");
    set(w.acts.startDraw, "play");
    set(w.acts.stopDraw, "stop");
    set(w.acts.newLine, "plus");
    set(w.acts.undo, "undo");
    setDanger(w.acts.clearAll, "eraser");
    set(w.acts.downloadJson, "file-down");
    set(w.acts.copyLayout, "clipboard");
    set(w.acts.uploadJson, "file-up");
    set(w.acts.console, "terminal");
    set(w.acts.script, "script");
    setDanger(w.acts.clearProject, "trash");
    set(w.acts.settings, "palette");
    set(w.acts.info, "help");
    set(w.acts.redo, "redo");
    set(w.acts.deleteLast, "minus");
    setDanger(w.acts.deleteLine, "trash");
    set(w.acts.deletePoint, "x");
    set(w.acts.deselect, "x");
    set(w.acts.zoomIn, "plus");
    set(w.acts.zoomOut, "minus");
    set(w.acts.fit, "fit");
    // The row's icon is its check box (browser .ctx-check): empty when off, the tick inside when on,
    // in the menu's text colour. Webcore keeps its pixel QMenu::indicator tick.
    for (QAction* a : {w.acts.showPoints, w.acts.showLines}) {
      if (!a) continue;
      const auto tick = [this, a] {
        if (ActionIconMotionRunner* r = icm::runnerOfAction(a)) delete r;
        a->setIcon(support::skinTraits().hasMenuCheckIcons ? menuCheckBox(a->isChecked(), w.painted.iconColor, TOOL_ICON)
                                                           : QIcon());
      };
      tick();
      if (!a->property("tickSync").toBool()) {
        a->setProperty("tickSync", true);
        QObject::connect(a, &QAction::toggled, &w, tick);
      }
    }
    set(w.acts.panel, w.acts.panel && w.acts.panel->isChecked() ? "chevron-right" : "chevron-left");
    set(w.acts.toolbars, "chevron-up");   // top-menu (toolbars) show/hide, View menu only
    set(w.acts.chat, "sparkle");          // AI Assistant chat dock (browser sparkle parity)
    // Each toggle's hover moves the way the click will (iconMotion.json maximize / minimize;
    // browser: fullscreen/layer.js).
    set(w.acts.fullscreen, w.fs.active ? "minimize" : "maximize");
    set(w.acts.fullscreenWindow, w.fs.active && w.fs.inWindow ? "minimize" : "monitor");
    set(w.acts.tooltip, "message");
    set(w.acts.allowFormulas, "function");
    for (QAction* u : {w.units.unitCm, w.units.unitMm, w.units.unitIn}) set(u, "ruler");
    // Always the mask glyph, but REGISTERED like the rest: the ghost toggle's ink flips to
    // on-accent when it lights up, and only a named glyph is repainted for that.
    set(w.acts.incognito, "incognito");
    set(w.acts.settings, "palette");
    set(w.acts.accent, "palette");   // Settings section: the accent/visuals popover
    set(w.acts.projects, "layers");          // browser projects-btn glyph (layers, not folder)
    set(w.acts.newProject, "file-text");
    set(w.acts.saveProject, "save");
    set(w.acts.saveProjectFile, "save");     // Projects toolbar: Download Project (.stencil)
    set(w.acts.openProjectFile, "folder");   // Projects toolbar: Open Project (.stencil)
    set(w.acts.stencilLiveSync, "refresh-cw");  // Projects toolbar: live sync to file
    // The two destructive ones keep the danger tint; a plain set() here would repaint them neutral.
    setDanger(w.acts.deleteProjectFile, "trash");
    setDanger(w.acts.clearProject, "trash");
    set(w.acts.closeProject, "x");           // closes, removes nothing: no danger tint
    set(w.acts.saveSession, "clipboard");
    set(w.acts.downloadJson, "file-down");
    set(w.acts.uploadJson, "file-up");
    set(w.acts.console, "terminal");
    set(w.acts.script, "script");
    set(w.acts.copyLayout, "clipboard");
    set(w.acts.pasteLayout, "paste");
    // Always the "Current" glyph, whichever variant they perform (browser: export/optionsMenu.js
    // VARIANT_ICONS).
    set(w.acts.saveImage, "download");        // browser save-image glyph (download)
    set(w.acts.copyImage, "copy");
    set(w.acts.saveImageCurrentRow, "download");   // "Current"'s own row — same glyph as the primary
    set(w.acts.copyImageCurrentRow, "copy");
    // Split siblings and fixed variants each get their own glyph (browser: contextMenu.js copyImg-
    // sub/dlImg-sub).
    set(w.acts.saveImageSplit, "compare");
    set(w.acts.copyImageSplit, "compare");
    set(w.acts.copyImageTint, "palette");
    set(w.acts.saveImageOriginal, "image");
    set(w.acts.saveImageTint, "palette");
    set(w.acts.copyImageOriginal, "image");
    set(w.acts.shareImage, "share");
    set(w.acts.pasteImage, "paste");
    // Browser pair: the gear opens Shortcuts, the question mark opens Help (browser/js/ui/toolbar/toolbar.js).
    set(w.acts.info, "help");
    set(w.acts.shortcuts, "gear");
    set(w.acts.quit, "power"), set(w.acts.closeWindow, "x");
    set(w.ctxMenu.drawLineNow, "line");
    set(w.ctxMenu.drawRectNow, "rect");
    set(w.acts.theme, dark ? "sun" : "moon");
    // Shows the destination scheme. Through `set`, not setIcon: only a registered glyph gets the
    // white-on-fill pass.

    // Toolbuttons without a QAction. The ✓/✗ take the same accent-filled chip as the ✎/🎨 they
    // replace; a QIcon is the only way in.
    const QColor affordanceInk = chipInk(iconColor, themePalette(dark, w.settings.accentColor).onAccent);
    const auto affordanceIcon = [&](const char* glyph) {
      // A plain themedIcon, not a composed pixmap: the icon-motion filter finds it by QIcon::cacheKey.
      return themedIcon(glyph, affordanceInk, NAME_CHIP_GLYPH);
    };
    if (w.nameBar.edit) w.nameBar.edit->setIcon(affordanceIcon("pencil"));
    if (w.nameBar.colorBtn) w.nameBar.colorBtn->setIcon(affordanceIcon("palette"));
    if (w.nameBar.copyBtn) w.nameBar.copyBtn->setIcon(affordanceIcon("copy"));
    if (w.nameBar.accept) w.nameBar.accept->setIcon(affordanceIcon("check"));
    if (w.nameBar.cancel) w.nameBar.cancel->setIcon(affordanceIcon("x"));
    // blankColorBtn's icon is a live swatch; the Draw toggles repaint through their face
    // (support/theme/faceSwap.hpp).
    syncDrawModeFace(w.canvas && w.canvas->getDrawMode() == CanvasWidget::DrawMode::RECT, false);
    styleDangerToolButtons();          // filled-red trash buttons (browser .danger parity)
    restyleContextToggles(iconColor);  // theme-text (not accent) checkbox/radio indicators
  }

}  // namespace stencil::gui
