#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace logan {

struct Chunk {
    std::size_t begin;  // inclusive
    std::size_t end;    // exclusive
};

class LogParser {
public:
    explicit LogParser(std::string path);

    // Reads the whole file, one element per line. Throws std::runtime_error on failure.
    void load();

    // Splits [0, lines().size()) into n roughly-equal contiguous ranges.
    std::vector<Chunk> partition(std::size_t n) const;

    const std::vector<std::string>& lines() const { return lines_; }

private:
    std::string path_;
    std::vector<std::string> lines_;
};

}  // namespace logan
