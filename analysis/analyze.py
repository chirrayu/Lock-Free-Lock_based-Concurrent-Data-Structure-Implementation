#!/usr/bin/env python3
"""Analyze real benchmark CSV output from this project.

This script never synthesizes measurements. It validates that the CSV files
contain the expected executed matrix, then produces derived tables, figures,
and a data-derived results document.
"""

from __future__ import annotations

import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / "results" / "raw"
TABLES = ROOT / "results" / "tables"
FIGURES = ROOT / "results" / "figures"
DOCS = ROOT / "docs"

PILOT_CSV = RAW / "windows_pilot.csv"
PIN_CSV = RAW / "windows_pin_probe.csv"

REQUIRED_COLUMNS = [
    "implementation",
    "structure",
    "workload",
    "label",
    "platform",
    "compiler",
    "pin_mode",
    "threads",
    "ops_per_thread",
    "initial_size",
    "seed",
    "warmup",
    "repetition",
    "timestamp_unix",
    "logical_cpus",
    "cache_line_bytes",
    "atomic128_lock_free",
    "total_operations",
    "elapsed_ns",
    "cpu_ns",
    "throughput_ops_s",
    "cpu_utilization",
    "latency_samples",
    "latency_min_ns",
    "latency_p50_ns",
    "latency_p90_ns",
    "latency_p95_ns",
    "latency_p99_ns",
    "latency_p999_ns",
    "latency_max_ns",
    "cpu_min_ns",
    "cpu_max_ns",
    "cpu_cv",
    "empty_removes",
    "peak_rss_kb",
    "context_switches",
    "cas_count",
    "cache_miss_count",
]

NUMERIC_COLUMNS = [
    column
    for column in REQUIRED_COLUMNS
    if column
    not in {
        "implementation",
        "structure",
        "workload",
        "label",
        "platform",
        "compiler",
        "pin_mode",
        "context_switches",
        "cas_count",
        "cache_miss_count",
    }
]

CRITICAL_NUMERIC = [
    "threads",
    "ops_per_thread",
    "initial_size",
    "seed",
    "warmup",
    "repetition",
    "timestamp_unix",
    "total_operations",
    "elapsed_ns",
    "throughput_ops_s",
    "latency_samples",
    "latency_min_ns",
    "latency_p50_ns",
    "latency_p90_ns",
    "latency_p95_ns",
    "latency_p99_ns",
    "latency_p999_ns",
    "latency_max_ns",
]

LATENCY_COLUMNS = [
    "latency_min_ns",
    "latency_p50_ns",
    "latency_p90_ns",
    "latency_p95_ns",
    "latency_p99_ns",
    "latency_p999_ns",
    "latency_max_ns",
]

PILOT_IMPLS = {
    "mutex-queue",
    "ttas-backoff-queue",
    "two-lock-queue",
    "treiber-hp",
    "ms-hp",
    "tagged-ms-hp",
}
PILOT_THREADS = {1, 2, 4, 8}
PILOT_WORKLOADS = {"balanced", "producer-heavy", "consumer-heavy"}
PILOT_REPS = 10
PILOT_GROUPS = {
    (impl, threads, workload)
    for impl in PILOT_IMPLS
    for threads in PILOT_THREADS
    for workload in PILOT_WORKLOADS
}

PIN_IMPLS = {"mutex-queue", "two-lock-queue", "ms-hp"}
PIN_MODES = {"none", "sequential", "spread"}
PIN_THREADS = {8}
PIN_WORKLOADS = {"balanced"}
PIN_REPS = 3
PIN_GROUPS = {
    (impl, pin_mode) for impl in PIN_IMPLS for pin_mode in PIN_MODES
}


def fail(message: str) -> None:
    raise SystemExit(f"DATA VALIDATION FAILED: {message}")


def markdown_table(frame: pd.DataFrame, float_digits: int = 2) -> str:
    """Render a small DataFrame as a GitHub-flavored Markdown table."""
    formatted = frame.copy()
    for column in formatted.columns:
        if pd.api.types.is_float_dtype(formatted[column]):
            formatted[column] = formatted[column].map(
                lambda value: "N/A"
                if pd.isna(value)
                else f"{value:.{float_digits}f}"
            )
    headers = [str(column) for column in formatted.columns]
    lines = [
        "| " + " | ".join(headers) + " |",
        "|" + "|".join(["---"] * len(headers)) + "|",
    ]
    for row in formatted.itertuples(index=False, name=None):
        lines.append("| " + " | ".join(str(value) for value in row) + " |")
    return "\n".join(lines)


def load_csv(path: Path) -> pd.DataFrame:
    if not path.exists():
        fail(f"missing real benchmark data: {path}")
    frame = pd.read_csv(path)
    if frame.empty:
        fail(f"empty benchmark data: {path}")
    missing = sorted(set(REQUIRED_COLUMNS) - set(frame.columns))
    if missing:
        fail(f"{path.name} missing columns: {missing}")
    for column in NUMERIC_COLUMNS:
        frame[column] = pd.to_numeric(frame[column], errors="coerce")
    for column in CRITICAL_NUMERIC:
        if frame[column].isna().any():
            fail(f"{path.name} has non-numeric values in {column}")
    return frame


def only_value(frame: pd.DataFrame, column: str):
    values = frame[column].dropna().unique()
    if len(values) != 1:
        fail(f"expected one value for {column}, got {values.tolist()}")
    return values[0]


def validate_latencies(frame: pd.DataFrame, name: str) -> None:
    for position in range(len(LATENCY_COLUMNS) - 1):
        left = LATENCY_COLUMNS[position]
        right = LATENCY_COLUMNS[position + 1]
        if (frame[left] > frame[right]).any():
            fail(f"{name} has rows where {left} > {right}")
    if (frame["throughput_ops_s"] <= 0.0).any():
        fail(f"{name} has non-positive throughput")
    if (frame["elapsed_ns"] <= 0).any():
        fail(f"{name} has non-positive elapsed_ns")
    if (
        frame["total_operations"]
        != frame["threads"] * frame["ops_per_thread"]
    ).any():
        fail(f"{name} has inconsistent total_operations")


def validate_pilot(frame: pd.DataFrame) -> None:
    actual_impls = set(frame["implementation"].unique())
    actual_threads = set(int(value) for value in frame["threads"].unique())
    actual_workloads = set(frame["workload"].unique())
    if actual_impls != PILOT_IMPLS:
        fail(f"pilot implementations differ: {sorted(actual_impls)}")
    if actual_threads != PILOT_THREADS:
        fail(f"pilot thread counts differ: {sorted(actual_threads)}")
    if actual_workloads != PILOT_WORKLOADS:
        fail(f"pilot workloads differ: {sorted(actual_workloads)}")

    for column in (
        "platform",
        "compiler",
        "label",
        "pin_mode",
        "ops_per_thread",
        "initial_size",
        "seed",
        "warmup",
        "logical_cpus",
        "cache_line_bytes",
        "atomic128_lock_free",
    ):
        only_value(frame, column)
    if str(only_value(frame, "platform")) != "Windows-MSYS2":
        fail("pilot data is not labelled Windows-MSYS2")
    if int(only_value(frame, "ops_per_thread")) != 1_000_000:
        fail("pilot is not 1,000,000 operations per thread")
    if int(only_value(frame, "initial_size")) != 1024:
        fail("pilot initial_size is not 1024")
    if int(only_value(frame, "warmup")) != 0:
        fail("pilot measured rows must record warmup=0")

    keys = ["implementation", "threads", "workload"]
    actual_groups = {
        (str(impl), int(threads), str(workload))
        for impl, threads, workload in frame[keys].drop_duplicates().itertuples(
            index=False, name=None
        )
    }
    if actual_groups != PILOT_GROUPS:
        missing = sorted(PILOT_GROUPS - actual_groups)
        extra = sorted(actual_groups - PILOT_GROUPS)
        fail(f"pilot matrix mismatch; missing={missing}, extra={extra}")

    grouped = frame.groupby(keys, sort=True)
    for key, group in grouped:
        if len(group) != PILOT_REPS:
            fail(f"pilot group {key} has {len(group)} rows, expected {PILOT_REPS}")
        if set(int(value) for value in group["repetition"]) != set(
            range(PILOT_REPS)
        ):
            fail(f"pilot group {key} has invalid repetition indices")
    validate_latencies(frame, "pilot")


def validate_pins(frame: pd.DataFrame) -> None:
    if set(frame["implementation"].unique()) != PIN_IMPLS:
        fail("pin probe implementations differ")
    if set(frame["pin_mode"].unique()) != PIN_MODES:
        fail("pin probe pin modes differ")
    if set(int(value) for value in frame["threads"].unique()) != PIN_THREADS:
        fail("pin probe thread counts differ")
    if set(frame["workload"].unique()) != PIN_WORKLOADS:
        fail("pin probe workloads differ")
    for column in (
        "platform",
        "compiler",
        "label",
        "threads",
        "workload",
        "ops_per_thread",
        "initial_size",
        "seed",
        "warmup",
    ):
        only_value(frame, column)
    if str(only_value(frame, "platform")) != "Windows-MSYS2":
        fail("pin probe data is not labelled Windows-MSYS2")

    keys = ["implementation", "pin_mode"]
    actual_groups = {
        (str(impl), str(pin))
        for impl, pin in frame[keys].drop_duplicates().itertuples(
            index=False, name=None
        )
    }
    if actual_groups != PIN_GROUPS:
        fail(f"pin probe matrix mismatch: {sorted(actual_groups)}")
    for key, group in frame.groupby(keys, sort=True):
        if len(group) != PIN_REPS:
            fail(f"pin group {key} has {len(group)} rows, expected {PIN_REPS}")
        if set(int(value) for value in group["repetition"]) != set(
            range(PIN_REPS)
        ):
            fail(f"pin group {key} has invalid repetition indices")
    validate_latencies(frame, "pin probe")


def summarize(pilot: pd.DataFrame) -> pd.DataFrame:
    keys = [
        "implementation",
        "structure",
        "workload",
        "label",
        "platform",
        "compiler",
        "pin_mode",
        "threads",
        "ops_per_thread",
        "initial_size",
        "seed",
        "warmup",
    ]
    summary = pilot.groupby(keys, as_index=False).agg(
        repetitions=("repetition", "count"),
        throughput_mean=("throughput_ops_s", "mean"),
        throughput_median=("throughput_ops_s", "median"),
        throughput_std=("throughput_ops_s", "std"),
        latency_p50_mean_ns=("latency_p50_ns", "mean"),
        latency_p95_mean_ns=("latency_p95_ns", "mean"),
        latency_p99_mean_ns=("latency_p99_ns", "mean"),
        cpu_util_mean=("cpu_utilization", "mean"),
        peak_rss_mean_kb=("peak_rss_kb", "mean"),
        empty_removes_mean=("empty_removes", "mean"),
    )
    return summary.sort_values(
        ["workload", "threads", "throughput_mean"],
        ascending=[True, True, False],
    ).reset_index(drop=True)


def save_table(frame: pd.DataFrame, name: str) -> Path:
    TABLES.mkdir(parents=True, exist_ok=True)
    path = TABLES / name
    frame.to_csv(path, index=False)
    return path


def plot_throughput(pilot: pd.DataFrame) -> Path:
    FIGURES.mkdir(parents=True, exist_ok=True)
    balanced = pilot[pilot["workload"] == "balanced"]
    pivot = balanced.pivot_table(
        index="threads",
        columns="implementation",
        values="throughput_ops_s",
        aggfunc="mean",
    )
    figure, axis = plt.subplots(figsize=(9, 5.5))
    pivot.plot(marker="o", ax=axis)
    axis.set_title("Windows/MSYS2 pilot: balanced throughput")
    axis.set_xlabel("Worker threads")
    axis.set_ylabel("Throughput (ops/s, mean)")
    axis.grid(True, alpha=0.3)
    axis.legend(fontsize=8, loc="best")
    figure.tight_layout()
    path = FIGURES / "throughput_vs_threads.png"
    figure.savefig(path, dpi=150)
    plt.close(figure)
    return path


def plot_latency(pilot: pd.DataFrame) -> Path:
    FIGURES.mkdir(parents=True, exist_ok=True)
    balanced = pilot[pilot["workload"] == "balanced"]
    pivot = balanced.pivot_table(
        index="threads",
        columns="implementation",
        values="latency_p99_ns",
        aggfunc="mean",
    )
    figure, axis = plt.subplots(figsize=(9, 5.5))
    pivot.plot(marker="s", ax=axis)
    axis.set_title("Windows/MSYS2 pilot: balanced p99 latency")
    axis.set_xlabel("Worker threads")
    axis.set_ylabel("p99 latency (ns, mean, histogram estimate)")
    axis.grid(True, alpha=0.3)
    axis.legend(fontsize=8, loc="best")
    figure.tight_layout()
    path = FIGURES / "latency_p99_vs_threads.png"
    figure.savefig(path, dpi=150)
    plt.close(figure)
    return path


def plot_workloads(pilot: pd.DataFrame) -> Path:
    FIGURES.mkdir(parents=True, exist_ok=True)
    pivot = pilot.pivot_table(
        index="workload",
        columns="implementation",
        values="throughput_ops_s",
        aggfunc="mean",
    )
    order = ["balanced", "producer-heavy", "consumer-heavy"]
    pivot = pivot.reindex([name for name in order if name in pivot.index])
    figure, axis = plt.subplots(figsize=(9, 5.5))
    pivot.plot(kind="bar", ax=axis)
    axis.set_title("Windows/MSYS2 pilot: throughput by workload")
    axis.set_xlabel("Workload")
    axis.set_ylabel("Throughput (ops/s, mean over thread counts)")
    axis.grid(True, axis="y", alpha=0.3)
    axis.legend(fontsize=8, loc="best")
    figure.tight_layout()
    path = FIGURES / "throughput_by_workload.png"
    figure.savefig(path, dpi=150)
    plt.close(figure)
    return path


def plot_pins(pins: pd.DataFrame) -> Path:
    FIGURES.mkdir(parents=True, exist_ok=True)
    pivot = pins.pivot_table(
        index="pin_mode",
        columns="implementation",
        values="throughput_ops_s",
        aggfunc="mean",
    )
    threads = int(only_value(pins, "threads"))
    workload = str(only_value(pins, "workload"))
    figure, axis = plt.subplots(figsize=(8, 5))
    pivot.plot(kind="bar", ax=axis)
    axis.set_title(f"Windows/MSYS2 pinning probe: {threads} threads, {workload}")
    axis.set_xlabel("Requested pin mode")
    axis.set_ylabel("Throughput (ops/s, mean)")
    axis.grid(True, axis="y", alpha=0.3)
    axis.legend(fontsize=8, loc="best")
    figure.tight_layout()
    path = FIGURES / "pin_probe.png"
    figure.savefig(path, dpi=150)
    plt.close(figure)
    return path


def thread_label(threads: int) -> str:
    return "thread" if threads == 1 else "threads"


def observations(summary: pd.DataFrame) -> list[str]:
    balanced = summary[summary["workload"] == "balanced"]
    lines: list[str] = []
    if balanced.empty:
        return lines
    max_row = balanced.loc[balanced["throughput_mean"].idxmax()]
    min_p99 = balanced.loc[balanced["latency_p99_mean_ns"].idxmin()]
    max_mem = summary.loc[summary["peak_rss_mean_kb"].idxmax()]
    max_threads = int(max_row["threads"])
    min_threads = int(min_p99["threads"])
    mem_threads = int(max_mem["threads"])
    lines.append(
        "- Highest mean balanced throughput in this dataset: "
        f"**{max_row['implementation']}** with {max_threads} "
        f"{thread_label(max_threads)} at {max_row['throughput_mean']:,.0f} ops/s."
    )
    lines.append(
        "- Lowest mean balanced p99 latency in this dataset: "
        f"**{min_p99['implementation']}** with {min_threads} "
        f"{thread_label(min_threads)} at "
        f"{min_p99['latency_p99_mean_ns']:,.1f} ns."
    )
    lines.append(
        "- Largest mean peak RSS in this dataset: "
        f"**{max_mem['implementation']}** with {mem_threads} "
        f"{thread_label(mem_threads)} under {max_mem['workload']} at "
        f"{max_mem['peak_rss_mean_kb']:,.0f} KiB. Producer-heavy runs retain "
        "more inserted nodes until destruction, so higher memory use there is "
        "expected and is not by itself a leak diagnosis."
    )
    lines.append(
        "- These are descriptive observations from one Windows/MSYS2 host with "
        "unpinned heterogeneous logical CPUs; they are not general performance "
        "conclusions."
    )
    return lines


def write_results_document(
    pilot: pd.DataFrame,
    summary: pd.DataFrame,
    pins: pd.DataFrame | None,
) -> Path:
    DOCS.mkdir(parents=True, exist_ok=True)
    path = DOCS / "results.md"
    platform = str(only_value(pilot, "platform"))
    compiler = str(only_value(pilot, "compiler"))
    cpus = int(only_value(pilot, "logical_cpus"))
    cache_line = int(only_value(pilot, "cache_line_bytes"))
    atomic128 = int(only_value(pilot, "atomic128_lock_free"))
    ops = int(only_value(pilot, "ops_per_thread"))
    initial = int(only_value(pilot, "initial_size"))
    seed = int(only_value(pilot, "seed"))
    warmup = int(only_value(pilot, "warmup"))
    reps = int(only_value(summary, "repetitions"))
    impls = ", ".join(sorted(pilot["implementation"].unique().tolist()))
    thread_counts = ", ".join(
        str(value) for value in sorted(pilot["threads"].unique())
    )

    compact = summary[
        [
            "implementation",
            "threads",
            "workload",
            "repetitions",
            "throughput_mean",
            "throughput_std",
            "latency_p50_mean_ns",
            "latency_p99_mean_ns",
            "cpu_util_mean",
            "peak_rss_mean_kb",
        ]
    ].copy()
    compact = compact.rename(
        columns={
            "throughput_mean": "throughput_mean_ops_s",
            "throughput_std": "throughput_std_ops_s",
        }
    )
    table_text = markdown_table(compact)

    pin_text = ""
    pin_figure_line = ""
    if pins is not None:
        pin_summary = pins.groupby(
            ["implementation", "pin_mode"], as_index=False
        ).agg(
            repetitions=("repetition", "count"),
            throughput_mean=("throughput_ops_s", "mean"),
        )
        pin_text = (
            "\n## Pinning probe\n\n"
            + markdown_table(pin_summary)
            + "\n\nPin modes were **requested** and recorded in the CSV. Achieved "
            "affinity was not recorded, so no claim about actual CPU placement "
            "is made. This host has heterogeneous logical CPUs.\n"
        )
        pin_figure_line = "- `results/figures/pin_probe.png`\n"

    content = f"""# Windows/MSYS2 pilot results

All numbers in this document were produced by `analysis/analyze.py` from CSV
files written by `build/lf_benchmark`. The script validated the complete
executed matrix before generating this report. No placeholder measurements were
used. These are **Windows/MSYS2 host results**, not Linux benchmark results.

## Measured configuration

| Item | Value |
|---|---|
| Platform | {platform} |
| Compiler | {compiler} |
| Logical CPUs | {cpus} |
| Cache line | {cache_line} bytes |
| 128-bit atomics lock-free | {atomic128} |
| Operations per thread | {ops:,} |
| Initial values | {initial:,} |
| Seed | {seed} |
| Warmups recorded per measured row | {warmup} |
| Repetitions per configuration | {reps} |
| Pilot rows validated | {len(pilot)} |
| Thread counts | {thread_counts} |
| Implementations | {impls} |
| Pinning in pilot matrix | none |

Warmups are executed once before a measured series when `--warmups` is set;
measured rows therefore record `warmup=0`. The shipped Windows scripts use zero
warmups. Latency percentiles are estimated from a 64-bucket logarithmic
histogram with linear interpolation inside a bucket. They are bounded-memory
estimates, not exact order statistics. Windows CPU time has coarse granularity;
`cpu_utilization` is written as `N/A` when the counter quantization makes a
value physically impossible. CAS counts, cache-miss counters, and Linux
context-switch data are `N/A` here.

## Summary table

{table_text}

## Observations from this dataset

{chr(10).join(observations(summary))}
{pin_text}
## Figures

- `results/figures/throughput_vs_threads.png`
- `results/figures/latency_p99_vs_threads.png`
- `results/figures/throughput_by_workload.png`
{pin_figure_line}
## Reproduce

```sh
make clean
make
make test
make benchmark
bash benchmarks/run_windows_pilot.sh
bash benchmarks/run_pin_probe.sh
make analyze
```

The research target remains Linux x86-64. A Linux host must provide its own
hardware record, pinning policy, `perf` counters, ThreadSanitizer run, and full
repetition experiment before any cross-platform performance conclusion is
published.
"""
    path.write_text(content, encoding="utf-8")
    return path


def main() -> int:
    pilot = load_csv(PILOT_CSV)
    validate_pilot(pilot)

    pins = None
    if PIN_CSV.exists():
        pins = load_csv(PIN_CSV)
        validate_pins(pins)

    summary = summarize(pilot)
    summary_path = save_table(summary, "summary_windows_pilot.csv")
    plot_throughput(pilot)
    plot_latency(pilot)
    plot_workloads(pilot)
    if pins is not None:
        plot_pins(pins)
    results_path = write_results_document(pilot, summary, pins)

    print(f"pilot_rows_validated={len(pilot)}")
    print(f"summary_rows={len(summary)}")
    print(f"summary_csv={summary_path}")
    print(f"results_doc={results_path}")
    print(f"pin_rows_validated={0 if pins is None else len(pins)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
