#!/usr/bin/env bash
# Edge cases for the benchmark command-line interface. Temporary CSV output is
# removed on exit; this script does not modify committed benchmark data.
set -eu
export PATH=/mingw64/bin:/usr/bin:$PATH
cd "$(dirname "$0")/.."

BIN=build/lf_benchmark
TMP=results/smoke/edge_cli
mkdir -p "$TMP"
trap 'rm -rf "$TMP"' EXIT

expect_fail() {
  if "$@" >/dev/null 2>&1; then
    echo "CLI_EDGE_FAIL: expected non-zero exit: $*" >&2
    exit 1
  fi
}

"$BIN" --help >/dev/null
"$BIN" --list >/dev/null
expect_fail "$BIN" --impl does-not-exist --out "$TMP/unused.csv"
expect_fail "$BIN" --impl mutex-queue --threads 0 --out "$TMP/unused.csv"
expect_fail "$BIN" --impl mutex-queue --threads 65 --out "$TMP/unused.csv"
expect_fail "$BIN" --impl mutex-queue --ops 0 --out "$TMP/unused.csv"
expect_fail "$BIN" --impl mutex-queue --workload bad --out "$TMP/unused.csv"
expect_fail "$BIN" --impl mutex-queue --pin bad --out "$TMP/unused.csv"
expect_fail "$BIN" --impl

"$BIN" \
  --impl mutex-queue \
  --threads 2 \
  --ops 1000 \
  --initial 0 \
  --seed 7 \
  --warmups 2 \
  --reps 3 \
  --workload balanced \
  --pin none \
  --out "$TMP/rows.csv" \
  --label edge-cli >/dev/null

"$BIN" \
  --impl mutex-queue \
  --threads 1 \
  --ops 500 \
  --reps 2 \
  --no-header \
  --out "$TMP/rows.csv" \
  --label edge-cli >/dev/null

python - "$TMP/rows.csv" <<'PY'
import sys
import pandas as pd

path = sys.argv[1]
frame = pd.read_csv(path)
assert len(frame) == 5, len(frame)
assert frame["repetition"].tolist() == [0, 1, 2, 0, 1], frame["repetition"].tolist()
assert frame["warmup"].tolist() == [0, 0, 0, 0, 0], frame["warmup"].tolist()
assert set(frame["initial_size"].iloc[:3]) == {0}
assert set(frame["label"]) == {"edge-cli"}
assert (frame["throughput_ops_s"] > 0).all()
print("cli_csv_rows_validated=5")
PY

echo "BENCHMARK_CLI_EDGE_PASS"
