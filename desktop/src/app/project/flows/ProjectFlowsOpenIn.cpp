#include "MainWindow.hpp"
#include "ProjectFlows.hpp"
#include "deepLink.hpp"
#include "displayName.hpp"
#include "OpenInDialog.hpp"
#include "CanvasWidget.hpp"
#include "modalReveal.hpp"
#include "Notifications.hpp"
#include "RemoteSession.hpp"
#include "ServerClient.hpp"
#include "../../../support/rowWork.hpp"

#include <QBuffer>
#include <QDesktopServices>

// "Open in another app": the source pick and the dispatch to browser/CLI/file manager.

namespace stencil::gui {

  // "Open in…": a server-linked session sends only the server reference (no token in any link); a local session embeds
  // image + layout in the browser fragment. Telegram is server-projects-only (a 64-char start payload).
  void ProjectFlows::openInAnotherApp() {
    if (!w.canvas->hasImage()) {
      w.notify->error("Load an image first");
      return;
    }
    // A paired project is local here: its address dies with the pairing (contracts/pair §7).
    const QString& addr = w.remote.session->getLink().address;
    const bool serverProject = !addr.isEmpty() && !w.remote.session->getLink().id.isEmpty() &&
                               !stencil::net::ServerClient::isPairAddress(addr);
    const QString botUsername = w.settings.telegramBotUsername.trimmed();
    const bool browserAvailable = !w.settings.browserBaseUrl.trimmed().isEmpty();
    const bool telegramAvailable = !botUsername.isEmpty() && serverProject;
    if (!browserAvailable && !telegramAvailable) {
      // Guard (acts.openIn is hidden when nothing's available).
      w.notify->info("Nothing to open into — set a browser URL in Project ▸ Open In Targets… "
                    "(or a Telegram bot for server projects).");
      return;
    }
    dispatchOpenIn(liveOpenInSource(), browserAvailable, telegramAvailable,
                   [this](OpenInDialog& dlg) { return w.execMaybePopover(dlg); });
  }

  ProjectFlows::OpenInSource ProjectFlows::liveOpenInSource() const {
    OpenInSource src;
    src.serverUrl = w.remote.session->getLink().address;
    src.serverId = w.remote.session->getLink().id;
    src.version = w.remote.session->getLink().version;
    if (stencil::net::ServerClient::isPairAddress(src.serverUrl)) {
      src.serverUrl.clear();
      src.serverId.clear();
      src.version = 0;
    }
    if (src.serverUrl.isEmpty() || src.serverId.isEmpty()) {
      src.image = w.canvas->getOriginalImage();
      src.name = host.projectBaseName();
      src.source = host.docSource.currentSource;
      src.resource = host.docSource.currentResource;
      src.layout = fileStore::buildLayoutJson(
          w.canvas->imageWidth(), w.canvas->imageHeight(), w.canvas->allLines(),
          w.settings.imageFilter, w.settings.filterColor, w.canvas->getCropRect(),
          w.canvas->getRotationQuarters(), w.currentLayoutMeta(), w.canvas->getMirrored(), w.canvas->getImageTurn());
    }
    src.startIncognito = host.incognito;
    return src;
  }

  QString ProjectFlows::browserLaunchUrl(const OpenInSource& src, bool incognito) const {
    QJsonObject payload;
    if (!src.serverUrl.isEmpty() && !src.serverId.isEmpty()) {
      QJsonObject server;
      server["url"] = src.serverUrl;
      server["id"] = src.serverId;
      if (src.version > 0) server["version"] = src.version;
      payload["server"] = server;
    } else {
      QByteArray png;
      QBuffer buf(&png);
      buf.open(QIODevice::WriteOnly);
      src.image.save(&buf, "PNG");
      payload["dataUrl"] =
          QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64());
      payload["name"] = src.name + ".png";
      payload["layout"] = src.layout;
      if (!src.source.isEmpty()) payload["source"] = src.source;
      if (!src.resource.isEmpty()) payload["resource"] = src.resource;
    }
    if (incognito) payload["incognito"] = true;
    return deepLink::buildBrowserLaunchUrl(w.settings.browserBaseUrl, payload);
  }

  ProjectFlows::LaunchFit ProjectFlows::launchUrlFit(const QString& url, bool serverProject) {
    if (serverProject) return LaunchFit::OK;
    return url.size() > deepLink::launchLimit(QStringLiteral("inlineMaxChars")) ? LaunchFit::REFUSE
        : url.size() > deepLink::launchLimit(QStringLiteral("inlineWarnChars")) ? LaunchFit::LARGE : LaunchFit::OK;
  }

  QString ProjectFlows::browserLaunchUrl(bool incognito, QString* err) const {
    if (!w.canvas->hasImage()) {
      *err = QStringLiteral("no image to hand off — open a project first");
      return {};
    }
    if (w.settings.browserBaseUrl.trimmed().isEmpty()) {
      *err = QStringLiteral("no browser URL — set one in Project ▸ Open In Targets…");
      return {};
    }
    const OpenInSource src = liveOpenInSource();
    const QString url = browserLaunchUrl(src, incognito);
    if (launchUrlFit(url, !src.serverUrl.isEmpty() && !src.serverId.isEmpty()) == LaunchFit::REFUSE) {
      *err = QStringLiteral("the picture is too large to hand off inline — save it to a server and open that project");
      return {};
    }
    return url;
  }

  // The hand-off itself; `run` shows the dialog as a popover off the toolbar, or out of a projects row.
  void ProjectFlows::dispatchOpenIn(const OpenInSource& src, bool browserAvailable,
                                  bool telegramAvailable,
                                  const std::function<int(OpenInDialog&)>& run) {
    const QString botUsername = w.settings.telegramBotUsername.trimmed();
    const bool serverProject = !src.serverUrl.isEmpty() && !src.serverId.isEmpty();
    OpenInDialog dlg(w.window, serverProject, src.serverUrl, browserAvailable, telegramAvailable,
                     src.startIncognito, src.serverId);
    // The 64-char overflow stays IN the dialog (the browser's fallback row) while the bot chat opens alongside.
    QObject::connect(&dlg, &OpenInDialog::telegramFallback, w.window, [botUsername] {
      QDesktopServices::openUrl(QUrl(QStringLiteral("https://t.me/") + botUsername));
    });
    QObject::connect(&dlg, &OpenInDialog::toast, w.window,
                     [this](const QString& text, bool fail) {
                       if (fail) w.notify->error(text);
                       else w.notify->success(text);
                     });
    if (run(dlg) != QDialog::Accepted) return;
    const bool incog = dlg.getIncognito();

    if (dlg.getOutcome() == OpenInDialog::Outcome::TELEGRAM) {
      if (!serverProject) return;  // the dialog disables this outcome anyway
      const QString payload =
          deepLink::encodeTelegramStartPayload(src.serverUrl, src.serverId);
      if (payload.isEmpty()) return;   // the dialog only accepts once the link fits
      QDesktopServices::openUrl(QUrl(deepLink::buildTelegramLink(botUsername, payload)));
      return;
    }

    const QString url = browserLaunchUrl(src, incog);
    const LaunchFit fit = launchUrlFit(url, serverProject);
    if (fit == LaunchFit::REFUSE) {
      w.notify->error(
          "Image too large to hand off inline — save it to a server and share the server link");
      return;
    }
    if (fit == LaunchFit::LARGE)
      w.notify->info("Large image — the hand-off may fail; prefer saving to a server");
    QDesktopServices::openUrl(QUrl(url));
  }

  // The projects list's per-row hand-off (browser projectsModal.js); the session's filter and page ride along since a project does not persist them.
  void ProjectFlows::openInAnotherAppFor(const QString& id, const QString& serverUrl,
                                      const QRect& closeRect) {
    if (stencil::net::ServerClient::isPairAddress(serverUrl)) {
      const auto& link = w.remote.session->getLink();
      if (link.address == serverUrl && link.id == id && w.canvas->hasImage()) return openInAnotherApp();
      w.notify->info("A paired project is handed on from the window that holds it");
      return;
    }
    const bool browserAvailable = !w.settings.browserBaseUrl.trimmed().isEmpty();
    const bool serverProject = !serverUrl.isEmpty();
    const bool telegramAvailable = !w.settings.telegramBotUsername.trimmed().isEmpty() && serverProject;
    if (!browserAvailable && !telegramAvailable) {
      w.notify->info("Nothing to open into — set a browser URL in Project ▸ Open In Targets… "
                    "(or a Telegram bot for server projects).");
      return;
    }
    if (!serverProject && id == host.activeProjectId && w.canvas->hasImage()) {
      openInAnotherApp();
      return;
    }

    OpenInSource src;
    src.serverUrl = serverUrl;
    src.serverId = id;
    // Read now: a local project's picture decodes on the pool first, and the pointer moves on.
    const QRect from = support::gestureAnchorRect();
    const auto dispatch = [this, browserAvailable, telegramAvailable, from, closeRect](const OpenInSource& ready) {
      dispatchOpenIn(ready, browserAvailable, telegramAvailable, [from, closeRect](OpenInDialog& dlg) {
        support::revealDialog(dlg, nullptr, from, closeRect);
        return dlg.exec();
      });
    };
    if (serverProject) return dispatch(src);
    Project* pr = host.findProject(id.toStdString());
    if (!pr) { w.notify->error("That project could not be read"); return; }
    src.name = support::shortName(QString::fromStdString(pr->meta.name));
    src.source = QString::fromStdString(pr->meta.source);
    src.resource = QString::fromStdString(pr->meta.resource);
    const auto withImage = [this, id, dispatch](OpenInSource ready) {
      const Project* now = host.findProject(id.toStdString());
      if (!now) { w.notify->error("That project could not be read"); return; }
      if (ready.image.isNull()) { w.notify->error("That project's image could not be loaded"); return; }
      ready.layout = fileStore::buildLayoutJson(ready.image.width(), ready.image.height(), now->lines,
                                                w.settings.imageFilter, w.settings.filterColor,
                                                now->cropRect, now->rotationQuarters, w.currentLayoutMeta(),
                                                now->mirrored, now->imageTurn);
      dispatch(ready);
    };
    // The ORIGINAL bytes: lines, crop, rotation and mirror travel in the layout. A blank project has no file — it is its fill.
    if (pr->imagePath.isEmpty()) {
      if (pr->meta.blank && pr->meta.imageW > 0 && pr->meta.imageH > 0) {
        src.image = QImage(pr->meta.imageW, pr->meta.imageH, QImage::Format_ARGB32);
        const QColor fill(QString::fromStdString(pr->meta.blankColor));
        src.image.fill(fill.isValid() ? fill : QColor(Qt::white));
      }
      return withImage(src);
    }
    const QString path = pr->imagePath;
    support::runOnPool<QImage>(w.window, [path] { return QImage(path); }, [src, withImage](QImage img) {
      OpenInSource ready = src;
      ready.image = img;
      withImage(ready);
    });
  }

}  // namespace stencil::gui
