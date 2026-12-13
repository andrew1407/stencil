// common/fixtures/llm/userEcho/cases.json through the real executor: each `url` case as an openUrl, each
// `path` case as an openFile and as a save destination, its text once as the turn in hand and once as an
// earlier turn of the user's (PlanTarget::userTypedText's one-a-line join). Twin: cli/tests/llm/user_echo_fixtures_test.zig.
#include "opPlan.hpp"
#include "planExecutor.hpp"

#include <QApplication>
#include <QImage>

#include "../../../support/check.hpp"
#include "../../../support/fixtureCorpus.hpp"

using namespace stencil::llm;

namespace {
  struct EchoTarget : CanvasPlanTarget {
    using CanvasPlanTarget::CanvasPlanTarget;
    QString typed;
    QStringList reached;
    QString userTypedText() const override { return typed; }
    bool openUrl(const QString& url, bool, QString*) override { return reached << url, true; }
    bool openFile(const QString& path, QString*) override { return reached << path, true; }
    bool saveProject(const QString&, const QString& dest, QString*) override { return reached << dest, true; }
  };

  // Whether the guard let `value` through to the target for one op over `typed`.
  bool passes(OpKind op, const QString& value, const QString& typed) {
    QImage img(16, 12, QImage::Format_RGB32);
    img.fill(Qt::white);
    EchoTarget target(img, stencil::core::PageSize{21.0, 29.7});
    target.typed = typed;
    Action a;
    a.op = op;
    (op == OpKind::OPEN_URL ? a.url : a.path) = value;
    OpPlan plan;
    plan.actions << a;
    const ExecResult res = executePlan(plan, target);
    // An unechoed save still saves, to the usual place (an empty destination): the value is what the guard costs.
    return res.ok && !value.isEmpty() && target.reached == QStringList{value};
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  bool ok = false;
  const QJsonArray cases = readJsonFile(corpusPath("llm/userEcho/cases.json"), &ok).array();
  check(ok, "llm/userEcho/cases.json loads");
  int urls = 0, paths = 0;
  for (const QJsonValue& cv : cases) {
    const QJsonObject c = cv.toObject();
    const QString name = c.value("name").toString(), text = c.value("text").toString(), value = c.value("value").toString();
    const bool want = c.value("echoed").toBool(), url = c.value("kind").toString() == QLatin1String("url");
    check(url || c.value("kind").toString() == QLatin1String("path"), qPrintable(name + ": a known kind"));
    ++(url ? urls : paths);
    const QString earlier = text + QStringLiteral("\ncrop it");
    for (const OpKind op : url ? QVector<OpKind>{OpKind::OPEN_URL} : QVector<OpKind>{OpKind::OPEN_FILE, OpKind::SAVE}) {
      const char* word = op == OpKind::OPEN_URL ? "openUrl" : op == OpKind::OPEN_FILE ? "openFile" : "save";
      check(passes(op, value, text) == want, qPrintable(QStringLiteral("%1 [%2, the turn in hand]").arg(name, QLatin1String(word))));
      check(passes(op, value, earlier) == want, qPrintable(QStringLiteral("%1 [%2, an earlier turn]").arg(name, QLatin1String(word))));
    }
    if (url) check(urlEchoedIn(text, value) == want, qPrintable(name + " [urlEchoedIn]"));
    else check(pathEchoedIn(text, value) == want, qPrintable(name + " [pathEchoedIn]"));
  }
  check(urls >= 15 && paths >= 14, "the corpus holds both kinds, at their floors");
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
