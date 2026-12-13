#include "ProjectsDialog.hpp"

#include "DescriptionDialog.hpp"
#include "ExpirationDialog.hpp"
#include "KeywordsDialog.hpp"
#include "../../../support/modal/modalReveal.hpp"

// The row menu's Description, Keywords and Expiration editors (row/ProjectsRowMenu.cpp), each
// stacked over this window and flown back into the row's "..." chip at `kebabGlobal`.

namespace stencil::gui {

  // "Add description" — the row's free-text description, written by the owner window (the
  // stay-open pattern, as a rename is). An empty value clears.
  void ProjectsDialog::editRowDescription(const QString& id, const QString& server, const QRect& kebabGlobal) {
    QString current;
    if (server.isEmpty()) {
      for (const auto& p : projects)
        if (QString::fromStdString(p.meta.id) == id) {
          current = QString::fromStdString(p.meta.description);
          break;
        }
    } else {
      for (const auto& sp : this->remote)
        if (sp.id == id && sp.serverUrl == server) { current = sp.description; break; }
    }
    // The toolbar's own Description window, over this one (browser row/actions.js editMeta).
    DescriptionDialog dlg(current, this);
    support::revealDialog(dlg, nullptr, support::gestureAnchorRect(), kebabGlobal);
    if (dlg.exec() != QDialog::Accepted) return;
    const QString text = dlg.text();
    if (text == current) return;        // nothing changed
    emit descriptionRequested(id, server, text);
  }

  // "Add keywords" — the row's search keywords as chips, normalized by KeywordsDialog the way the
  // browser store's setKeywords does. Empty clears.
  void ProjectsDialog::editRowKeywords(const QString& id, const QString& server, const QRect& kebabGlobal) {
    QStringList current;
    if (server.isEmpty()) {
      for (const auto& p : projects)
        if (QString::fromStdString(p.meta.id) == id) {
          for (const auto& k : p.meta.keywords) current << QString::fromStdString(k);
          break;
        }
    } else {
      for (const auto& sp : this->remote)
        if (sp.id == id && sp.serverUrl == server) { current = sp.keywords; break; }
    }
    KeywordsDialog dlg(current, this);
    support::revealDialog(dlg, nullptr, support::gestureAnchorRect(), kebabGlobal);
    if (dlg.exec() != QDialog::Accepted) return;
    const QStringList next = dlg.keywords();
    if (next == current) return;          // nothing changed
    emit keywordsRequested(id, server, next);
  }

  // "Set expiration" opens the expiration editor OVER this window (browser parity: ui/base.js
  // `stacked`), so the owner is signalled and calls setProjects() rather than closing the list.
  void ProjectsDialog::editRowExpiration(const QString& id, const QString& server, const QRect& kebabGlobal) {
    if (!server.isEmpty()) return;   // local only
    const core::ProjectMeta* meta = nullptr;
    for (const auto& p : projects)
      if (QString::fromStdString(p.meta.id) == id) { meta = &p.meta; break; }
    if (!meta) return;
    ExpirationDialog exp(QString::fromStdString(meta->name), meta->expiresAt,
                         QString::fromStdString(meta->refreshPeriod), meta->autoRefresh,
                         now, this);
    support::revealDialog(exp, nullptr, support::gestureAnchorRect(), kebabGlobal);
    if (exp.exec() != QDialog::Accepted) return;
    emit expirationRequested(id, exp.expiresAtMs(), exp.refreshPeriod(), exp.autoRefresh());
  }

}  // namespace stencil::gui
