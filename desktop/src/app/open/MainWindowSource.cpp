#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "../../support/rowWork.hpp"
#include "launchOptions.hpp"
#include "mainWindowShared.hpp"
#include "naturalPage.hpp"
#include "webScheme.hpp"

#include <QFileInfo>
#include <QImage>
#include <QTimer>
#include <QUrl>

#include <optional>

// What the OS hands the window — the launch options, a stencil:// link, a path routed by suffix —
// and the pool decode every picture load goes through.

namespace stencil::gui {

  // From the OS shell: a *.json is a layout, anything else goes via the --src path.
  void MainWindow::openPathFromOS(const QString& path, int frame) {
    if (path.isEmpty()) return;
    const QString suffix = QFileInfo(path).suffix();
    if (suffix.compare("json", Qt::CaseInsensitive) == 0) {
      parts.sourceOpener.applyLayoutFromSource(path);
      return;
    }
    if (suffix.compare("stencil", Qt::CaseInsensitive) == 0) {
      parts.sourceOpener.openProjectFile(path);
      return;
    }
    if (suffix.compare("stc", Qt::CaseInsensitive) == 0) {
      parts.scriptHost.runScriptFromFile(path);
      return;
    }
    parts.sourceOpener.openImageSource(path, frame);
  }

  void MainWindow::decodeForCanvas(std::function<QImage()> decode,
                                   std::function<void(const QImage&)> adopt,
                                   std::function<void()> dropped) {
    const quint64 load = canvas->beginPictureLoad();
    auto landed = [this, load, adopt = std::move(adopt), dropped = std::move(dropped)](QImage img) {
      if (canvas->pictureGeneration() != load) {
        if (dropped) dropped();
        return;
      }
      adopt(img);
    };
    support::runOnPool<QImage>(this, std::move(decode), std::move(landed));
  }

  // The desktop twin of the browser's URL launch (applyExternalLaunch + applyProjectDeepLink). Runs after show(): resolution is async.
  void MainWindow::applyLaunchOptions(const LaunchOptions& opts) {
    if (opts.empty()) return;

    // Incognito set FIRST so it gates the theme persist and every later write.
    if (opts.incognito && opts.project.isEmpty() && acts.incognito->isEnabled())
      acts.incognito->setChecked(true);  // drives incognito via its toggled slot

    if (opts.hasTheme) {
      Settings next = settings;   // a copy: applySettings compares it with the settings it replaces
      next.themeMode = (opts.theme == "dark" || opts.theme == "system") ? opts.theme : "light";
      applySettings(next, /*persist=*/true);
    }
    // A launch URI's connections come first, queued so each handshake runs on the event loop.
    for (const launchUri::Connect& c : opts.connect)
      QTimer::singleShot(0, this, [this, c] { projectHost.flows.connectLaunch(c.url, c.token); });

    // Taken before any load starts, so a linked script can tell when that picture has landed.
    const ScriptHost::LinkedPictureWait pictureBefore{canvas->getOriginalImage().cacheKey(),
                                                      projectHost.docSource.loadFailures};
    const bool picture = !opts.project.isEmpty() || !opts.projectFileUrl.isEmpty() ||
                         !opts.serverProjectId.isEmpty() || !opts.src.isEmpty() || !opts.file.isEmpty();

    // Priority: --project > a link's .stencil URL > stencil:// server reference > --src > positional file.
    if (!opts.project.isEmpty()) {
      if (!projectHost.flows.openProjectByName(opts.project)) {
        notify->error(QString("No project named \"%1\"").arg(opts.project));
        ++projectHost.docSource.loadFailures;
      }
    } else if (!opts.projectFileUrl.isEmpty()) {
      parts.sourceOpener.openProjectUrl(opts.projectFileUrl, opts.incognito);
    } else if (!opts.serverUrl.isEmpty() && !opts.serverProjectId.isEmpty()) {
      // Queued so the connect + download run after show().
      const QString url = opts.serverUrl, id = opts.serverProjectId;
      const bool incog = opts.incognito;
      const qint64 version = opts.serverVersion;
      QTimer::singleShot(0, this, [this, url, id, incog, version] {
        projectHost.flows.openServerLaunch(url, id, incog, version);
      });
    } else if (!opts.src.isEmpty()) {
      projectHost.docSource.pendingLaunchLayout = opts.layout;  // applied after the image loads
      projectHost.docSource.pendingLaunchStrict = opts.layoutFromLink;
      projectHost.docSource.pendingLaunchLayoutJson = opts.layoutJson;
      // Quick-crop override from the "Open in new window" handoff; consumed by applyQuickCrop().
      if (opts.hasCropOverride)
        projectHost.docSource.pendingCrop =
            opts.cropToPage
                ? QuickCropOpts{QuickCropOpts::Mode::PAGE, opts.cropLandscape, opts.cropPage,
                                {opts.cropX, opts.cropY, opts.cropW, opts.cropH}}
                : QuickCropOpts::none();
      // A picture named by URL keeps that URL as the project's source; a local path has none.
      if (net::fetchGuard::isWebScheme(opts.src)) projectHost.docSource.pendingProvSource = opts.src;
      parts.sourceOpener.openImageSource(opts.src, opts.frame, opts.srcFallbacks, opts.srcFromLink);
    } else if (!opts.file.isEmpty()) {
      projectHost.docSource.pendingLaunchLayout = opts.layout;
      openPathFromOS(opts.file, opts.frame);
    }

    // Queued so it runs after a primary load has been kicked off.
    if (opts.projects) QTimer::singleShot(0, this, [this] { projectHost.flows.openProjects(); });

    if (opts.scriptDropped)
      notify->error(QString("The script in the link was longer than %1 characters, so it was left out")
                        .arg(launchScriptMaxChars()));
    if (!opts.script.isEmpty())
      parts.scriptHost.adoptLinkedScript(opts.script, picture ? std::optional(pictureBefore) : std::nullopt);
  }

  // A stencil:// deep link on a RUNNING app (macOS QFileOpenEvent url).
  void MainWindow::openStencilUrl(const QUrl& url) {
    const LaunchOptions opts = parseStencilUrl(url);
    if (opts.empty()) {
      notify->error("Could not read the stencil:// link");
      return;
    }
    applyLaunchOptions(opts);
  }

  // Shared by openServerProject and the "Open in…" hand-off so both restore the exact session.
  void MainWindow::loadImageWithLayout(const QImage& img, const QJsonObject& layout,
                                       const QByteArray& bytes, const QString& ext) {
    // Untouched source bytes for a lossless .stencil re-bundle (empty ⇒ re-encode).
    projectHost.docSource.setBytes(bytes, ext);
    projectHost.flows.adoptServerLayoutMeta(layout);
    const core::PageSize page = naturalPageCm(pageSizeValue(),
                                              settings.customPageWidth,
                                              settings.customPageHeight);
    canvas->setPageCm(page.width, page.height);
    // Mirror and rotation apply before the crop (the crop lives in rotated-original space), the turn after.
    int lw = 0, lh = 0;
    core::CropRect crop;
    int rot = 0;
    bool mirrored = false;
    core::Turn turn;
    core::Lines lines = fileStore::parseLayoutJson(layout, lw, lh, &crop, &rot, &mirrored, &turn);
    // An empty layout resets to "none" + the default tint, so a prior filter never bleeds in; it
    // lands before the picture, so the stack the load starts carries it.
    QString filter, tint;
    parseLayoutFilter(layout, settings.filterColor, filter, tint);
    applyTintColor(QColor(tint), /*asUndoStep=*/false);
    applyImageFilter(filter, false);
    canvas->loadFromImage(img, crop, rot, mirrored, turn);
    if (!lines.empty()) canvas->setLines(lines);
  }

}  // namespace stencil::gui
