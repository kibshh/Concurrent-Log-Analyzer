#include "Worker.h"

#include <utility>

namespace logan {

Worker::Worker(const std::vector<std::string>& lines, Chunk chunk,
               std::string level_filter, bool normalize_messages)
    : lines_(lines), chunk_(chunk),
      level_filter_(std::move(level_filter)),
      normalize_messages_(normalize_messages) {}

Stats Worker::run() const {
    Stats local(normalize_messages_);
    for (std::size_t i = chunk_.begin; i < chunk_.end; ++i) {
        const auto& line = lines_[i];
        if (!level_filter_.empty() && line.find(level_filter_) == std::string::npos) {
            continue;
        }
        local.countLine(line);
    }
    return local;
}

}  // namespace logan
