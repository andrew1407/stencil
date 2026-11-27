#pragma once
// Why a typed op plan may not run on someone else's behalf (contracts/pair §6b/§6c): a viewer's turn may change
// nothing, and a guest's message may run only the ops it is allowed, never variants (result files beside the
// host's picture). Pure over the typed plan.
#include "opRegistry.hpp"

#include <QString>
#include <QStringList>
#include <algorithm>
#include <optional>

namespace stencil::llm {

  // '' when `plan` may run: `note` empty, or no work in it; `note` alone refuses any work; with `ops`, an op
  // outside them or any variant refuses it whole.
  inline QString planRefusal(const OpPlan& plan, const QString& note, const std::optional<QStringList>& ops) {
    if (note.isEmpty() || (plan.actions.isEmpty() && plan.variants.isEmpty())) return QString();
    if (!ops || !plan.variants.isEmpty()) return note;
    const auto allowed = [&ops](const Action& a) { return ops->contains(opName(a.op)); };
    return std::all_of(plan.actions.begin(), plan.actions.end(), allowed) ? QString() : note;
  }

}  // namespace stencil::llm
