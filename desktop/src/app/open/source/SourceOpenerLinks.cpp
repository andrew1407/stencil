#include "MainWindow.hpp"
#include "SharedState.hpp"
#include "SourceOpener.hpp"
#include "stamps.hpp"
#include "CanvasWidget.hpp"
#include "LinksDialog.hpp"
#include "Notifications.hpp"

// The project metadata dialogs: links, description, keywords.

namespace stencil::gui {

  // Link edits persist to the active project and the in-memory provenance; a URL load routes through loadImageByUrl().
  void SourceOpener::openLinks() {
    // Seed from the active project's stored provenance, else the live current* provenance.
    QString src = hooks.projectHost->docSource.currentSource, res = hooks.projectHost->docSource.currentResource;
    if (!hooks.projectHost->activeProjectId.isEmpty()) {
      Project* pr = hooks.projectHost->findProject(hooks.projectHost->activeProjectId.toStdString());
      if (pr) {
        src = QString::fromStdString(pr->meta.source);
        res = QString::fromStdString(pr->meta.resource);
      }
    }

    // The Name seed the browser's linksModal shows: the bound project's name, else the image's base name.

    LinksDialog dlg(src, res, hooks.canvas()->hasImage(), hooks.settings->pageSize,
                    hooks.settings->units, &w);
    hooks.execMaybePopover(dlg, nullptr);

    if (dlg.getLoadRequested()) {
      // Quick pre-load edits, consumed once by onLaunchImageLoaded.
      if (dlg.cropToPage())
        hooks.projectHost->docSource.pendingCrop = {QuickCropOpts::Mode::PAGE, dlg.getCropLandscape(), dlg.getCropPageSize(), {}};
      else
        hooks.projectHost->docSource.pendingCrop = QuickCropOpts::none();
      // Adopt the pixels the preview already decoded (no second download/seek).
      const QImage previewed = dlg.previewedImage();
      if (!previewed.isNull()) {
        hooks.projectHost->docSource.pendingProvSource = dlg.urlSource();
        hooks.projectHost->docSource.pendingProvResource = dlg.urlResource();
        onLaunchImageLoaded(previewed, QString());
      } else {
        loadImageByUrl(dlg.urlSource(), dlg.urlResource(), dlg.urlFrame());
      }
      return;
    }

    // No image → add-by-URL mode just closed; nothing to save.
    if (!hooks.canvas()->hasImage()) return;

    // Browser parity: no Cancel/Save — apply whatever changed.
    if (dlg.source() == src && dlg.resource() == res) return;   // links untouched
    hooks.projectHost->docSource.currentSource = dlg.source();
    hooks.projectHost->docSource.currentResource = dlg.resource();
    if (!hooks.projectHost->activeProjectId.isEmpty()) {
      Project* pr = hooks.projectHost->findProject(hooks.projectHost->activeProjectId.toStdString());
      if (pr) {
        pr->meta.source = hooks.projectHost->docSource.currentSource.toStdString();
        pr->meta.resource = hooks.projectHost->docSource.currentResource.toStdString();
        pr->meta.updatedAt = nowMs();
        SharedState::instance().saveProjects(&w);
        hooks.notify()->success("Links saved");
        return;
      }
    }
    hooks.notify()->info("Links updated — save to a project to keep them");
  }

  // Remembers the URL + resource as provenance for the next project save.
  void SourceOpener::loadImageByUrl(const QString& source, const QString& resource,
                                  int frame) {
    if (source.isEmpty()) return;
    hooks.projectHost->docSource.pendingProvSource = source;
    hooks.projectHost->docSource.pendingProvResource = resource;
    openImageSource(source, frame);
  }
}  // namespace stencil::gui
