#!/usr/bin/env bash
# ThreadSanitizer validation template for a native Linux x86-64 host.
#
# NOT EXECUTED on the Windows/MSYS2 development host. The script refuses to run
# anywhere else and does not claim a sanitizer result until the suite exits 0.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin:$PATH
cd "$(dirname "$0")/.."

if [[ "$(uname -s)" != "Linux" ]]; then
  echo "run_tsan_linux.sh requires native Linux; no sanitizer result is claimed." >&2
  exit 1
fi

probe=$(mktemp /tmp/lf_tsan_probe.XXXXXX)
if ! printf 'int main(void) { return 0; }\n' \
  | gcc -x c - -fsanitize=thread -o "$probe" >/dev/null 2>&1; then
  rm -f "$probe"
  echo "GCC ThreadSanitizer is unavailable; no sanitizer result is claimed." >&2
  exit 1
fi
rm -f "$probe"

export TSAN_OPTIONS=${TSAN_OPTIONS:-halt_on_error=1}
make clean
make \
  CFLAGS="-O1 -g -std=c11 -Wall -Wextra -Wpedantic -pthread -fno-omit-frame-pointer -fsanitize=thread" \
  LDFLAGS="-pthread -fsanitize=thread" \
  LDLIBS="-latomic -lm"
make test

echo "THREADSANITIZER_SUITE_EXIT_0"
