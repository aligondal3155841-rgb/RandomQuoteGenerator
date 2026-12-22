#pragma once
#include <random>
#include <string>
#include <vector>

struct Quote {
    std::string text;
    std::string author;
};

// Loads quotes from a file and picks one at random.
class QuoteStore {
public:
    explicit QuoteStore(const std::string& path);
    bool empty() const { return quotes_.empty(); }
    // Returns a random index that differs from `last`.
    int randomIndex(int last);
    const Quote& get(int index) const { return quotes_[index]; }
private:
    std::vector<Quote> quotes_;
    std::mt19937 rng_;
};
