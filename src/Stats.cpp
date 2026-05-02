#include "Stats.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace logan {

namespace {

// Recognized log levels. Matched as whole tokens against each line.
constexpr std::array<std::string_view, 5> kKnownLevels = {
    "ERROR", "WARNING", "WARN", "INFO", "DEBUG"
};

std::string_view detectLevel(const std::string& line) {
    for (auto level : kKnownLevels) {
        auto pos = line.find(level);
        if (pos == std::string::npos) continue;
        // ensure level is a standalone word (not part of another word)
        const bool left_ok = (pos == 0) || !std::isalnum(static_cast<unsigned char>(line[pos - 1]));
        const std::size_t end = pos + level.size();
        const bool right_ok = (end == line.size()) || !std::isalnum(static_cast<unsigned char>(line[end]));
        if (left_ok && right_ok) return level;
    }
    return {};
}

}  // namespace

void Stats::countLine(const std::string& line) {
    ++total_lines_;
    if (line.empty()) return;

    auto level = detectLevel(line);
    if (!level.empty()) {
        ++level_counts_[std::string(level)];
    }
    ++message_counts_[line];
}

void Stats::merge(const Stats& other) {
    total_lines_ += other.total_lines_;
    for (const auto& [k, v] : other.level_counts_) level_counts_[k] += v;
    for (const auto& [k, v] : other.message_counts_) message_counts_[k] += v;
}

std::vector<std::pair<std::string, std::size_t>> Stats::topMessages(std::size_t n) const {
    std::vector<std::pair<std::string, std::size_t>> ranked(message_counts_.begin(), message_counts_.end());
    const std::size_t k = std::min(n, ranked.size());
    std::partial_sort(ranked.begin(), ranked.begin() + k, ranked.end(),
                      [](const auto& a, const auto& b) {
                          if (a.second != b.second) return a.second > b.second;
                          return a.first < b.first;
                      });
    ranked.resize(k);
    return ranked;
}

void SynchronizedStats::merge(const Stats& other) {
    std::lock_guard<std::mutex> lock(mu_);
    stats_.merge(other);
}

Stats SynchronizedStats::take() {
    std::lock_guard<std::mutex> lock(mu_);
    return std::move(stats_);
}

}  // namespace logan
