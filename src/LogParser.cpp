#include "LogParser.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace logan {

LogParser::LogParser(std::string path) : path_(std::move(path)) {}

void LogParser::load() {
    std::ifstream in(path_);
    if (!in) {
        throw std::runtime_error("cannot open file: " + path_);
    }

    lines_.clear();
    std::string line;
    while (std::getline(in, line)) {
        // Remove /r on some platforms (Windows)
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines_.push_back(std::move(line));
        line.clear();
    }
}

std::vector<Chunk> LogParser::partition(std::size_t n) const {
    if (n == 0) n = 1;
    const std::size_t total = lines_.size();
    const std::size_t workers = std::min(n, std::max<std::size_t>(total, 1));

    std::vector<Chunk> chunks;
    chunks.reserve(workers);

    const std::size_t base = total / workers;
    const std::size_t rem = total % workers;

    std::size_t cursor = 0;
    for (std::size_t i = 0; i < workers; ++i) {
        const std::size_t size = base + (i < rem ? 1 : 0);
        chunks.push_back({cursor, cursor + size});
        cursor += size;
    }
    return chunks;
}

}  // namespace logan
