#pragma once
// Connect dialog (browser modal.js), backed by the window's net::ConnectionManager.
#include <QDialog>
#include <QSet>
#include <QString>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QKeyEvent;
class QLineEdit;
class QListWidgetItem;
class QListWidget;
class QHBoxLayout;
class QVBoxLayout;
class QWidget;

namespace stencil::net {
  class ConnectionManager;
  class ServerClient;
}

namespace stencil::gui {

  class ListFilterFade;

  class ConnectDialog : public QDialog {
    Q_OBJECT
   public:
    explicit ConnectDialog(stencil::net::ConnectionManager* manager, QWidget* parent = nullptr);
    // Pending removal slots collapse at once so nothing stale survives into a later show.
    void done(int r) override;
    // Browser modal.js #connect-sync; the setting is MainWindow's (Settings.syncToServer).
    void setSyncToServer(bool on);
    // The rows' sheet re-taken from the look now on (a skin's toggle strips its hover rules).
    void restyleRows();

   signals:
    void syncToServerToggled(bool on);
    // Browser parity: a toast on the app's stack (MainWindow owns it), not a native alert box.
    void toast(const QString& text, bool failed);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    // Return connects wherever the focus is — a removed row can leave the dialog with no focus widget.
    void keyPressEvent(QKeyEvent* e) override;

   private:
    // Construction order is observable (tab order, findChildren); buildConnectForm hands back the default button.
    QPushButton* buildConnectForm(QVBoxLayout* root);
    void buildConnectionPrefs(QVBoxLayout* root);
    void buildConnectBatchBar(QVBoxLayout* root);
    void buildConnectionList(QVBoxLayout* root);
    void rebuildList();
    // The manager's servers in order, its pairing links left out: a pairing has its own window.
    QStringList serverUrls() const;
    // `rowIndex` is the drag-reorder slot.
    void addConnectionRow(const QString& url, int rowIndex);
    QCheckBox* makeSelectBox(QWidget* row, const QString& url);   // a card's batch checkbox, its card marked with it
    void addConnectionRowActions(QHBoxLayout* h, const QString& url,
                                 stencil::net::ServerClient* cl, bool expired, bool admin);
    QString rowStyleSheet() const;
    int rowWidth() const;
    // The widget twin of the projects delegate's reveal dissolve.
    void applyRowReveal();
    // View state only — never persisted.
    void applyKindFilter();
    ListFilterFade* getFilterFade();
    // Fresh session first, then a token prompt if the server refuses.
    void reauthenticate(const QString& url);
    // A painted list row has no widget of its own, so its RECT comes apart.
    void scatterRows(const QStringList& urls);
    void closeSlot(QListWidgetItem* it, int ms);   // an emptied row's slot shrinks to nothing over `ms`
    void doConnect();
    void updateBatchBar();
    QStringList shownUrls() const;
    bool allShownSelected() const;
    void toggleSelectAll();
    // The single remove path: per-row ✕, batch Disconnect, and the drag-out gesture.
    void confirmDisconnect(const QString& url);

    stencil::net::ConnectionManager* manager;
    QLineEdit* urlEdit = nullptr;
    QLineEdit* tokenEdit = nullptr;
    QListWidget* list = nullptr;
    QPushButton* reconnectAllBtn = nullptr;
    // A connection preference (net::connectionStore), not a Settings one.
    QCheckBox* autoConnect = nullptr;
    QCheckBox* syncToServer = nullptr;
    QComboBox* kindFilter = nullptr;
    QSet<QString> selected;
    // Retire-then-finalize (projectsDialog parity): rebuildList waits until the dust settles.
    QSet<QString> doomed;
    QSet<QString> known;
    QWidget* batchBar = nullptr;
    QLabel* batchCount = nullptr;
    QPushButton* selectAllBtn = nullptr;
    // ONE group so the bar's reveal is a single flight (browser .connect-batch-actions).
    QWidget* batchSelectedGroup = nullptr;
    ListFilterFade* filterFade = nullptr;
  };

}  // namespace stencil::gui
