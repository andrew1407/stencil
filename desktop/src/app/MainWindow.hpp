#pragma once
#include "BlockedCursor.hpp"
#include "ChatPlanTarget.hpp"
#include "ContextMenuParts.hpp"
#include "HeldKeys.hpp"
#include "HotkeyTable.hpp"
#include "NarrowLayout.hpp"
#include "PaintedTheme.hpp"
#include "PanelSlide.hpp"
#include "ProjectHost.hpp"
#include "ProjectNameBar.hpp"
#include "RemoteState.hpp"
#include "SessionController.hpp"
#include "ToolbarControls.hpp"
#include "UnitsController.hpp"
#include "WindowActions.hpp"
#include "WindowOverlays.hpp"
#include "WindowParts.hpp"
#include "fileStore.hpp"
#include "formulaParser.hpp"
#include "pageMetrics.hpp"
#include "tooltipRows.hpp"
#include <QByteArray>
#include <QMainWindow>
#include <QPointer>
#include <QString>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QColor;
class QComboBox;
class QDockWidget;
class QImage;
class QJsonObject;
class QLabel;
class QScrollArea;
class QToolButton;
class QUrl;
class QVBoxLayout;
class MainWindowGuiTest;

// Top-level window; browser twin js/ui/layout.js + toolbar.js + the DrawingApp wiring.
namespace stencil::net::pair {
  struct PairBacking;
  struct PairEntry;
}
namespace stencil::gui {

  class ArrowPanner;
  class CanvasWidget;
  class ChatDock;
  class ChatSessionController;
  class DataExportController;
  class MediaLoader;
  class Notifications;
  class PairController;
  class ProjectTitleController;
  class ProjectTransferController;
  class RemoteSyncController;
  class SelectedLineBar;
  class SelectionPanel;
  class StencilFileSync;
  struct LaunchOptions;

  class MainWindow : public QMainWindow {
    Q_OBJECT
   public:
    // restoreLast=false begins blank (a "New Incognito Editor" window, an incognito launch).
    explicit MainWindow(QWidget* parent = nullptr, bool restoreLast = true);
    // Out-of-line, so unique_ptr members of forward-declared types see a complete type.
    ~MainWindow() override;
    // Called from main() AFTER show(), so async image/video/network resolution runs on the loop.
    void applyLaunchOptions(const LaunchOptions& opts);
    void openPathFromOS(const QString& path, int frame = 0);
    void openStencilUrl(const QUrl& url);
    // The project this window holds and its flows; another window's code reaches it here.
    ProjectHost& projects() { return projectHost; }
    QAction* incognitoAction() const { return acts.incognito; }
    // The console's and a plan target's seams: a headless suite builds its host, any caller a target, on them.
    ConsoleHost::Hooks consoleSeam();
    ChatPlanTarget::Hooks planTargetSeam();

   private:
    void newBlankImage();
    // Browser cropModal.js. Confirms before discarding lines when the orientation flips.
    void openCropDialog();
    void refreshActions();
    void onCanvasChanged();
    void onSelectionChanged();
    void applyImageFilter(const QString& mode, bool asUndoStep = true);
    void applyTintColor(const QColor& color, bool asUndoStep = true);
    void updateColorSwatch(QToolButton* btn, const QColor& color);
    // Filter chain in THIS order: a void handler observes, an answering one ends it (composition.gui pins it).
    bool eventFilter(QObject* obj, QEvent* event) override;
    void updateImageSizeInfo();
    QString incognitoTagHtml() const;
    // Pinned to the taller state so the incognito indicator never reflows the window.
    void reserveImageInfoHeight();
    QString pageSizeValue() const;
    core::PageSize currentPageDimensions() const;
    core::Point pageCoords(double imageX, double imageY) const;
    core::UnitFormat unitFormat() const;
    // `reveal` false: a zoom the user did not make (a fit following the layout) leaves the scrollbars hidden.
    void setZoom(double scale, bool syncCombo = true, bool reveal = true);
    void fitToWindow();
    void spinControlsPill(bool animate);
    void setPanelShown(bool show, bool animate);
    void openChatCompact(QWidget* anchor);
    void setZoomAnchored(double newScale, const QPoint& cursorInViewport);
    QWidget* buttonForAction(QAction* act) const;
    void applySettings(const Settings& s, bool persist);
    void scheduleAutosave();
    void saveSessionNow();
    stencil::net::ConnectionManager* ensureConnections();
    // Plaintext http to a remote host sends the bearer token + image bytes in the clear.
    void warnInsecureConnections();
    // `decode` runs on the pool and touches no GUI object; `adopt` gets its pixels (null: the decode
    // failed) on the GUI thread, or `dropped` does when a newer picture load began meanwhile.
    void decodeForCanvas(std::function<QImage()> decode, std::function<void(const QImage&)> adopt,
                         std::function<void()> dropped = {});
    void loadImageWithLayout(const QImage& img, const QJsonObject& layout,
                             const QByteArray& bytes = {}, const QString& ext = {});
    // The project StencilFileSync writes out; the live sync itself is that controller's.
    QByteArray buildStencilBytes();
    fileStore::LayoutMeta currentLayoutMeta() const;
    QColor toolButtonIconColor(QAction* act, const QColor& normal, const QToolButton* btn = nullptr) const;   // btn: act's own button, else looked up
    void applyTheme(bool keyed = false);   // keyed: the palette pass only when its look moved
    void positionOverlayArrows();
    // A file dialog closes every open popup; Upload/Download re-open the flyout on the script row.
    void reopenScriptFlyout();
    // The seams ProjectHost (app/project/MainWindowProjectSeam.cpp) and the owned parts (WindowParts.hpp) reach it through.
    ProjectWindow projectSeam();
    HoverTip::Hooks hoverTipSeam();
    ExportMenus::Hooks exportMenusSeam();
    StyleControls::Hooks styleControlsSeam();
    ChatAppliers::Hooks chatAppliersSeam();
    SettingsDialogs::Hooks settingsDialogsSeam();
    ScriptHost::Hooks scriptHostSeam();
    DocumentPersistence::Hooks persistenceSeam();
    PopoverController::Hooks popoverSeam();
    FullscreenMode::Hooks fullscreenSeam();
    ChatDockHost::Hooks chatDockHostSeam();
    ActionsBuilder::Hooks actionsBuilderSeam();
    MenuBuilder::Hooks menuBuilderSeam();
    ToolbarBuilder::Hooks toolbarBuilderSeam();
    CanvasContextMenu::Hooks canvasMenuSeam();
    SourceOpener::Hooks sourceOpenerSeam();
    DockChrome::Hooks dockChromeSeam();
    ThemePainter::Hooks themeSeam();
    EditorView::Hooks viewSeam();
    void persistSettings();
    // The pairing (app/pair/MainWindowPair.cpp): its controller, a project as a share entry, the windows.
    void setupPairing();
    std::optional<stencil::net::pair::PairEntry> pairEntryOf(const QString& id);
    stencil::net::pair::PairBacking pairBacking();
    void openPairDialog();
    QString viewerRefusal(bool say = false);   // pair §6b: why this editor takes no edit ('' = it does); toasted when `say`
    void setActionTip(QAction* a, const QString& desc);
    void updateStatusIdle();
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    int execMaybePopover(QDialog& dlg, QAction* opener = nullptr);
    void dismissPopover();
    bool chatCompactShowing() const;
    void playImageArrival();
    // First-show window-opacity ramp (browser appReveal). Runs once; later shows are instant.
    void showEvent(QShowEvent* event) override;
    // Settles the rows a resize re-wrapped before the frame is painted (macOS snapshots it leaving fullscreen).
    void resizeEvent(QResizeEvent* event) override;
    // Closing is immediate on every path — no confirmation modal, a deliberate decision.
    void closeEvent(QCloseEvent* event) override;
    // The dispatcher (WindowEvents), the assembler (WindowAssembly) and the GUI e2e reach the private hub.
    friend class WindowEvents;
    friend class WindowAssembly;
    friend class ::MainWindowGuiTest;

    HeldKeys held;
    CanvasWidget* canvas = nullptr;
    QScrollArea* scroll = nullptr;
    SelectionPanel* selPanel = nullptr;
    SelectedLineBar* selectedLineBar = nullptr;
    // A dock area, not a QToolBar row: it stretches to the full width the FlowLayout wraps against.
    class QDockWidget* selectedLineDock = nullptr;
    class QVBoxLayout* centralLayout = nullptr;
    // Toolbars, docks and canvas; the chat docks AROUND it, as the browser panel insets the page.
    class QMainWindow* editor = nullptr;
    ChatDock* chatDock = nullptr;
    // QPointer: notify dies with the scroll viewport while dock signals can still fire in teardown.
    QPointer<Notifications> notify;
    WindowOverlays overlays;
    QLabel* status = nullptr;
    QComboBox* zoom = nullptr;
    SessionController session;
    ProjectNameBar nameBar;
    bool toolbarsShown = true, tearingDown = false;
    UnitsController units;
    WindowActions acts;
    ToolbarControls tools;
    ContextMenuParts ctxMenu;
    WindowParts parts{*this, {hoverTipSeam(), exportMenusSeam(), styleControlsSeam(), chatAppliersSeam(), settingsDialogsSeam(),
                            scriptHostSeam(), persistenceSeam(), popoverSeam(), consoleSeam(), fullscreenSeam(),
                            chatDockHostSeam(), toolbarBuilderSeam(), actionsBuilderSeam(), menuBuilderSeam(),
                            canvasMenuSeam(), sourceOpenerSeam(), dockChromeSeam(), themeSeam(), viewSeam()}};
    bool showCovered = false, firstShow = true;
    BlockedCursor blocked;
    PaintedTheme painted;
    PanelSlide panelSlide;
    HotkeyTable keys;
    Settings settings;
    ProjectHost projectHost;
    RemoteState remote;
    MediaLoader* mediaLoader = nullptr;
    std::unique_ptr<DataExportController> dataExport;
    std::unique_ptr<RemoteSyncController> remoteSync;
    std::unique_ptr<ProjectTransferController> projectTransfer;
    std::unique_ptr<StencilFileSync> stencilSync;
    std::unique_ptr<ChatSessionController> chatSession;
    std::unique_ptr<ProjectTitleController> projectTitle;
    std::unique_ptr<ArrowPanner> arrowPan;
    std::unique_ptr<PairController> pairing;
    std::unique_ptr<NarrowLayout> narrow;   // the narrow-window steps (app/narrow/)
    RemoteLink linkBeforePairing;
  };
}  // namespace stencil::gui
