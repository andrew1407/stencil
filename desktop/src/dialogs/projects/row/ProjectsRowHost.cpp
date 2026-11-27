// A local project row's host entries while this window is a paired guest (contracts/pair §6a): the
// project is saved to the host (the open one then edits the host's copy), moved there (the local
// copy goes) or copied under a name; a viewer is offered none. Browser twin: browser/js/ui/pair/guest/rowItems.js.
#include "ProjectsDialog.hpp"
#include "iconSet.hpp"
#include "../../../support/displayName.hpp"
#include "../../../support/modal/modalChrome.hpp"

#include <QMenu>

namespace stencil::gui {

  QStringList ProjectsDialog::serverUrls() const {
    QStringList out;
    for (const QString& u : connections ? connections->urls() : QStringList())
      if (!stencil::net::ServerClient::isPairAddress(u)) out << u;
    return out;
  }

  void ProjectsDialog::addHostRowItems(QMenu& menu, const QString& rowId, const QColor& ico) {
    if (listing.pair.host.isEmpty() || listing.pair.viewer) return;   // a viewer saves, moves and copies nothing there
    QString name = QStringLiteral("Untitled");
    for (const Project& p : projects)
      if (QString::fromStdString(p.meta.id) == rowId && !p.meta.name.empty()) name = QString::fromStdString(p.meta.name);
    const QString host = listing.pair.hostName.isEmpty() ? tr("the host") : listing.pair.hostName;
    const auto save = [this, rowId, name, host](bool move) {
      ConfirmSpec spec;
      spec.flight.closeRect = hover.menuKebabRect;
      spec.title = move ? tr("Move to host") : tr("Save to host");
      spec.message = move ? tr("Move \"%1\" to %2? It leaves this device and lives on the host.").arg(support::shortName(name), host)
                          : tr("Save \"%1\" to %2? It stays here too.").arg(support::shortName(name), host);
      spec.confirmLabel = move ? tr("Move") : tr("Save");
      spec.confirmIcon = QStringLiteral("upload");
      if (!confirmModal(this, spec) || listing.pair.host.isEmpty()) return;   // the pairing ended under the question
      selectedId = rowId;
      selectedServerUrl = listing.pair.host;
      action = move ? Action::MOVE_TO_SERVER : Action::SAVE_TO_SERVER;
      accept();
    };
    menu.addAction(themedIcon("upload", ico, 16), tr("Save to host"), this, [save] { save(false); });
    menu.addAction(themedIcon("peers", ico, 16), tr("Move to host"), this, [save] { save(true); });
    menu.addAction(themedIcon("copy", ico, 16), tr("Copy to host"), this, [this, rowId, name] {
      PromptSpec spec;
      spec.title = tr("Copy to host");
      spec.message = tr("Name for the host's copy:");
      spec.confirmLabel = tr("Copy");
      spec.confirmIcon = QStringLiteral("copy");
      spec.defaultValue = name + "-copy";
      const auto copyName = promptModal(this, spec);
      if (!copyName || copyName->isEmpty() || listing.pair.host.isEmpty()) return;
      selectedId = rowId;
      selectedServerUrl = listing.pair.host;
      newName = *copyName;
      action = Action::COPY_TO_SERVER;
      accept();
    });
  }

}  // namespace stencil::gui
