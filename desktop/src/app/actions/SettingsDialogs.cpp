// The window's settings windows: the assistant settings the dock's gear raises, app settings, the
// info and shortcuts windows, and applying the hotkey overrides.
#include "SettingsDialogs.hpp"
#include "HotkeyTable.hpp"
#include "PopoverController.hpp"
#include "WindowActions.hpp"
#include "fileStore.hpp"
#include "mainWindowShellParts.hpp"
#include "modalReveal.hpp"
#include "AssistantSettingsDialog.hpp"
#include "SettingsDialog.hpp"
#include "keySeq.hpp"
#include "InfoDialog.hpp"
#include "ToolbarLookDialog.hpp"
#include "Notifications.hpp"
#include "ChatSessionController.hpp"
#include "ShortcutsDialog.hpp"
#include "OpenInTargetsDialog.hpp"
#include "ChatDock.hpp"

#include <QKeySequence>
#include <QToolButton>
#include <functional>

namespace stencil::gui {

  // llm-contract.md §5. The gear sits in the dock's "…" menu, closed by now — so the "…" anchors the flight.
  void SettingsDialogs::openAssistantSettings() {
    openAssistantSettingsFrom(hooks.chatDock() ? hooks.chatDock()->moreButton() : nullptr);
  }

  void SettingsDialogs::openAssistantSettingsFrom(QWidget* anchor, const QRect& anchorRect) {
    // While a paired host's assistant answers here (§6c) its settings are the host's: there are none to open.
    if (const QString why = hooks.chat() ? hooks.chat()->assistantLock() : QString(); !why.isEmpty()) return hooks.notify()->info(why);
    // The WINDOW, whichever door opened it: exec() centres a dialog on its parent's window, and the
    // outside-press catcher covers only that window, so a floating chat is never the parent.
    AssistantSettingsDialog dlg(*hooks.settings, hooks.window);
    wireWindowSwitching(dlg, hooks.popover->getDialogActions(), hooks.acts->assistantSettings);
    support::revealDialog(dlg, anchor, anchorRect);
    if (dlg.exec() == QDialog::Accepted) hooks.applySettings(dlg.result());
  }

  void SettingsDialogs::openSettings() {
    SettingsDialog dlg(*hooks.settings, hooks.window);
    // Live-apply: every row persists itself as it changes; no Save/Cancel. Laid over the LIVE settings,
    // so a toolbar change made while it stands open (side by side) is never put back.
    const auto overLive = [this, &dlg] { Settings s = *hooks.settings; dlg.applyTo(s); return s; };
    dlg.setOnChange([this, overLive](const Settings&) { if (hooks.settleAccentPreview) hooks.settleAccentPreview(); hooks.applySettings(overLive()); });
    dlg.setAccentPreview(hooks.previewAccent);
    QObject::connect(&dlg, &SettingsDialog::visualsReset, hooks.window,
                     [this] { hooks.notify()->success(QStringLiteral("Visual defaults reset")); });
    hooks.execPopover(dlg, hooks.acts->settings);
    // Settle-up catches a field left mid-edit; skipped when nothing changed.
    const Settings settled = overLive();
    if (fileStore::settingsToJson(settled) != fileStore::settingsToJson(*hooks.settings))
      hooks.applySettings(settled);
  }

  void SettingsDialogs::openInfo() {
    InfoDialog dlg(hooks.window);
    QObject::connect(&dlg, &InfoDialog::toast, hooks.window, [this](const QString& text, bool fail) { fail ? hooks.notify()->error(text) : hooks.notify()->success(text); });
    hooks.execPopover(dlg, hooks.acts->info);   // the controls/shortcuts window grows out of its icon too
  }

  void SettingsDialogs::openToolbarLook() {
    ToolbarLookDialog dlg(hooks.settings->toolbarLayout, hooks.window);
    if (hooks.execPopover(dlg, hooks.acts->toolbars) != QDialog::Accepted) return;
    Settings s = *hooks.settings;
    s.toolbarLayout = dlg.result();
    hooks.applySettings(s);
  }

  void SettingsDialogs::openShortcuts() {
    // Config order (the browser walks HOTKEY_DEFS).
    QVector<ShortcutsDialog::Entry> entries;
    for (const QString& id : hooks.keys->order) {
      ShortcutsDialog::Entry e;
      e.id = id;
      e.label = hooks.keys->labels.value(id);
      e.defaultSeq = hooks.keys->defaults.value(id);
      e.currentSeq = hooks.keys->bound.value(id, e.defaultSeq);
      entries.push_back(e);
    }
    ShortcutsDialog dlg(entries, hooks.window);
    // Live-apply (browser hotkeys.save parity); Close is the only way out.
    QObject::connect(&dlg, &ShortcutsDialog::overridesChanged, hooks.window,
                     [this, &dlg] { applyHotkeyOverrides(dlg.overrides()); });
    QObject::connect(&dlg, &ShortcutsDialog::allReset, hooks.window,
                     [this] { hooks.notify()->success(QStringLiteral("Hotkeys reset to defaults")); });
    QObject::connect(&dlg, &ShortcutsDialog::conflict, hooks.window,
                     [this](const QString& msg) { hooks.notify()->error(msg); });
    QObject::connect(&dlg, &ShortcutsDialog::toast, hooks.window, [this](const QString& text, bool fail) { fail ? hooks.notify()->error(text) : hooks.notify()->success(text); });
    hooks.execPopover(dlg, hooks.acts->shortcuts);   // grows out of its icon too
  }

  void SettingsDialogs::openInTargets() {
    OpenInTargetsDialog dlg(hooks.settings->browserBaseUrl, hooks.settings->telegramBotUsername, hooks.window);
    hooks.execPopover(dlg, hooks.acts->openInTargets);
    if (dlg.result() != QDialog::Accepted) return;
    Settings s = *hooks.settings;
    s.browserBaseUrl = dlg.browserUrl();
    s.telegramBotUsername = dlg.botUsername();
    hooks.applySettings(s);
    hooks.refreshActions();   // Open In… shows or hides with its targets
  }

  void SettingsDialogs::applyHotkeyOverrides(const QHash<QString, QString>& overrides) {
    hooks.keys->bound = hooks.keys->defaults;
    for (auto it = overrides.begin(); it != overrides.end(); ++it)
      hooks.keys->bound.insert(it.key(), it.value());
    if (!hooks.incognito()) fileStore::saveHotkeys(overrides);  // incognito suppresses

    // Warn (still apply) on a duplicate binding, as the browser does; PortableText so equivalent spellings collide.
    QHash<QString, QString> seen;  // normalized seq -> first id using it
    for (auto it = hooks.keys->bound.begin(); it != hooks.keys->bound.end(); ++it) {
      const QString seq =
          QKeySequence(it.value()).toString(QKeySequence::PortableText);
      if (seq.isEmpty()) continue;  // unset bindings are never duplicates
      const auto prior = seen.constFind(seq);
      if (prior != seen.constEnd()) {
        auto label = [this](const QString& id) {
          const QString l = hooks.keys->labels.value(id);
          return l.isEmpty() ? id : l;
        };
        // Error is the strongest cue Notifications has; only the shown seq is native.
        const QString shown = QKeySequence(seq).toString(QKeySequence::NativeText);
        hooks.notify()->error(QString("Duplicate shortcut: '%1' is bound to %2 and %3")
                           .arg(shown, label(prior.value()), label(it.key())));
        break;  // one warning is enough; still applies below
      }
      seen.insert(seq, it.key());
    }

    // platformizeSeq keeps the delete combos on the macOS Backspace key.
    for (auto it = hooks.keys->actions.begin(); it != hooks.keys->actions.end(); ++it) {
      const QString seq = hooks.keys->bound.value(it.key(), hooks.keys->defaults.value(it.key()));
      it.value()->setShortcut(QKeySequence(platformizeSeq(qtKeySeq(seq))));
    }
    hooks.refreshActions();   // the drawing toggle's key belongs to whichever of Start / Stop is live
  }

}  // namespace stencil::gui
