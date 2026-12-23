#include "ConsoleHostParts.hpp"
#include "CanvasWidget.hpp"
#include "ChatPlanTarget.hpp"
#include "DataExportController.hpp"
#include "RemoteSession.hpp"
#include "ScriptDoc.hpp"
#include "imageTurn.hpp"
#include "scriptRun.hpp"
#include "theme.hpp"
#include "CliStage.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <memory>

// The status line and the edit, page, colour and theme flows the console commands drive, each
// through the same appliers a click or a script op takes. Browser twin: the facade calls in
// js/console/shell/handlersEdit.js.

namespace stencil::gui {

  using support::ConsoleOutput;

  namespace {
    constexpr int MAX_UNDO = 1000;
    QString round1(double v) { return QString::number(qRound(v * 10) / 10.0); }
    bool isColour(const QString& c) { return QColor(c).isValid(); }
    QString orDefault(const QString& v, const char* fallback) { return v.isEmpty() ? QString::fromLatin1(fallback) : v; }
  }  // namespace

  bool ConsoleHost::hasImage() const { return hooks.canvas() && hooks.canvas()->hasImage(); }
  QString ConsoleHost::editRefusal() const { return hooks.viewerRefusal(); }

  // cli/src/console/ui.zig status(): `image: <name> (<w>x<h> px · <page>)  [in-memory, temporary]  [n/m]`.
  ConsoleHost::Status ConsoleHost::status() const {
    Status s;
    s.hasImage = hasImage();
    if (!s.hasImage) {
      s.text = QStringLiteral("image: (none) — upload, paste, or create one first");
      return s;
    }
    s.name = hooks.projects->projectBaseName();
    const QString ext = hooks.canvas()->imageExt();
    if (!ext.isEmpty() && !s.name.endsWith(QLatin1Char('.') + ext, Qt::CaseInsensitive)) s.name += QLatin1Char('.') + ext;
    s.color = hooks.projects->flows.projectNameColor();
    const QString fmt = hooks.pageSizeValue();
    const QSizeF page = hooks.pageCm();
    const bool temporary = hooks.projects->incognito || (hooks.projects->activeProjectId.isEmpty() && hooks.remote->session->getLink().id.isEmpty());
    // The pristine picture is the history's floor (step -1), so it counts as state 1.
    const int steps = hooks.canvas()->historySize() + 1;
    const int at = hooks.canvas()->historyStep() + 2;
    s.text = QStringLiteral("image: %1 (%2x%3 px · %4 %5×%6cm)%7%8")
                 .arg(s.name).arg(hooks.canvas()->imageWidth()).arg(hooks.canvas()->imageHeight())
                 .arg(fmt == QLatin1String("custom") ? fmt : fmt.toUpper(), round1(page.width()), round1(page.height()),
                      temporary ? QStringLiteral("  [in-memory, temporary]") : QString(),
                      steps > 1 ? QStringLiteral("  [%1/%2]").arg(at).arg(steps) : QString());
    return s;
  }

  // A script suspends across its loads: it holds the plan gate, as every other run does, so no chat plan,
  // reload or second run edits the canvas between its ops.
  void ConsoleHost::runScript(const QString& text, support::ConsoleDone done) {
    auto gate = hooks.holdPlanGate();
    if (!gate) return done(ConsoleOutput::error(QStringLiteral("wait for the running plan or script to finish")));
    auto target = hooks.planTarget();
    runScriptThen(model::ScriptDoc::parse(text), *target, [target, gate, done](const ScriptRunResult& r) {
      if (r.isOk) return done(ConsoleOutput());
      done(ConsoleOutput::error(r.line > 0 ? QStringLiteral("line %1: %2").arg(r.line).arg(r.error) : r.error));
    });
  }

  void ConsoleHost::rotate(int quarters) {
    const int q = ((quarters % 4) + 4) % 4;
    if (q == 3 && hooks.acts->rotateLeft) return hooks.acts->rotateLeft->trigger();
    for (int i = 0; i < q; ++i) hooks.acts->rotateRight->trigger();
  }
  double ConsoleHost::tilt(double degrees, std::optional<QPointF> at) {
    if (!at) return hooks.canvas()->tiltImage(degrees);
    return hooks.canvas()->tiltImage(degrees, core::Point{at->x(), at->y()});
  }
  std::optional<double> ConsoleHost::rotateLine(int n, double degrees, std::optional<QPointF> at) {
    CanvasWidget* canvas = hooks.canvas();
    core::Lines lines = canvas->getLines();
    const std::optional<core::Point> pivot = at ? std::optional(core::Point{at->x(), at->y()}) : std::nullopt;
    const std::optional<double> applied = model::rotateLineOf(lines, n, degrees, pivot, canvas->getImage().size());
    if (applied && *applied != 0) canvas->commitLines(lines);
    return applied;
  }
  int ConsoleHost::lineCount() const { return static_cast<int>(hooks.canvas()->getLines().size()); }
  void ConsoleHost::flip() { hooks.acts->flipImage->trigger(); }

  bool ConsoleHost::step(bool redo) {
    if (redo ? !hooks.canvas()->canRedo() : !hooks.canvas()->canUndo()) return false;
    (redo ? hooks.acts->redo : hooks.acts->undo)->trigger();
    return true;
  }
  int ConsoleHost::undoAll() {
    int n = 0;
    while (n < MAX_UNDO && step(false)) ++n;
    return n;
  }

  // `[format] [w h] [color]`: a page format or an explicit pixel pair, never both, then a colour.
  QString ConsoleHost::blank(const QStringList& words) {
    static const QString usage = QStringLiteral("blank takes '[format] [w h] [color]' — e.g. '/blank 800 600 white' or '/blank b5 pink'");
    QString format, color = QStringLiteral("#ffffff");
    int width = 0, height = 0, i = 0;
    if (i < words.size() && core::namedPageSize(words[i].toLower().toStdString()).width > 0) format = words[i++].toUpper();
    if (i < words.size() && words[i].toInt() > 0) {
      if (!format.isEmpty() || i + 1 >= words.size() || words[i + 1].toInt() <= 0) return usage;
      width = words[i].toInt();
      height = words[i + 1].toInt();
      i += 2;
    }
    if (i < words.size()) color = words[i++];
    if (i != words.size()) return usage;
    if (!isColour(color)) return QStringLiteral("'%1' is not a colour").arg(color);
    if (width > 0) {
      if (!hooks.confirmBlankOverServer()) return QStringLiteral("left unchanged — the replace was declined");
      hooks.createBlankImage(QColor(color), width, height);
      return {};
    }
    QString err;
    hooks.planTarget()->newBlank(color, format, 0, 0, &err);
    return err;
  }

  QStringList ConsoleHost::format(const QStringList& words, QString* err) {
    const auto target = hooks.planTarget();
    if (words.isEmpty())
      return {QStringLiteral("page format: ") + hooks.pageSizeValue(),
              QStringLiteral("formats: %1 custom <w> <h>").arg(QString::fromLatin1(core::pageFormatNames()))};
    if (words[0].toLower() == QLatin1String("custom")) {
      const double cw = words.value(1).toDouble(), ch = words.value(2).toDouble();
      if (!(cw > 0 && ch > 0)) {
        *err = QStringLiteral("custom takes '<w> <h>' in cm — e.g. '/format custom 20 15'");
        return {};
      }
      target->setPageCustom(cw, ch);
      return {QStringLiteral("page format: custom %1×%2cm").arg(cw).arg(ch)};
    }
    if (core::namedPageSize(words[0].toLower().toStdString()).width <= 0) {
      *err = QStringLiteral("no page format '%1' — '/format' lists them").arg(words[0]);
      return {};
    }
    target->setPageFormat(words[0].toUpper());
    return {QStringLiteral("page format: ") + hooks.pageSizeValue()};
  }

  QString ConsoleHost::filterLabel() const {
    return hooks.settings->imageFilter + (hooks.settings->imageFilter == QLatin1String("custom") ? QLatin1Char(' ') + hooks.settings->filterColor : QString());
  }

  QString ConsoleHost::lineColor() const { return hooks.settings->defaultColor; }
  QString ConsoleHost::setLineColor(const QString& color) {
    if (!isColour(color)) return QStringLiteral("color takes '#hex' or a colour name");
    llm::Action a;
    a.color = color;
    hooks.planTarget()->setDefaultLineStyle(a);
    return {};
  }
  QString ConsoleHost::pointColor() const { return orDefault(hooks.settings->defaultPointColor, "(follows the line colour)"); }
  QString ConsoleHost::setPointColor(const QString& color) {
    if (!color.isEmpty() && !isColour(color)) return QStringLiteral("point-color takes '#hex', a name, or 'clear'");
    llm::Action a;
    a.pointColorSet = true;
    a.pointColor = color;
    hooks.planTarget()->setDefaultLineStyle(a);
    return {};
  }
  QString ConsoleHost::projectColor() const { return orDefault(hooks.projects->flows.activeProjectColor(), "(default)"); }
  QString ConsoleHost::setProjectColor(const QString& color) {
    if (hooks.projects->activeProjectId.isEmpty() && hooks.remote->session->getLink().id.isEmpty()) return QStringLiteral("save the project first");
    if (color.isEmpty()) {
      hooks.projects->flows.setActiveProjectColor(QString());
      return {};
    }
    const std::optional<QString> hex = hooks.projects->flows.normalizeProjectColor(color);
    if (!hex) return QStringLiteral("project-color takes '#hex', a name, or 'clear'");
    hooks.projects->flows.setActiveProjectColor(*hex);
    return {};
  }

  void ConsoleHost::applyLayoutJson(const QString& json, support::ConsoleDone done) {
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) return done(ConsoleOutput::error(QStringLiteral("apply: that is not a layout JSON object")));
    hooks.dataExport()->applyLayoutJson(doc.object());
    done(ConsoleOutput::plain(QStringLiteral("layout drawn")));
  }

  void ConsoleHost::save(const QString& path, support::ConsoleDone done) {
    if (path.isEmpty()) {
      QString err;
      const bool ok = hooks.planTarget()->saveProject(QString(), QString(), &err);
      return done(ok ? ConsoleOutput::plain(QStringLiteral("saved")) : ConsoleOutput::error(err));
    }
    hooks.planTarget()->saveProjectThen(QString(), path, [done, path](bool ok, const QString& err) {
      done(ok ? ConsoleOutput::plain(QStringLiteral("saved ") + path) : ConsoleOutput::error(err));
    });
  }
  void ConsoleHost::saveLayout() { hooks.dataExport()->downloadLayout(); }

  // `dark|light|auto` is the theme mode (auto = the system's); anything else names the accent.
  QStringList ConsoleHost::theme(const QString& arg, QString* err) {
    const QString word = arg.toLower();
    QStringList presets;
    for (const AccentPreset& p : accentPresets()) presets << p.key;
    if (word.isEmpty())
      return {QStringLiteral("theme: %1 · accent: %2").arg(hooks.settings->themeMode, hooks.settings->accentColor),
              QStringLiteral("modes: light dark auto · accents: %1 #hex").arg(presets.join(QLatin1Char(' ')))};
    const auto target = hooks.planTarget();
    if (stage) stage->wearSkin(nullptr);   // a worn skin comes off first, as the Zig /theme does
    if (word == QLatin1String("dark") || word == QLatin1String("light") || word == QLatin1String("auto") || word == QLatin1String("system")) {
      target->setTheme(word == QLatin1String("auto") ? QStringLiteral("system") : word);
      return {QStringLiteral("theme: ") + hooks.settings->themeMode};
    }
    QString note;
    if (presets.contains(word)) target->setAccentPreset(word, &note);
    else if (word.startsWith(QLatin1Char('#')) && isColour(word)) target->setAccent(word);
    else {
      *err = QStringLiteral("no theme '%1' — modes: light dark auto; accents: %2 #hex").arg(arg, presets.join(QLatin1Char(' ')));
      return {};
    }
    return {QStringLiteral("theme set to %1 (%2)").arg(hooks.settings->accentColor, accentPrimary(hooks.settings->accentColor).name())};
  }

}  // namespace stencil::gui
