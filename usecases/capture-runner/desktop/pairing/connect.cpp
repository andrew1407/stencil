// pair-connect under usecases/docs/desktop/img: two windows pair through their Pairing windows, host on the
// left, guest on the right — Start hosting, New invite, the code pasted under Join, the answer pasted back
// and Let in — until both show one code and the host's picture opens on the guest. WebRTC is the app's alone
// (StencilPairRadios.cmake), so the codes are text and Let in joins the two over a loopback link.
#include "strip.hpp"

#include "CanvasWidget.hpp"
#include "PairLink.hpp"
#include "pairWindowState.hpp"
#include "pair/PairController.hpp"

#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <QTabBar>
#include <QTabWidget>
#include <QtTest/QTest>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

namespace {
  constexpr QSize SIDE(900, 700);   // each window; the Pairing window sits over its middle
  const QString VERIFY = QStringLiteral("48291376");

  // A code as long and as unreadable as a real one, the same on every run.
  QString codeOf(const char* head, quint32 seed) {
    static const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    QRandomGenerator rng(seed);
    QString out = QLatin1String(head);
    for (int i = 0; i < 620; ++i) out += QLatin1Char(ALPHABET[rng.bounded(64)]);
    return out;
  }

  struct Side {
    PairDialog* dlg;
    QWidget* win;
    template <typename T> T* find(const char* name) const { return dlg->findChild<T*>(QLatin1String(name)); }
    void show() const {
      dlg->show();
      dlg->move(win->geometry().center().x() - dlg->width() / 2, win->geometry().top() + 70);
    }
  };

  bool filmUntil(pairStrip::Film& film, const std::function<bool()>& ready, int ms = 10000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) { pumpFor(100); film.frame(); }
    return ready();
  }
  void press(pairStrip::Film& film, int side, QWidget* w) {
    if (!w || !w->isVisible()) return;
    film.press(side, w);
    film.frame(4);
  }
  void click(pairStrip::Film& film, int side, QPushButton* b) { press(film, side, b); b->click(); film.frame(2); }
  void type(pairStrip::Film& film, int side, QLineEdit* f, const QString& text) {
    press(film, side, f);
    f->setText(text);
    film.frame(DWELL / 2);
  }

  // A loopback guest learns no code of its own: it shows the one its host does.
  std::function<PairDialog::State()> stateOf(PairController* c) {
    return [c] {
      PairDialog::State s = pairWindowState(*c);
      s.webrtc = true;
      if (s.role == QLatin1String("guest")) s.verification = VERIFY;
      return s;
    };
  }

  // The real dialogs over each controller; only the codes and the link under Let in are the capture's.
  PairDialog::Hooks hostHooks(PairController* hc, PairController* gc, PairDialog::Done& joined) {
    PairDialog::Hooks hh;
    hh.state = stateOf(hc);
    hh.host = [hc](const QStringList& ids, PairDialog::Done done) { hc->host(ids, std::move(done)); };
    hh.invite = [](PairDialog::Made done) { QTimer::singleShot(900, [done] { done(true, 1, codeOf("STENCIL-OFFER-1:", 7)); }); };
    hh.inviteOpen = [](int) { return true; };
    hh.cancelInvite = [](int) {};
    hh.letIn = [hc, gc, &joined](int, const QString&, PairDialog::Done done) {
      const auto [hostEnd, guestEnd] = pair::loopbackPair(hc);
      pair::PairHost::LinkOptions opts;
      opts.access = [] { return QStringLiteral("edit"); };
      opts.secret = QStringLiteral("capture");
      opts.verification = VERIFY;
      hc->addGuestLink(hostEnd, opts);
      gc->join(guestEnd, opts.secret, [&joined, done](bool ok, QString why) { if (joined) joined(ok, why); done(ok, why); });
    };
    return hh;
  }

  PairDialog::Hooks guestHooks(PairController* gc, PairDialog::Done& joined) {
    PairDialog::Hooks gh;
    gh.state = stateOf(gc);
    gh.join = [&joined](const QString&, PairDialog::Done answered, PairDialog::Done done) {
      joined = std::move(done);
      QTimer::singleShot(700, [answered] { answered(true, codeOf("STENCIL-ANSWER-1:", 11)); });
    };
    gh.leave = [gc] { gc->leave(); };
    return gh;
  }

  // Host, then guest, each from its Pairing button: hosting, the invite, Join, the answer back and Let in.
  bool walk(pairStrip::Film& film, const Side& l, const Side& r, QWidget* hostBtn, QWidget* guestBtn, PairController* gc) {
    pumpFor(300);
    film.frame(DWELL / 2);
    press(film, 0, hostBtn);
    l.show();
    pumpFor(400);
    film.frame(DWELL / 2);
    click(film, 0, l.find<QPushButton>("pairHost"));
    filmUntil(film, [&] { auto* b = l.find<QPushButton>("pairInvite"); return b->isVisible() && b->isEnabled(); });
    click(film, 0, l.find<QPushButton>("pairInvite"));
    filmUntil(film, [&] { return l.find<QLineEdit>("pairAnswerIn") != nullptr; });
    film.frame(DWELL);

    press(film, 1, guestBtn);
    r.show();
    pumpFor(400);
    auto* tabs = r.find<QTabWidget>("pairTabs");
    film.press(1, tabs->tabBar()->mapToGlobal(tabs->tabBar()->tabRect(1).center()));
    tabs->setCurrentIndex(1);
    pumpFor(400);
    film.frame(DWELL / 2);
    type(film, 1, r.find<QLineEdit>("pairOfferIn"), codeOf("STENCIL-OFFER-1:", 7));
    click(film, 1, r.find<QPushButton>("pairJoin"));
    auto* out = r.find<QLineEdit>("pairAnswerOut");
    filmUntil(film, [&] { return !out->text().isEmpty(); });
    film.frame(DWELL);

    type(film, 0, l.find<QLineEdit>("pairAnswerIn"), out->text());
    click(film, 0, l.find<QPushButton>("pairLetIn"));
    const bool paired = filmUntil(film, [&] { return gc->state().status == QLatin1String("joined"); });
    pumpFor(600);
    QWidget* head = l.dlg->findChild<QWidget*>(QStringLiteral("pairGuestHead"));
    if (paired && head && !head->property("expanded").toBool()) {
      press(film, 0, head);
      QTest::mouseClick(head, Qt::LeftButton);
      pumpFor(600);
    }
    film.frame(DWELL * 3);
    r.dlg->reject();
    l.dlg->reject();
    return paired;
  }
}  // namespace

void MainWindowGuiTest::pairConnectShot(const ShotSet& shots) {
  if (!shots.has("pair-connect")) return;
  MainWindow host(nullptr, /*restoreLast=*/false), guest(nullptr, /*restoreLast=*/false);
  host.pairing->h.localName = [] { return QStringLiteral("Studio"); };
  guest.pairing->h.localName = [] { return QStringLiteral("Laptop"); };
  const auto follow = qScopeGuard([was = PairFollow::readOn()] { PairFollow::writeOn(was); });
  PairFollow::writeOn(true);
  for (MainWindow* w : {&host, &guest}) {
    w->resize(SIDE);
    w->show();
    if (!QTest::qWaitForWindowExposed(w)) return;
    w->acts.toolbars->setChecked(false);
    w->acts.panel->setChecked(false);
  }
  guest.move(SIDE.width() + 60, 0);
  useProject(host, "poster", "Shared poster", subject());
  host.canvas->setLines(catLines());
  fit(host);

  PairDialog::Done joined;
  PairDialog hd(hostHooks(host.pairing.get(), guest.pairing.get(), joined), {{QStringLiteral("poster"), QStringLiteral("Shared poster"), true}}, &host);
  PairDialog gd(guestHooks(guest.pairing.get(), joined), {}, &guest);
  QObject::connect(host.pairing.get(), &PairController::changed, &hd, &PairDialog::refresh);
  QObject::connect(guest.pairing.get(), &PairController::changed, &gd, &PairDialog::refresh);
  Side l{&hd, &host}, r{&gd, &guest};
  pairStrip::Film film(&host, &guest, QStringLiteral("pair-connect"));
  const bool paired = walk(film, l, r, host.buttonForAction(host.acts.pair), guest.buttonForAction(guest.acts.pair), guest.pairing.get());
  if (paired && filmUntil(film, [&] { return guest.canvas->hasImage(); })) {
    pumpFor(300);
    fit(guest);
    film.frame(DWELL * 3);
  }
  std::printf("  pair-connect/ (frames)%s\n", paired ? "" : " — NOT PAIRED");
  host.pairing->leave();
  pumpFor(300);
}
