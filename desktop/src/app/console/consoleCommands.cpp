#include "consoleCommands.hpp"
#include "ConsoleHost.hpp"
#include "consoleGrammar.hpp"

#include <QSet>

namespace stencil::gui {

  using support::ConsoleOutput;

  namespace {
    // The rows that change the picture, its lines, the page its layout carries or the project record, `filter`,
    // `format`, `fit` and `project-color` only when given a value: where the editor takes no edit they answer its reason (§6b).
    bool editsProject(const QString& row, const QString& arg) {
      static const QSet<QString> always{QStringLiteral("apply"), QStringLiteral("crop"), QStringLiteral("rotate"),
                                        QStringLiteral("tilt"), QStringLiteral("rotate-line"), QStringLiteral("flip"),
                                        QStringLiteral("script"), QStringLiteral("undo"),
                                        QStringLiteral("redo"), QStringLiteral("reset")};
      static const QSet<QString> withValue{QStringLiteral("filter"), QStringLiteral("format"), QStringLiteral("fit"),
                                         QStringLiteral("project-color")};
      return always.contains(row) || (withValue.contains(row) && !arg.trimmed().isEmpty());
    }
  }  // namespace

  const QHash<QString, ConsoleHandler>& consoleHandlers() {
    static const QHash<QString, ConsoleHandler> table = [] {
      QHash<QString, ConsoleHandler> t;
      registerEditCommands(t);
      registerSessionCommands(t);
      registerFitCommand(t);
      return t;
    }();
    return table;
  }

  void runConsoleLine(ConsoleContext& ctx, const QString& line, support::ConsoleDone done) {
    const support::ParsedConsoleLine parsed = support::parseConsoleLine(line);
    if (parsed.word.isEmpty()) return done(ConsoleOutput());
    const support::CommandSpec* spec = support::resolveConsoleCommand(parsed.word, ctx.cli);
    const ConsoleHandler handler = spec ? consoleHandlers().value(spec->name) : ConsoleHandler();
    if (!handler)
      return done(ConsoleOutput::error(QStringLiteral("unknown command '%1' — type 'help' for the command list").arg(parsed.word)));
    if (editsProject(spec->name, parsed.arg))
      if (const QString why = ctx.host.editRefusal(); !why.isEmpty()) return done(ConsoleOutput::error(why));
    handler(ctx, parsed.arg, std::move(done));
  }

  bool needImage(ConsoleContext& ctx, const support::ConsoleDone& done) {
    if (ctx.host.hasImage()) return true;
    done(ConsoleOutput::error(QStringLiteral("no image loaded — '/upload', '/blank' or '/open' first")));
    return false;
  }

}  // namespace stencil::gui
