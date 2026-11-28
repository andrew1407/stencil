// The Host page's Projects to share over a real PairController: before hosting a tick is a pick for Start
// hosting; while hosting a tick shares that project at once and an untick takes it back, Select all and
// Clear all do it for every row, and a project the editor led the guests to shows ticked.
// Browser twin: ui/pair/hostTab.js renderShares.
#include "ServerClient.hpp"
#include "pairFakes.hpp"

#include <QApplication>
#include <QJsonObject>
#include <QListWidget>
#include <QPushButton>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;

namespace {

  QStringList sharedOf(const PairController& c) {
    const pair::PairSession* s = c.session();
    return s && s->store() ? s->store()->ids() : QStringList();
  }

  void tick(QListWidget* list, int row, bool on) { list->item(row)->setCheckState(on ? Qt::Checked : Qt::Unchecked); }

  bool isTicked(QListWidget* list, int row) { return list->item(row)->checkState() == Qt::Checked; }

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  installFakeSignaling();
  QObject owner;
  auto* mgr = new stencil::net::ConnectionManager(&owner);
  PairController host(&owner, {[mgr] { return mgr; }, [] { return QStringLiteral("Host"); }, [] { return QStringLiteral("p1"); },
                               [](const QString& id) -> std::optional<pair::PairEntry> {
                                 return pair::PairEntry{QJsonObject{{"id", id}, {"name", id}, {"createdAt", 1}, {"updatedAt", 1}}, QJsonValue::Null, {}};
                               },
                               {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
  PairDialog dlg(hooksFor(&host), {{QStringLiteral("p1"), QStringLiteral("One"), true}, {QStringLiteral("p2"), QStringLiteral("Two")}});
  QObject::connect(&host, &PairController::changed, &dlg, &PairDialog::refresh);
  auto* list = find<QListWidget>(&dlg, "pairShareList");
  auto* all = find<QPushButton>(&dlg, "pairShareAll");

  tick(list, 1, true);
  check(host.session() == nullptr, "before hosting a tick shares nothing: it is a pick for Start hosting");
  tick(list, 1, false);
  find<QPushButton>(&dlg, "pairHost")->click();
  check(pumpUntil([&host] { return host.state().status == QLatin1String("hosting"); }), "Start hosting hosts the ticked project");
  check(list->isEnabled() && all->isEnabled(), "while hosting the list stays open to change (user report)");
  check(sharedOf(host) == QStringList{QStringLiteral("p1")} && isTicked(list, 0) && !isTicked(list, 1), "…its ticks the shared set");

  tick(list, 1, true);
  check(sharedOf(host).contains(QLatin1String("p2")), "a tick while hosting shares that project at once");
  tick(list, 0, false);
  check(!sharedOf(host).contains(QLatin1String("p1")), "an untick takes it back from the guests");

  host.share(QStringLiteral("p1"));
  check(isTicked(list, 0), "a project shared from outside the window, as a follow shares it, shows ticked");
  all->click();
  check(sharedOf(host).isEmpty() && !isTicked(list, 0) && !isTicked(list, 1), "Clear all takes every project back");
  all->click();
  check(sharedOf(host).size() == 2 && isTicked(list, 0) && isTicked(list, 1), "Select all shares every one");

  host.leave();
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
