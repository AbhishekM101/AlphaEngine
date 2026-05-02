#include "BinanceClient.hpp"

#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/beast/websocket/ssl.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

namespace alphaengine {

namespace beast     = boost::beast;
namespace http      = beast::http;
namespace websocket = beast::websocket;
namespace net       = boost::asio;
namespace ssl       = net::ssl;
using tcp           = net::ip::tcp;
using json          = nlohmann::json;

BinanceClient::BinanceClient(std::string symbol, OrderBook& book, UpdateCallback cb)
    : symbol_(std::move(symbol)), book_(book), on_update_(std::move(cb)) {}

BinanceClient::~BinanceClient() { stop(); }

void BinanceClient::stop() { stop_.store(true); }

void BinanceClient::run() {
    int backoff_ms = 1000;
    while (!stop_.load()) {
        try {
            runOnce();
            backoff_ms = 1000;
        } catch (const std::exception& e) {
            std::cerr << "[binance] disconnected: " << e.what()
                      << " — reconnecting in " << backoff_ms << "ms\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(backoff_ms));
            backoff_ms = std::min(backoff_ms * 2, 30000);
        }
    }
}

void BinanceClient::runOnce() {
    const std::string host   = "stream.binance.com";
    const std::string port   = "9443";
    std::string       stream = symbol_;
    std::transform(stream.begin(), stream.end(), stream.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    const std::string target = "/ws/" + stream + "@depth20@100ms";

    net::io_context ioc;
    ssl::context    ctx(ssl::context::tlsv12_client);
    ctx.set_default_verify_paths();
    ctx.set_verify_mode(ssl::verify_peer);

    tcp::resolver resolver(ioc);
    websocket::stream<beast::ssl_stream<tcp::socket>> ws(ioc, ctx);

    const auto results = resolver.resolve(host, port);
    net::connect(beast::get_lowest_layer(ws), results);

    // SNI — required by modern TLS virtual hosting.
    if (!SSL_set_tlsext_host_name(ws.next_layer().native_handle(), host.c_str())) {
        throw beast::system_error(
            beast::error_code(static_cast<int>(::ERR_get_error()),
                              net::error::get_ssl_category()),
            "SNI hostname");
    }
    ws.next_layer().handshake(ssl::stream_base::client);
    ws.set_option(websocket::stream_base::decorator(
        [](websocket::request_type& req) {
            req.set(http::field::user_agent, "alphaengine/0.1");
        }));
    ws.handshake(host + ":" + port, target);

    std::cout << "[binance] connected to " << host << target << "\n";

    beast::flat_buffer buffer;
    while (!stop_.load()) {
        buffer.consume(buffer.size());
        ws.read(buffer);
        const std::string msg = beast::buffers_to_string(buffer.data());
        json j;
        try {
            j = json::parse(msg);
        } catch (...) {
            continue;
        }

        // Partial-depth streams look like:
        //   { "lastUpdateId": 123, "bids": [["px","qty"], ...], "asks": [...] }
        if (!j.contains("bids") || !j.contains("asks")) continue;

        std::vector<Level> bids, asks;
        bids.reserve(j["bids"].size());
        asks.reserve(j["asks"].size());
        for (const auto& lv : j["bids"]) {
            if (lv.size() < 2) continue;
            bids.push_back({std::stod(lv[0].get<std::string>()),
                            std::stod(lv[1].get<std::string>())});
        }
        for (const auto& lv : j["asks"]) {
            if (lv.size() < 2) continue;
            asks.push_back({std::stod(lv[0].get<std::string>()),
                            std::stod(lv[1].get<std::string>())});
        }

        book_.replaceBids(bids);
        book_.replaceAsks(asks);
        if (on_update_) on_update_();
    }

    beast::error_code ec;
    ws.close(websocket::close_code::normal, ec);
}

} // namespace alphaengine
