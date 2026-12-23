// The edit half of the console's commands: what brings a picture in, the transforms, the
// colours and the saves. Each is a ConsoleHost flow behind a line of argument parsing.
#include "consoleCommands.hpp"
#include "ConsoleHost.hpp"
#include "consoleGrammar.hpp"

#include <QRegularExpression>

#include <cmath>

namespace stencil::gui {

  using support::ConsoleOutput;

  namespace {
    ConsoleOutput lineOf(const QString& text) { return ConsoleOutput::plain(text); }

    // The crop, filter, layout and script rows run a one-line .stc program, so the grammar and
    // the messages are the contract's (contracts/stc/stc-contract.md §3).
    void viaScript(ConsoleContext& ctx, const QString& program, const QString& ok, support::ConsoleDone done) {
      ctx.host.runScript(program, [ok, done](const ConsoleOutput& out) {
        done(out.lines.isEmpty() ? lineOf(ok) : out);
      });
    }

    void colourRow(ConsoleContext& ctx, const QString& arg, const QString& what,
                   const std::function<QString(const QString&)>& set, const std::function<QString()>& get,
                   const support::ConsoleDone& done) {
      if (!arg.isEmpty()) {
        const QString err = set(arg.trimmed().toLower() == QLatin1String("clear") ? QString() : arg.trimmed());
        if (!err.isEmpty()) return done(ConsoleOutput::error(err));
      }
      Q_UNUSED(ctx);
      done(lineOf(QStringLiteral("%1: %2").arg(what, get())));
    }

    // `/tilt <degrees> [x y]`: the reply names the degrees applied, short of the asked when the edge stopped it.
    void tiltCommand(ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
      if (!needImage(ctx, done)) return;
      static const QRegularExpression SPACE(QStringLiteral("\\s+"));
      const QStringList words = arg.trimmed().split(SPACE, Qt::SkipEmptyParts);
      bool okD = false, okX = true, okY = true;
      const double deg = words.value(0).toDouble(&okD);
      const QPointF at(words.value(1).toDouble(&okX), words.value(2).toDouble(&okY));
      const bool hasPivot = words.size() == 3;
      const bool isDegreesValid = okD && std::isfinite(deg) && std::abs(deg) <= 360;
      const bool isPivotValid = !hasPivot || (okX && okY && std::isfinite(at.x()) && std::isfinite(at.y()));
      if (!isDegreesValid || !isPivotValid || (words.size() != 1 && !hasPivot))
        return done(ConsoleOutput::error(QStringLiteral("tilt takes degrees — e.g. '/tilt 7.5', '/tilt -30 120 80'")));
      const double applied = ctx.host.tilt(deg, hasPivot ? std::optional<QPointF>(at) : std::nullopt);
      if (std::abs(applied - deg) < 1e-6) return done(lineOf(QStringLiteral("tilted %1°").arg(deg)));
      done(lineOf(QStringLiteral("tilted %1° (stopped at the edge)").arg(std::round(applied * 100.0) / 100.0)));
    }

    // `/rotate-line <n> <degrees> [x y]`: line 1 is the first, -1 the last; the reply is /tilt's.
    void rotateLineCommand(ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
      if (!needImage(ctx, done)) return;
      static const QRegularExpression SPACE(QStringLiteral("\\s+"));
      const QStringList words = arg.trimmed().split(SPACE, Qt::SkipEmptyParts);
      bool isLine = false, isValid = words.size() == 2 || words.size() == 4;
      const int n = words.value(0).toInt(&isLine);
      QList<double> nums;
      for (const QString& word : words.mid(1)) {
        bool ok = false;
        nums << word.toDouble(&ok);
        isValid = isValid && ok && std::isfinite(nums.last());
      }
      if (!isValid || !isLine || n == 0 || std::abs(nums[0]) > 360)
        return done(ConsoleOutput::error(QStringLiteral("rotate-line takes a line and degrees — e.g. '/rotate-line 1 30', '/rotate-line -1 90 120 80'")));
      const double deg = nums[0];
      const std::optional<double> applied =
          ctx.host.rotateLine(n, deg, nums.size() == 3 ? std::optional<QPointF>(QPointF(nums[1], nums[2])) : std::nullopt);
      if (!applied)
        return done(ConsoleOutput::error(QStringLiteral("there is no line %1 — the picture has %2").arg(n).arg(ctx.host.lineCount())));
      if (std::abs(*applied - deg) < 1e-6) return done(lineOf(QStringLiteral("rotated line %1 by %2°").arg(n).arg(deg)));
      done(lineOf(QStringLiteral("rotated line %1 by %2° (stopped at the edge)").arg(n).arg(std::round(*applied * 100.0) / 100.0)));
    }

    // What brings a picture in, and the transforms.
    void registerPictureCommands(QHash<QString, ConsoleHandler>& t) {
      t.insert(QStringLiteral("upload"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        ctx.host.upload(arg, std::move(done));
      });
      t.insert(QStringLiteral("blank"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        const QString err = ctx.host.blank(support::splitConsoleWords(arg));
        done(err.isEmpty() ? lineOf(QStringLiteral("blank page ready")) : ConsoleOutput::error(err));
      });
      t.insert(QStringLiteral("format"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        QString err;
        const QStringList lines = ctx.host.format(support::splitConsoleWords(arg), &err);
        done(ConsoleOutput::plainOrError(lines, err));
      });
      t.insert(QStringLiteral("apply"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        if (arg.isEmpty())
          return done(ConsoleOutput::error(QStringLiteral("apply needs a layout: '/apply <path|url>' or '/apply {\"lines\":[…]}'")));
        if (arg.trimmed().startsWith(QLatin1Char('{'))) return ctx.host.applyLayoutJson(arg, std::move(done));
        ctx.host.applyLayoutFrom(arg.trimmed(), std::move(done));
      });
      t.insert(QStringLiteral("crop"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        if (arg.isEmpty())
          return done(ConsoleOutput::error(QStringLiteral("crop takes edges — e.g. '/crop x1=10% x2=90% y1=10% y2=90%' (units: px, cm, mm, in, %)")));
        viaScript(ctx, QStringLiteral("@crop ") + arg, QStringLiteral("cropped"), std::move(done));
      });
      t.insert(QStringLiteral("rotate"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        bool ok = false;
        const int n = arg.toInt(&ok);
        if (!ok) return done(ConsoleOutput::error(QStringLiteral("rotate takes a whole number of quarter turns — e.g. '/rotate 1', '/rotate -1'")));
        const int turns = ((n % 4) + 4) % 4;
        if (turns == 0) return done(lineOf(QStringLiteral("no change (a full turn)")));
        ctx.host.rotate(turns);
        done(lineOf(QStringLiteral("rotated %1°").arg(n * 90)));
      });
      t.insert(QStringLiteral("tilt"), tiltCommand);
      t.insert(QStringLiteral("rotate-line"), rotateLineCommand);
      t.insert(QStringLiteral("flip"), [](ConsoleContext& ctx, const QString&, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        ctx.host.flip();
        done(lineOf(QStringLiteral("flipped")));
      });
      t.insert(QStringLiteral("filter"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        if (arg.isEmpty()) return done(lineOf(QStringLiteral("filter: ") + ctx.host.filterLabel()));
        viaScript(ctx, QStringLiteral("@filter ") + arg, QStringLiteral("filter: ") + arg.trimmed().toLower(), std::move(done));
      });
      t.insert(QStringLiteral("script"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        if (arg.isEmpty())
          return done(ConsoleOutput::error(QStringLiteral("script takes .stc directives — e.g. '/script @crop 10%; @filter bw'")));
        static const QRegularExpression SEMI(QStringLiteral("\\s*;\\s*"));
        viaScript(ctx, arg.split(SEMI, Qt::SkipEmptyParts).join(QLatin1Char('\n')), QStringLiteral("script ran"), std::move(done));
      });
    }

    // History, the colours and the saves.
    void registerHistoryCommands(QHash<QString, ConsoleHandler>& t) {
      t.insert(QStringLiteral("undo"), [](ConsoleContext& ctx, const QString&, support::ConsoleDone done) {
        done(lineOf(ctx.host.step(false) ? QStringLiteral("undone") : QStringLiteral("nothing to undo")));
      });
      t.insert(QStringLiteral("redo"), [](ConsoleContext& ctx, const QString&, support::ConsoleDone done) {
        done(lineOf(ctx.host.step(true) ? QStringLiteral("redone") : QStringLiteral("nothing to redo")));
      });
      t.insert(QStringLiteral("reset"), [](ConsoleContext& ctx, const QString&, support::ConsoleDone done) {
        const int n = ctx.host.undoAll();
        done(lineOf(n ? QStringLiteral("reset: %1 edit%2 undone").arg(n).arg(n == 1 ? "" : "s")
                      : QStringLiteral("nothing to undo (at the original)")));
      });
      t.insert(QStringLiteral("color"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        colourRow(ctx, arg, QStringLiteral("line colour"), [&ctx](const QString& c) { return ctx.host.setLineColor(c); },
                  [&ctx] { return ctx.host.lineColor(); }, done);
      });
      t.insert(QStringLiteral("point-color"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        colourRow(ctx, arg, QStringLiteral("point colour"), [&ctx](const QString& c) { return ctx.host.setPointColor(c); },
                  [&ctx] { return ctx.host.pointColor(); }, done);
      });
      t.insert(QStringLiteral("project-color"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        colourRow(ctx, arg, QStringLiteral("project colour"), [&ctx](const QString& c) { return ctx.host.setProjectColor(c); },
                  [&ctx] { return ctx.host.projectColor(); }, done);
      });
      t.insert(QStringLiteral("save"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        ctx.host.save(arg.trimmed(), std::move(done));
      });
      t.insert(QStringLiteral("layout"), [](ConsoleContext& ctx, const QString&, support::ConsoleDone done) {
        if (!needImage(ctx, done)) return;
        ctx.host.saveLayout();
        done(lineOf(QStringLiteral("layout saved")));
      });
    }
  }  // namespace

  void registerEditCommands(QHash<QString, ConsoleHandler>& t) {
    registerPictureCommands(t);
    registerHistoryCommands(t);
  }

}  // namespace stencil::gui
