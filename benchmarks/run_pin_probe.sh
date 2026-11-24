#!/usr/bin/env bash
# Demonstrates the configurable pinning modes. Windows logical CPUs are
# heterogeneous, so these numbers are descriptive only, not a fair comparison.
set -eu
export PATH=/mingw64/bin:/usr/bin:$PATH
cd "$(dirname "$0")/.."

mkdir -p results/raw
CSV=results/raw/windows_pin_probe.csv

IMPLS=(mutex-queue two-lock-queue ms-hp)
PINS=(none sequential spread)

header_opt=--header
for impl in "${IMPLS[@]}"; do
  for pin in "${PINS[@]}"; do
    ./build/lf_benchmark \
      --impl "$impl" \
      --threads 8 \
      --ops 1000000 \
      --initial 1024 \
      --seed 98765 \
      --warmups 0 \
      --reps 3 \
      --workload balanced \
      --pin "$pin" \
      --out "$CSV" \
      --label windows-pin-probe \
      $header_opt
    header_opt=--no-header
  done
done

echo "WROTE $CSV"
