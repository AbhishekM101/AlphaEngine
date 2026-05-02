"""Command-line backtest runner.

Usage::

    python run_backtest.py --csv data/ticks.csv --out output/
    python run_backtest.py --synthetic --out output/

Produces an equity chart, a signal panel, and a JSON metrics summary.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path

from alphaengine import (
    Backtester,
    SignalConfig,
    StrategyConfig,
    compute_signals,
    generate_synthetic_ticks,
    load_ohlcv,
    load_ticks,
)
from alphaengine.data import SyntheticConfig
from alphaengine.plotting import plot_backtest, plot_signal_panel


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="AlphaEngine backtester")
    src = p.add_mutually_exclusive_group(required=True)
    src.add_argument("--csv",        type=Path, help="tick CSV from the C++ core")
    src.add_argument("--ohlcv",      type=Path, help="OHLCV bar CSV")
    src.add_argument("--synthetic",  action="store_true",
                     help="use generated synthetic ticks (no data required)")

    p.add_argument("--out",          type=Path, default=Path("output"))
    p.add_argument("--window",       type=int, default=200)
    p.add_argument("--entry",        type=float, default=0.5)
    p.add_argument("--exit",         type=float, default=0.1, dest="exit_")
    p.add_argument("--cost-bps",     type=float, default=1.0)
    p.add_argument("--slippage-bps", type=float, default=0.5)
    p.add_argument("--max-position", type=float, default=1.0)
    p.add_argument("--n-synth",      type=int, default=20_000)
    return p.parse_args()


def main() -> int:
    args = parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    if args.synthetic:
        df = generate_synthetic_ticks(SyntheticConfig(n=args.n_synth))
    elif args.csv:
        df = load_ticks(args.csv)
    else:
        df = load_ohlcv(args.ohlcv)

    sig_cfg = SignalConfig(window=args.window)
    df = compute_signals(df, sig_cfg)

    strat = StrategyConfig(
        entry_threshold=args.entry,
        exit_threshold=args.exit_,
        max_position=args.max_position,
        cost_bps=args.cost_bps,
        slippage_bps=args.slippage_bps,
        signal_cfg=sig_cfg,
    )
    result = Backtester(strat).run(df)

    equity_path = plot_backtest(result, args.out / "equity.png")
    signal_path = plot_signal_panel(result.data, args.out / "signals.png")
    data_path   = args.out / "backtest_data.csv"
    result.data.to_csv(data_path)

    summary = result.to_dict()
    summary_path = args.out / "summary.json"
    summary_path.write_text(json.dumps(summary, indent=2, default=float))

    print("=" * 60)
    print("AlphaEngine backtest")
    print("=" * 60)
    for k, v in summary.items():
        if isinstance(v, float):
            print(f"  {k:<20} {v:+.4f}")
        else:
            print(f"  {k:<20} {v}")
    print()
    print(f"  equity chart  -> {equity_path}")
    print(f"  signal chart  -> {signal_path}")
    print(f"  enriched data -> {data_path}")
    print(f"  summary json  -> {summary_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
