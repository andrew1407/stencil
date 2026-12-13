#pragma once
#include <string>
#include <string_view>

// The browser's duplicate-name fold, port of `String(name).trim().toLowerCase()` in
// browser/js/core/project/meta/projectNaming.js, over UTF-8: the trim strips what JS trim strips
// and the lower case is the full Unicode one, a capital sigma taking its final form at a word's
// end. The tables are generated from Node by tools/unicode/genNameFold.mjs; bytes that are no
// UTF-8 pass through as they are.
namespace stencil::core {

  // JS String.prototype.trim.
  std::string_view trimName(std::string_view utf8);

  // trimName, then JS String.prototype.toLowerCase.
  std::string foldName(std::string_view utf8);

}  // namespace stencil::core
