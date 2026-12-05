// MainWindow's data actions (clipboard + layout/image export), routed through DataExportController.
#include "MainWindow.hpp"
#include "ActionsBuilder.hpp"
#include "DataExportController.hpp"
#include "StencilFileSync.hpp"
#include "../../support/share/shareImage.hpp"    // isShareSheetAvailable — no Share button on Linux
#include <QClipboard>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>

namespace stencil::gui {

  namespace {
    // Ctrl/⌘C belongs to the text selection under the focus first (browser parity); true when it copied text.
    bool copyFocusedSelection() {
      QWidget* f = QApplication::focusWidget();
      if (!f) return false;
      QString text;
      if (auto* label = qobject_cast<QLabel*>(f)) {
        if (label->hasSelectedText()) text = label->selectedText();
      } else if (auto* edit = qobject_cast<QLineEdit*>(f)) {
        if (edit->hasSelectedText()) text = edit->selectedText();
      } else if (auto* plain = qobject_cast<QPlainTextEdit*>(f)) {
        if (plain->textCursor().hasSelection()) text = plain->textCursor().selectedText();
      } else if (auto* rich = qobject_cast<QTextEdit*>(f)) {
        if (rich->textCursor().hasSelection()) text = rich->textCursor().selectedText();
      }
      if (text.isEmpty()) return false;
      // Qt reports paragraph breaks as U+2029.
      text.replace(QChar(0x2029), QLatin1Char('\n'));
      QApplication::clipboard()->setText(text);
      return true;
    }
  }  // namespace

  void ActionsBuilder::createDataActions() {
    // Clipboard hotkeys come from hotkeysConfig.json so a rebind re-applies live; the file export/import are menu-only.
    hooks.acts->downloadJson = newAction("Export Layout JSON…", hooks.keys->value("downloadJson", "Ctrl+Shift+J"));
    hooks.acts->uploadJson = newAction("Import Layout JSON…", hooks.keys->value("uploadJson", "Ctrl+Shift+U"));
    hooks.acts->console = newAction("Console…", hooks.keys->value("openConsole", "Alt+Shift+T"));
    hooks.acts->script = newAction("Stencil Script…", hooks.keys->value("openScript", "Alt+Shift+S"));
    hooks.acts->saveProjectFile = newAction("Download Project… (.stencil)", hooks.keys->value("saveProject", "Ctrl+Shift+S"));
    hooks.acts->openProjectFile = newAction("Open Project… (.stencil)", hooks.keys->value("openProject", "Ctrl+Shift+F"));
    // Both must carry the registry's combos, or the Shortcuts window lists chords that do nothing.
    hooks.acts->stencilLiveSync = newAction("Live Sync with File", hooks.keys->value("toggleLiveSync", "Ctrl+Shift+Y"));
    hooks.acts->stencilLiveSync->setCheckable(true);
    hooks.acts->stencilLiveSync->setEnabled(false);   // enabled once the project is linked to a .stencil file
    hooks.setActionTip(hooks.acts->stencilLiveSync, "Live sync this project to its .stencil file (auto-save + watch for changes)");
    hooks.acts->deleteProjectFile = newAction("Delete Project File (.stencil)", hooks.keys->value("deleteProject", "Ctrl+Shift+Backspace"));
    hooks.acts->deleteProjectFile->setEnabled(false);   // enabled once the project is linked to a .stencil file
    hooks.setActionTip(hooks.acts->deleteProjectFile, "Delete the linked .stencil file from disk (the project stays open here)");
    hooks.acts->copyLayout = newAction("Copy Layout JSON", hooks.keys->value("copyLayout", "Ctrl+Shift+Alt+C"));
    hooks.acts->pasteLayout = newAction("Paste Layout JSON", QString());
    // acts.saveImage owns Ctrl+Shift+D: always "Current". acts.saveImageSplit is hidden until a split compare view is active;
    // syncSplitCopyDownloadSlot() moves the shortcut onto it then, so it gets no initial shortcut here.
    hooks.acts->saveImage = newAction("Current (Tint + Lines/Points)", hooks.keys->value("saveImage", "Ctrl+Shift+D"));
    hooks.acts->saveImageSplit = newAction("With Compare", QString());
    hooks.acts->saveImageSplit->setVisible(false);
    hooks.acts->saveImageOriginal = newAction("Original (No Tint, No Lines/Points)", hooks.keys->value("saveImageOriginal", "Ctrl+Alt+D"));
    // "Filter Only" renders identical to "Original" with no filter — hidden until one is active.
    hooks.acts->saveImageTint = newAction("Filter Only (No Lines/Points)", hooks.keys->value("saveImageTint", "Ctrl+Shift+Alt+D"));
    hooks.acts->saveImageTint->setVisible(hooks.settings->imageFilter != QLatin1String("none"));
    // acts.copyImage owns Ctrl+C — mirrors acts.saveImage above.
    hooks.acts->copyImage = newAction("Current (Tint + Lines/Points)", hooks.keys->value("copyImage", "Ctrl+C"));
    hooks.acts->copyImageSplit = newAction("With Compare", QString());
    hooks.acts->copyImageSplit->setVisible(false);
    hooks.acts->copyImageOriginal = newAction("Original (No Tint, No Lines/Points)", hooks.keys->value("copyImageOriginal", "Ctrl+Shift+C"));
    hooks.acts->copyImageTint = newAction("Filter Only (No Lines/Points)", hooks.keys->value("copyImageTint", "Ctrl+Alt+C"));
    hooks.acts->copyImageTint->setVisible(hooks.settings->imageFilter != QLatin1String("none"));
    // "Current"'s OWN row, separate so it can hide without hiding the toolbar button; its TEXT mirrors the live combo. Hidden until there are lines/points.
    hooks.acts->saveImageCurrentRow = newAction("Current (Tint + Lines/Points)", QString());
    hooks.acts->saveImageCurrentRow->setVisible(false);
    hooks.acts->copyImageCurrentRow = newAction("Current (Tint + Lines/Points)", QString());
    hooks.acts->copyImageCurrentRow->setVisible(false);
    hooks.acts->shareImage = newAction("Share Image…", hooks.keys->value("shareImage", "Ctrl+Alt+S"));
    // Hidden where the OS has no share sheet (Linux); browser: utils.js supportsShareFiles().
    hooks.acts->shareImage->setVisible(support::isShareSheetAvailable());
    // Ctrl+V: image over layout JSON text (drawingApp.js :563-591); pasteImage() dispatches.
    hooks.acts->pasteImage = newAction("Paste (Image or Layout)", hooks.keys->value("paste", "Ctrl+V"));

    QObject::connect(hooks.acts->downloadJson, &QAction::triggered, &w, [this] { hooks.dataExport()->downloadLayout(); });
    QObject::connect(hooks.acts->uploadJson, &QAction::triggered, &w, [this] { hooks.dataExport()->uploadLayout(); });
    QObject::connect(hooks.acts->console, &QAction::triggered, &w, [this] { hooks.parts->console.openConsole(); });
    QObject::connect(hooks.acts->script, &QAction::triggered, &w, [this] { hooks.parts->scriptHost.openScript(); });
    QObject::connect(hooks.acts->saveProjectFile, &QAction::triggered, &w, [this] { hooks.parts->persistence.saveProjectFileAs(); });
    QObject::connect(hooks.acts->stencilLiveSync, &QAction::toggled, &w, [this](bool on) { hooks.stencilSync()->setLiveSync(on); });
    QObject::connect(hooks.acts->deleteProjectFile, &QAction::triggered, &w, [this] { hooks.parts->persistence.deleteProjectFile(); });
    QObject::connect(hooks.acts->openProjectFile, &QAction::triggered, &w, [this] {
      const QString path = QFileDialog::getOpenFileName(
          &w, "Open project", QString(), "Stencil project (*.stencil)");
      if (!path.isEmpty()) hooks.parts->sourceOpener.openProjectFile(path);
    });
    QObject::connect(hooks.acts->copyLayout, &QAction::triggered, &w, [this] { hooks.dataExport()->copyLayout(); });
    QObject::connect(hooks.acts->pasteLayout, &QAction::triggered, &w, [this] { hooks.dataExport()->pasteLayout(); });
    QObject::connect(hooks.acts->saveImage, &QAction::triggered, &w, [this] { hooks.dataExport()->saveImageFile("current"); });
    QObject::connect(hooks.acts->saveImageCurrentRow, &QAction::triggered, &w, [this] { hooks.dataExport()->saveImageFile("current"); });
    QObject::connect(hooks.acts->saveImageSplit, &QAction::triggered, &w, [this] { hooks.dataExport()->saveImageFile("split"); });
    QObject::connect(hooks.acts->saveImageOriginal, &QAction::triggered, &w, [this] { hooks.dataExport()->saveImageFile("original"); });
    QObject::connect(hooks.acts->saveImageTint, &QAction::triggered, &w, [this] { hooks.dataExport()->saveImageFile("tint"); });
    // The button itself, not the window — DataExportController.hpp shareImage().
    QObject::connect(hooks.acts->shareImage, &QAction::triggered, &w,
                     [this] { hooks.dataExport()->shareImage(hooks.buttonForAction(hooks.acts->shareImage)); });
    // Text selection under the focus first (browser parity); the image is the fallback.
    QObject::connect(hooks.acts->copyImage, &QAction::triggered, &w, [this] {
      if (copyFocusedSelection()) return;
      hooks.dataExport()->copyImageToClipboard("current");
    });
    QObject::connect(hooks.acts->copyImageCurrentRow, &QAction::triggered, &w, [this] {
      if (copyFocusedSelection()) return;
      hooks.dataExport()->copyImageToClipboard("current");
    });
    QObject::connect(hooks.acts->copyImageSplit, &QAction::triggered, &w, [this] {
      if (copyFocusedSelection()) return;
      hooks.dataExport()->copyImageToClipboard("split");
    });
    QObject::connect(hooks.acts->copyImageOriginal, &QAction::triggered, &w, [this] {
      if (copyFocusedSelection()) return;
      hooks.dataExport()->copyImageToClipboard("original");
    });
    QObject::connect(hooks.acts->copyImageTint, &QAction::triggered, &w, [this] {
      if (copyFocusedSelection()) return;
      hooks.dataExport()->copyImageToClipboard("tint");
    });
    QObject::connect(hooks.acts->pasteImage, &QAction::triggered, &w, [this] { hooks.parts->sourceOpener.pasteImage(); });

  }

}  // namespace stencil::gui
