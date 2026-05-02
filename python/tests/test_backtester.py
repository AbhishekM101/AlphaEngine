"""Smoke tests — run with ``python -m pytest`` or just ``python test_backtester.py``."""

from __future__ import annotations

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import numpy as np
import pandas as pd

from alphaengine import (
    Backtester,
    SignalConfig,
    StrategyConfig,
    compute_signals,
    generate_synthetic_ticks,
    performance_summary,
    sharpe_ratio,
    max_drawdown,
)
from alphaengine.data import SyntheticConfig


def test_synthetic_pipeline_runs() -> None:
    df = generate_synthetic_ticks(SyntheticConfig(n=2_000, seed=1))
    df = compute_signals(df, SignalConfig(window=100))
    for col in ("momentum", "bollinger_z", "ofi", "vwap"):
        assert col in df.columns, col
    result = Backtester(StrategyConfig()).run(df)
    assert result.data.shape[0] == df.shape[0]
    assert "equity" in result.data.columns
    assert np.isfinite(result.performance.sharpe)
    assert result.performance.n_trades >= 0


def test_metrics_are_reasonable() -> None:
    idx = pd.date_range("2024-01-01", periods=252, freq="1D", tz="UTC")
    r = pd.Series(np.random.default_rng(0).normal(0.001, 0.01, 252), index=idx)
    s = sharpe_ratio(r)
    assert np.isfinite(s)
    eq = (1.0 + r).cumprod()
    assert max_drawdown(eq) <= 0.0
    perf = performance_summary(r)
    assert perf.sharpe == s


if __name__ == "__main__":
    test_synthetic_pipeline_runs()
    test_metrics_are_reasonable()
    print("ok")
