#pragma once
#include "ProjectMeta.hpp"
#include "text.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// In-memory project registry + expiry rules. Port of the *pure* parts of
// browser/js/core/project/store/projectsStore.js; serialization and file I/O live in the adapters.
namespace stencil::core {

  class ProjectsStore {
   public:
    static constexpr long long DAY_MS = 24LL * 60 * 60 * 1000;
    // The default refresh period and the "week" preset (browser EXPIRY_MS).
    static constexpr long long EXPIRY_MS = 7 * DAY_MS;
    // Browser WARN_MS.
    static constexpr long long WARN_MS = DAY_MS;
    static constexpr const char* DEFAULT_PERIOD = "week";

    // Fixed durations (month=30d, year=365d) so the C++ and JS ports agree with no
    // calendar library. Row for row the PERIOD_MS of browser/js/core/project/meta/projectPeriods.js.
    static constexpr std::array<Keyed<long long>, 7> PERIOD_MS = {{
        {"day", DAY_MS},
        {"week", EXPIRY_MS},
        {"fortnight", 14 * DAY_MS},
        {"month", 30 * DAY_MS},
        {"3month", 90 * DAY_MS},
        {"6month", 180 * DAY_MS},
        {"year", 365 * DAY_MS},
    }};

    // Unknown / empty is one week.
    static long long periodMs(const std::string& period);
    static long long addPeriod(long long from, const std::string& period);

    static bool shouldPersist(const std::optional<std::string>& activeId,
                              bool temporary);

    void load(std::vector<ProjectMeta> registry);

    std::vector<ProjectMeta> list() const;

    // list() without the copies; valid until the next mutation.
    std::vector<const ProjectMeta*> listRefs() const;

    // Insertion order, unsorted, and still holding the id-less rows list() drops.
    const std::vector<ProjectMeta>& getRegistry() const { return registry; }

    // Valid until the next mutation; nullptr for an unknown id.
    const ProjectMeta* find(const std::string& id) const;

    void remove(const std::string& id);

    void clearAll();

    // The largest stamp both sides hold exactly (JS Number.MAX_SAFE_INTEGER); a later one is clamped to it.
    static constexpr long long MAX_STAMP = 9007199254740991LL;
    // An expiresAt as it is stored, from the number a record holds: 0 stays 0 ("keep forever"),
    // a negative, tiny (under 1 ms) or non-finite one is -1 (expired), a later one is cut to whole
    // ms and clamped to MAX_STAMP. A record whose expiresAt is no number at all holds 0 (the adapter's).
    static long long expiryStamp(double raw) {
      if (raw == 0) return 0;  // keep forever
      if (!std::isfinite(raw) || raw < 1) return -1;
      return raw >= static_cast<double>(MAX_STAMP) ? MAX_STAMP : static_cast<long long>(raw);
    }

    // Expiry: all keyed on the stored expiresAt, where 0 is "keep forever" and a negative one expired.
    bool isExpired(const ProjectMeta& meta, long long now) const;
    std::optional<long long> expiresAt(const ProjectMeta& meta) const;

    // Due within WARN_MS; already-expired projects answer false.
    bool isExpiringSoon(const ProjectMeta& meta, long long now) const;

    std::vector<std::string> sweepExpired(long long now);

    // "p" + base36(now) + "_" + salt; `salt` stands in for the browser's Math.random().
    std::string createId(long long now, const std::string& salt) const;

    std::string defaultName() const;

    // Trimmed and case-folded as the browser folds a name (nameFold.hpp), ignoring `exceptId` (the project being renamed).
    bool nameExists(const std::string& name, const std::string& exceptId = {}) const;

    struct NameCheck {
      bool ok = false;
      std::string reason;  // human-readable rejection reason when !ok
    };
    // Characters. Callers that pre-trim a name clamp to this, never to a literal 80.
    static constexpr std::size_t MAX_NAME_LENGTH = 80;

    // Rejects empty / too-long / duplicate names with a reason.
    NameCheck validateName(const std::string& name, const std::string& exceptId = {}) const;

    // "Make a copy" naming (twin: projectNaming.js copySuffixName): one trailing "-copy" / "-copy(N)"
    // dropped, then "<base>-copy", "<base>-copy(1)", … — the first free, cut to MAX_NAME_LENGTH characters.
    std::string copySuffixName(const std::string& name) const;

   private:
    std::vector<ProjectMeta>::iterator findById(const std::string& id);
    std::vector<ProjectMeta>::const_iterator findById(const std::string& id) const;

    // First occurrence of an id wins, like the linear scan it replaces.
    void reindex();

    std::vector<ProjectMeta> registry;
    std::unordered_map<std::string, std::size_t> index;  // id -> position in registry
  };

}
