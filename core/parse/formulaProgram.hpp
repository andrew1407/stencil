#pragma once
#include "formulaContext.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The formula grammar of formulaParser.hpp, compiled. Twin: compileFormula in
// browser/js/core/parse/formulaEngine.js.
namespace stencil::core {

  /* A formula compiled once to postfix steps, run per point: the same operations in the same
   * order as one evaluate(), so each result is the identical double. A name resolves per run. */
  struct FormulaProgram {
    enum class Op : std::uint8_t { NUM, NAME, NEG, ADD, SUB, MUL, DIV, POW };
    struct Step {
      Op op;
      double num;
      std::uint32_t name;
    };
    std::vector<Step> steps;
    std::vector<std::string> names;
    bool ok = false;

    // Not ok on a syntax error, past MAX_CHARS or past the depth cap.
    static FormulaProgram compile(const std::string& expr);
    // A finite result, else nullopt; `stack` is the caller's scratch, reused across runs.
    std::optional<double> run(char varName, double varValue, const FormulaContext& ctx,
                              std::vector<double>& stack) const;
  };

}  // namespace stencil::core
