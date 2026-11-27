// What a host is told and gives back when guests remove (contracts/pair §6): a guest's delete of a file the
// host held reaches the responder's `removed` hook, never a missing file or the host's own delete; and a
// project a guest created holds its place in caps.maxGuestProjects only until unshared.
// Browser twin: browser/tests/net/pair/guestRemovals.test.js.
#include "PairResponder.hpp"

#include <QCoreApplication>

#include "../../support/check.hpp"

using namespace stencil::net::pair;

namespace {
  PairRequest del(const QString& kind) {
    return {QStringLiteral("DELETE"), QStringLiteral("/projects/p1/files/") + kind, QString(),
            QJsonObject{{"authorization", "Bearer t"}}, QByteArray()};
  }

  QString create(PairHostStore& store, const QString& name, bool guest, QString* id = nullptr) {
    QJsonObject out;
    const QString why = store.create(QJsonObject{{"name", name}}, guest, out);
    if (id) *id = out.value("id").toString();
    return why;
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  {
    PairHostStore store({});
    PairEntry e;
    e.record = QJsonObject{{"id", "p1"}, {"name", "Shared"}, {"version", 0}};
    e.files.insert(QStringLiteral("variant2"), PairFile{QByteArray("\x01", 1), QStringLiteral("png")});
    e.files.insert(QStringLiteral("video"), PairFile{QByteArray("\x02", 1), QStringLiteral("mp4")});
    store.share(e);
    QStringList tokens{QStringLiteral("t")};
    QStringList heard;
    const PairRemoved removed = [&heard](const QString& id, const QString& kind) { heard << id + '/' + kind; };
    check(respond(store, tokens, del("variant2"), true, false, nullptr, removed).status == 204, "a guest's delete is 204");
    check(respond(store, tokens, del("variant2"), true, false, nullptr, removed).status == 204, "gone already: still 204");
    check(respond(store, tokens, del("video"), false, false, nullptr, removed).status == 204, "the host's own delete is 204");
    check(heard == QStringList{QStringLiteral("p1/variant2")}, "only a guest's removal of a file the host held is heard");
  }
  {
    PairHostStore store({});
    Caps caps = store.caps();
    caps.maxGuestProjects = 1;
    store.setCaps(caps);
    QString first;
    check(create(store, "A", true, &first).isEmpty(), "a guest creates its one project");
    check(create(store, "B", true) == QLatin1String("full"), "a second is past caps.maxGuestProjects");
    check(create(store, "Host own", false).isEmpty(), "the host's own create is never counted");
    store.unshare(first);
    check(create(store, "C", true).isEmpty(), "an unshared guest project gives its place back");
  }
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
