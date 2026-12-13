#pragma once
#include "jsText.hpp"
#include "jsonReader.hpp"
#include "jsonWriter.hpp"
#include "../repoFiles.hpp"

#include <filesystem>
#include <map>
#include <string>

// The op-plan corpus as the core suites read it: the canonical registry under common/config/llm/,
// its fixtures under common/fixtures/llm/, each case's text built the way genOpPlanFixtures.mjs does.
namespace opplanCorpus {

  inline std::filesystem::path llmDir() { return repoFiles::root() / "common" / "config" / "llm"; }
  inline std::filesystem::path llmFixturesDir() { return repoFiles::root() / "common" / "fixtures" / "llm"; }

  inline std::string registryText() { return repoFiles::read(llmDir() / "opRegistry.json"); }

  inline stencil::core::json::Value readFile(const std::filesystem::path& p) {
    return stencil::core::json::readJson(repoFiles::read(p)).value;
  }

  inline std::string fromBase64(const std::string& s) {
    std::string out;
    unsigned val = 0;
    int bits = -8;
    for (unsigned char c : s) {
      int d = -1;
      if (c >= 'A' && c <= 'Z') d = c - 'A';
      else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
      else if (c >= '0' && c <= '9') d = c - '0' + 52;
      else if (c == '+') d = 62;
      else if (c == '/') d = 63;
      if (d < 0) continue;
      val = ((val << 6) | static_cast<unsigned>(d)) & 0xFFFFFFu;
      bits += 6;
      if (bits >= 0) {
        out.push_back(static_cast<char>((val >> bits) & 0xFF));
        bits -= 8;
      }
    }
    return out;
  }

  // A case's reply bytes: `inputBase64` raw, else `parts`, else `input` verbatim or as
  // JSON.stringify writes it — a lone surrogate then arrives as TextEncoder's U+FFFD.
  inline std::string caseText(const stencil::core::json::Value& c) {
    using namespace stencil::core::json;
    if (const Value* b = c.get("inputBase64")) return fromBase64(b->text);
    std::string text;
    if (const Value* parts = c.get("parts")) {
      for (const Value& p : parts->items)
        for (int i = 0; i < static_cast<int>(p.items[1].number); ++i) text += p.items[0].text;
    } else if (const Value* in = c.get("input")) {
      text = in->isString() ? in->text : toJson(*in, LoneSurrogates::ESCAPE);
    }
    return wellFormed(text);
  }

  // name → case, per source bundle ("hand", "generated", "oracle").
  inline std::map<std::string, std::map<std::string, stencil::core::json::Value>> sources() {
    std::map<std::string, std::map<std::string, stencil::core::json::Value>> out;
    const std::map<std::string, std::filesystem::path> files{
        {"hand", llmFixturesDir() / "opPlan/cases.json"},
        {"generated", llmFixturesDir() / "opPlan/generated/cases.json"},
        {"oracle", llmFixturesDir() / "opPlan/oracle/inputs.json"},
    };
    for (const auto& [source, path] : files) {
      stencil::core::json::Value doc = readFile(path);
      if (const stencil::core::json::Value* cases = doc.get("cases"))
        for (const stencil::core::json::Value& c : cases->items)
          if (const stencil::core::json::Value* name = c.get("name")) out[source][name->text] = c;
    }
    return out;
  }

}  // namespace opplanCorpus
