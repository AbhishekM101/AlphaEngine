#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

#include "OrderBook.hpp"

namespace alphaengine {

// Minimal Binance public-stream WebSocket client.
// Subscribes to <symbol>@depth20@100ms which publishes partial top-20 book
// snapshots every 100ms -- simpler than the incremental diff stream and
// perfectly sufficient for top-of-book / signal demos.
class BinanceClient {
public:
    using UpdateCallback = std::function<void()>;

    BinanceClient(std::string symbol, OrderBook& book, UpdateCallback on_update);
    ~BinanceClient();

    BinanceClient(const BinanceClient&)            = delete;
    BinanceClient& operator=(const BinanceClient&) = delete;

    void run();        // blocking; reconnects on error with backoff
    void stop();

private:
    void runOnce();

    std::string    symbol_;
    OrderBook&     book_;
    UpdateCallback on_update_;
    std::atomic<bool> stop_{false};
};

} // namespace alphaengine
