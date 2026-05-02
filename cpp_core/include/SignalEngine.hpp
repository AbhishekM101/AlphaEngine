#pragma once

#include <deque>
#include <cstddef>
#include <optional>

#include "OrderBook.hpp"

namespace alphaengine {

struct SignalSnapshot {
    double mid               = 0.0;
    double vwap              = 0.0;
    double momentum          = 0.0;   // (mid - rolling VWAP) / rolling VWAP
    double bollinger_z       = 0.0;   // (mid - SMA) / sigma
    double order_flow_imb    = 0.0;   // (bidVol - askVol) / (bidVol + askVol)
    std::size_t samples      = 0;
};

// Rolling-window signal engine. Thread-compatible (single producer).
class SignalEngine {
public:
    SignalEngine(std::size_t window          = 200,
                 std::size_t book_depth      = 10);

    // Push a new tick (called every book update). Returns the latest signals.
    SignalSnapshot onBookUpdate(const OrderBook& book);

    [[nodiscard]] std::size_t window() const { return window_; }

private:
    std::size_t window_;
    std::size_t book_depth_;

    // Rolling accumulators for Bollinger bands and momentum VWAP.
    std::deque<double> mids_;
    std::deque<double> tick_vwaps_;      // per-tick book-VWAP over depth
    std::deque<double> tick_weights_;    // total size used for the VWAP
    double sum_mid_       = 0.0;
    double sum_mid_sq_    = 0.0;
    double sum_wvwap_num_ = 0.0;         // sum(vwap_i * weight_i)
    double sum_wvwap_den_ = 0.0;         // sum(weight_i)
};

} // namespace alphaengine
