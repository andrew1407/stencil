#pragma once
// The Pairing window's Join page: an invite code, by hand or from the clipboard, Join and the Cancel that
// stops waiting, then the answer to copy back to the host, folded once the join ends however it ends.
// Browser twin: ui/pair/joinTab.js.
#include "PairDialog.hpp"

#include <QObject>
#include <functional>
#include <utility>

namespace stencil::gui {

  class PairJoinPage : public QObject {
   public:
    struct Hooks {
      std::function<void(const QString& offerCode, PairDialog::Done answered, PairDialog::Done joined)> join;
      std::function<void()> leave;
      std::function<void(const QString& text, bool failed)> say;   // the window's line
      std::function<void(const QString& text)> tell;               // a confirmation: a toast
      std::function<void(const QString& text, const QString& what)> copyText;
      std::function<void(QLineEdit* field)> pasteInto;
      std::function<void()> refresh;
    };
    PairJoinPage(Hooks hooks, QDialog* dlg) : QObject(dlg), hooks(std::move(hooks)), dlg(dlg) {}

    QWidget* build(QTabWidget* tabs);
    void join();
    // The host may never answer: Cancel drops the answer and any link it opened, and the page starts over.
    void cancel();
    bool waiting() const { return joinWaiting; }   // a join's answer or welcome is still to come
    void gate(const PairDialog::State& s, bool active, const QString& busy, const QString& noRtc);
    void syncCancel();

   private:
    Hooks hooks;
    QDialog* dlg;
    QTabWidget* tabs = nullptr;
    QLineEdit* offerIn = nullptr;
    QPushButton* joinBtn = nullptr;
    QPushButton* joinCancel = nullptr;
    QPushButton* paste = nullptr;
    bool joinWaiting = false;
    int joinSeq = 0;            // a cancelled join's late answers are dropped
    QWidget* answerBox = nullptr;
    QLineEdit* answerOut = nullptr;
  };

}  // namespace stencil::gui
