#!/usr/bin/env bash
# Reproducible Windows/MSYS2 pilot experiment.
# This is not a Linux benchmark. Results are labelled as Windows-MSYS2 in CSV.
set -eu
export PATH=/mingw64/bin:/usr/bin:$PATH
cd "$(dirname "$0")/.."

mkdir -p results/raw
CSV=results/raw/windows_pilot.csv

IMPLS=(
  mutex-queue
  ttas-backoff-queue
  two-lock-queue
  treiber-hp
  ms-hp
  tagged-ms-hp
)
THREADS=(1 2 4 8)
WORKLOADS=(balanced producer-heavy consumer-heavy)

OPS=1000000
INITIAL=1024
SEED=12345
REPS=10
WARMUPS=0
PIN=none
LABEL=windows-pilot

header_opt=--header
for impl in "${IMPLS[@]}"; do
  for threads in "${THREADS[@]}"; do
    for workload in "${WORKLOADS[@]}"; do
      ./build/lf_benchmark \
        --impl "$impl" \
        --threads "$threads" \
        --ops "$OPS" \
        --initial "$INITIAL" \
        --seed "$SEED" \
        --warmups "$WARMUPS" \
        --reps "$REPS" \
        --workload "$workload" \
        --pin "$PIN" \
        --out "$CSV" \
        --label "$LABEL" \
        $header_opt
      header_opt=--no-header
    done
  done
done

echo "WROTE $CSV"
