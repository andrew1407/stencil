#pragma once
// The destiny emblems by icon name, as part lists (shapes.hpp) the painter (../icons.cpp) outlines and fills in
// silver. Twins of browser/js/ui/destiny/runes/editing.js, documents.js and chrome.js, part for part.
#include "shapes.hpp"

#include <QHash>

namespace stencil::support::runes {

  using RuneTable = QHash<QString, Rune>;

  // The drawing tools: chevrons, blades, ticks, the cross, crop brackets, turns and the shape handles.
  RuneTable editingRunes();
  // Files and projects: urns, pages, boards, folders, layers, flags and pins.
  RuneTable documentRunes();
  // The window and its talk: moon and sun, corners, links, locks, cogs, seals, eyes, nodes and speech plates.
  RuneTable chromeRunes();

}  // namespace stencil::support::runes
