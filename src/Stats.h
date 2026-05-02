#pragma once

#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace logan {

class Stats {
public:
    explicit Stats(bool normalize_messages = true);

    void countLine(const std::string& line);

    void merge(const Stats& other);

    std::size_t totalLines() const { return total_lines_; }
    const std::unordered_map<std::string, std::size_t>& levelCounts() const { return level_counts_; }
    const std::unordered_map<std::string, std::size_t>& messageCounts() const { return message_counts_; }

    std::vector<std::pair<std::string, std::size_t>> topMessages(std::size_t n) const;

private:
    bool normalize_messages_ = true;
    std::size_t total_lines_ = 0;
    std::unordered_map<std::string, std::size_t> level_counts_;
    std::unordered_map<std::string, std::size_t> message_counts_;
};

class SynchronizedStats {
public:
    void merge(const Stats& other);
    Stats take();

private:
    std::mutex mu_;
    Stats stats_;
};

}  // namespace logan
