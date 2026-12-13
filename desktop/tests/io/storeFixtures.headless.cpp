// Walks the shared persistence conformance corpora against the real desktop io/fileStore:
// llm/fixtures/chatDoc (§12.1 chat documents), fixtures/layout (the envelope plus tolerant line
// parsing) and fixtures/stencilProject (.stencil files). The corpora pin the BROWSER reference, and
// measured desktop differences live in tests/fixtureOverrides.json. Structurally unwalkable here:
// chatDoc's savedAt tolerance, and layout's expectKeyOrder, expectSanitized and expectLinesSameRef.
#include "storeFixturesParts.hpp"

#include <QDirIterator>
#include <QHash>
#include <QSet>
#include <functional>

namespace {

  // Every key of tests/fixtureOverrides.json still names a case its family's corpus holds: a renamed
  // or deleted fixture would leave its override silently applying to nothing.
  void checkNoDeadOverrides() {
    const QHash<QString, QString> dirOf{
        {"providerWire", "llm/providerWire"}, {"sanitizer", "llm/sanitizer"}, {"opPlan", "llm/opPlan"},
        {"chatDoc", "llm/chatDoc"},           {"layout", "layout"},           {"stencilProject", "stencilProject"},
        {"deepLink", "deepLink"},             {"imageHeader", "imageHeader"}, {"net", "net"}};
    QHash<QString, QSet<QString>> names;
    const std::function<void(const QJsonValue&, QSet<QString>&)> collect = [&](const QJsonValue& v, QSet<QString>& into) {
      if (v.isArray()) for (const QJsonValue& x : v.toArray()) collect(x, into);
      if (!v.isObject()) return;
      const QJsonObject o = v.toObject();
      if (o.value("name").isString()) into.insert(o.value("name").toString());
      for (const QJsonValue& x : o) collect(x, into);
    };
    const QJsonObject& map = fixtureOverrides();
    check(!map.isEmpty(), "fixtureOverrides.json loads");
    int dead = 0;
    for (auto it = map.begin(); it != map.end(); ++it) {
      const QString family = it.key().section('/', 0, 0), name = it.key().section('/', 1, -1);
      if (!dirOf.contains(family)) { ++dead; std::printf("  unknown override family: %s\n", qPrintable(it.key())); continue; }
      if (!names.contains(family)) {
        QSet<QString>& into = names[family];
        for (QDirIterator d(corpusPath(qPrintable(dirOf.value(family))), {"*.json"}, QDir::Files, QDirIterator::Subdirectories); d.hasNext();)
          if (const QJsonDocument doc = readJsonFile(d.next()); doc.isArray()) collect(doc.array(), into);
          else collect(doc.object(), into);
      }
      if (!names.value(family).contains(name)) { ++dead; std::printf("  override names no corpus case: %s\n", qPrintable(it.key())); }
    }
    check(dead == 0, qPrintable(QStringLiteral("every one of %1 overrides names a live corpus case").arg(map.size())));
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  int overridden = 0;
  overridden += walkChatDoc();
  overridden += walkLayout();
  overridden += walkStencilProject("valid.json");
  overridden += walkStencilProject("invalid.json");
  std::printf("local overrides applied: %d\n", overridden);
  checkNoDeadOverrides();

  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures,
              failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
