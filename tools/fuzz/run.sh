#!/usr/bin/env bash
# Run the libFuzzer harnesses (tools/fuzz/README.md).
#
#   tools/fuzz/run.sh [--time SECONDS] [--jobs N] [target ...]
#   tools/fuzz/run.sh --regress            # replay tests/fuzz/<target>/* once, no fuzzing, and
#                                          # check that loading ROMs repeatedly doesn't leak
#
# Targets are the binaries' names without "fuzz_" (rom_nes, state_md, cue, ...); default: all.
# Corpora live in bin/fuzz/corpus/<target> (tools/fuzz/seeds.py), crashes are saved to
# bin/fuzz/crashes/<target>/, and each run's log to bin/fuzz/logs/<target>.log.
set -uo pipefail
cd "$(dirname "$0")/../.."

time=300
jobs=4
regress=0
targets=()
while [ $# -gt 0 ]; do
  case "$1" in
    --time) time=$2; shift 2 ;;
    --jobs) jobs=$2; shift 2 ;;
    --regress) regress=1; shift ;;
    *) targets+=("$1"); shift ;;
  esac
done
if [ ${#targets[@]} -eq 0 ]; then
  for exe in bin/fuzz/fuzz_*; do
    case "$exe" in *.dSYM) continue ;; esac
    [ -x "$exe" ] && targets+=("${exe#bin/fuzz/fuzz_}")
  done
fi
[ ${#targets[@]} -gt 0 ] || { echo "no fuzz binaries: make -f tools/fuzz/Makefile"; exit 2; }

max_len() {
  case "$1" in
    rom_*) echo 1048576 ;;
    state_*) echo 4194304 ;;
    archive) echo 262144 ;;
    *) echo 65536 ;;
  esac
}

if [ "$regress" = 1 ]; then
  status=0
  for t in "${targets[@]}"; do
    dir="tests/fuzz/$t"
    [ -d "$dir" ] || continue
    n=$(find "$dir" -type f | wc -l | tr -d ' ')
    if bin/fuzz/fuzz_$t $(find "$dir" -type f | sort) > "bin/fuzz/regress-$t.log" 2>&1; then
      echo "ok    $t ($n inputs)"
    else
      echo "FAIL  $t (log: bin/fuzz/regress-$t.log)"
      # The input that failed, then the start of the report (the error line and the top frames).
      grep -E '^Running: ' "bin/fuzz/regress-$t.log" | tail -1
      grep -m1 -A30 -E 'runtime error|ERROR: [A-Za-z]+Sanitizer|ERROR: libFuzzer|Assertion .* failed|deadly signal' "bin/fuzz/regress-$t.log"
      status=1
    fi
    # Leak check for the ROM harnesses: 300 and then 3000 loads (the inputs and seeded mutations of
    # them, in a scratch corpus libFuzzer may add to); memory may not grow by more than 16 MB. Each
    # SMS/GG load used to leak 48 KB (130 MB here). FUZZ_LEAK_CHECK=0 skips it (ASan builds: freed
    # memory stays in ASan's quarantine, so memory grows without a leak).
    case "${FUZZ_LEAK_CHECK:-1}:$t" in 1:rom_*)
      leakdir=$(mktemp -d "${TMPDIR:-/tmp}/mesen-fuzz-leak.XXXXXX")
      cp "$dir"/* "$leakdir/"
      r1=$(bin/fuzz/fuzz_$t -seed=1 -runs=300 -max_len=1048576 "$leakdir" 2>&1 | grep -oE "rss: [0-9]+Mb" | tail -1 | grep -oE "[0-9]+")
      r2=$(bin/fuzz/fuzz_$t -seed=1 -runs=3000 -max_len=1048576 "$leakdir" 2>&1 | grep -oE "rss: [0-9]+Mb" | tail -1 | grep -oE "[0-9]+")
      rm -f "$leakdir"/*
      rmdir "$leakdir"
      if [ -z "$r1" ] || [ -z "$r2" ] || [ $((r2 - r1)) -gt 16 ]; then
        echo "FAIL  $t leak check: ${r1:-?} MB after 300 loads, ${r2:-?} MB after 3000"; status=1
      else
        echo "ok    $t leak check (${r1} -> ${r2} MB over 300 -> 3000 loads)"
      fi ;;
    esac
  done
  exit $status
fi

mkdir -p bin/fuzz/logs
touch bin/fuzz/.run-start
run_one() {
  local t=$1
  mkdir -p "bin/fuzz/corpus/$t" "bin/fuzz/crashes/$t"
  bin/fuzz/fuzz_$t "bin/fuzz/corpus/$t" -max_total_time="$time" -max_len="$(max_len "$t")" \
    -rss_limit_mb=4096 -timeout=30 -print_final_stats=1 \
    -artifact_prefix="bin/fuzz/crashes/$t/" > "bin/fuzz/logs/$t.log" 2>&1
  local rc=$?
  local stats
  stats=$(grep -E "^stat::number_of_executed_units|^stat::new_units_added" "bin/fuzz/logs/$t.log" | awk -F: '{printf "%s=%s ", $3, $4}')
  if [ $rc -eq 0 ]; then
    echo "ok    $t  $stats"
  else
    echo "CRASH $t (rc $rc): $(ls -t bin/fuzz/crashes/$t | head -1)  log: bin/fuzz/logs/$t.log"
  fi
}

running=0
for t in "${targets[@]}"; do
  run_one "$t" &
  running=$((running + 1))
  if [ $running -ge "$jobs" ]; then
    wait -n
    running=$((running - 1))
  fi
done
wait
# Exit 1 if this run saved any crash, timeout or out-of-memory input (libFuzzer's slow-unit reports,
# over 10 s, are kept for inspection but don't fail the run; -timeout=30 catches hangs).
if [ -n "$(find bin/fuzz/crashes -type f ! -name 'slow-unit-*' -newer bin/fuzz/.run-start 2>/dev/null | head -1)" ]; then
  exit 1
fi
