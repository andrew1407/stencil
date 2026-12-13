#pragma once
#include "fileStore.hpp"
#include "PairTarget.hpp"
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <functional>
#include <utility>

class QAction;
class QColor;
class QDialog;
class QImage;
class QJsonObject;
class QWidget;

namespace stencil::gui {

  class CanvasWidget;
  class ChatSessionController;
  class DataExportController;
  class MainWindow;
  class MediaLoader;
  class Notifications;
  class OpenImageDialog;
  class PairController;
  class PopoverController;
  class ProjectHost;
  class ProjectTitleController;
  class RemoteSyncController;
  class StencilFileSync;
  class UnitsController;
  struct RemoteState;
  struct WindowActions;
  struct WindowOverlays;

  // Opens a picture into the editor or a new window: the Open-Image dialog's outcomes, a local
  // file, a URL or video frame through MediaLoader, a blank page, and replacing the active
  // project's image. Filing the result as a project stays on the window.
  class SourceOpener {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      WindowOverlays* overlays = nullptr;
      ProjectHost* projectHost = nullptr;
      RemoteState* remote = nullptr;
      Settings* settings = nullptr;
      UnitsController* units = nullptr;
      PopoverController* popover = nullptr;
      MediaLoader** mediaLoader = nullptr;   // the window's, made on the first load
      std::function<bool()> tearingDown;
      std::function<CanvasWidget*()> canvas;
      std::function<Notifications*()> notify;
      std::function<ChatSessionController*()> chatSession;
      std::function<DataExportController*()> dataExport;
      std::function<PairController*()> pairing;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<RemoteSyncController*()> remoteSync;
      std::function<StencilFileSync*()> stencilSync;
      std::function<void(const QString& mode, bool asUndoStep)> applyImageFilter;
      std::function<void(bool keyed)> applyTheme;
      std::function<void(std::function<QImage()> decode, std::function<void(const QImage&)> adopt,
                         std::function<void()> dropped)> decodeForCanvas;
      std::function<int(QDialog&, QAction* opener)> execMaybePopover;
      std::function<void()> fitToWindow;
      std::function<void(const QImage&, const QJsonObject& layout, const QByteArray& bytes, const QString& ext)>
          loadImageWithLayout;
      std::function<QString()> pageSizeValue;
      std::function<void()> persistSettings;
      std::function<void()> playImageArrival;
      std::function<void()> refreshActions;
      std::function<void()> saveSessionNow;
      std::function<QString(bool say)> viewerRefusal;
    };
    SourceOpener(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    void openImageDialog(bool startBlank);
    // The Open dialog's Create blank over a picture: true = replace it. `overWindow`: raised over another window.
    bool confirmReplaceWithBlank(QWidget* dialog, bool overWindow);
    // A replace question over a server project's picture, replaced for everyone on it, says so (browser loadFlow.js).
    QString replaceQuestion(const QString& question) const;
    // A console or assistant blank over a server project replaces its picture for every peer: asked as
    // the Open dialog asks (the browser's stencil.blank). False: the user kept the picture.
    bool confirmBlankOverServer();
    // `address`: create it on that server (a guest's host included) instead of here.
    void createBlankImage(const QColor& color, int width, int height, const QString& address = QString());
    // While joined to a host, where a new image goes (SourceOpenerPair.cpp, pairTarget::placeNewImage);
    // `over` is the window the question rises over. nullopt: the user backed out.
    std::optional<pairTarget::Placed> placeNewImage(const QString& address, bool answered, QWidget* over = nullptr);
    // A picture laid over an open server-linked project (a paired host's own editor included)
    // replaces its image in place and uploads it; false when the editor holds no such project.
    bool loadOverCurrent(const QImage& img, const QString& blankColor = QString());
    // On a guest showing one of its host's projects, the editor starts over as a fresh local one
    // before anything loads over it (contracts/pair §6a); false when it shows none.
    bool leaveHostProject();
    // The editor leaves any pairing's project, the host's own included: for a picture that is no one's work.
    bool leavePairedProject();
    void openImageHere(const QString& path, bool incognito);
    void openImageInNewWindow(const QString& path, bool incognito);
    // `fallbacks`: the ranked candidates to try after `src` (a linked image's other urls). `strict`:
    // the source is a page's choice (a web drop), so loopback is refused too (fetchGuard's strict tier).
    void openSourceHere(const QString& src, int frame, bool incognito,
                        const QStringList& fallbacks = {}, bool strict = false);
    // `cropRect` is what the Open-Image stage was left on; empty ⇒ the new window centres it.
    void openSourceInNewWindow(const QString& src, int frame, bool incognito,
                               const QStringList& fallbacks = {}, bool strict = false, bool hasPreview = false,
                               bool cropToPage = false, bool cropLandscape = false,
                               const QString& cropPage = QString(),
                               const core::CropRect& cropRect = {});
    void openPreviewedImageHere(const QImage& image, const QString& localPath,
                                const QString& provSource, bool incognito, bool cropToPage,
                                bool cropLandscape, const QString& cropPage,
                                const core::CropRect& cropRect = {});
    bool canReplaceActive() const;
    void replaceProjectImage(const QString& path, bool rename, bool keepAnnotations);
    // Uploads the canvas as the linked project's picture, then `blankColor` (a blank's fill) when given;
    // the echoes wait behind it as behind a push, so neither reloads the old picture.
    void replaceServerOriginal(std::function<void()> done = {}, const QString& blankColor = QString());
    void loadLocalImageReset(const QString& path, std::function<void(bool)> done);
    // A new picture is on the canvas, its bytes recorded: its provenance (`fill`: a recolourable blank's),
    // the actions, the fit and the arrival, in the one order every load path shares.
    void settleArrival(const QString& fill = {}, const QString& source = {}, const QString& resource = {});
    void onLaunchImageLoaded(const QImage& image, const QString& localPath);
    void applyQuickCrop();
    // `strict`: the URL came from a link, so loopback is refused too (fetchGuard's strict tier).
    void applyLayoutFromSource(const QString& src, bool strict = false);
    void openImageSource(const QString& src, int frame, const QStringList& fallbacks = {}, bool strict = false);
    // Set while a link-delivered script runs: every source it opens is fetched strict.
    bool strictSources = false;
    void ensureMediaLoader();
    void retainSourceFromFile(const QString& path);

    // Browser linksModal.js.
    void openLinks();
    void loadImageByUrl(const QString& source, const QString& resource, int frame);
    // A plan's opens: `done` answers once the picture (or project) is in, so the plan's next
    // action edits it — at once when it loaded synchronously, else from the event loop.
    void chatOpenFileThen(const QString& path, std::function<void(bool ok, const QString& err)> done);
    void chatLoadSourceThen(const QString& src, bool incognito, int frame,
                            std::function<void(bool ok, const QString& why)> done);
    void openImage();
    void pasteImage();
    void openProjectFile(const QString& path, std::function<void(bool)> done = {},
                         bool incognito = false);
    void openProjectUrl(const QString& url, bool incognito);
    // A dropped .stencil: a fresh editor in the half's mode, as a dropped image gets.
    void openProjectFileHere(const QString& path, bool incognito);

   private:
    void openProjectData(const QString& path, const QByteArray& fetched,
                         std::function<void(bool)> done, bool incognito);
    // Every load "here" passes it, so a guest leaves its host's project first.
    void freshEditorIn(bool incognito);
    void newEditor();
    // Forgets what a media load carried for its picture (layout, provenance, quick crop).
    void dropPendingLoad();
    // What is open is kept before the editor moves on: its project, else the session; nothing of an incognito one.
    void keepWhatIsOpen();
    // Fills the Open dialog's Save to picker; the urls it offers.
    QStringList offerTargets(OpenImageDialog& dlg);
    MainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
