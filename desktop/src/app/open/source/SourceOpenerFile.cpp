#include "MediaLoader.hpp"
#include "MainWindow.hpp"
#include "SharedState.hpp"
#include "SourceOpener.hpp"
#include "ChatSessionController.hpp"
#include "Notifications.hpp"
#include "fileBytes.hpp"
#include "StencilFileSync.hpp"
#include "fetchGuard.hpp"

#include <QUrl>

#include <memory>

// Loading a source by path or URL, and the .stencil project file.

namespace stencil::gui {

  // Open a portable .stencil project; mirrors browser DrawingApp.applyProjectFile. The picture
  // decodes on the pool; `done` hears whether it landed (a newer load wins). `incognito` files no
  // project and links no file, so nothing it holds is written back.
  void SourceOpener::openProjectFile(const QString& path, std::function<void(bool)> done,
                                     bool incognito) {
    openProjectData(path, QByteArray(), std::move(done), incognito);
  }

  // A link's `.stencil` URL: strict (no loopback), as every source a link names is fetched.
  void SourceOpener::openProjectUrl(const QString& url, bool incognito) {
    net::fetchGuard::get(&w, QUrl(url), /*strict=*/true, [this, incognito](const QByteArray& body, const QString& err) {
      if (err.isEmpty()) return openProjectData(QString(), body, {}, incognito);
      hooks.notify()->error(QStringLiteral("Could not fetch the project file: ") + err);
      ++hooks.projectHost->docSource.loadFailures;
    });
  }

  // `fetched` empty = read `path`; an empty `path` (a fetched file) links no file for live sync.
  void SourceOpener::openProjectData(const QString& path, const QByteArray& fetched,
                                     std::function<void(bool)> done, bool incognito) {
    // Filled on the pool (the read, the parse and its base64, the picture), read here once it lands.
    struct Parsed {
      QByteArray bytes;
      fileStore::ProjectFileData pf;
      QString err;
    };
    const auto parsed = std::make_shared<Parsed>();
    hooks.decodeForCanvas(
        [path, fetched, parsed] {
          QString why;
          parsed->bytes = fetched;
          if (fetched.isEmpty() && !readFileBytes(path, parsed->bytes)) parsed->err = QStringLiteral("Could not read the project file");
          else if (!fileStore::parseProjectFile(parsed->bytes, parsed->pf, &why))
            parsed->err = QStringLiteral("Invalid .stencil file: ") + why;
          if (!parsed->err.isEmpty()) return QImage();
          bool tooLarge = false;
          const QImage img = decodeCapped(parsed->pf.imageBytes, &tooLarge);
          if (tooLarge) parsed->err = imageTooLargeMessage();
          else if (img.isNull()) parsed->err = QStringLiteral("Could not decode the project image");
          return img;
        },
        [this, path, parsed, done, incognito](const QImage& img) {
          if (img.isNull()) {
            hooks.notify()->error(parsed->err);
            ++hooks.projectHost->docSource.loadFailures;
            if (done) done(false);
            return;
          }
          const QByteArray& bytes = parsed->bytes;
          const fileStore::ProjectFileData& pf = parsed->pf;
          hooks.projectHost->activeProjectId.clear();   // an opened project file is a fresh editor (Save to Project keeps it)
          hooks.loadImageWithLayout(img, pf.layout, pf.imageBytes, pf.imageExt);
          hooks.projectHost->docSource.setOrigin(pf.source, pf.resource);   // no blank (browser settle.js)
          // Only a file that carried a theme changes the user's; a custom-hex accent is ignored (desktop
          // uses presets).
          if (pf.hasTheme) {
            bool changed = false;
            if (pf.themeMode == "light" || pf.themeMode == "dark") {
              hooks.settings->themeMode = pf.themeMode;
              changed = true;
            }
            if (!pf.themeAccent.isEmpty()) {
              for (const auto& preset : accentPresets()) {
                if (pf.themeAccent == preset.key) {
                  hooks.settings->accentColor = pf.themeAccent;
                  changed = true;
                  break;
                }
              }
            }
            if (changed) {
              hooks.applyTheme(false);
              hooks.persistSettings();
            }
          }
          if (!incognito) {
            hooks.projectHost->createLocalProject(pf.name, /*announce=*/false, /*fromFile=*/true);
            if (!path.isEmpty()) hooks.stencilSync()->link(path, bytes);
          }
          // Chat persistence (§12.3): adopt the file's saved chat when the opt-in is on.
          if (hooks.settings->saveChatsWithProject) {
            hooks.chatSession()->restoreChatFromDoc(pf.chat);
            if (!pf.chat.isEmpty()) {
              if (Project* pr = hooks.projectHost->findProject(hooks.projectHost->activeProjectId.toStdString())) {
                pr->chat = hooks.chatSession()->buildActiveChatDoc();
                SharedState::instance().saveProjects(&w);
              }
            }
          }
          hooks.fitToWindow();
          hooks.playImageArrival();   // a .stencil open is a fresh image landing (browser: ghostIn)
          if (done) done(true);
        },
        [done] { if (done) done(false); });
  }

  void SourceOpener::openProjectFileHere(const QString& path, bool incognito) {
    freshEditorIn(incognito);
    openProjectFile(path, {}, incognito);
  }
}  // namespace stencil::gui
