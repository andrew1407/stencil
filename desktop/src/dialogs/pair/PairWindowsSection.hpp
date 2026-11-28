#pragma once
// The Host page's Other Stencil windows (contracts/pair §8): the windows of this machine that answer the
// roll call, each with its Viewer / Editor and an Invite that becomes Cancel while the invite waits. The
// section stands from the first frame, so the roll call's answer never moves an opening window.
// Browser twin: ui/pair/hostTab.js, the tab list.
#include <QHash>
#include <QList>
#include <QString>
#include <QWidget>
#include <functional>

class QComboBox;
class QDialog;
class QLabel;
class QPushButton;
class QTabWidget;
class QVBoxLayout;

namespace stencil::gui {

  class FoldSection;

  class PairWindowsSection : public QWidget {
    Q_OBJECT
   public:
    struct Window {
      QString id;
      QString label;   // how this window lists it: "Window · name", numbered when two read the same
    };
    // `withdrawn` when the invite was taken back, not refused.
    using Done = std::function<void(bool ok, const QString& why, bool withdrawn)>;
    struct Hooks {
      std::function<void(std::function<void(const QList<Window>&)>)> discover;
      std::function<void(const QString& id, const QString& access, Done done)> invite;
      std::function<void(const QString& id)> cancel;
      std::function<void(const QString& id, const QString& access)> setAccess;
    };
    using AccessCombo = std::function<QComboBox*(const QString& access, QWidget* parent, std::function<void(const QString&)>)>;
    using Say = std::function<void(const QString& text, bool failed)>;

    PairWindowsSection(Hooks hooks, QDialog* dlg, QTabWidget* tabs, QWidget* parent, AccessCombo combo, Say say);
    // Closing the window withdraws every invite still waiting, as its cards' are.
    ~PairWindowsSection() override;

    // Calls the roll again; the rows and the section's showing follow the answers.
    void refreshList();
    int rows() const { return static_cast<int>(lines.size()); }

   private:
    struct Line {
      QWidget* row = nullptr;
      QComboBox* access = nullptr;
      QPushButton* invite = nullptr;
      QPushButton* cancel = nullptr;
      bool isWaiting = false;
    };
    void render(const QList<Window>& found);
    void addRow(const Window& w);
    void invite(const QString& id);
    void settle(const QString& id, bool ok, const QString& why, bool withdrawn);
    void refit();

    Hooks h;
    QDialog* dlg = nullptr;
    QTabWidget* tabs = nullptr;
    AccessCombo combo;
    Say say;
    FoldSection* fold = nullptr;
    QVBoxLayout* list = nullptr;
    QLabel* empty = nullptr;
    QHash<QString, Line> lines;     // window id -> its row, forgotten when the roll no longer finds it
    QHash<QString, QString> chosen;  // window id -> the access picked for it here
    int roll = 0;                    // a later roll call's answers replace an earlier one's
  };

}  // namespace stencil::gui
