// Core's normalized action (declared keys, registry defaults, trims) becoming the typed Action: the
// per-op field filling, plus the layout envelope's own. Types, enums, ranges, grammars, presence
// rules and the surface rules are core's; the openFile read scope is the desktop's own extra.
#include "opPlanParts.hpp"

namespace stencil::llm::opdetail {

    bool fillLayout(const QJsonObject& n, Action& a, QString* e) {
      for (const QJsonValue& lv : n.value("lines").toArray()) {
        const QJsonObject o = lv.toObject();
        core::Line line;
        for (const QJsonValue& pv : o.value("points").toArray()) {
          const QJsonObject po = pv.toObject();
          line.points.push_back({po.value("x").toDouble(), po.value("y").toDouble()});
        }
        if (line.points.empty())
          return err(e, QStringLiteral("Invalid layout action: a line needs a non-empty \"points\" array"));
        if (present(o, "color")) line.color = o.value("color").toString().toStdString();
        if (present(o, "thickness")) line.thickness = o.value("thickness").toDouble();
        if (present(o, "pointSize")) line.pointSize = o.value("pointSize").toDouble();
        if (present(o, "style")) line.style = o.value("style").toString().toStdString();
        if (present(o, "locked")) line.locked = o.value("locked").toBool();
        if (present(o, "fillColor")) line.fillColor = o.value("fillColor").toString().toStdString();
        if (present(o, "pointColor")) line.pointColor = o.value("pointColor").toString().toStdString();
        a.lines.push_back(std::move(line));
      }
      return true;
    }

    // "" anchor = keep the current one.
    bool fillPageFit(const QJsonObject& n, Action& a) {
      a.pageFit = n.value(QLatin1String("fit")).toString();
      a.pageAnchor = n.value(QLatin1String("anchor")).toString();
      return true;
    }

    namespace {
    bool fillCrop(const QJsonObject& n, Action& a) {
      const QJsonObject spec = n.value("spec").toObject();
      a.x1 = spec.value("x1").toString();
      a.x2 = spec.value("x2").toString();
      a.y1 = spec.value("y1").toString();
      a.y2 = spec.value("y2").toString();
      a.aspect = spec.value("aspect").toString();
      return true;
    }

    // The registry took x and y together or neither.
    bool fillTilt(const QJsonObject& n, Action& a) {
      a.degrees = n.value(QLatin1String("degrees")).toDouble();
      a.pivotSet = present(n, "x");
      a.pivotX = n.value(QLatin1String("x")).toDouble();
      a.pivotY = n.value(QLatin1String("y")).toDouble();
      return true;
    }

    // A LOCAL file (the registry rejects URL schemes) in a format this app
    // opens; whether the USER wrote it is the executor's echo guard.
    bool fillOpenFile(const QJsonObject& n, Action& a, QString* e) {
      a.path = n.value(QLatin1String("path")).toString();
      if (!isOpenableFile(a.path))
        return err(e, QStringLiteral("Invalid openFile action: \"%1\" is not an image, video, "
                                     ".json layout or .stencil project")
                          .arg(a.path));
      return true;
    }

    // The normalized action's values, read by key.
    struct FieldReader {
      const QJsonObject& n;
      QString str(const char* k) const { return n.value(QLatin1String(k)).toString(); }
      double num(const char* k) const { return n.value(QLatin1String(k)).toDouble(); }
      int integer(const char* k) const { return n.value(QLatin1String(k)).toInt(); }
      bool flag(const char* k) const { return n.value(QLatin1String(k)).toBool(); }
    };

    // The app, project and window ops; fillAction answers the picture's own.
    bool fillAppAction(const QJsonObject& n, Action& a, QString* e) {
      const FieldReader r{n};
      switch (a.op) {
        case OpKind::CLEAR:
        case OpKind::CLEAR_CHAT:
          break;
        case OpKind::COPY:
          a.what = r.str("what");
          break;
        case OpKind::OPEN_URL:
          a.url = r.str("url");
          a.incognito = r.flag("incognito");
          break;
        case OpKind::OPEN_FILE: return fillOpenFile(n, a, e);
        case OpKind::CONNECT:
        case OpKind::DISCONNECT:
          a.server = r.str("server").trimmed();
          break;
        case OpKind::REMOVE_PROJECT:
          a.name = r.str("name");
          a.current = r.flag("current");
          break;
        case OpKind::CLEAR_PROJECTS:
          a.current = r.flag("keepCurrent");   // the shared "the open one" presence flag
          break;
        case OpKind::COMPARE:
          a.mode = r.str("mode");
          a.split = r.num("split");
          break;
        case OpKind::ZOOM:
          a.fit = r.flag("fit");
          a.percent = static_cast<int>(std::lround(r.num("percent")));
          break;
        case OpKind::RENAME_PROJECT:
          a.name = r.str("name");
          break;
        case OpKind::PROJECT_COLOR:   // "" = the explicit clear
        case OpKind::BLANK_COLOR:
          a.color = r.str("color");
          break;
        case OpKind::OPEN_PROJECT:
          a.name = r.str("name");
          a.current = r.flag("last");   // "the latest one" rides removeProject's flag
          break;
        case OpKind::INCOGNITO:
          a.incognito = r.flag("on");
          break;
        case OpKind::COPY_PROJECT:
          a.what = r.str("what");
          a.open = r.str("open");
          a.incognito = r.flag("incognito");
          a.local = r.flag("local");
          break;
        case OpKind::CHAT_PANEL:
          if (present(n, "open")) a.chatOpen = r.flag("open") ? 1 : 0;
          a.dock = r.str("dock");
          break;
        case OpKind::DIALOG:
          a.dialog = r.str("name");
          a.current = r.flag("close");   // "close what is open" rides the shared flag
          break;
        case OpKind::IMAGE:
          a.index = r.integer("index");
          break;
        case OpKind::SAVE:
          a.name = r.str("name");
          a.path = r.str("path");   // trimmed by the registry; "" = no destination
          break;
        default:
          break;
      }
      return true;
    }

    }  // namespace

    bool fillAction(const QString& op, const QJsonObject& n, Action& a, QString* e) {
      if (!opKindFor(op, &a.op))
        return err(e, QStringLiteral("Invalid %1 action: no desktop executor").arg(op));
      const FieldReader r{n};
      switch (a.op) {
        case OpKind::CROP: return fillCrop(n, a);
        case OpKind::ROTATE:
          a.rotateLeft = r.str("dir") == QLatin1String("left");
          a.times = r.integer("times");
          break;
        case OpKind::TILT: return fillTilt(n, a);
        case OpKind::FILTER:
          a.mode = r.str("mode");
          a.tint = r.str("tint");
          break;
        case OpKind::LAYOUT:
          return fillLayout(n, a, e);
        case OpKind::FORMULA:
          if (present(n, "enabled")) {
            a.formulaEnabled = r.flag("enabled") ? 1 : 0;
          } else {
            a.axis = r.str("axis").at(0);
            a.expr = r.str("expr").trimmed();   // blank = clear that axis
          }
          break;
        case OpKind::PAGE:
          a.format = r.str("format");
          a.widthCm = r.num("width");
          a.heightCm = r.num("height");
          break;
        case OpKind::PAGE_FIT: return fillPageFit(n, a);
        case OpKind::BLANK:
          a.color = r.str("color");
          a.format = r.str("format");
          a.widthCm = r.num("width");
          a.heightCm = r.num("height");
          break;
        case OpKind::UNDO:
        case OpKind::REDO:
          a.steps = r.integer("steps");
          break;
        case OpKind::FRAME:
          if (present(n, "index")) a.indices.push_back(r.integer("index"));
          for (const QJsonValue& v : n.value("indices").toArray()) a.indices.push_back(v.toInt());
          break;
        case OpKind::THEME:
          a.mode = r.str("mode");
          break;
        case OpKind::ACCENT:
          a.color = r.str("color");
          a.preset = r.str("preset");
          break;
        case OpKind::LINE_STYLE:
          a.color = r.str("color");
          a.thickness = r.integer("thickness");
          a.pointSize = r.integer("pointSize");
          a.style = r.str("style");
          // "" = follow the stroke — meaningful, so a presence flag rides along.
          a.pointColorSet = present(n, "pointColor");
          a.pointColor = r.str("pointColor");
          a.drawMode = r.str("drawMode");
          a.fillColor = r.str("fillColor");
          break;
        case OpKind::UNITS:
          a.value = r.str("value");
          break;
        case OpKind::VIEW:
          if (present(n, "points")) a.viewPoints = r.flag("points") ? 1 : 0;
          if (present(n, "lines")) a.viewLines = r.flag("lines") ? 1 : 0;
          break;
        default:
          return fillAppAction(n, a, e);
      }
      return true;
    }
}  // namespace stencil::llm::opdetail
