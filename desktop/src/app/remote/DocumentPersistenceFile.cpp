#include "DocumentPersistence.hpp"
#include "MediaLoader.hpp"   // decodeCapped
#include "ProjectHost.hpp"
#include "fileStore.hpp"
#include "fileBytes.hpp"
#include "CanvasWidget.hpp"
#include "lineUnion.hpp"
#include "../../support/modal/modalChrome.hpp"  // confirmModal — the browser-styled question
#include "Notifications.hpp"
#include "StencilFileSync.hpp"

#include <QFileInfo>
#include <QImage>
#include <QJsonObject>

// The project a .stencil file holds: serialize it, Save-As / delete the file, and load an external
// version (applied or merged); StencilFileSync keeps the link in step.

namespace stencil::gui {

  void DocumentPersistence::saveProjectFileAs() {
    if (!hooks.canvas()->hasImage()) {
      hooks.notify()->error("Load an image first");
      return;
    }
    const QString suggested = hooks.projects->projectBaseName() + ".stencil";
    const QString path = showSaveDialog(hooks.window, "Download project", suggested,
                                        "Stencil project (*.stencil)");
    if (path.isEmpty()) return;
    const QByteArray out = hooks.stencilBytes();
    if (!writeFileBytes(path, out)) {
      hooks.notify()->error("Could not write the project file");
      return;
    }
    hooks.fileSync()->link(path, out);   // this file becomes the project's live-sync target
    hooks.notify()->success("Project saved");
  }

  // After a confirm; the project stays open, only the file goes. Mirrors the browser
  // ExportService.deleteProjectFile.
  void DocumentPersistence::deleteProjectFile() {
    if (hooks.fileSync()->linkedPath().isEmpty()) {
      hooks.notify()->error("No linked .stencil file to delete");
      return;
    }
    const QString path = hooks.fileSync()->linkedPath();
    const QString shown = QFileInfo(path).fileName();
    // The browser's styled confirm (project/filePicker.js confirmIcon): the project's bin, red.
    ConfirmSpec spec;
    spec.title = QObject::tr("Delete project file");
    spec.message = QObject::tr("Delete “%1” from disk? This can’t be undone. The project stays open here.").arg(shown);
    spec.confirmLabel = QObject::tr("Delete");
    spec.confirmIcon = QStringLiteral("project-delete");
    spec.danger = true;
    if (!confirmModal(hooks.window, spec)) { hooks.notify()->info("Delete canceled"); return; }

    if (!QFile::remove(path)) {
      hooks.notify()->error("Could not delete the project file");   // keep the link so live-sync survives
      return;
    }
    hooks.fileSync()->unlink();   // gone from disk → nothing to sync to
    hooks.notify()->success(QObject::tr("Deleted “%1”").arg(shown));
  }

  void DocumentPersistence::applyStencilExternal(const QByteArray& text, bool merge) {
    fileStore::ProjectFileData pf;
    QString err;
    if (!fileStore::parseProjectFile(text, pf, &err)) {
      hooks.notify()->error("Could not read the changed project file");
      return;
    }
    // Decoded on the pool; a link that moved on meanwhile drops the result.
    const QString link = hooks.fileSync()->linkedPath();
    hooks.decode(
        [image = pf.imageBytes] { return decodeCapped(image); },
        [this, link, text, merge, pf](const QImage& img) {
          if (img.isNull() || hooks.fileSync()->linkedPath() != link) return;
          QJsonObject layout = pf.layout;
          if (merge) {
            int width = 0, height = 0;
            const core::Lines fileLines = fileStore::parseLayoutJson(pf.layout, width, height);
            layout["lines"] = fileStore::linesToJson(model::unionLines(fileLines, hooks.canvas()->allLines()).lines);
          }
          hooks.fileSync()->setApplying(true);
          hooks.loadWithLayout(img, layout, pf.imageBytes, pf.imageExt);
          hooks.fileSync()->setApplying(false);
          if (merge) {
            hooks.fileSync()->writeNow();   // push the merged result back to the file
            hooks.notify()->success("Merged with file");
          } else {
            hooks.fileSync()->adoptBaseline(text);
            hooks.notify()->success("Reloaded from file");
          }
          hooks.refreshActions();
        },
        {});
  }
}  // namespace stencil::gui
