#include "OrderBook.hpp"

#include <algorithm>
#include <cmath>

namespace alphaengine {

namespace {

template <typename Map>
void applyUpdates(Map& book, const std::vector<Level>& levels) {
    for (const auto& lv : levels) {
        if (lv.quantity <= 0.0) {
            book.erase(lv.price);
        } else {
            book[lv.price] = lv.quantity;
        }
    }
}

template <typename Map>
void replaceBook(Map& book, const std::vector<Level>& levels) {
    book.clear();
    for (const auto& lv : levels) {
        if (lv.quantity > 0.0) {
            book.emplace(lv.price, lv.quantity);
        }
    }
}

} // namespace

void OrderBook::applyBids(const std::vector<Level>& levels) {
    std::lock_guard<std::mutex> lk(mu_);
    applyUpdates(bids_, levels);
}

void OrderBook::applyAsks(const std::vector<Level>& levels) {
    std::lock_guard<std::mutex> lk(mu_);
    applyUpdates(asks_, levels);
}

void OrderBook::replaceBids(const std::vector<Level>& levels) {
    std::lock_guard<std::mutex> lk(mu_);
    replaceBook(bids_, levels);
}

void OrderBook::replaceAsks(const std::vector<Level>& levels) {
    std::lock_guard<std::mutex> lk(mu_);
    replaceBook(asks_, levels);
}

TopOfBook OrderBook::top() const {
    std::lock_guard<std::mutex> lk(mu_);
    TopOfBook t;
    if (!bids_.empty()) {
        const auto& b = *bids_.begin();
        t.bid_price = b.first;
        t.bid_qty   = b.second;
    }
    if (!asks_.empty()) {
        const auto& a = *asks_.begin();
        t.ask_price = a.first;
        t.ask_qty   = a.second;
    }
    return t;
}

double OrderBook::bidVolume(std::size_t depth) const {
    std::lock_guard<std::mutex> lk(mu_);
    double sum = 0.0;
    std::size_t n = 0;
    for (const auto& [px, qty] : bids_) {
        if (n++ >= depth) break;
        sum += qty;
    }
    return sum;
}

double OrderBook::askVolume(std::size_t depth) const {
    std::lock_guard<std::mutex> lk(mu_);
    double sum = 0.0;
    std::size_t n = 0;
    for (const auto& [px, qty] : asks_) {
        if (n++ >= depth) break;
        sum += qty;
    }
    return sum;
}

std::optional<double> OrderBook::microVwap(std::size_t depth) const {
    std::lock_guard<std::mutex> lk(mu_);
    double num = 0.0, den = 0.0;
    std::size_t n = 0;
    for (const auto& [px, qty] : bids_) {
        if (n++ >= depth) break;
        num += px * qty;
        den += qty;
    }
    n = 0;
    for (const auto& [px, qty] : asks_) {
        if (n++ >= depth) break;
        num += px * qty;
        den += qty;
    }
    if (den <= 0.0) return std::nullopt;
    return num / den;
}

} // namespace alphaengine
