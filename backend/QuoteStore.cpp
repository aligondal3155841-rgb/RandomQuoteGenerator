#include "QuoteStore.h"
#include <ctime>
#include <fstream>

QuoteStore::QuoteStore(const std::string& path) : rng_(static_cast<unsigned>(std::time(nullptr))) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t bar = line.rfind('|');
        if (bar != std::string::npos && bar > 0)
            quotes_.push_back({line.substr(0, bar), line.substr(bar + 1)});
    }
}

int QuoteStore::randomIndex(int last) {
    int count = static_cast<int>(quotes_.size());
    if (count < 2) return 0;
    bool skip = last >= 0 && last < count;
    int pick = std::uniform_int_distribution<int>(0, count - (skip ? 2 : 1))(rng_);
    if (skip && pick >= last) ++pick;
    return pick;
}
