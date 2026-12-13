// A guest's new colour on a stored blank asks the host to redraw it (contract §6a): the guest sends
// the colour alone, and the picture the host stores comes from the host's own redraw.
// Browser twin: browser/tests/net/pair/blankRecolour.test.js.
#include "PairHostStore.hpp"

#include <QCoreApplication>

#include "../../support/check.hpp"

using namespace stencil::net::pair;

namespace {
  struct Rig {
    QList<QPair<QJsonObject, PairBacking::BlankWrite>> calls;
    PairHostStore store;
    Rig() : store(backing()) {
      PairEntry e;
      e.record = QJsonObject{{"id", "b1"}, {"name", "blank"}, {"blankColor", "#ffffff"}, {"hasImage", true},
                             {"imageW", 4}, {"imageH", 3}, {"version", 0}};
      e.files.insert(QStringLiteral("original"), PairFile{QByteArray("\x01", 1), QStringLiteral("png")});
      store.share(e);
    }
    PairBacking backing() {
      PairBacking b;
      b.blankRecoloured = [this](const QJsonObject& rec, PairBacking::BlankWrite write) { calls.append({rec, write}); };
      return b;
    }
    QString put(const QString& id, QJsonObject patch, bool guest) {
      patch.insert("version", double(store.version(id)));
      QJsonObject out;
      return store.update(id, patch, out, guest);
    }
  };
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  {
    Rig r;
    check(r.put("b1", {{"blankColor", "#ff0000"}}, true).isEmpty(), "a guest's new blank colour is accepted");
    check(r.calls.size() == 1, "the host is asked to redraw the blank");
    check(r.calls.value(0).first.value("imageW").toInt() == 4 && r.calls.value(0).first.value("imageH").toInt() == 3,
          "the redraw keeps the stored size");
    const qint64 before = r.store.version("b1");
    r.calls[0].second(QByteArray("\x09\x09", 2), 4, 3);
    PairFile f;
    check(r.store.getFile("b1", "original", f).isEmpty() && f.bytes == QByteArray("\x09\x09", 2), "the redraw is stored");
    check(r.store.version("b1") == before + 1, "the stored redraw moves the version");
  }
  {
    Rig r;
    r.put("b1", {{"blankColor", "#00ff00"}}, false);
    r.put("b1", {{"blankColor", "#00ff00"}}, true);
    r.put("b1", {{"name", "renamed"}}, true);
    PairEntry photo;
    photo.record = QJsonObject{{"id", "p1"}, {"name", "photo"}, {"hasImage", true}, {"version", 0}};
    r.store.share(photo);
    r.put("p1", {{"blankColor", "#123456"}}, true);
    check(r.calls.isEmpty(), "no redraw for the host, an unchanged colour, a rename or a project that is no blank");
  }
  {
    Rig r;
    PairEntry photo;
    photo.record = QJsonObject{{"id", "p1"}, {"name", "photo"}, {"hasImage", true}, {"version", 0}};
    photo.files.insert(QStringLiteral("original"), PairFile{QByteArray("\x07", 1), QStringLiteral("png")});
    r.store.share(photo);
    check(r.put("p1", {{"blankColor", "#ff0000"}, {"name", "tinted"}}, true).isEmpty(), "a guest's put on a photo is taken");
    check(r.put("p1", {{"blankColor", "#0000ff"}}, true).isEmpty(), "and so is its second colour");
    QJsonObject rec;
    QJsonValue layout;
    r.store.get("p1", rec, layout);
    PairFile f;
    check(rec.value("name").toString() == QLatin1String("tinted") && !rec.contains("blankColor") && !rec.value("blank").toBool(),
          "a guest's colour never marks a photo a blank");
    check(r.calls.isEmpty() && r.store.getFile("p1", "original", f).isEmpty() && f.bytes == QByteArray("\x07", 1),
          "so no second colour has the host redraw the photo");
    check(r.put("p1", {{"blankColor", "#00ff00"}}, false).isEmpty() && r.store.get("p1", rec, layout)
              && rec.value("blankColor").toString() == QLatin1String("#00ff00"),
          "the host's own colour on it still lands");
  }
  return failures ? 1 : 0;
}
