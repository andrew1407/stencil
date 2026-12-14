#pragma once
#include <QComboBox>

#include <algorithm>
#include <QElapsedTimer>
#include <QTimer>
#include <functional>

// Desktop port of the browser's enhanceSelect({ search: true }) (browser/js/ui/control/customSelect.js).
// Not a QCompleter popup: that is a bare top-level QListView the app stylesheet never reaches.
class QAbstractItemDelegate;
class QLabel;
class QLineEdit;
class QListView;
class QSortFilterProxyModel;

namespace stencil::gui {

  class ShimmerOverlay;

  // `searchable` false drops the search row but keeps the themed popup: the OS popup is
  // drawn by macOS and uncss-able. Only the long ISO page lists keep the box.
  class SearchComboBox : public QComboBox {
  public:
    explicit SearchComboBox(QWidget* parent = nullptr, bool searchable = true);

    void showPopup() override;
    void hidePopup() override;
    // Installed when the popup is built. Owned by the list.
    void setListDelegate(QAbstractItemDelegate* delegate);
    // Browser twin: customSelect's `preview`. Called with a row's DATA on hover and with
    // currentData() when the pointer leaves; it must only repaint, never persist.
    void setPreview(std::function<void(const QString&)> fn);
    QListView* popupList();
    // A row of the open list dragged out onto the image (app/drag): previewed as a rested hover would be at once,
    // -1 puts the committed value back; pickRow picks it as a click does. Rows are the list's (filtered) rows.
    void previewRow(int listRow);
    void pickRow(int listRow) { choose(listRow); }
    // A press past the slop drags its current value (app/drag), so its list opens on the click instead of the press.
    void setLiftable(bool on);
    bool liftable() const { return lifts; }
    QWidget* popupWindow() const { return popup; }   // null until the first open
    // A preferred-width floor (px) shared with its row's group, never a minimum: a narrow window still squeezes it.
    void setWidthFloor(int px) { if (px != widthFloor) widthFloor = px, updateGeometry(); }
    QSize sizeHint() const override { QSize s = QComboBox::sizeHint(); s.setWidth(std::max(s.width(), widthFloor)); return s; }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

  private:
    int widthFloor = 0;
    // Press, drag past the slop, release: on a row it picks it as a click does, off the list it
    // closes it (browser dropdownMenu.js wireDragPick). Qt's own combo list already does this.
    bool dragPick(QObject* watched, QEvent* event);
    void ensurePopup();
    QWidget* buildSearchRow(QWidget* frame);   // the popup's search field over its hairline
    void buildList(QWidget* frame);            // the filtered list, its hover preview and keys
    void installListDelegate();
    void choose(int proxyRow);
    void restorePreview();          // put the committed value back after a hover preview
    void moveHighlight(int delta);
    void applyFilter(const QString& query);
    void positionPopup();

    bool searchable = true;        // false → no search row (short lists)
    QWidget* popup = nullptr;      // Qt::Popup container (translucent corners)
    QLineEdit* search = nullptr;
    QAbstractItemDelegate* delegate = nullptr;   // setListDelegate, applied in ensurePopup
    std::function<void(const QString&)> preview;   // setPreview: hover-preview callback
    bool previewing = false;       // a preview is showing → restorePreview() should revert
    QTimer previewTimer;           // rested-intent delay before a hover previews
    QString pendingPreview;        // …the row-value it will preview when it fires
    QListView* list = nullptr;
    QLabel* noMatch = nullptr;
    QSortFilterProxyModel* proxy = nullptr;
    // Browser toggle: the outside-press auto-close fires first, so without this timestamp
    // the combo click would instantly reopen the popup.
    QElapsedTimer lastHide;
    void armDragPick(const QPoint& from);   // GLOBAL: where the held press stands as the list opens
    QPoint dragFrom;            // the press that opened the list, while its button is held
    bool dragArmed = false;
    bool lifts = false;         // setLiftable
    unsigned liftDrags = 0;     // support::dragsStarted() at a lifting press
    bool dragging = false;      // …and has moved past the slop
    ShimmerOverlay* sweep = nullptr;   // its own hover sweep, held while its list grabs the pointer
  };

}
