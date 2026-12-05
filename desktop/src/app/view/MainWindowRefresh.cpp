#include "toolbarMetrics.hpp"
#include "keySeq.hpp"
#include "MainWindow.hpp"
#include "PairController.hpp"
#include "PairTarget.hpp"
#include "ServerClient.hpp"
#include "tipContent.hpp"
#include "ProjectTitleController.hpp"
#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include "CanvasWidget.hpp"
#include "RemoteSession.hpp"
#include "../../support/control/reveal/controlReveal.hpp"

#include <QAction>
#include <QToolButton>
#include <QLineEdit>
#include <algorithm>

// refreshActions(): the single enable/visibility pass over every action and control.

namespace stencil::gui {

  namespace {
    // A binding's sequence, parsed again only when the binding moved: refreshActions runs on every canvas change.
    QKeySequence parsedOnce(const QString& spec) {
      static std::pair<QString, QKeySequence> last;
      if (spec != last.first || last.second.isEmpty()) last = {spec, QKeySequence(platformizeSeq(qtKeySeq(spec)))};
      return last.second;
    }
  }  // namespace

  namespace {
    // The bin: hidden while linked to a real server; through a pairing a host removes its own, a guest sees it
    // greyed, saying the host removes it (browser control/state.js imageGates).
    void gateClearProject(QAction* bin, const QString& link, const PairController* pairing, bool hasImage) {
      const bool guest = pairTarget::hostOwns(pairing, link);
      bin->setVisible(link.isEmpty() || net::ServerClient::isPairAddress(link));
      bin->setEnabled(hasImage && !guest);
      const QString reason = guest ? QString::fromLatin1(pairTarget::HOST_OWNS)
                                   : QStringLiteral("Open an image first — nothing to remove");
      if (bin->property(TIP_REASON_PROPERTY).toString() != reason) setTipReason(bin, reason);
    }
    // What a viewer guest's lock greys (browser ui/control/viewerGate.js LOCKED): the picture, its lines, the
    // project's own fields and the page and formulas its layout carries; viewing, units, zoom and copies stay live.
    QList<QObject*> viewerControls(const WindowActions& a, const ToolbarControls& t, const ProjectNameBar& n,
                                   const UnitsController& u, const ContextMenuParts& m) {
      return {a.crop, a.rotateLeft, a.rotateRight, a.flipImage, a.cycleFilter, a.cycleFilterPrev, a.startDraw, a.newLine,
              a.undo, a.redo, a.deleteLast, a.deleteLine, a.deletePoint, a.clearAll, a.links, a.description, a.keywords,
              a.renameProject, a.projectColor, a.projectColorClear, a.uploadJson, a.script, t.imageFilter, t.filterColorBtn,
              t.startDrawBtn, t.drawModeBtn, n.blankColorBtn, n.edit, n.colorBtn, u.pageSize, u.customW, u.customH,
              a.allowFormulas, t.allowFormulas, t.formulaX, t.formulaY, m.allowFormulas, m.formulaX, m.formulaY};
    }
  }  // namespace

  void MainWindow::refreshActions() {
    // A lifted viewer lock gives each control its own state back first; this pass then decides it (§6b).
    const bool viewer = !viewerRefusal().isEmpty();
    const QList<QObject*> gated = viewerControls(acts, tools, nameBar, units, ctxMenu);
    if (!viewer) pairTarget::lockForViewer(gated, false);
    // A compare view is read-only: every annotation-editing action is disabled while it is on.
    const bool ro = canvas->compareReadOnly();
    acts.undo->setEnabled(canvas->canUndo() && !ro);
    acts.redo->setEnabled(canvas->canRedo() && !ro);
    acts.saveProject->setEnabled(!projectHost.activeProjectId.isEmpty());
    // Mirrors the browser toggleDrawing guards.
    const bool drawing = canvas->getIsDrawing();
    acts.startDraw->setEnabled(canvas->hasImage() && !drawing && !ro);
    acts.stopDraw->setEnabled(drawing && !ro);
    // One key toggles drawing; it rides only the live action, as two enabled owners would fire neither.
    const QKeySequence drawKey = parsedOnce(keys.value("startDraw", keys.defaults.value("startDraw")));
    acts.startDraw->setShortcut(drawing ? QKeySequence() : drawKey);
    acts.stopDraw->setShortcut(drawing ? drawKey : QKeySequence());
    // One Draw button for both: handing it the other action carries icon, tooltip, state and
    // target across (browser: syncDrawToggleUI).
    if (tools.startDrawBtn) {
      // Pin the width to the wider label once (browser: .btn-draw-fixed); measured here because
      // the icon and padding exist only after the first show.
      if (tools.startDrawBtn->maximumWidth() == QWIDGETSIZE_MAX && tools.startDrawBtn->isVisible() &&
          !tools.startDrawBtn->icon().isNull()) {
        QAction* keep = tools.startDrawBtn->defaultAction();
        int widest = 0;
        for (QAction* state : {acts.startDraw, acts.stopDraw}) {
          tools.startDrawBtn->setDefaultAction(state);
          const int w = tools.startDrawBtn->sizeHint().width();
          tools.startDrawBtn->setProperty(faceHintKey(state->iconText()).constData(), w);
          widest = std::max(widest, w);
        }
        tools.startDrawBtn->setDefaultAction(keep);
        tools.startDrawBtn->setFixedWidth(widest);
      }
      // Animated, and a no-op when the state has not moved, so refreshActions can call this
      // freely.
      parts.theme.syncDrawToggleFace(drawing, true);
    }
    // Same gate as the browser's #draw-mode-toggle and the same one-shot width pin as Start.
    if (tools.drawModeBtn) {
      tools.drawModeBtn->setEnabled(canvas->hasImage() && !ro);
      if (tools.drawModeBtn->maximumWidth() == QWIDGETSIZE_MAX && tools.drawModeBtn->isVisible() &&
          !tools.drawModeBtn->icon().isNull()) {
        const QString keep = tools.drawModeBtn->text();
        int widest = 0;
        for (const char* t : {"Line", "Rect"}) {
          tools.drawModeBtn->setText(t);
          const int w = tools.drawModeBtn->sizeHint().width();
          tools.drawModeBtn->setProperty(faceHintKey(QLatin1String(t)).constData(), w);
          widest = std::max(widest, w);
        }
        tools.drawModeBtn->setText(keep);
        tools.drawModeBtn->setFixedWidth(widest);
      }
    }
    acts.newLine->setEnabled(!ro);
    acts.deleteLast->setEnabled(!ro);
    // Clear All Lines greys with nothing to clear (browser setDisabled('clear-all-lines')).
    acts.clearAll->setEnabled(!ro && !canvas->allLines().empty());
    acts.deleteLine->setEnabled(!ro);
    acts.deletePoint->setEnabled(!ro);
    acts.incognito->setEnabled(!canvas->hasImage());
    // Paste stays enabled so the Ctrl+V dispatch can still notify "Load an image first".
    const bool hasImg = canvas->hasImage();
    const bool hasLines = !canvas->allLines().empty();
    // Crop, flip and rotate gate on image presence only (browser drawingApp.updateButtons): the
    // "Original" compare view still reflects them.
    acts.crop->setEnabled(hasImg);
    acts.rotateLeft->setEnabled(hasImg);
    acts.rotateRight->setEnabled(hasImg);
    acts.flipImage->setEnabled(hasImg);
    // Nothing to zoom without an image (browser: zoom-in / zoom-out / zoom-fit / zoom-input).
    for (QAction* a : {acts.zoomIn, acts.zoomOut, acts.fit}) a->setEnabled(hasImg);
    if (zoom) zoom->setEnabled(hasImg);
    if (zoom && !hasImg && zoom->currentText() != QLatin1String("100")) {   // browser control/state.js: the plain 100%
      QSignalBlocker block(zoom);
      zoom->setEditText(QStringLiteral("100"));
    }
    // The tint is chosen ahead of a picture too (browser control/state.js), so it never greys.
    if (tools.imageFilter) tools.imageFilter->setEnabled(true);
    if (tools.filterColorBtn) tools.filterColorBtn->setEnabled(true);
    if (acts.cycleFilter) acts.cycleFilter->setEnabled(true);
    if (acts.cycleFilterPrev) acts.cycleFilterPrev->setEnabled(true);
    // restoreSession() ignores a session with no image and no lines: saving one is a no-op.
    acts.saveSession->setEnabled(hasImg || hasLines);
    acts.downloadJson->setEnabled(hasLines);
    acts.copyLayout->setEnabled(hasLines);
    acts.uploadJson->setEnabled(hasImg);
    acts.saveProjectFile->setEnabled(hasImg);
    acts.pasteLayout->setEnabled(hasImg);
    parts.exportMenus.syncExportActions();
    // Empty state (browser #load-image-btn <-> #image-actions): the BUTTONS are toggled, never the
    // actions, which also back menu entries. Half sand (state.js parity).
    const auto swapShown = [](QWidget* w, bool show) {
      revealControls(w, show, /*dust=*/show);   // arrivals ride the sand; leaving is instant
    };
    if (tools.openImageBtn) swapShown(tools.openImageBtn, !hasImg);
    for (const QPointer<QToolButton>& b : parts.toolbarBuilder.needsImageButtons())
      if (b) swapShown(b, parts.toolbarBuilder.sectionButtonVisible(b->defaultAction(), b));
    if (tools.compareCombo) tools.compareCombo->setEnabled(hasImg);
    if (acts.cycleCompare) acts.cycleCompare->setEnabled(hasImg);
    if (ctxMenu.compareGroup) ctxMenu.compareGroup->setEnabled(hasImg);
    if (acts.copyProject) acts.copyProject->setEnabled(hasImg);   // browser #copy-project-btn, with the image actions
    // "Open in…" mirrors the browser's #open-in-btn gating: hidden with no target, else enabled
    // only with an image.
    if (acts.openIn) {
      const bool serverProj = !remote.session->getLink().address.isEmpty() && !remote.session->getLink().id.isEmpty();
      const bool browserAvail = !settings.browserBaseUrl.trimmed().isEmpty();
      const bool telegramAvail = !settings.telegramBotUsername.trimmed().isEmpty() && serverProj;
      const bool anyAvail = browserAvail || telegramAvail;
      acts.openIn->setVisible(anyAvail);
      acts.openIn->setEnabled(hasImg && anyAvail);
    }
    if (acts.clearProject)
      gateClearProject(acts.clearProject, remote.session->getLink().address, pairing.get(), canvas->hasImage());
    projectTitle->updateProjectTitle();   // keep the window title + toolbar name field in sync
    // Rename follows the name field itself, so the menu entry and the ✎ agree.
    if (acts.renameProject) acts.renameProject->setEnabled(nameBar.field && nameBar.field->isEnabled());
    canvas->setViewOnly(viewer);
    if (viewer) pairTarget::lockForViewer(gated, true);
    if (pairing) pairing->editorMoved();   // a host's guests follow its editor (contracts/pair §6a)
  }

}  // namespace stencil::gui
