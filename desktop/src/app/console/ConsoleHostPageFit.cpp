// `/fit [fit [anchor]]`: how the image sits on its page, set through the toolbar's two combos
// (EditorView::applyPageFit) as a pick there would. Browser twin: the console's fit handler
// over js/core/parse/pageFit.js.
#include "ConsoleHost.hpp"
#include "MainWindow.hpp"
#include "consoleCommands.hpp"
#include "consoleGrammar.hpp"
#include "pageFitCore.hpp"

#include <algorithm>

namespace stencil::gui {

  namespace {
    QString withAnchor(const QString& fit, const QString& anchor) {
      return model::isPlaceFit(fit) ? fit + QStringLiteral(" at ") + anchor : fit;
    }
    // A row of keys with the current one starred.
    QString marked(const QString& title, const QStringList& keys, const QString& current) {
      QStringList out;
      for (const QString& k : keys) out << (k == current ? QLatin1Char('*') + k : k);
      return title + out.join(QLatin1Char(' '));
    }
    // The key a word names, any case; "" when none does.
    QString keyOf(const QStringList& keys, const QString& word) {
      const auto hit = std::find_if(keys.cbegin(), keys.cend(),
                                    [&word](const QString& k) { return k.compare(word, Qt::CaseInsensitive) == 0; });
      return hit == keys.cend() ? QString() : *hit;
    }
  }  // namespace

  QStringList ConsoleHost::fit(const QStringList& words, QString* err) {
    const QString fit = model::canonicalPageFit(w.settings.pageFit);
    const QString anchor = model::canonicalPageAnchor(w.settings.pageAnchor);
    if (words.isEmpty())
      return {QStringLiteral("page fit: ") + withAnchor(fit, anchor),
              marked(QStringLiteral("fits: "), model::pageFitKeys(), fit),
              marked(QStringLiteral("anchors: "), model::pageAnchorKeys(), anchor)};
    const QString wantFit = keyOf(model::pageFitKeys(), words[0]);
    if (wantFit.isEmpty() || words.size() > 2) {
      *err = QStringLiteral("no page fit '%1' — '/fit' lists them").arg(words.join(QLatin1Char(' ')));
      return {};
    }
    const QString wantAnchor = words.size() > 1 ? keyOf(model::pageAnchorKeys(), words[1]) : anchor;
    if (wantAnchor.isEmpty()) {
      *err = QStringLiteral("no anchor '%1' — '/fit' lists them").arg(words[1]);
      return {};
    }
    w.parts.view.applyPageFit(wantFit, wantAnchor);
    return {QStringLiteral("page fit set to ") + withAnchor(w.settings.pageFit, w.settings.pageAnchor)};
  }

  void registerFitCommand(QHash<QString, ConsoleHandler>& t) {
    t.insert(QStringLiteral("fit"), [](ConsoleContext& ctx, const QString& arg, support::ConsoleDone done) {
      QString err;
      const QStringList lines = ctx.host.fit(support::splitConsoleWords(arg), &err);
      done(err.isEmpty() ? support::ConsoleOutput::plain(lines) : support::ConsoleOutput::error(err));
    });
  }

}  // namespace stencil::gui
