#pragma once
#include "projectsDialogState.hpp"
#include "fileStore.hpp"
#include "ServerClient.hpp"
#include "tooltipRows.hpp"
#include <QColor>
#include <QDialog>
#include <QHash>
#include <QPair>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QSet>
#include <QString>
#include <QVector>
#include <optional>
#include <vector>

class QVBoxLayout;
class QListWidget;
class QListWidgetItem;
class QComboBox;
class QLineEdit;
class QTimer;
class QVariantAnimation;
class QPushButton;
class QMouseEvent;

namespace stencil::net {
  class ConnectionManager;
}

// Saved-projects browser (browser/js/ui/projects/window/projectsModal.js). With a ConnectionManager, server
// projects are listed alongside the local ones and kept live on a short timer.
namespace stencil::gui {

  class ProjectDragZones;
  class ListFilterFade;

  class ProjectsDialog : public QDialog {
    Q_OBJECT
   public:
    void setDragZones(ProjectDragZones* z) { dragZones = z; }
    void setOpenInAvailable(bool local, bool server) { openInLocalOk = local; openInServerOk = server; }
    void setOpenHere(const QString& id, const QString& serverUrl = QString());
    bool setPair(const ProjectsPairParts& pair) { const bool moved = !(listing.pair == pair); listing.pair = pair; return moved; }

    // Beyond getAction(): OpenRemote → getSelectedServerUrl() + getSelectedId(); transfers add getNewName();
    // Batch* → batchItems(); SetColor → getSelectedColor(). BatchRemove emits removeRequested instead.
    enum class Action { NONE, OPEN, OPEN_IN_NEW_WINDOW, NEW, RENAME,
                        OPEN_REMOTE, MOVE_TO_SERVER, MOVE_TO_LOCAL, MAKE_LOCAL_COPY, COPY_TO_SERVER, SET_COLOR,
                        BATCH_REMOVE, BATCH_MOVE_TO_SERVER, BATCH_COPY_TO_SERVER,
                        BATCH_MOVE_TO_LOCAL, BATCH_COPY_TO_LOCAL, CLEAR_ALL, SAVE_TO_SERVER };

    // `now` (epoch ms) is passed in so the dialog stays free of time sources; `accentColor` is kept for ABI.
    explicit ProjectsDialog(const std::vector<Project>& projects, long long now,
                            stencil::net::ConnectionManager* connections = nullptr,
                            const QHash<QString, QPixmap>& thumbs = {},
                            QWidget* parent = nullptr,
                            const QString& activeProjectId = QString(),
                            const QColor& accentColor = QColor());

    void setTemporary(bool temporary, bool incognito = false);

    Action getAction() const { return action; }
    QString getSelectedId() const { return selectedId; }
    QString getSelectedServerUrl() const { return selectedServerUrl; }
    QString getNewName() const { return newName; }
    QString getSelectedColor() const { return selectedColor; }
    const QVector<QPair<QString, QString>>& batchItems() const { return batch.batchItems; }

    // Called after acting on a signalled request, so the dialog STAYS OPEN; the overload carries
    // the session state in the SAME repaint.
    void setProjects(const std::vector<Project>& projects);
    void setProjects(const std::vector<Project>& projects, bool temporary, bool incognito);
    // A server row's meta PUT landed: its cached record edited, at `version`, and repainted.
    void patchServerRow(const QString& id, const QString& serverUrl, qint64 version,
                        const std::function<void(stencil::net::ServerProject&)>& edit);
    // Removed server rows (`items` as removeRequested's) leave the cached listing for the next rebuild.
    void dropServerRows(const QVector<QPair<QString, QString>>& items);
    void relistServers() { refreshRemote(); }   // a refused delete: the listing is fetched again
    // A local row's picture arriving after the rows were built; kept across rebuilds.
    void setLocalThumb(const QString& id, const QPixmap& thumb);

   signals:
    // Every signal is the stay-open pattern: the dialog confirmed in place, the owner acts and calls setProjects().
    void clearAllRequested();
    void removeRequested(const QVector<QPair<QString, QString>>& items);
    void renameRequested(const QString& id, const QString& newName);
    // The row menu's Description and Keywords edits; `server` is empty for a local row.
    void descriptionRequested(const QString& id, const QString& server, const QString& text);
    void keywordsRequested(const QString& id, const QString& server, const QStringList& keywords);
    void expirationRequested(const QString& id, long long expiresAt,
                             const QString& refreshPeriod, bool autoRefresh);
    // `closeRect` is the row's "⋯" chip in GLOBAL coords, where the dialog flies back to.
    void openInRequested(const QString& id, const QString& serverUrl, const QRect& closeRect);
    // "Make a copy" of a row (a stay-open request too); `scope` is a support::CopyScope.
    void copyRequested(const QString& id, const QString& serverUrl, int scope, const QRect& closeRect);
    // A "Copy ›" pick (a support::ShareItem): `text` is its name or stencil:// link, else the owner reads it.
    void clipboardRequested(const QString& id, const QString& serverUrl, int item, const QString& text);
    void closeProjectRequested();   // the open project was dropped on Close
    void closeProjectAsked(const QRect& from);   // its row menu's "Close project": asks first, grown from `from` (GLOBAL)
    void blankRequested(const QRect& from);   // GLOBAL: the Blank image button, its dialog stacked over this one

   protected:
    // Run in THIS order; filterHoverPreview only observes, an answer from the rest ends the chain.
    bool eventFilter(QObject* obj, QEvent* ev) override;
    void filterHoverPreview(QObject* obj, QEvent* ev);
    std::optional<bool> filterListKeys(QObject* obj, QEvent* ev);
    std::optional<bool> filterListViewport(QObject* obj, QEvent* ev);
    std::optional<bool> filterRenameBox(QObject* obj, QEvent* ev);
    // Pending retirements finalize BEFORE the close flight photographs the dialog.
    void done(int result) override;

   private:
    // Construction order is observable (tab order, findChildren) — tests/dialogs/projects/list/ProjectsDialogRows.headless.cpp pins it.
    void buildSearchRow(QVBoxLayout* layout);
    void buildBatchBar(QVBoxLayout* layout);
    void buildProjectList();
    void wireRowGestures();
    void dropHeldRow(QListWidgetItem* it);
    void buildFooter(struct ModalChrome& chrome);
    void startRemotePolling();
    void refresh();
    // The data each phase writes onto an item is pinned by the same test.
    void buildSortedRows(const core::ProjectsStore& store);
    void addLocalProjectRow(const Project& pr, const core::ProjectsStore& store);
    void addServerProjectRow(const stencil::net::ServerProject& sp);
    QString projectRowTooltip(int w, int h, const QString& description, const QString& origin) const;
    void refreshRemote();
    QPixmap remoteThumb(const stencil::net::ServerProject& sp);
    // Asynchronous, each swapping the row icon in on arrival; `key` is the listing.remoteThumbs cache key.
    void fetchServerThumbAsync(const QString& key, const stencil::net::ServerProject& sp);
    void fetchSourceThumbAsync(const QString& key, const stencil::net::ServerProject& sp);
    void applyRemoteThumb(const QString& key, const QString& id, const QString& serverUrl,
                          const QImage& img);
    QPixmap placeholderIcon(bool remote) const;
    QPixmap temporaryIcon(bool incognito) const;
    // Browser enableThumbZoom: the preview forms from motes out of the row's icon cell. `it` owns the flight.
    bool dustHoverPreview(QListWidgetItem* it, bool gather);
    void hideHoverPreview();
    // Browser positionZoom.
    void placeHoverPreview(const QPoint& globalCursor);
    // Shared by the first show, a swap onto another row, and the Alt re-scale.
    void revealHoverPreview(QListWidgetItem* it);
    QVariantAnimation* hoverFade();
    // The REAL cursor, not an event's claim: our own preview window sliding under the pointer fires spurious Leaves.
    bool pointerOverPreviewedIcon() const;
    void onViewportMove(QMouseEvent* me);   // the kebab hover, the sliding tip, the row cursor, the thumb preview
    void showHoverPreview(QListWidgetItem* it, const QPixmap& src, const QPoint& globalCursor);   // an appearance
    // `heldFrom` pops it up for a dragged row, its dust out of that point, and hands it over.
    QMenu* showRowMenu(QListWidgetItem* it, const QPoint& globalPos, const QPoint* heldFrom = nullptr);
    // Its items, the open project's or a server row's set; `removeAct`/`dangerColor` name the danger row.
    void addRowMenuActions(QMenu& menu, QListWidgetItem* it, const QRect& kebabGlobal, QAction*& removeAct, QColor& dangerColor);
    // Its Description, Keywords and Expiration editors (row/ProjectsRowEdits.cpp), stacked over this window.
    void editRowDescription(const QString& id, const QString& server, const QRect& kebabGlobal);
    void editRowKeywords(const QString& id, const QString& server, const QRect& kebabGlobal);
    void editRowExpiration(const QString& id, const QString& server, const QRect& kebabGlobal);
    void openSelected();
    void openSelectedInNewWindow();
    // Browser parity: a single click confirms then opens HERE, a double click opens at once, Ctrl/⌘
    // makes a NEW window; the single click is deferred by doubleClickInterval() so a double click cancels it.
    void scheduleRowOpen(QListWidgetItem* it);
    void fireRowOpen();
    void openRow(QListWidgetItem* it, bool newWindow, bool confirm);
    // confirmOpen false accepts straight away; Cancel keeps the dialog up.
    void finishOpen(Action act, bool newWindow, const QString& name);
    void deleteSelected();
    void moveToServerSelected();
    void copyToServerSelected();
    void moveToLocalSelected();
    void makeLocalCopySelected();
    void applyFilter();
    // Rows that are LEFT arrive out of sand via the shared ListFilterFade::dustRowIn.
    ListFilterFade* getFilterFade();
    void rebuildFilterOptions();
    void onItemChanged(QListWidgetItem* it);
    void updateBatchBar();
    void updateSelectAll();
    bool allFilteredChecked() const;
    void toggleSelectAll();
    void runBatch(Action act);
    // Browser parity: Enter saves via renameRequested, Esc or a click away discards.
    void beginInlineRename(QListWidgetItem* it);
    void closeInlineRename();
    void setColorSelected();
    void clearColorSelected();
    void emitSetColor(QListWidgetItem* it, const QString& color);
    QString rowColor(const QListWidgetItem* it) const;
    void addRowCopyMenu(QMenu& menu, const QString& rowId, const QString& rowServer, const QColor& ico);
    void addHostRowItems(QMenu& menu, const QString& rowId, const QColor& ico);   // row/ProjectsRowHost.cpp
    QStringList serverUrls() const;   // the connected servers, a pairing's address never among them
    QString currentRowColor() const;
    QString rowKeyAt(int i) const;
    // Empty `keys` = every data row.
    void scatterRows(const QSet<QString>& keys = {});
    // Blanks `it` the instant its scatter starts, drops the item once the animation has played.
    void retireRow(QListWidgetItem* it);
    void closeSlot(QListWidgetItem* it, int ms);   // a doomed row's slot shrinks to nothing over `ms`
    void createNew();
    void createBlank();
    ProjectsBatchParts batch;   // furniture in projectsDialogState.hpp
    ProjectsHoverParts hover;
    ProjectsPressParts press;
    ProjectsListingParts listing;
    bool openInLocalOk = false, openInServerOk = false;
    std::vector<Project> projects;
    long long now = 0;
    stencil::net::ConnectionManager* connections = nullptr;
    QString activeProjectId;
    QVBoxLayout* barSlot = nullptr;
    bool built = false, building = false;
    bool temporary = false, incognito = false;
    QHash<QString, QPixmap> thumbs;
    QVector<stencil::net::ServerProject> remote;
    // -1 = none. Only its OWN hover styles the chip.
    void setKebabHover(int row);
    QListWidget* list = nullptr;
    QPushButton* clearAllBtn = nullptr;
    QComboBox *filter = nullptr, *sortCombo = nullptr, *searchModeCombo = nullptr;
    ListFilterFade* filterFade = nullptr;
    ProjectDragZones* dragZones = nullptr;
    QLineEdit* search = nullptr;
    QPushButton* selectAllBtn = nullptr;
    QWidget* renameBox = nullptr;
    bool confirmOpen = true;
    Action action = Action::NONE;
    QString selectedId, selectedServerUrl, newName, selectedColor;
  };
}
