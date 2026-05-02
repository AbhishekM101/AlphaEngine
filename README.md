# AlphaEngine

A low-latency **order book simulator** and **alpha signal engine** with three
components:

1. **C++ core** — Boost.Beast WebSocket client that connects to Binance's public
   market-data stream, maintains a real-time L2 order book in a sorted `std::map`,
   and computes three alpha signals every tick. Prints live top-of-book, spread
   and signals to the terminal, and can log enriched ticks to CSV.
2. **Python backtester** — loads historical/tick CSV data, computes the same
   signals, simulates a long/short strategy with configurable transaction costs,
   and produces a matplotlib chart pack (equity curve, drawdown, signal panel)
   plus a JSON performance summary (Sharpe, max drawdown, cumulative PnL, hit
   rate, turnover).
3. **Jupyter notebook** — `notebooks/alpha_analysis.ipynb` runs an in-sample /
   out-of-sample comparison, renders the signal correlation matrix, and reports
   per-signal OOS attribution.

Everything is dockerised — `docker compose up` spins up the live C++ engine,
runs a backtest, and serves the notebook on port 8888.

---

## Layout

```text
AlphaEngine/
├── cpp_core/                     # C++ WebSocket client + order book + signals
│   ├── CMakeLists.txt
│   ├── Dockerfile
│   ├── include/
│   │   ├── BinanceClient.hpp
│   │   ├── OrderBook.hpp
│   │   └── SignalEngine.hpp
│   └── src/
│       ├── BinanceClient.cpp
│       ├── OrderBook.cpp
│       ├── SignalEngine.cpp
│       └── main.cpp
├── python/
│   ├── alphaengine/              # backtester library (signals, strategy, metrics)
│   ├── tests/
│   ├── run_backtest.py           # CLI entry point
│   ├── Dockerfile
│   └── requirements.txt
├── notebooks/
│   └── alpha_analysis.ipynb      # OOS analysis + correlation matrix
├── data/                         # shared volume (live tick capture lands here)
├── docker-compose.yml
└── README.md
```

---

## The three signals

| Signal          | Formula                                                | Idea                                               |
| --------------- | ------------------------------------------------------ | -------------------------------------------------- |
| `momentum`      | `(mid − rolling_VWAP) / rolling_VWAP`                  | Price extends above/below short-term book VWAP     |
| `bollinger_z`   | `(mid − SMA) / stdev` over `window` ticks              | Mean-reversion z-score                             |
| `ofi`           | `(bid_vol − ask_vol) / (bid_vol + ask_vol)` on top `N` | Order-flow imbalance at top of book                |

The C++ `SignalEngine` and Python `compute_signals()` implement the same formulas
so signals produced live match those used in backtesting.

---

## Quick start (Docker)

```bash
docker compose build
docker compose up cpp_core           # live feed + terminal dashboard + CSV capture
docker compose run --rm backtester   # run a backtest on the captured/synthetic data
docker compose up notebook           # jupyter on http://localhost:8888 (token: alphaengine)
```

Override the symbol or Jupyter token via env vars:

```bash
SYMBOL=ethusdt JUPYTER_TOKEN=mysecret docker compose up
```

---

## Quick start (local)

### C++ core

```bash
cd cpp_core
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

./build/alphaengine --symbol btcusdt --window 200 --depth 10 \
                    --csv-out ../data/ticks.csv
```

Required dependencies: Boost (system), OpenSSL, nlohmann-json, CMake ≥ 3.16,
a C++17 compiler.
On Debian/Ubuntu:
`sudo apt install build-essential cmake libboost-system-dev libssl-dev nlohmann-json3-dev`.
On macOS with Homebrew: `brew install cmake boost openssl@3 nlohmann-json`.

Example terminal output:

```text
[btcusdt] bid=  67421.22 (0.0153)  ask=  67421.23 (0.0088)  spread=0.01  mid=67421.23  |  mom=+0.00003  bz=+0.421  ofi=-0.117  n=200
```

### Python backtester

```bash
cd python
python -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt

# offline demo — no data needed
python run_backtest.py --synthetic --out output

# backtest on a CSV captured by the C++ core
python run_backtest.py --csv ../data/ticks.csv --out output
```

The backtester writes four artefacts to `output/`:

- `equity.png` — equity, drawdown, price/position panel
- `signals.png` — rolling plot of the three signals
- `backtest_data.csv` — input frame enriched with signals, alpha, position, PnL
- `summary.json` — performance metrics

### Jupyter notebook

```bash
cd python && source .venv/bin/activate
ALPHAENGINE_TICKS=../data/ticks.csv jupyter notebook ../notebooks/alpha_analysis.ipynb
```

If `ALPHAENGINE_TICKS` is unset or the file is missing, the notebook falls back
to a 40k-row synthetic sample.

---

## Configuration knobs

| Flag / option                     | Default    | Description                                   |
| --------------------------------- | ---------- | --------------------------------------------- |
| `alphaengine --symbol`            | `btcusdt`  | Any Binance symbol (lower-cased)              |
| `alphaengine --window`            | `200`      | Rolling window in ticks                       |
| `alphaengine --depth`             | `10`       | Book depth for OFI / micro-VWAP               |
| `run_backtest.py --window`        | `200`      | Rolling window for signals                    |
| `run_backtest.py --entry/--exit`  | `0.5/0.1`  | Combined-alpha thresholds (z-score units)     |
| `run_backtest.py --cost-bps`      | `1.0`      | Per-trade transaction cost, bps of notional   |
| `run_backtest.py --slippage-bps`  | `0.5`      | Per-trade slippage, bps                       |

---

## Performance metrics produced

- **Sharpe ratio** — annualised from the median sampling interval
- **Annualised return / vol**
- **Maximum drawdown**
- **Cumulative PnL** (final equity − 1)
- **Hit rate** — fraction of positive-return periods
- **Turnover** — sum of absolute position changes
- **Number of trades** — count of position changes

Note: when running the backtester on 100 ms tick data, annualised numbers will
look enormous because the sampling interval is so fine. For realistic strategy
evaluation, resample to bar data (for example 1 minute) or pass `--ohlcv`.

---

## Running the tests

```bash
cd python
python tests/test_backtester.py     # smoke test on synthetic data
```
