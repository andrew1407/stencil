#pragma once
#include <QDialog>
#include <QHash>
#include <QString>
#include <QVector>

class QColor;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class QVBoxLayout;
class QWidget;

// Shortcut rebinding dialog — the browser's "Keyboard Shortcuts" modal: an Action /
// Shortcut / Default table drawn in the tooltips' keycaps (support/icon/KeycapChip.hpp).
// Edits apply LIVE — overridesChanged() fires on each change and the owner persists and
// re-applies overrides(); a combo already used elsewhere is refused (conflict()).
// Mirrors the browser's STORAGE_KEYS.hotkeys layered over hotkeysConfig.json.
namespace stencil::gui {

  class ShortcutsDialog : public QDialog {
    Q_OBJECT
   public:
    struct Entry {
      QString id;
      QString label;
      QString defaultSeq;  // from hotkeysConfig.json
      QString currentSeq;  // effective (override or default)
    };

    ShortcutsDialog(const QVector<Entry>& entries, QWidget* parent = nullptr);

    // Overrides to persist: id -> sequence, only for rows that differ from the
    // config default (a reset / matching-default row produces no override).
    QHash<QString, QString> overrides() const;

   signals:
    void overridesChanged();   // a binding was set, cleared or reset — apply overrides()
    void allReset();           // Reset All was confirmed (the owner toasts it)
    void conflict(const QString& message);   // a taken combo was refused (the owner toasts it)
    void toast(const QString& text, bool fail);   // the about row's copy (the owner toasts it)

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void reserveHeadGutter();   // pad the pinned head by the scrollbar's slot
    // The ctor's table: every widget in each keycap column gathers in `KeycapCols` to be fitted.
    struct KeycapCols { QList<QWidget*> combo, def; };
    void buildHead(KeycapCols& cols, int padX);   // pinned ABOVE the scrolling rows (the browser's sticky <thead>)
    void addShortcutRow(const Entry& e, int idx, QWidget* content, QVBoxLayout* layout, int padX, const QColor& muted,
                        KeycapCols& cols);
    void addFooter(struct ModalChrome& chrome);   // the how-to hint beside Reset All

    struct Row {
      QString id;
      QString defaultSeq;        // PortableText, so a compare with lastSeq is enough
      QString label;             // for the search filter
      QString lastSeq;           // the committed binding (PortableText)
      QWidget* widget = nullptr; // the whole table row
      class ComboCell* cell = nullptr;   // the combo, as keycaps that capture on click
      QToolButton* reset = nullptr;
    };
    QVector<Row> rows;
    QLineEdit* search = nullptr;
    QLabel* empty = nullptr;
    QWidget* head = nullptr;
    QHBoxLayout* headWrap = nullptr;   // pads the head to the rows' side edges
    int dialogW = 0;                   // the shell width the keycap columns need
    int sidePad = 0;                   // the body's side padding the head lines up with
    QScrollArea* scroll = nullptr;
    QPushButton* resetAllBtn = nullptr;   // disabled while every row is its default (browser hotkeysAtDefaults)

    // Show only rows whose action, combo or default contains `query` (case-insensitive).
    void applyFilter(const QString& query);
    // A row's edit produced `seq`: resolve conflicts, then commit or revert.
    void captured(int rowIndex, const QString& seq);
    // Write `seq` into a row; the reset glyph follows. `formed` plays the new caps in
    // as dust (browser markIn).
    void setRowSeq(Row& row, const QString& seq, bool formed = false);
    QString capsHtml(const QString& seq, qreal scale) const;
    void resetAll();
    bool atDefaults() const;   // nothing Reset All would change
  };

}
