#pragma once
// A folding section of the Pairing window: a header — chevron, section words, a count and an optional
// control at its end — that a click, Space or Enter folds, over a body that comes and goes as a row does
// on the motion mode in force, the window refitting with it. Browser twin: ui/pair/motion.js slideFold.
#include <QObject>
#include <QPointer>
#include <QString>

class QDialog;
class QLabel;
class QTabWidget;
class QVBoxLayout;
class QWidget;

namespace stencil::gui {

  class FoldSection : public QObject {
   public:
    static constexpr int FOLD_MS = 180;   // a quick slide: the window follows it frame by frame
    // A body forms twice as fast as a row (user report: opening lagged its close); browser motion.js FOLD_OPEN_PACE.
    static constexpr double OPEN_PACE = 2.0;

    // `prefix` names the parts <prefix>Head, <prefix>Chevron, <prefix>Count; `trailing` ends the header
    // and keeps its own presses. `dlg` and `tabs` are the window that refits as the body slides.
    FoldSection(QDialog* dlg, QTabWidget* tabs, QWidget* parent, const QString& title, const QString& prefix,
                QWidget* trailing = nullptr);

    QWidget* head() const { return headRow; }
    QWidget* body() const { return bodyBox; }
    QVBoxLayout* bodyLayout() const { return bodyColumn; }
    QLabel* count() const { return countLabel; }
    // Plays while the window is on show and motion is on; folds at once otherwise.
    void setOpen(bool on);

    // `w` heads open or shut on the fold's slide, at once while its page is not on show; false when headed there already.
    static bool slide(QWidget* w, bool show, QDialog* dlg, QTabWidget* tabs);
    // A slide is moving `dlg`'s height now: a refit waits for its end, which refits.
    static bool sliding(const QWidget* dlg);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    QPointer<QDialog> dlg;
    QPointer<QTabWidget> tabs;
    QWidget* headRow = nullptr;
    QLabel* chevron = nullptr;
    QLabel* countLabel = nullptr;
    QWidget* trailing = nullptr;
    QWidget* bodyBox = nullptr;
    QVBoxLayout* bodyColumn = nullptr;
    bool open = true;
  };

}  // namespace stencil::gui
