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

bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Skip a leading ISO 8601 datetime: YYYY-MM-DD[T ]HH:MM:SS[.fraction][±HH[:]MM | Z]
// Returns the index past the timestamp + any trailing space, or 0 if no match.
std::size_t skipIsoTimestamp(const std::string& s) {
    if (s.size() < 19) return 0;
    if (!isDigit(s[0]) || !isDigit(s[1]) || !isDigit(s[2]) || !isDigit(s[3])) return 0;
    if (s[4] != '-' || !isDigit(s[5]) || !isDigit(s[6]) || s[7] != '-') return 0;
    if (!isDigit(s[8]) || !isDigit(s[9])) return 0;
    if (s[10] != 'T' && s[10] != ' ') return 0;
    if (!isDigit(s[11]) || !isDigit(s[12]) || s[13] != ':') return 0;
    if (!isDigit(s[14]) || !isDigit(s[15]) || s[16] != ':') return 0;
    if (!isDigit(s[17]) || !isDigit(s[18])) return 0;

    std::size_t i = 19;
    if (i < s.size() && s[i] == '.') {
        ++i;
        while (i < s.size() && isDigit(s[i])) ++i;
    }
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
        ++i;
        while (i < s.size() && (isDigit(s[i]) || s[i] == ':')) ++i;
    } else if (i < s.size() && s[i] == 'Z') {
        ++i;
    }
    while (i < s.size() && s[i] == ' ') ++i;
    return i;
}

// Build a stable key for a log line by removing volatile parts that would
// otherwise prevent identical events from collapsing: the leading ISO
// timestamp and any bracketed numeric PID like "[1746]" -> "[PID]".
std::string normalizeMessage(const std::string& line) {
    const std::size_t start = skipIsoTimestamp(line);

    std::string out;
    out.reserve(line.size() - start);

    for (std::size_t i = start; i < line.size();) {
        if (line[i] == '[') {
            std::size_t j = i + 1;
            while (j < line.size() && isDigit(line[j])) ++j;
            if (j > i + 1 && j < line.size() && line[j] == ']') {
                out += "[PID]";
                i = j + 1;
                continue;
            }
        }
        out += line[i];
        ++i;
    }
    return out;
}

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

Stats::Stats(bool normalize_messages) : normalize_messages_(normalize_messages) {}

void Stats::countLine(const std::string& line) {
    ++total_lines_;
    if (line.empty()) return;

    auto level = detectLevel(line);
    if (!level.empty()) {
        ++level_counts_[std::string(level)];
    }

    if (normalize_messages_) {
        ++message_counts_[normalizeMessage(line)];
    } else {
        ++message_counts_[line];
    }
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
