// Headless checks for llm/plan/planRefusal.hpp (contracts/pair §6b/§6c): no note or no work runs; a viewer's note
// refuses any work; a guest's allowed ops run alone, and one op outside them or any variant refuses the plan whole.
#include "planRefusal.hpp"

#include <QCoreApplication>
#include <cstdio>

#include "../../support/check.hpp"

namespace {
  stencil::llm::OpPlan plan(const char* json) { return stencil::llm::parseOpPlan(QString::fromUtf8(json)).plan; }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  using stencil::llm::planRefusal;
  const QString note = QStringLiteral("nothing was changed");
  const QStringList ops{QStringLiteral("rotate")};
  const auto turn = plan(R"({"version":1,"reply":"Turned.","actions":[{"op":"rotate","dir":"left"}]})");
  const auto mixed = plan(R"({"version":1,"reply":"Done.","actions":[{"op":"rotate","dir":"left"},{"op":"theme","mode":"dark"}]})");
  const auto variants = plan(R"({"version":1,"reply":"A take.","variants":[{"label":"turned","actions":[{"op":"rotate","dir":"left"}]}]})");
  const auto talk = plan(R"({"version":1,"reply":"Hello.","actions":[]})");
  check(turn.actions.size() == 1 && mixed.actions.size() == 2 && variants.variants.size() == 1, "the plans parse as written");

  check(planRefusal(turn, QString(), ops).isEmpty() && planRefusal(mixed, QString(), std::nullopt).isEmpty(), "no note: every plan runs");
  check(planRefusal(talk, note, std::nullopt).isEmpty() && planRefusal(talk, note, ops).isEmpty(), "an empty plan passes, note or not");
  check(planRefusal(turn, note, std::nullopt) == note, "a viewer's note refuses any work");
  check(planRefusal(variants, note, std::nullopt) == note, "…variants too");
  check(planRefusal(turn, note, ops).isEmpty(), "a guest's allowed op runs");
  check(planRefusal(mixed, note, ops) == note, "one op outside them refuses the whole plan");
  check(planRefusal(variants, note, ops) == note, "variants are refused even when each only turns the picture");
  check(planRefusal(turn, note, QStringList{}) == note, "no allowed ops: nothing runs");
  std::printf("%s\n", failures ? "FAILED" : "OK");
  return failures ? 1 : 0;
}
