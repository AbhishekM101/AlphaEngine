#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include "BinanceClient.hpp"
#include "OrderBook.hpp"
#include "SignalEngine.hpp"

using namespace alphaengine;

namespace {

std::atomic<bool> g_stop{false};

void handleSignal(int) { g_stop.store(true); }

struct Config {
    std::string symbol      = "btcusdt";
    std::size_t window      = 200;
    std::size_t depth       = 10;
    int         print_ms    = 500;
    std::string csv_out;        // optional tick log for the Python backtester
};

Config parseArgs(int argc, char** argv) {
    Config c;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](const char* name) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "missing value for " << name << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        if      (a == "--symbol")    c.symbol   = next("--symbol");
        else if (a == "--window")    c.window   = std::stoul(next("--window"));
        else if (a == "--depth")     c.depth    = std::stoul(next("--depth"));
        else if (a == "--print-ms")  c.print_ms = std::stoi(next("--print-ms"));
        else if (a == "--csv-out")   c.csv_out  = next("--csv-out");
        else if (a == "-h" || a == "--help") {
            std::cout <<
                "alphaengine — live Binance L2 + alpha signals\n"
                "  --symbol     SYMBOL     (default btcusdt)\n"
                "  --window     N          rolling window size (default 200)\n"
                "  --depth      N          book depth for OFI/VWAP (default 10)\n"
                "  --print-ms   MS         terminal refresh rate (default 500)\n"
                "  --csv-out    PATH       append tick log for backtester\n";
            std::exit(0);
        }
    }
    return c;
}

} // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT,  handleSignal);
    std::signal(SIGTERM, handleSignal);
    std::setvbuf(stdout, nullptr, _IOLBF, 0);

    const Config cfg = parseArgs(argc, argv);

    OrderBook      book;
    SignalEngine   engine(cfg.window, cfg.depth);
    std::mutex     snap_mu;
    SignalSnapshot latest;

    std::unique_ptr<std::ofstream> csv;
    if (!cfg.csv_out.empty()) {
        csv = std::make_unique<std::ofstream>(cfg.csv_out, std::ios::app);
        if (csv->tellp() == 0) {
            (*csv) << "timestamp_ns,bid,bid_qty,ask,ask_qty,mid,vwap,"
                      "momentum,bollinger_z,ofi\n";
        }
    }

    auto on_update = [&]() {
        auto snap = engine.onBookUpdate(book);
        {
            std::lock_guard<std::mutex> lk(snap_mu);
            latest = snap;
        }
        if (csv && snap.samples > 0) {
            const auto tob = book.top();
            const auto ts = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
            (*csv) << ts << ',' << tob.bid_price << ',' << tob.bid_qty << ','
                   << tob.ask_price << ',' << tob.ask_qty << ',' << snap.mid << ','
                   << snap.vwap << ',' << snap.momentum << ','
                   << snap.bollinger_z << ',' << snap.order_flow_imb << '\n';
        }
    };

    BinanceClient client(cfg.symbol, book, on_update);
    std::thread ws_thread([&]() { client.run(); });

    std::cout << "AlphaEngine live — symbol=" << cfg.symbol
              << " window=" << cfg.window << " depth=" << cfg.depth << "\n";
    std::cout << "Ctrl+C to exit.\n\n";

    while (!g_stop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(cfg.print_ms));

        SignalSnapshot s;
        {
            std::lock_guard<std::mutex> lk(snap_mu);
            s = latest;
        }
        const auto tob = book.top();
        if (!tob.valid() || s.samples == 0) {
            std::cout << "\rwaiting for book..." << std::flush;
            continue;
        }

        std::printf("\r[%s] bid=%10.2f (%.4f)  ask=%10.2f (%.4f)  "
                    "spread=%.2f  mid=%.2f  |  mom=%+.5f  bz=%+.3f  ofi=%+.3f  "
                    "n=%zu   ",
                    cfg.symbol.c_str(),
                    tob.bid_price, tob.bid_qty,
                    tob.ask_price, tob.ask_qty,
                    tob.spread(), s.mid,
                    s.momentum, s.bollinger_z, s.order_flow_imb, s.samples);
        std::fflush(stdout);
    }

    std::cout << "\nshutting down...\n";
    client.stop();
    if (ws_thread.joinable()) ws_thread.join();
    return 0;
}
