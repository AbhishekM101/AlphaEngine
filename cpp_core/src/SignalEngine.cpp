#include "SignalEngine.hpp"

#include <algorithm>
#include <cmath>

namespace alphaengine {

SignalEngine::SignalEngine(std::size_t window, std::size_t book_depth)
    : window_(window), book_depth_(book_depth) {}

SignalSnapshot SignalEngine::onBookUpdate(const OrderBook& book) {
    SignalSnapshot s;

    const auto tob = book.top();
    if (!tob.valid()) return s;

    const double mid = tob.mid();
    const double bv  = book.bidVolume(book_depth_);
    const double av  = book.askVolume(book_depth_);
    const double weight = bv + av;
    const auto vwap_opt = book.microVwap(book_depth_);
    if (!vwap_opt || weight <= 0.0) return s;
    const double vwap = *vwap_opt;

    // --- Update rolling state -------------------------------------------------
    mids_.push_back(mid);
    sum_mid_    += mid;
    sum_mid_sq_ += mid * mid;

    tick_vwaps_.push_back(vwap);
    tick_weights_.push_back(weight);
    sum_wvwap_num_ += vwap * weight;
    sum_wvwap_den_ += weight;

    while (mids_.size() > window_) {
        const double m  = mids_.front();
        sum_mid_    -= m;
        sum_mid_sq_ -= m * m;
        mids_.pop_front();

        const double v  = tick_vwaps_.front();
        const double w  = tick_weights_.front();
        sum_wvwap_num_ -= v * w;
        sum_wvwap_den_ -= w;
        tick_vwaps_.pop_front();
        tick_weights_.pop_front();
    }

    const std::size_t n = mids_.size();
    s.samples = n;
    s.mid     = mid;

    // Rolling VWAP across the window, weighted by book size each tick.
    const double roll_vwap = sum_wvwap_den_ > 0.0 ? sum_wvwap_num_ / sum_wvwap_den_ : mid;
    s.vwap     = roll_vwap;
    s.momentum = roll_vwap > 0.0 ? (mid - roll_vwap) / roll_vwap : 0.0;

    // Bollinger z-score.
    if (n >= 2) {
        const double mean = sum_mid_ / static_cast<double>(n);
        const double var  = std::max(0.0, sum_mid_sq_ / static_cast<double>(n) - mean * mean);
        const double sd   = std::sqrt(var);
        s.bollinger_z = sd > 1e-12 ? (mid - mean) / sd : 0.0;
    }

    // Order-flow imbalance at the top `book_depth_` levels.
    s.order_flow_imb = (bv + av) > 0.0 ? (bv - av) / (bv + av) : 0.0;

    return s;
}

} // namespace alphaengine
