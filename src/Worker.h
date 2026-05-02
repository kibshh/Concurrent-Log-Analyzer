#pragma once

#include "LogParser.h"
#include "Stats.h"

#include <string>
#include <vector>

namespace logan {

class Worker {
public:
    Worker(const std::vector<std::string>& lines, Chunk chunk,
           std::string level_filter = {}, bool normalize_messages = true);

    // Processes the assigned chunk and returns local stats.
    // Local-only accumulation — no shared state touched here.
    Stats run() const;

private:
    const std::vector<std::string>& lines_;
    Chunk chunk_;
    std::string level_filter_;
    bool normalize_messages_;
};

}  // namespace logan
