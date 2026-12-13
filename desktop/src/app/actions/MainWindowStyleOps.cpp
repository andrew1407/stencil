#include "MainWindow.hpp"
#include "Notifications.hpp"
#include "windowSheets.hpp"
#include <QButtonGroup>
#include <QComboBox>
#include "CanvasWidget.hpp"
#include "RemoteSyncController.hpp"
#include "theme.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skin/skinSheet.hpp"

#include <QAbstractButton>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QSignalBlocker>
#include <QToolButton>
#include "../../support/sheets/solidBorders.hpp"

// Line style, filter/tint and colour-swatch appliers — the shared apply paths behind the
// toolbar controls and their context-menu twins. A filter pick is one undo step; `asUndoStep`
// false adopts one (a load, a peer, an undo) under the step already there.

namespace stencil::gui {




  void MainWindow::applyImageFilter(const QString& asked, bool asUndoStep) {
    // A pick this editor refuses (a viewer's, pair §6b) puts the controls back on the filter that stands.
    const bool refused = asUndoStep && !viewerRefusal(true).isEmpty();
    const QString mode = refused ? settings.imageFilter : asked;
    settings.imageFilter = mode;
    if (tools.imageFilter) {  // sync toolbar combo by canonical data value
      const int idx = tools.imageFilter->findData(mode);
      if (idx >= 0) {
        QSignalBlocker b(tools.imageFilter);
        tools.imageFilter->setCurrentIndex(idx);
      }
    }
    if (ctxMenu.filterButtons) {  // sync context-menu radio group (blocked so it doesn't re-apply)
      for (QAbstractButton* b : ctxMenu.filterButtons->buttons())
        if (b->property("filterValue").toString() == mode) {
          QSignalBlocker bl(b);
          b->setChecked(true);
          break;
        }
    }
    if (tools.filterColorBtn) tools.filterColorBtn->setVisible(mode == "custom");
    // Re-gate the export rows live so "Filter Only" shows/hides at once.
    parts.exportMenus.syncExportActions();
    if (refused) return;
    if (asUndoStep) canvas->commitFilter(mode, tools.filterColorValue);
    else canvas->setImageFilter(mode, tools.filterColorValue);
    persistSettings();
    if (!remote.reloading) projectHost.filterDirty = true;   // user changed the filter
    remoteSync->scheduleRemotePush();   // live co-edit: an adopted filter emits no changed()
  }

  void MainWindow::applyTintColor(const QColor& color, bool asUndoStep) {
    if (asUndoStep && !viewerRefusal(true).isEmpty()) return;
    tools.filterColorValue = color;
    settings.filterColor = color.name(QColor::HexRgb);
    if (tools.filterColorBtn) updateColorSwatch(tools.filterColorBtn, color);
    if (asUndoStep) canvas->commitFilter(settings.imageFilter, tools.filterColorValue);
    else canvas->setImageFilter(settings.imageFilter, tools.filterColorValue);
    persistSettings();
    if (!remote.reloading) projectHost.filterDirty = true;   // user changed the tint
    remoteSync->scheduleRemotePush();   // live co-edit: push tint changes to peers
  }


  // The browser uses <input type=color>.
  void MainWindow::updateColorSwatch(QToolButton* btn, const QColor& color) {
    // The same input palette as the spinboxes beside it, swatch drawn inside; re-run from
    // applyTheme.
    const Palette pal = themePalette(parts.theme.paintingDark(), settings.accentColor);
    const bool labelled = !btn->text().isEmpty();
    btn->setFixedHeight(26);
    if (labelled) btn->setMinimumWidth(46);
    else btn->setFixedWidth(46);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setProperty("colorSwatch", true);   // a field, never a skin's round lens
    const bool skin = support::skinTraits().hasSquareCorners;   // the chip included
    if (const auto own = support::skinLook().swatchLook())   // tiles.css input[type=color]: the skin's well in its pale rule
      btn->setStyleSheet(stencil::support::solidSheet(support::colorSwatchSheet(support::skinRgba(own->well), support::skinRgba(own->rim), support::skinRgba(own->rim),
                                                   pal.textMain.name(), labelled, own->radius)));
    else btn->setStyleSheet(stencil::support::solidSheet(support::colorSwatchSheet(pal, labelled, skin)));
    // A luminance-tuned outline keeps a colour near the input background visible in either theme.
    QPixmap pm(32, 16);
    pm.fill(Qt::transparent);
    {
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing, !skin);
      const bool lightFill = color.lightnessF() > 0.7;
      p.setPen(QPen(skin ? QColor(Qt::black)
                         : lightFill ? QColor(0, 0, 0, 102) : QColor(255, 255, 255, 102), 1));
      p.setBrush(color);
      const QRectF chip(0.5, 0.5, 31.0, 15.0);
      if (skin) p.drawRect(chip); else p.drawRoundedRect(chip, 4, 4);
    }
    btn->setIcon(QIcon(pm));
    btn->setIconSize(pm.size());
  }

  ExportMenus::Hooks MainWindow::exportMenusSeam() {
    return {this, &acts, [this] { return canvas; }, &settings};
  }

  StyleControls::Hooks MainWindow::styleControlsSeam() {
    return {[this] { return canvas; }, &settings, &tools, &ctxMenu, [this] { persistSettings(); },
            [this] { refreshActions(); }};
  }

  SettingsDialogs::Hooks MainWindow::settingsDialogsSeam() {
    SettingsDialogs::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.keys = &keys;
    h.popover = &parts.popover;
    h.settings = &settings;
    h.incognito = [this] { return projectHost.incognito; };
    h.chatDock = [this] { return chatDock; };
    h.chat = [this] { return chatSession.get(); };
    h.notify = [this] { return notify.data(); };
    h.applySettings = [this](const Settings& s) { applySettings(s, true); };
    h.previewAccent = [this](const QString& key) { key.isEmpty() ? parts.theme.endAccentPreview() : parts.theme.previewAccent(key); };
    h.settleAccentPreview = [this] { parts.theme.settleAccentPreview(); };
    h.execPopover = [this](QDialog& dlg, QAction* opener) { return execMaybePopover(dlg, opener); };
    h.refreshActions = [this] { refreshActions(); };
    return h;
  }

}  // namespace stencil::gui
