#pragma once
// The Pairing window (browser ui/pair/modal.js): a status band — the session's word, a guest's six-digit
// verification code and Disconnect on one row — over Host (following, the connected guests and the projects
// to share, each folding, Start hosting, one card per open invite), Join (an invite code, then the answer to
// copy back, Cancel while it waits) and Advanced (a STUN address and a TURN relay); a tab the role rules out greys.
#include "PairAdvancedTab.hpp"
#include "PairWindowsSection.hpp"
#include "modalChrome.hpp"
#include "rowDust.hpp"

#include <QDialog>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

class QCheckBox;
class QComboBox;
class QFrame;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;
class QTabWidget;
class QVBoxLayout;

namespace stencil::gui {

  class PairDialog : public QDialog {
    Q_OBJECT
   public:
    struct ShareRow {
      QString id;
      QString name;
      bool open = false;   // the project the editor holds: ticked by default
    };

    // A host's guest, with the code the two of them show; `id` names it to
    // Hooks::removeGuest for as long as its link lives.
    struct Peer {
      QString name;
      QString verification;
      int id = 0;
      QString access = QStringLiteral("edit");   // what the guest may do (contracts/pair §6b)
    };
    // What the band shows (PairController::State), whether WebRTC is built in, and whether the
    // guest cap leaves room for another invite. `verification` is a guest's one code.
    struct State {
      QString role, status, peerName, verification;
      QList<Peer> peers;
      bool webrtc = false;
      bool full = false;
      bool follow = true, chatShare = false;   // the host leads its guests' editors (§6a), shares its chat (§6c)
      QString endCode{};    // the ended pairing's close code (pair.json closeCodes)
      QStringList shared{};   // as host, the projects its guests may open (browser state.shared)
    };
    using Done = std::function<void(bool ok, QString result)>;
    using Made = std::function<void(bool ok, int inviteId, QString codeOrWhy)>;
    struct Hooks {
      std::function<State()> state;
      std::function<void(const QStringList& ids, Done done)> host;
      std::function<void(Made done)> invite;
      std::function<void(int inviteId, const QString& answerCode, Done done)> letIn;
      std::function<void(int inviteId)> cancelInvite;
      // False once the invite was withdrawn: expired, or spent on a connection that failed.
      std::function<bool(int inviteId)> inviteOpen;
      std::function<void(const QString& offerCode, Done answered, Done joined)> join;
      std::function<void()> leave;
      PairAdvancedTab::Hooks advanced;
      std::function<void(bool on)> setFollow, setChatShare;
      // Ends that one guest's link with `removed`; the pairing and the other guests stay.
      std::function<void(int guestId)> removeGuest;
      // What a joined guest, or an invite's guest once welcomed, may do (contracts/pair §6b).
      std::function<void(int id, const QString& access)> setGuestAccess, setInviteAccess;
      std::function<void(const QString& id, bool on)> share;   // as host: a ticked project shared at once, an unticked one taken back
      PairWindowsSection::Hooks windows = {};   // this machine's other windows; empty: the section is left out
    };

    PairDialog(Hooks hooks, const QList<ShareRow>& rows, QWidget* parent = nullptr);
    // An invite is answered on its card: closing the window withdraws every one still open.
    ~PairDialog() override;
    // Re-reads the state into the band and the buttons.
    void refresh();

    // `dlg` at its tab page's height, eased once shown (support/easeWindowHeight.hpp).
    static void fitToPage(QDialog* dlg, QTabWidget* tabs, bool ease = true);
    static constexpr const char* FULL_TEXT_PROPERTY = "stencilFullText";   // a card button's words, its glyph alone while the card is too narrow
    static constexpr const char* CODE_DISPLAY_PROPERTY = "codeDisplay";   // the skins' QLineEdit[codeDisplay="true"]: a quiet well, no ring or glow
    static constexpr const char* ACCESS_CHOSEN_PROPERTY = "pairAccessChosen";   // picked here: Settings' default no longer moves it
    static QString statusText(const State& s);
    // Why a pairing ended, for a close code that says more than "it ended"; "" otherwise.
    static QString endReason(const QString& code);
    // The muted line under the tabs, hidden while it has nothing to say.
    static void sayIn(QLabel* note, const QString& text, bool failed);
    // The band's Disconnect, hidden: it keeps its room, so the band's one row never changes height.
    static QPushButton* makeDisconnect(QWidget* band);
    // `w` enabled, or greyed with `why` as its tip's warning note (support/tip/tipContent.hpp).
    static void gate(QWidget* w, bool on, const QString& why);
    // How `dlg`'s rows come and go (rowDust.hpp): their clouds ride its height ease, each frame re-hugs
    // `tabs`' page after `also` so the page never clips a sliding row, and the last one refits `dlg`.
    static RowDust rowMotion(QDialog* dlg, QTabWidget* tabs, std::function<void()> also = {});
    int connectingMs = 0;   // ms a let-in guest's "is connecting" line waits for its welcome (pair.json helloTimeoutMs); a suite shortens it

   signals:
    void copied(const QString& what);
    // A confirmation for the app's toasts (browser notify 'ok'): the window keeps no line of it.
    void noticed(const QString& text);

   protected:
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    static constexpr int GUEST_ROWS_SHOWN = 4;  // the connected guests scroll past this many
    static constexpr int CARD_GAP = 8;
    static constexpr double CARDS_SHOWN = 2.5;   // half a card peeks out: the list scrolls
    static constexpr double GUESTS_PACE = 1.5;   // Guests by code moves this much quicker (user report; browser GUEST_ROW)
    // One guest's card, its number kept across the invites a renewal mints for it.
    enum class Phase { WAITING, CONNECTING, WITHDRAWN };
    struct InviteCard {
      int guest = 0;
      int id = 0;
      QString code;
      Phase phase = Phase::WAITING;
      QWidget* slot = nullptr;   // the box and the gap above it, which come and go together
      QWidget* box = nullptr;
      QLabel* caption = nullptr;
      QWidget* answerRow = nullptr;
      QLineEdit* answer = nullptr;
      QPushButton* letIn = nullptr;
      QPushButton* again = nullptr;
      QPushButton* renew = nullptr;
      QPushButton* cancel = nullptr;
      QComboBox* access = nullptr;
      QHBoxLayout* buttons = nullptr;
    };

    // One line for a code: they run to caps of thousands of characters, whitespace ignored.
    static QLineEdit* codeField(QWidget* parent, const QString& objectName, const QString& placeholder);
    // A code to copy, never to type: read-only, drawn as a display (CODE_DISPLAY_PROPERTY), and wholly
    // selected by a click or focus so it can be copied by hand.
    static QLineEdit* codeDisplay(QWidget* parent, const QString& objectName);
    void buildBand(QVBoxLayout* body);
    // A verification code's tooltip and accessible name: what the six digits are for.
    static void markVerification(QLabel* label, const QString& code);
    QWidget* buildGuestSection(QWidget* tab);
    QFrame* guestRow(const Peer& p);
    // The Viewer / Editor choice at `access`; `picked` hears the user's pick (PairDialogAccess.cpp).
    QComboBox* accessCombo(const QString& access, QWidget* parent, std::function<void(const QString&)> picked);
    bool syncPeers(const State& s);
    void sizeGuestList();
    void elideName(QLabel* name);
    QWidget* buildHostTab(const QList<ShareRow>& rows);
    QWidget* buildShares(QWidget* tab, const QList<ShareRow>& rows);
    void countShares();
    void tickAll();
    // One pairing at a time: the tabs the role rules out grey, and the controls say why they rest.
    void syncRoles(const State& s, bool hosting, bool guest);
    void gateControls(const State& s, bool active, bool hosting, bool guest);
    void buildGuests(QWidget* tab, QVBoxLayout* v);
    QWidget* buildJoinTab();
    void say(const QString& note, bool failed = false);
    void tell(const QString& text);   // a confirmation: a toast, and the window's line cleared
    void copyText(const QString& text, const QString& what);
    void pasteInto(QLineEdit* field);   // the clipboard's code into a code field, as typing would put it
    void startHosting();
    // A fresh invite for guest `guest`'s card, or for a new card when 0.
    void mintInvite(int guest);
    void addCard(int id, const QString& code);
    void renewCard(int guest, int id, const QString& code);
    void setPhase(InviteCard& c, Phase phase, const QString& why = QString());
    InviteCard* card(int guest);
    void removeCard(int guest);
    void dropCards();
    bool syncGuests();
    int cardsHeight() const;
    void sizeCards();
    void fitCardButtons();
    RowDust pageMotion();
    RowDust guestsMotion();   // pageMotion at GUESTS_PACE: the invite cards, their fields and the empty line
    void settleAfterSlides(const QList<QWidget*>& rows);
    void letIn(int guest);
    void join();
    void cancelJoin();
    QStringList tickedIds() const;

    Hooks h;
    ModalChrome chrome;
    QTabWidget* tabs = nullptr;
    QWidget* statusBand = nullptr;   // the status row, up only while a pairing is under way or has just ended
    QLabel *statusLabel = nullptr, *verifyLabel = nullptr;
    struct PeerRow { Peer peer; QFrame* row = nullptr; QComboBox* access = nullptr; };
    QWidget* guestSection = nullptr;
    FoldSection* guestFold = nullptr;
    QScrollArea* guestScroll = nullptr;
    QVBoxLayout* guestList = nullptr;
    QList<PeerRow> peerRows;
    QLabel* note = nullptr;
    int connectingFrom = -1;   // guests when Let in was pressed, until one more is in; -1 = no such note
    QPushButton* disconnectBtn = nullptr;
    FoldSection* shareFold = nullptr;
    QPushButton* shareAll = nullptr;
    QListWidget* shareList = nullptr;
    QCheckBox* followBox = nullptr;
    QCheckBox* chatShareBox = nullptr;
    QPushButton* hostBtn = nullptr;
    QWidget* hostRow = nullptr;
    QLabel* guestsHint = nullptr;
    QWidget* cardsRow = nullptr;
    QScrollArea* cardScroll = nullptr;
    QVBoxLayout* cardList = nullptr;
    QPushButton* inviteBtn = nullptr;
    QList<InviteCard> cards;
    bool refitQueued = false;
    bool closing = false;   // being destroyed: the invites it withdraws re-read nothing
    int guestNumber = 0;
    bool minting = false;   // an invite gathering its addresses: New invite waits for it
    QLineEdit* offerIn = nullptr;
    QPushButton* joinBtn = nullptr;
    QPushButton* joinCancel = nullptr;
    bool joinWaiting = false;   // a join's answer or welcome is still to come
    int joinSeq = 0;            // a cancelled join's late answers are dropped
    QWidget* answerBox = nullptr;
    QLineEdit* answerOut = nullptr;
    PairAdvancedTab* advancedTab = nullptr;
  };

}  // namespace stencil::gui
