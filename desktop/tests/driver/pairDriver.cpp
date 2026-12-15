// A desktop Stencil for the cross-app pairing e2e (e2e/tests/pairing/): one offscreen MainWindow driven
// by JSON lines on stdin, each answered by one JSON line on stdout; its state lives in STENCIL_STATE_DIR.
// Test-only, never shipped. Its twins: the browser's window.stencil facade, the CLI's --console.
#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "ChatSessionController.hpp"
#include "PairController.hpp"
#include "RemoteSession.hpp"
#include "consoleCommands.hpp"
#include "ServerClient.hpp"
#include "fileStore.hpp"
#include "../../src/net/pair/rtc/RtcInvite.hpp"

#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSocketNotifier>
#include <cstdio>
#include <functional>
#include <unistd.h>

using namespace stencil::gui;
namespace net = stencil::net;

namespace {

  void reply(QJsonObject out) {
    if (!out.contains("ok")) out.insert("ok", true);
    std::printf("%s\n", QJsonDocument(out).toJson(QJsonDocument::Compact).constData());
    std::fflush(stdout);
  }
  void fail(const QString& why) { reply({{"ok", false}, {"error", why}}); }
  // Called once per answer: a Done that fires twice (an answer, then the join) speaks once.
  auto once(std::function<void(bool, QString)> f) {
    return [f, done = std::make_shared<bool>(false)](bool ok, QString why) {
      if (std::exchange(*done, true)) return;
      f(ok, why);
    };
  }

}  // namespace

// The window's friend under the GUI suites' name (MainWindow.hpp), as every GUI e2e reaches it.
class MainWindowGuiTest {
 public:
  explicit MainWindowGuiTest(MainWindow& w) : w(w) {}

  void run(const QJsonObject& req) {
    const QString cmd = req.value("cmd").toString();
    if (cmd == "blank") return blank(req);
    if (cmd == "host") return w.pairing->host({}, once([this](bool ok, QString why) { answer(ok, why); }));
    if (cmd == "invite") return invite(req.value("access").toString());
    if (cmd == "accept")
      return w.pairing->letIn(req.value("invite").toInt(), req.value("code").toString(),
                              once([this](bool ok, QString why) { answer(ok, why); }));
    if (cmd == "join") return join(req.value("code").toString());
    if (cmd == "state") return reply(state());
    if (cmd == "draw") return draw(req.value("y").toDouble(40));
    if (cmd == "projects") return projects();
    if (cmd == "remove") return remove();
    if (cmd == "access") return access(req.value("n").toInt(), req.value("access").toString());
    if (cmd == "kick") return kick(req.value("n").toInt());
    if (cmd == "console") return console(req.value("line").toString());
    if (cmd == "llm") return llm(req.value("url").toString());
    if (cmd == "chatShare") { w.pairing->setChatShare(req.value("on").toBool()); return reply({}); }
    if (cmd == "chat") { w.chatSession->onChatSend(req.value("text").toString()); return reply({}); }
    if (cmd == "transcript") return transcript();
    if (cmd == "leave") { w.pairing->leave(); return reply({}); }
    if (cmd == "quit") { reply({}); QCoreApplication::quit(); return; }
    fail(QStringLiteral("unknown command ") + cmd);
  }

 private:
  void answer(bool ok, const QString& why) {
    if (ok) reply({{"address", w.pairing->state().address.isEmpty() ? "" : "set"}});
    else fail(why);
  }

  // A flat picture saved as a local project: what a host shares.
  void blank(const QJsonObject& req) {
    const int width = req.value("w").toInt(400), height = req.value("h").toInt(300);
    QImage img(width, height, QImage::Format_RGB32);
    img.fill(QColor(req.value("color").toString("#ffffff")));
    w.loadImageWithLayout(img, fileStore::buildLayoutJson(width, height, {}, "none", DEFAULT_ACCENT_HEX,
                                                         stencil::core::CropRect{0, 0, double(width), double(height)}));
    w.projectHost.createLocalProject(QStringLiteral("driver %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    reply({{"id", w.projectHost.activeProjectId}});
  }

  // `access` (§6b): what its guest may do; empty = the default, a viewer.
  void invite(const QString& access) {
    w.pairing->invite([this, access](bool ok, int id, QString codeOrWhy) {
      if (ok && !access.isEmpty()) w.pairing->setInviteAccess(id, access);
      if (ok) reply({{"invite", id}, {"code", codeOrWhy}});
      else fail(codeOrWhy);
    });
  }

  // Answers with the answer code; the join itself shows in `state`.
  void join(const QString& offer) {
    w.pairing->joinCode(offer, once([](bool ok, QString answerOrWhy) {
      if (ok) reply({{"code", answerOrWhy}});
      else fail(answerOrWhy);
    }), [](bool, QString) {});
  }

  QJsonObject state() const {
    const PairController::State s = w.pairing->state();
    QJsonArray shared, colors;
    for (const auto& l : w.canvas->allLines()) colors.append(QString::fromStdString(l.color).toLower());
    if (auto* session = w.pairing->session(); session && session->store())
      for (const QString& id : session->store()->ids()) shared.append(id);
    return {{"role", s.role}, {"status", s.status}, {"peers", int(s.peers.size())},
            {"verification", s.verification}, {"shared", shared},
            {"lines", int(w.canvas->allLines().size())}, {"colors", colors},
            {"filter", w.canvas->getImageFilter()}, {"image", w.canvas->hasImage()},
            {"project", w.projectHost.activeProjectId},
            {"linked", net::ServerClient::isPairAddress(w.remote.session->getLink().address)}, {"access", s.access},
            {"endCode", s.status == QLatin1String("ended") ? s.endCode : QString()}};
  }

  // One more line: an edit that travels as any stroke does.
  void draw(double y) {
    stencil::core::Lines lines = w.canvas->allLines();
    stencil::core::Line l;
    l.points = {{10, y}, {100, y}};
    lines.push_back(l);
    w.canvas->commitLines(lines);
    reply({{"lines", int(lines.size())}});
  }

  // What a Projects window lists from its connections: a guest's host rows.
  void projects() {
    if (!w.remote.conns()) return reply({{"ids", QJsonArray()}});
    w.remote.conns()->sharedProjectsAsync([](QVector<net::ServerProject> ps) {
      QJsonArray ids;
      for (const net::ServerProject& p : ps) ids.append(p.id);
      reply({{"ids", ids}});
    });
  }

  // As host, guest `n` (1-based, in joining order) may do `level` (contracts/pair §6b).
  void access(int n, const QString& level) {
    const auto peers = w.pairing->state().peers;
    if (n < 1 || n > peers.size() || !w.pairing->setGuestAccess(peers[n - 1].id, level)) return fail(QStringLiteral("no such guest"));
    reply({});
  }

  // As host, guest `n` (1-based, in joining order) leaves alone (contracts/pair §5 `bye removed`).
  void kick(int n) {
    const auto peers = w.pairing->state().peers;
    if (n < 1 || n > peers.size() || !w.pairing->removeGuest(peers[n - 1].id)) return fail(QStringLiteral("no such guest"));
    reply({});
  }

  // One console line through the window's own console, as a user types it; its first line answers.
  void console(const QString& line) {
    ConsoleContext ctx{w.parts.console, false};
    runConsoleLine(ctx, line, [](const stencil::support::ConsoleOutput& out) {
      QJsonArray said;
      for (const auto& l : out.lines) said.append(l.text);
      reply({{"said", said}});
    });
  }

  // An OpenAI-compatible assistant at `url` (the harness's stub), held for this run only.
  void llm(const QString& url) {
    w.settings.llmProvider = QStringLiteral("openai-compat");
    w.settings.llmBaseUrl = url;
    w.settings.llmModel = QStringLiteral("e2e-model");
    reply({});
  }

  // The chat as this window shows it, a guest's own words under its name (§6c).
  void transcript() {
    QJsonArray rows;
    for (const auto& r : w.chatSession->sharedRows())
      rows.append(r.by.isEmpty() ? r.text : r.by + QStringLiteral(": ") + r.text);
    reply({{"rows", rows}});
  }

  // The host's bin: its open project removed, and so no longer shared.
  void remove() {
    const QString id = w.projectHost.activeProjectId;
    if (id.isEmpty()) return fail(QStringLiteral("no open project"));
    w.projectHost.flows.eraseLocalProject(id);
    w.projectHost.flows.resetToBlankEditor();
    reply({{"id", id}});
  }

  MainWindow& w;
};

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  stencil::net::pair::installRtcSignaling();
  MainWindow win(nullptr, /*restoreLast=*/false);
  win.resize(1000, 700);
  win.show();
  MainWindowGuiTest driver(win);
  QByteArray pending;
  QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
  QObject::connect(&input, &QSocketNotifier::activated, &app, [&] {
    char buf[65536];
    const ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
    if (n <= 0) { input.setEnabled(false); QCoreApplication::quit(); return; }
    pending.append(buf, int(n));
    for (qsizetype nl; (nl = pending.indexOf('\n')) >= 0;) {
      const QByteArray line = pending.left(nl).trimmed();
      pending.remove(0, nl + 1);
      if (line.isEmpty()) continue;
      const QJsonDocument doc = QJsonDocument::fromJson(line);
      if (!doc.isObject()) { fail(QStringLiteral("not a JSON object")); continue; }
      driver.run(doc.object());
    }
  });
  reply({{"ready", true}});
  return app.exec();
}
