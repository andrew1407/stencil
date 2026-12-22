// The image tilt's three typed routes: the assistant's `tilt` op (the later layout turning with the
// picture), the .stc `@tilt` (an `@undo` putting the turn back) and the console's `/tilt` with its
// replies. Browser twins: tests/llm/plan/opPlanExecutor.test.js, tests/console/shell/handlers.test.js.
#include "CanvasWidget.hpp"
#include "ConsoleHost.hpp"
#include "MainWindow.hpp"
#include "consoleCommands.hpp"
#include "opPlan.hpp"
#include "planExecutor.hpp"
#include "scriptRun.hpp"

#include <QApplication>
#include <QImage>
#include <cmath>
#include <cstdio>

#include "../support/check.hpp"

using namespace stencil;
using stencil::core::Turn;

namespace {
  bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }

  QImage picture(int w, int h) {
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(Qt::gray);
    return img;
  }

  Turn turnOf(const llm::PlanTarget& t) { return t.captureEdit()->turn; }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  const core::PageSize a4{21.0, 29.7};

  std::printf("the assistant's tilt op:\n");
  {
    const llm::OpPlanResult parsed = llm::parseOpPlan(QStringLiteral(
        R"({"version":1,"reply":"ok","actions":[{"op":"tilt","degrees":90},)"
        R"({"op":"layout","lines":[{"points":[{"x":150,"y":50},{"x":100,"y":50}]}]}]})"));
    check(parsed.ok && parsed.plan.actions.size() == 2 && parsed.plan.actions[0].op == llm::OpKind::TILT &&
              parsed.plan.actions[0].degrees == 90 && !parsed.plan.actions[0].pivotSet,
          "the op maps to a typed tilt about the centre");
    llm::CanvasPlanTarget target(picture(200, 100), a4);
    const llm::ExecResult r = llm::executePlan(parsed.plan, target);
    check(r.ok, "the plan runs");
    check(near(turnOf(target).degrees, 90), "the picture turned 90°");
    const core::Lines lines = target.captureEdit()->lines;
    check(lines.size() == 1 && near(lines[0].points[0].x, 100) && near(lines[0].points[0].y, 100) &&
              near(lines[0].points[1].x, 100) && near(lines[0].points[1].y, 50),
          "a later layout point turns with the picture about the same pivot");
    const llm::OpPlanResult pivoted = llm::parseOpPlan(QStringLiteral(
        R"({"version":1,"reply":"ok","actions":[{"op":"tilt","degrees":-30,"x":20,"y":10}]})"));
    check(pivoted.ok && pivoted.plan.actions[0].pivotSet && pivoted.plan.actions[0].pivotX == 20 &&
              pivoted.plan.actions[0].pivotY == 10, "x and y ride as the pivot");
    llm::CanvasPlanTarget other(picture(200, 100), a4);
    llm::executePlan(pivoted.plan, other);
    check(near(turnOf(other).degrees, -30) && !near(turnOf(other).dx, 0), "a pivot off the centre shifts the picture");
    const llm::OpPlanResult cropped = llm::parseOpPlan(QStringLiteral(
        R"({"version":1,"reply":"ok","actions":[{"op":"crop","spec":{"x1":"100px"}},)"
        R"({"op":"tilt","degrees":90,"x":150,"y":50},{"op":"layout","lines":[{"points":[{"x":160,"y":50}]}]}]})"));
    llm::CanvasPlanTarget third(picture(400, 200), a4);
    check(llm::executePlan(cropped.plan, third).ok, "crop, pivoted tilt and layout run");
    const core::Lines turned = third.captureEdit()->lines;
    check(turned.size() == 1 && near(turned[0].points[0].x, 50) && near(turned[0].points[0].y, 60),
          "the pivot maps through the crop as the layout points do (llm-contract §1)");
  }

  std::printf("the .stc @tilt:\n");
  {
    llm::CanvasPlanTarget target(picture(200, 100), a4);
    const gui::ScriptRunResult r = gui::runScript(QStringLiteral("@tilt 10 at (20px, 10px)\n"), target);
    check(r.isOk && r.ops == 1, "@tilt runs");
    check(near(turnOf(target).degrees, 10) && !near(turnOf(target).dx, 0), "about the pixel it names");
    llm::CanvasPlanTarget undone(picture(200, 100), a4);
    const gui::ScriptRunResult u = gui::runScript(QStringLiteral("@tilt 5\n@tilt 7\n@undo\n"), undone);
    check(u.isOk && near(turnOf(undone).degrees, 5), "@undo puts the turn before the last tilt back");
  }

  std::printf("the console's /tilt:\n");
  {
    gui::MainWindow win(nullptr, /*restoreLast=*/false);
    gui::CanvasWidget* canvas = win.findChild<gui::CanvasWidget*>();
    canvas->loadFromImage(picture(400, 300), core::CropRect{0, 0, 400, 300}, 0);
    gui::ConsoleHost host(win.consoleSeam());
    gui::ConsoleContext ctx{host, false};
    support::ConsoleOutput got;
    const auto take = [&got](const support::ConsoleOutput& out) { got = out; };
    const auto text = [&got] { return got.lines.isEmpty() ? QString() : got.lines.first().text; };
    gui::runConsoleLine(ctx, QStringLiteral("/tilt 7.5"), take);
    check(text() == QStringLiteral("tilted 7.5°") && near(canvas->getImageTurn().degrees, 7.5), "/tilt 7.5");
    gui::runConsoleLine(ctx, QStringLiteral("/tilt -30 120 80"), take);
    check(text() == QStringLiteral("tilted -30°") && !near(canvas->getImageTurn().dx, 0), "/tilt about a pixel");
    gui::runConsoleLine(ctx, QStringLiteral("/tilt x"), take);
    check(text() == QStringLiteral("error: tilt takes degrees — e.g. '/tilt 7.5', '/tilt -30 120 80'"), "a word is no angle");
    gui::runConsoleLine(ctx, QStringLiteral("/tilt 5 1"), take);
    check(got.lines.first().kind == support::ConsoleKind::ERROR, "a pivot needs both x and y");
    core::Line edge;
    edge.points = {{200, 150}, {390, 290}};
    canvas->loadFromImage(picture(400, 300), core::CropRect{0, 0, 400, 300}, 0);
    canvas->commitLines({edge});
    gui::runConsoleLine(ctx, QStringLiteral("/tilt 30"), take);
    check(text().startsWith(QStringLiteral("tilted ")) && text().endsWith(QStringLiteral("° (stopped at the edge)")) &&
              canvas->getImageTurn().degrees < 30, "the edge stops it short and the reply says so");
  }

  std::printf(failures ? "\nFAILED (%d)\n" : "\nOK\n", failures);
  return failures ? 1 : 0;
}
