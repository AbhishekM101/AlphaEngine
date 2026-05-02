#pragma once

#include <map>
#include <mutex>
#include <vector>
#include <functional>
#include <cstddef>
#include <optional>

namespace alphaengine {

struct Level {
    double price;
    double quantity;
};

struct TopOfBook {
    double bid_price  = 0.0;
    double bid_qty    = 0.0;
    double ask_price  = 0.0;
    double ask_qty    = 0.0;

    [[nodiscard]] double mid()    const { return 0.5 * (bid_price + ask_price); }
    [[nodiscard]] double spread() const { return ask_price - bid_price; }
    [[nodiscard]] bool   valid()  const { return bid_price > 0.0 && ask_price > 0.0; }
};

// Thread-safe L2 order book. Bids sorted descending, asks ascending.
class OrderBook {
public:
    OrderBook() = default;

    // Apply a batch of price-level updates. A quantity of zero removes the level.
    void applyBids(const std::vector<Level>& levels);
    void applyAsks(const std::vector<Level>& levels);

    // Replace the entire book (used for snapshots / partial-depth streams).
    void replaceBids(const std::vector<Level>& levels);
    void replaceAsks(const std::vector<Level>& levels);

    [[nodiscard]] TopOfBook top() const;

    // Aggregate quantity for the first `depth` levels on each side.
    [[nodiscard]] double bidVolume(std::size_t depth) const;
    [[nodiscard]] double askVolume(std::size_t depth) const;

    // Volume-weighted average price across top `depth` levels (both sides).
    [[nodiscard]] std::optional<double> microVwap(std::size_t depth) const;

private:
    mutable std::mutex mu_;
    std::map<double, double, std::greater<double>> bids_;
    std::map<double, double>                        asks_;
};

} // namespace alphaengine
