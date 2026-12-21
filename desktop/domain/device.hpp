// Qt-free domain rules, so they can be tested without a GUI toolkit.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace ow {

enum class Status { Offline, Online, Changed };

struct Change {
    std::string id;
    std::string category;
    std::string property;
    std::string previous;
    std::string current;
    std::string detectedAt;
    bool acknowledged = false;
};

struct Device {
    std::string id;
    std::string name;
    std::string type;
    std::string workspace;
    std::string group;
    std::string os;
    std::string lastSeen;
    std::string registered;
    bool connected = false;
    std::vector<Change> changes;

    int pendingChanges() const {
        return static_cast<int>(std::count_if(changes.begin(), changes.end(),
            [](const Change& c) { return !c.acknowledged; }));
    }

    Status status() const {
        if (pendingChanges() > 0) return Status::Changed;
        return connected ? Status::Online : Status::Offline;
    }

    bool acknowledge(std::string_view changeId) {
        for (auto& c : changes) {
            if (c.id == changeId && !c.acknowledged) {
                c.acknowledged = true;
                return true;
            }
        }
        return false;
    }
};

// ASCII-only case folding; the Qt layer passes UTF-8 and other scripts match exactly.
inline std::string lower(std::string_view s) {
    std::string out(s);
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

struct Filter {
    std::string workspace;  // empty means any
    std::string group;      // empty means any
    std::string query;
    int status = -1;        // -1 means any, otherwise a Status value

    bool matches(const Device& d) const {
        if (!workspace.empty() && d.workspace != workspace) return false;
        if (!group.empty() && d.group != group) return false;
        if (status >= 0 && static_cast<int>(d.status()) != status) return false;
        return query.empty() || lower(d.name + " " + d.type + " " + d.id).find(lower(query)) != std::string::npos;
    }
};

}  // namespace ow
