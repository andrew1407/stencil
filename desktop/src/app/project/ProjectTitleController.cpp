#include "ProjectTitleController.hpp"
#include "windowSheets.hpp"
#include "CanvasWidget.hpp"
#include "ProjectNameBar.hpp"
#include "RemoteSession.hpp"
#include "ServerClient.hpp"
#include "RemoteState.hpp"
#include "WindowActions.hpp"
#include "fileStore.hpp"
#include "theme.hpp"
#include "../../support/control/reveal/controlReveal.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/vice/inks.hpp"

#include "iconSet.hpp"

#include <QAction>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>
#include "../../support/sheets/solidBorders.hpp"

// The title, the name field and its chips, and the field's two styles. Renaming in place is in
// ProjectTitleControllerEdit.cpp.

namespace stencil::gui {

  namespace {
    constexpr const char* REMOTE_GOLD = "#d4a017";   // browser --remote-gold, shell.qss's frame
  }

  ProjectTitleController::ProjectTitleController(QWidget* host, CanvasWidget* canvas, QScrollArea* scroll,
                                                 const bool& incognito, const QString& activeProjectId,
                                                 ProjectNameBar& nameBar, WindowActions& acts,
                                                 RemoteState& remote, const QPointer<Notifications>& notify,
                                                 const Settings& settings, Hooks hooks)
      : QObject(host), host(host), canvas(canvas), scroll(scroll), incognito(incognito),
        activeProjectId(activeProjectId), nameBar(nameBar), acts(acts), remote(remote), notify(notify),
        settings(settings), h(std::move(hooks)) {}

  void ProjectTitleController::updateProjectTitle() {
    QString name;
    bool editable = false;
    const bool remote = !this->remote.session->getLink().id.isEmpty();
    if (incognito) {
      name = "Incognito";
    } else if (!activeProjectId.isEmpty()) {
      name = h.activeProjectName();
      editable = true;   // an active LOCAL project is always renameable/colourable (even if the
                         // registry name lookup momentarily returns empty and we fall back to the id)
    } else if (remote) {
      name = this->remote.session->getLink().name;   // server-linked session (no local project id)
      editable = true;   // server projects are renameable/colourable too (pushed via commitProjectName)
    }
    if (name.isEmpty() && canvas && canvas->hasImage())
      name = canvas->imageBaseName();   // show the image name until it's a saved project
    host->setWindowTitle(name.isEmpty() ? QStringLiteral("Stencil")
                                  : QString("%1 — Stencil").arg(name));
    // Golden frame for a server-backed picture, doubled for a host's (browser .remote-editing /
    // .pair-editing); dynamic properties (shell.qss) so it layers on the themed border.
    const bool framed = remote && canvas && canvas->hasImage() && !(h.ownPaired && h.ownPaired());
    const QString address = this->remote.session->getLink().address;
    const bool paired = net::ServerClient::isPairAddress(address);
    if (QLabel* badge = nameBar.remoteBadge) {
      if (framed) {
        badge->setPixmap(themedIcon(paired ? "peers" : "server", QColor(REMOTE_GOLD), 13).pixmap(QSize(13, 13), badge->devicePixelRatioF()));
        badge->setToolTip(paired ? QStringLiteral("Editing a project shared by %1").arg(h.hostLabel ? h.hostLabel(address) : QStringLiteral("Paired host"))
                                 : QStringLiteral("Editing a project stored on %1").arg(address));
      }
      badge->setVisible(framed);
    }
    if (scroll) {
      scroll->setProperty("remoteEditing", framed);
      scroll->setProperty("pairEditing", framed && paired);
      scroll->style()->unpolish(scroll);
      scroll->style()->polish(scroll);
    }
    // Only the field is tinted — the title is OS-drawn (browser: coloured #project-name-input).
    const bool hasProject = !incognito && (!activeProjectId.isEmpty() || remote);
    if (nameBar.field && !nameBar.field->hasFocus()) {
      nameBar.field->setText(name);
      nameBar.field->setEnabled(editable);
      nameBar.field->setReadOnly(true);  // back to read-only after any edit (enter edit via ✎/dbl-click)
      nameBar.field->setPlaceholderText(
          incognito ? QStringLiteral("Incognito (unsaved)") : QStringLiteral("No project"));
      // Custom colour, else the shared neutral #80868f (browser --project-name-fg); no border in
      // read-only mode.
      applyProjectNameStyle(false);
      refreshProjectNameButtons();
    }
    if (acts.projectColor) acts.projectColor->setEnabled(hasProject);
    // With no custom colour there is nothing to clear, so the row greys out.
    if (acts.projectColorClear)
      acts.projectColorClear->setEnabled(hasProject && !h.projectColor().isEmpty());
    // buildToolbars bakes each cursor from the enabled state at construction and nothing else re-
    // reads it.
    if (nameBar.colorBtn) {
      nameBar.colorBtn->setEnabled(hasProject);
      nameBar.colorBtn->setCursor(hasProject ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
    }
    if (nameBar.copyBtn) {
      nameBar.copyBtn->setEnabled(!name.isEmpty());
      nameBar.copyBtn->setCursor(name.isEmpty() ? Qt::ForbiddenCursor : Qt::PointingHandCursor);
    }
    if (nameBar.edit) {
      nameBar.edit->setEnabled(editable);
      nameBar.edit->setCursor(editable ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
    }
    // browser: activeProjectId && !incognito; the tooltips carry the reason while greyed out.
    const bool savedProject = !incognito && !activeProjectId.isEmpty();
    for (QAction* a : {acts.description, acts.keywords, acts.links})
      if (a) a->setEnabled(savedProject);
    h.imageInfoChanged();
  }

  // ✓/✗ only IN edit mode, ✎ only OUT of it; ✓ enabled only for a changed, valid name.
  void ProjectTitleController::refreshProjectNameButtons() {
    if (!nameBar.field || !nameBar.accept || !nameBar.cancel) return;
    // Toggle the QWidgetActions (not the widgets) so the toolbar re-lays-out. revealControls is a no-op when the state matches.
    const auto chips = nameBar.chips(nameBar.field->isEnabled(), !h.blankColor().isEmpty());
    revealControls(nameBar.accept, chips.marks);
    revealControls(nameBar.cancel, chips.marks);
    // ✎/🎨 keep their slots and are painted out (the browser's `visibility: hidden`), or the "?" shifts sideways.
    const bool affordable = chips.affordances;
    const auto placeAffordances = [this](bool on) {
      if (nameBar.edit) nameBar.edit->setVisible(on);
      if (nameBar.colorBtn) nameBar.colorBtn->setVisible(on);
      if (nameBar.copyBtn) nameBar.copyBtn->setVisible(on);
      setPaintedOut(nameBar.edit, on && !nameBar.hover);
      setPaintedOut(nameBar.colorBtn, on && !nameBar.hover && !nameBar.colorDrag);
      setPaintedOut(nameBar.copyBtn, on && !nameBar.hover);
    };
    if (!affordable) {
      placeAffordances(false);
    } else if (nameBar.edit && nameBar.edit->isVisible()) {
      placeAffordances(true);   // already there: nothing is coming or going
    } else {
      // Leaving edit mode: wait for the ✓/✗ slots to close before ✎/🎨 take them, or all four sit in the row at once.
      QPointer<ProjectTitleController> self(this);
      QTimer::singleShot(support::motionMs(CONTROL_REVEAL_OUT_MS), this, [self, placeAffordances] {
        if (!self) return;
        placeAffordances(self->nameBar.field && self->nameBar.field->isEnabled()
                         && !self->nameBar.editing);
      });
    }
    // Shown only for a blank image (recolourable), saved or not; the icon is a live swatch of the fill.
    if (nameBar.blankColorBtn) {
      nameBar.blankColorBtn->setVisible(chips.blankSwatch);   // a plain layout widget, gated directly
      if (chips.blankSwatch) {
        // Same chip recipe as the line-style colour button.
        const QColor c(h.blankColor());
        h.paintSwatch(nameBar.blankColorBtn, c.isValid() ? c : QColor("#ffffff"));
      }
    }
    if (!nameBar.editing) return;
    const QString v = nameBar.field->text().trimmed();
    // The CURRENT name: the server link's for a server-linked session, else the local one.
    const QString current = !remote.session->getLink().id.isEmpty() ? remote.session->getLink().name : h.activeProjectName();
    const bool changed = v != current;
    bool ok = changed;
    // No rest-state tooltip on ✓ (browser parity); only a REJECTED name explains itself.
    QString reason;
    if (changed && remote.session->getLink().id.isEmpty()) {
      const auto check = h.checkName(v, activeProjectId);
      ok = check.ok;
      if (!ok) reason = check.reason;
    } else if (changed) {  // server project: uniqueness is the server's job
      ok = !v.isEmpty();
      if (!ok) reason = QStringLiteral("Enter a name");
    }
    nameBar.accept->setEnabled(ok);
    nameBar.accept->setCursor(ok ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
    nameBar.accept->setToolTip(reason);
  }

  // Editing → accent-outlined input; read-only → a plain title with NO border (browser title look).
  bool ProjectTitleController::takesProjectColor() const {
    return !incognito && (!activeProjectId.isEmpty() || !remote.session->getLink().id.isEmpty());
  }

  void ProjectTitleController::previewProjectColor(const QString& color) {
    if (previewColor == color) return;
    previewColor = color;
    applyProjectNameStyle(nameBar.editing);
  }

  void ProjectTitleController::applyProjectNameStyle(bool editing) {
    if (!nameBar.field) return;
    const QString color = incognito ? QString() : !previewColor.isEmpty() ? previewColor : h.projectColor();
    const QColor c(color);
    const QColor skinInk = support::skinLook().ink(support::SkinLookStrategy::Ink::PROJECT_NAME, h.dark());
    // Bold + a lighter grey than the browser's #80868f: Qt can't give a QLineEdit the legibility text-shadow.
    const QString fg = (!color.isEmpty() && c.isValid()) ? c.name()
                       : support::skinTraits().isInfoInkMuted ? QStringLiteral("#9aa0a8")
                       : skinInk.isValid() ? skinInk.name()
                       : themePalette(h.dark(), settings.accentColor).textMain.name();
    // This sheet outranks the skin's field rules, so a skin's own focus frame is carried in (creed's gold, user report).
    const QColor frame = support::skinLook().ink(support::SkinLookStrategy::Ink::FIELD_FOCUS, h.dark());
    const QColor accent = frame.isValid() ? frame : accentPrimary(settings.accentColor);
    nameBar.field->setStyleSheet(stencil::support::solidSheet(editing ? support::projectNameEditingSheet(fg, accent) : support::projectNameRestingSheet(fg, accent)));
  }

}  // namespace stencil::gui
