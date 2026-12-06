// A reply picture saved as a NEW project (llm-chat.md §14; browser core/project/copy/picture.js): a fresh row from
// its bytes alone, made here or on a server or a paired host the way a copy is, then opened where it was saved
// when asked. The open project is untouched; the name is made free by the destination's own rule.
#include "ProjectCopy.hpp"
#include "MainWindow.hpp"
#include "Notifications.hpp"
#include "ServerClient.hpp"
#include "generatedPictures.hpp"
#include "stamps.hpp"   // nowMs

#include <QPointer>

namespace stencil::gui {

  void ProjectCopy::savePicture(const llm::ReplyPicture& pic, const QString& wanted, const QString& description,
                                const QString& server, bool open, std::function<void(bool, QString)> done) {
    CopySource src;
    src.meta.description = description.toStdString();
    src.meta.imageW = pic.image.width();
    src.meta.imageH = pic.image.height();
    src.meta.expiresAt = core::ProjectsStore::addPeriod(nowMs(), core::ProjectsStore::DEFAULT_PERIOD);
    src.bytes = pic.bytes;
    src.image = pic.image;
    src.server = server;
    const CopyOpen how = open ? CopyOpen::HERE : CopyOpen::NONE;
    if (server.isEmpty()) {
      const QString name = w.parts.chatAppliers.uniqueLocalProjectName(wanted);
      const QString id = createLocal(src, support::CopyScope::PROJECT, name);
      if (id.isEmpty()) return done(false, name);
      return openSaved(how, QString(), id, [done, name] { done(true, name); });
    }
    stencil::net::ServerClient* c = w.remote.conns() ? w.remote.conns()->find(server) : nullptr;
    if (!c) {
      w.notify->error(QStringLiteral("Not connected to %1").arg(server));
      return done(false, wanted);
    }
    QPointer<QWidget> self(w.window);
    c->listProjectsAsync([this, self, src, wanted, how, done](bool ok, QVector<stencil::net::ServerProject> list) {
      if (!self) return;
      QStringList taken;
      for (const auto& p : ok ? list : QVector<stencil::net::ServerProject>{}) taken << p.name;
      const QString name = llm::freeGeneratedName(wanted, taken);
      createOnServer(src, support::CopyScope::PROJECT, name, [this, self, how, server = src.server, name, done](bool made, QString id) {
        if (!self) return;
        if (!made) return done(false, name);
        openSaved(how, server, id, [done, name] { done(true, name); });
      });
    });
  }

}  // namespace stencil::gui
