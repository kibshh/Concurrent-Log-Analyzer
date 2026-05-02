#include "LogParser.h"
#include "Stats.h"
#include "Worker.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Options {
    std::string file;
    std::size_t threads = 1;
    std::string level_filter;
    std::size_t top_n = 5;
};

[[noreturn]] void usage(const char* prog, int code) {
    std::cerr
        << "Usage: " << prog << " <log_file> --threads <N> [--level <LEVEL>] [--top <N>]\n"
        << "  <log_file>          Path to the log file to analyze.\n"
        << "  --threads <N>       Number of worker threads (>= 1).\n"
        << "  --level  <LEVEL>    Only process lines containing LEVEL (e.g. ERROR).\n"
        << "  --top    <N>        Show top N most frequent messages (default 5).\n";
    std::exit(code);
}

Options parseArgs(int argc, char** argv) {
    if (argc < 2) usage(argv[0], 1);

    Options opts;
    opts.file = argv[1];

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* name) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "missing value for " << name << "\n";
                usage(argv[0], 1);
            }
            return argv[++i];
        };

        if (a == "--threads") {
            try {
                long n = std::stol(next("--threads"));
                if (n <= 0) throw std::out_of_range("threads must be > 0");
                opts.threads = static_cast<std::size_t>(n);
            } catch (const std::exception& e) {
                std::cerr << "invalid --threads: " << e.what() << "\n";
                usage(argv[0], 1);
            }
        } else if (a == "--level") {
            opts.level_filter = next("--level");
        } else if (a == "--top") {
            try {
                long n = std::stol(next("--top"));
                if (n < 0) throw std::out_of_range("top must be >= 0");
                opts.top_n = static_cast<std::size_t>(n);
            } catch (const std::exception& e) {
                std::cerr << "invalid --top: " << e.what() << "\n";
                usage(argv[0], 1);
            }
        } else if (a == "-h" || a == "--help") {
            usage(argv[0], 0);
        } else {
            std::cerr << "unknown argument: " << a << "\n";
            usage(argv[0], 1);
        }
    }
    return opts;
}

void printReport(const logan::Stats& stats, std::size_t top_n,
                 std::chrono::milliseconds elapsed) {
    std::cout << "=== Log Analysis Report ===\n";
    std::cout << "Total lines processed: " << stats.totalLines() << "\n";
    std::cout << "Elapsed: " << elapsed.count() << " ms\n\n";

    std::cout << "Log levels:\n";
    if (stats.levelCounts().empty()) {
        std::cout << "  (none detected)\n";
    } else {
        for (const auto& [level, count] : stats.levelCounts()) {
            std::cout << "  " << level << ": " << count << "\n";
        }
    }

    std::cout << "\nTop " << top_n << " messages:\n";
    auto top = stats.topMessages(top_n);
    if (top.empty()) {
        std::cout << "  (no messages)\n";
        return;
    }
    int rank = 1;
    for (const auto& [msg, count] : top) {
        std::cout << "  " << rank++ << ". [" << count << "] " << msg << "\n";
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const auto opts = parseArgs(argc, argv);

        const auto t0 = std::chrono::steady_clock::now();

        logan::LogParser parser(opts.file);
        parser.load();

        const auto chunks = parser.partition(opts.threads);

        logan::SynchronizedStats global;
        std::vector<std::thread> pool;
        pool.reserve(chunks.size());

        for (const auto& chunk : chunks) {
            pool.emplace_back([&, chunk]() {
                logan::Worker worker(parser.lines(), chunk, opts.level_filter);
                // Local accumulation — single merge into the shared stats per thread.
                logan::Stats local = worker.run();
                global.merge(local);
            });
        }
        for (auto& t : pool) t.join();

        auto merged = global.take();

        const auto t1 = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0);

        printReport(merged, opts.top_n, elapsed);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 2;
    }
}
