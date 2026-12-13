// The editor-settings ops — theme, accent, units, view, zoom, disconnect, projects, chat panel and
// incognito; connect and openProject wait on I/O, so they start from planExecutorAwait.cpp. None is
// allowed inside a variant, and each rides §10's true+note contract.
#include "planExecutorParts.hpp"

namespace stencil::llm::exec {

  namespace {
    // §10: the true+note contract - a non-empty note (no active project, non-blank editor,
    // unknown/ambiguous name, declined confirm) is surfaced and the plan continues; false fails it.
    bool noted(const char* opName, bool ok, const QString& note, QStringList* notes, QString* err) {
      if (!ok) { *err = note; return false; }
      if (!note.isEmpty() && notes)
        *notes << QStringLiteral("%1: %2").arg(QLatin1String(opName), note);
      return true;
    }

    // §10: copy what:"layout" needs drawn lines; the default image form needs a working image -
    // both are a note+skip, never a failed plan.
    bool applyCopy(const Action& a, PlanTarget& target, QStringList* notes, QString* err) {
      if (a.what == QLatin1String("layout")) {
        if (!target.hasDrawnLines()) {
          if (notes)
            *notes << QStringLiteral("Skipped copy — no drawn lines to copy");
          return true;
        }
        return target.copyLayout(err);
      }
      if (!target.hasImage()) {
        if (notes) *notes << QStringLiteral("Skipped copy — no working image to copy");
        return true;
      }
      return target.copyImage(err);
    }

    // One editor-settings op, past the variant guard.
    bool applySetting(const Action& a, PlanTarget& target, FrameMap& frame, QStringList* notes, QString* err) {
      switch (a.op) {
        case OpKind::THEME: target.setTheme(a.mode); return true;
        case OpKind::ACCENT: {
          // §10: a PRESET persists and syncs; unknown preset names are the
          // target's note+skip. A raw hex keeps the current behaviour.
          if (!a.preset.isEmpty()) {
            QString note;
            target.setAccentPreset(a.preset, &note);
            if (!note.isEmpty() && notes)
              *notes << QStringLiteral("accent: %1").arg(note);
            return true;
          }
          target.setAccent(a.color);
          return true;
        }
        case OpKind::LINE_STYLE:
          // §10: fillColor is a BROWSER-only control — this editor notes
          // and skips that field, applying the rest.
          if (!a.fillColor.isEmpty() && notes)
            *notes << QStringLiteral(
                "lineStyle: fillColor is a browser-editor control — skipped here");
          target.setDefaultLineStyle(a);
          return true;
        case OpKind::UNITS: target.setUnits(a.value); return true;
        case OpKind::VIEW: target.setViewVisibility(a.viewPoints, a.viewLines); return true;
        case OpKind::CLEAR: target.clearImage(); frame.reset(); return true;
        case OpKind::COPY: return applyCopy(a, target, notes, err);
        case OpKind::REMOVE_PROJECT: {
          QString note;
          return noted("removeProject", target.removeProjectNamed(a.name, a.current, &note), note, notes, err);
        }
        case OpKind::CLEAR_PROJECTS: {
          QString note;
          return noted("clearProjects", target.clearProjects(a.current, &note), note, notes, err);
        }
        case OpKind::COMPARE:
          return target.setCompare(a.mode, a.split, err);
        case OpKind::ZOOM:
          return target.setZoom(a.percent, a.fit, err);
        case OpKind::RENAME_PROJECT: {
          QString note;
          return noted("renameProject", target.renameActiveProject(a.name, &note), note, notes, err);
        }
        case OpKind::PROJECT_COLOR: {
          QString note;
          return noted("projectColor", target.setProjectColor(a.color, &note), note, notes, err);
        }
        case OpKind::BLANK_COLOR: {
          QString note;
          return noted("blankColor", target.setBlankColor(a.color, &note), note, notes, err);
        }
        case OpKind::INCOGNITO: {
          QString note;
          return noted("incognito", target.setIncognito(a.incognito, &note), note, notes, err);
        }
        case OpKind::CHAT_PANEL: {
          QString note;
          return noted("chatPanel", target.setChatPlacement(a.chatOpen, a.dock, &note), note, notes, err);
        }
        default: return target.disconnectServer(a.server, err);
      }
    }
  }  // namespace

  bool applyStateAction(const Action& a, PlanTarget& target, FrameMap& frame, bool inVariant,
                       QStringList* notes, bool* handled, QString* err) {
    *handled = true;
    switch (a.op) {
        case OpKind::CLEAR_CHAT:
        case OpKind::DIALOG:
          // executePlan defers these past every other action; reaching here
          // means a variant/preview slipped through the parse ban.
          *err = QStringLiteral("editor-settings ops are not allowed inside a variant");
          return false;
        // §10 editor-settings ops (parse-banned in variants; the inVariant
        // guard below is defensive only)
        case OpKind::THEME:
        case OpKind::ACCENT:
        case OpKind::LINE_STYLE:
        case OpKind::UNITS:
        case OpKind::VIEW:
        case OpKind::CLEAR:
        case OpKind::DISCONNECT:
        case OpKind::COPY:
        case OpKind::REMOVE_PROJECT:
        case OpKind::CLEAR_PROJECTS:
        case OpKind::COMPARE:
        case OpKind::ZOOM:
        case OpKind::RENAME_PROJECT:
        case OpKind::PROJECT_COLOR:
        case OpKind::BLANK_COLOR:
        case OpKind::CHAT_PANEL:
        case OpKind::INCOGNITO: {
          if (inVariant) {
            *err = QStringLiteral("editor-settings ops are not allowed inside a variant");
            return false;
          }
          return applySetting(a, target, frame, notes, err);
        }
      default: break;
    }
    *handled = false;
    return false;
  }

}  // namespace stencil::llm::exec
