#pragma once
// Shared ground for the pairing GUI suites (tests/app/pair/, the chat's share status): the polling
// wait, the in-process link two windows pair over, and the Pairing window's fake rows and states.
#include "MainWindow.gui.hpp"
#include "PairDialog.hpp"
#include "../src/app/pair/PairController.hpp"
#include "../src/net/pair/PairLink.hpp"

#include <functional>

namespace stencil::guitest {
  // Poll `ready` for up to `ms`, spinning the loop in 20 ms beats; its last answer.
  inline bool waitFor(const std::function<bool()>& ready, int ms = 5000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) QTest::qWait(20);
    return ready();
  }

  // `host` shares what it holds and `guest` joins it over a loopback link as `access` with `secret`;
  // false when either side never answers. The picture and the landing are the caller's.
  inline bool linkPair(stencil::gui::PairController& host, stencil::gui::PairController& guest,
                       const QString& access, const QString& secret) {
    namespace pair = stencil::net::pair;
    bool hosted = false, joined = false;
    host.host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return false;
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [access] { return access; };
    opts.secret = secret;
    host.addGuestLink(hostEnd, opts);
    guest.join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&joined] { return joined; });
  }

  template <typename T>
  T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  inline void showUp(QDialog& dlg) {
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::qWait(50);
  }

  // `n` projects to share, the first one ticked.
  inline QList<stencil::gui::PairDialog::ShareRow> rows(int n) {
    QList<stencil::gui::PairDialog::ShareRow> out;
    for (int i = 0; i < n; ++i)
      out << stencil::gui::PairDialog::ShareRow{QStringLiteral("p%1").arg(i), QStringLiteral("project %1").arg(i), i == 0};
    return out;
  }
}  // namespace stencil::guitest
