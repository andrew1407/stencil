#pragma once
#include "types.hpp"

#include <array>
#include <string_view>

// Tokens -> statements, grouped into raw blocks. Port target: browser/js/core/script/parser.js.
namespace stencil::core::script {

  /* Resolved once by the parser, so nothing downstream re-compares words. Internal to the
   * C++: it never crosses the ABI. CROP..ROTATE_LINE is the contiguous edit set. */
  enum class Directive {
    NONE = 0,
    SOURCE,
    STENCIL,
    USE,
    SAVE,
    FRAME,
    UNDO,
    REDO,
    FIT,
    PAGE_FIT,      // @page-fit: @fit under its long name
    PAGE_ANCHOR,   // @page-anchor: the anchor alone, the fit kept
    CROP,
    FILTER,
    LINE,
    RECT,
    LAYOUT,
    TILT,
    ROTATE_LINE,
  };

  struct DirectiveWord {
    std::string_view word;
    Directive kind;
  };

  // In the order the JS twin's DIRECTIVES lists them — stc.tmLanguage.json asserts against it.
  inline constexpr std::array<DirectiveWord, 17> DIRECTIVE_WORDS = {{
      {"source", Directive::SOURCE},
      {"stencil", Directive::STENCIL},
      {"use", Directive::USE},
      {"crop", Directive::CROP},
      {"filter", Directive::FILTER},
      {"line", Directive::LINE},
      {"rect", Directive::RECT},
      {"layout", Directive::LAYOUT},
      {"save", Directive::SAVE},
      {"frame", Directive::FRAME},
      {"undo", Directive::UNDO},
      {"redo", Directive::REDO},
      {"fit", Directive::FIT},
      {"page-fit", Directive::PAGE_FIT},
      {"page-anchor", Directive::PAGE_ANCHOR},
      {"tilt", Directive::TILT},
      {"rotate-line", Directive::ROTATE_LINE},
  }};

  // @fit, @page-fit and @page-anchor: each lowers to the one FIT op.
  inline bool isFitDirective(Directive d) {
    return d == Directive::FIT || d == Directive::PAGE_FIT || d == Directive::PAGE_ANCHOR;
  }

  inline bool isEditDirective(Directive d) {
    return d >= Directive::CROP && d <= Directive::ROTATE_LINE;
  }

  struct Stmt {
    std::string directive;      // lower-cased, without '@' — "crop", "use", "source"…
    Directive kind = Directive::NONE;
    std::vector<Token> args;    // argument tokens, comments and separators removed
    bool opensBlock = false;    // a trailing ':'
    int line = 1;
    int col = 1;
    int len = 0;
    int callLine = 0;           // the outermost `@use stencil` that expanded it; 0 = written
    int callCol = 0;
    int callLen = 0;
  };

  // A `@stencil name …:` definition. `arity` is the highest @n its body references.
  struct TemplateDef {
    std::string name;
    std::vector<Stmt> body;
    int arity = 0;
    int line = 1;
    int col = 1;
    int len = 0;
    bool used = false;
  };

  struct RawBlock {
    Stmt header;                // directive "" for the implicit project block
    std::vector<Stmt> body;
    bool implicit = true;
  };

  struct ParseResult {
    std::vector<RawBlock> blocks;
    std::vector<TemplateDef> templates;
    std::vector<Diagnostic> diagnostics;
  };

  ParseResult parseScript(const std::vector<Token>& tokens);

}  // namespace stencil::core::script
