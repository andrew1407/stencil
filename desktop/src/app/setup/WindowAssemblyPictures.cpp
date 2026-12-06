// MainWindow construction, the chat's reply pictures (llm-chat.md §14): where Open & replace, Save a copy and the
// bubble menu's Download and Save as project send a picture — the replace path, the copy's and the file's save paths.
// Browser twin: browser/js/ui/chat/row/pictureActions.js.
#include "MainWindow.hpp"
#include "WindowAssembly.hpp"
#include "CanvasWidget.hpp"
#include "ChatSessionController.hpp"
#include "Notifications.hpp"
#include "PairController.hpp"
#include "PairTarget.hpp"
#include "RemoteSession.hpp"
#include "ServerClient.hpp"
#include "fileStore.hpp"
#include "generatedPictures.hpp"
#include "modalChrome.hpp"   // showSaveDialog
#include "stamps.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>

namespace stencil::gui {

  namespace {
    struct Source {
      QString project;
      QString base;
    };

    // The picture's own file among the project images, the one the replaced project now points at.
    QString writePicture(const llm::ReplyPicture& pic) {
      const QString dir = fileStore::stateDir() + QStringLiteral("/images");
      QDir().mkpath(dir);
      const QString path = QStringLiteral("%1/%2-%3.%4").arg(dir).arg(nowMs())
                               .arg(QString::fromStdString(makeSalt()), llm::pictureExtension(pic.mediaType));
      QFile f(path);
      if (f.open(QIODevice::WriteOnly) && f.write(pic.bytes) == pic.bytes.size()) return path;
      f.remove();
      return QString();
    }
  }  // namespace

  void WindowAssembly::setupChatPictures() {
    if (!w.chatSession) return;
    // §14.3: the open saved project's name, else the open image's base name, else nothing.
    const auto source = [this] {
      if (w.projectHost.incognito) return Source{QString(), w.canvas->hasImage() ? w.canvas->imageBaseName() : QString()};
      const QString linked = w.remote.session->getLink().address.isEmpty() ? QString() : w.remote.session->getLink().name;
      const QString project = linked.isEmpty() ? w.projectHost.activeProjectName() : linked;
      return Source{project, project.isEmpty() && w.canvas->hasImage() ? w.canvas->imageBaseName() : QString()};
    };
    // §14.2: what is live now — each connected server, and the host while this guest may write there.
    const auto live = [this] {
      QStringList servers;
      QString host, hostName;
      const QStringList urls = w.remote.conns() ? pairTarget::targetUrls(w.pairing.get(), w.remote.conns()->urls()) : QStringList();
      for (const QString& u : urls) {
        if (!stencil::net::ServerClient::isPairAddress(u)) servers << u;
        else if (const auto joined = pairTarget::joinedHost(w.pairing.get())) { host = u; hostName = joined->name; }
      }
      return llm::pictureDestinations(servers, host, hostName);
    };
    const auto saveAs = [this, source](const llm::ReplyPicture& pic, const llm::PictureDestination& dest, bool open) {
      const Source from = source();
      QPointer<QWidget> self(&w);
      w.projectHost.copy.savePicture(pic, llm::generatedName(from.project, from.base),
                                     llm::generatedDescription(from.project, from.base), dest.address, open,
                                     [this, self, dest, open](bool ok, const QString& name) {
        if (self && ok && w.notify) w.notify->success(llm::savedPictureNotice(name, dest, open));
      });
    };
    ReplyPictureActions acts;
    acts.destinations = live;
    // §14.2 Download: the editor's own save-file question, under §14.3's name.
    acts.downloadName = [source] {
      const Source from = source();
      return llm::generatedName(from.project, from.base);
    };
    acts.savePath = [this](const QString& title, const QString& suggested, const QString& filter) {
      return showSaveDialog(&w, title, suggested, filter);
    };
    acts.downloaded = [this](bool ok, const QString& path) {
      if (!w.notify) return;
      if (ok) w.notify->success(QStringLiteral("Saved %1").arg(QFileInfo(path).fileName()));
      else w.notify->error(QStringLiteral("Could not write %1").arg(QFileInfo(path).fileName()));
    };
    acts.saveAs = saveAs;
    acts.saveCopy = [this, live, saveAs](const llm::ReplyPicture& pic) {
      saveAs(pic, llm::homeDestination(live(), w.remote.session->getLink().address), false);
    };
    // §14.1: the open project's image replaced in place (name, id and home kept); an incognito image swapped in
    // memory; with nothing to replace, the picture opens as a new local project.
    acts.openReplace = [this, saveAs](const llm::ReplyPicture& pic) {
      if (w.parts.sourceOpener.canReplaceActive()) {
        const QString path = writePicture(pic);
        if (!path.isEmpty()) w.parts.sourceOpener.replaceProjectImage(path, /*rename=*/false, /*keepAnnotations=*/true);
        else if (w.notify) w.notify->error(QStringLiteral("Could not write the picture to local storage"));
        return;
      }
      if (w.projectHost.incognito && w.canvas->hasImage()) {
        w.loadImageWithLayout(pic.image, QJsonObject());
        w.playImageArrival();
        return;
      }
      saveAs(pic, llm::PictureDestination{}, true);
    };
    w.chatSession->pictureActions = acts;
  }

}  // namespace stencil::gui
