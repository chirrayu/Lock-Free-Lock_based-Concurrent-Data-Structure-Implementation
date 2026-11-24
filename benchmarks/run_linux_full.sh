#!/usr/bin/env bash
# Controlled Linux x86-64 experiment template.
#
# NOT EXECUTED on the Windows/MSYS2 development host. Run only on a documented
# Linux machine with perf access and enough CPUs for the requested thread counts.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin:$PATH
cd "$(dirname "$0")/.."

if [[ "$(uname -s)" != "Linux" ]]; then
  echo "run_linux_full.sh requires Linux; refusing to emulate Linux results." >&2
  exit 1
fi

GOVERNOR=${GOVERNOR:-performance}
OPS=${OPS:-1000000}
INITIAL=${INITIAL:-1024}
SEED=${SEED:-12345}
WARMUPS=${WARMUPS:-1}
REPS=${REPS:-10}
PIN=${PIN:-spread}
LABEL=${LABEL:-linux-full}
PERF_EVENTS=${PERF_EVENTS:-cache-misses,cache-references,context-switches,cpu-migrations}
THREADS_REQUESTED=${THREADS:-1 2 4 8 16}

IMPLS=(
  mutex-queue
  mutex-stack
  ttas-queue
  ttas-stack
  ttas-backoff-queue
  ttas-backoff-stack
  two-lock-queue
  treiber-deferred
  treiber-hp
  tagged-treiber
  tagged-treiber-hp
  ms-deferred
  ms-hp
  tagged-ms
  tagged-ms-hp
)
WORKLOADS=(balanced producer-heavy consumer-heavy)

command -v perf >/dev/null 2>&1 || {
  echo "perf not found; set PERF_EVENTS=none to skip counters or install perf." >&2
  exit 1
}

logical_cpus=$(getconf _NPROCESSORS_ONLN)
threads=()
for count in $THREADS_REQUESTED; do
  if (( count <= logical_cpus )); then
    threads+=("$count")
  else
    echo "Skipping $count threads: only $logical_cpus logical CPUs online."
  fi
done
if (( ${#threads[@]} == 0 )); then
  echo "No usable thread counts." >&2
  exit 1
fi

if [[ -r /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor ]]; then
  current_governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor)
  if [[ "$current_governor" != "$GOVERNOR" ]]; then
    echo "CPU governor is '$current_governor', not '$GOVERNOR'." >&2
    echo "Set it before running if a controlled comparison is required." >&2
  fi
fi

make benchmark

mkdir -p results/raw results/raw/perf results/tables results/figures
CSV=results/raw/linux_full.csv
header_opt=(--header)

for impl in "${IMPLS[@]}"; do
  for thread_count in "${threads[@]}"; do
    for workload in "${WORKLOADS[@]}"; do
      tag="${impl}_t${thread_count}_${workload}_s${SEED}"
      common_args=(
        --impl "$impl"
        --threads "$thread_count"
        --ops "$OPS"
        --initial "$INITIAL"
        --seed "$SEED"
        --warmups "$WARMUPS"
        --reps "$REPS"
        --workload "$workload"
        --pin "$PIN"
        --out "$CSV"
        --label "$LABEL"
        "${header_opt[@]}"
      )

      if [[ "$PERF_EVENTS" == "none" || -z "$PERF_EVENTS" ]]; then
        ./build/lf_benchmark "${common_args[@]}"
      else
        perf stat -x, -e "$PERF_EVENTS" \
          -o "results/raw/perf/${tag}.csv" \
          ./build/lf_benchmark "${common_args[@]}"
      fi
      header_opt=(--no-header)
    done
  done
done

echo "WROTE $CSV"
echo "PERF_LOGS results/raw/perf"
