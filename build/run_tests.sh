#!/bin/sh
# Copyright 2026 veyne.
# SPDX-License-Identifier: Apache-2.0

set -u

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TIMEOUT=${TIMEOUT:-30}
SUMMARY_RE='total[[:space:]]+[0-9]+[[:space:]]+[0-9]+[[:space:]]+[0-9]+'
JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)
ROWS=$(mktemp)
REGRESSION_PASS=1

trap 'rm -f "$ROWS"' EXIT

record() {
    printf '%-20s %s\n' "$1" "$2" >> "$ROWS"
}

build() {
    name=$1
    shift
    printf '[build] %-8s ... ' "$name"
    if make -C "$ROOT" -j"$JOBS" "$@" >/dev/null 2>&1; then
        printf 'ok\n'
        record "$name build" PASS
    else
        printf 'FAILED\n'
        record "$name build" FAIL
        REGRESSION_PASS=0
    fi
}

run_target() {
    name=$1
    timeout_s=$2
    serial=$3
    shift 3
    printf '[run]   %-8s\n' "$name"
    rm -f "$serial"
    timeout "$timeout_s" make -C "$ROOT" "$@" run >/dev/null 2>&1 &
    runner=$!
    waited=0
    summary=""
    while [ "$waited" -lt "$timeout_s" ]; do
        sleep 2
        waited=$((waited + 2))
        if [ -f "$serial" ]; then
            summary=$(grep -oE "$SUMMARY_RE" "$serial" | tail -1)
            if [ -n "$summary" ]; then
                break
            fi
            if [ $((waited % 10)) -eq 0 ]; then
                last=$(grep -oE '=== [a-z_]+ ===' "$serial" | tail -1)
                printf '  waiting %ss/%ss  %s\n' "$waited" "$timeout_s" "$last"
            fi
        fi
    done
    kill -TERM -"$runner" 2>/dev/null || kill -TERM "$runner" 2>/dev/null
    sleep 1
    kill -KILL -"$runner" 2>/dev/null || true
    wait "$runner" 2>/dev/null || true
    ps -eo pid,args | grep '[q]emu-system' | awk '{print $1}' | while read p; do kill -KILL "$p" 2>/dev/null; done
    sleep 1
    if [ -z "$summary" ]; then
        printf '  %s: no summary (timeout or boot failure)\n' "$name"
        record "$name run" "TIMEOUT/NO SUMMARY"
        REGRESSION_PASS=0
    else
        pass_count=$(echo "$summary" | awk '{print $2}')
        fail_count=$(echo "$summary" | awk '{print $3}')
        total_count=$(echo "$summary" | awk '{print $4}')
        printf '  %s: %s/%s\n' "$name" "$pass_count" "$total_count"
        record "$name run" "$pass_count/$total_count"
        if [ "$fail_count" -ne 0 ]; then
            tail -n 40 "$serial"
            REGRESSION_PASS=0
        fi
    fi
}

if [ "${SKIP_X86:-0}" != "1" ]; then
    build "x86-64" ARCH=x86 BITS=64
    build "x86-32" ARCH=x86 BITS=32
fi
build "arm64" ARCH=arm64

if [ "$REGRESSION_PASS" -eq 1 ]; then
    if [ "${SKIP_X86:-0}" != "1" ]; then
        run_target "x86-64" "$TIMEOUT" "$ROOT/out/x86_64/serial.log" ARCH=x86 BITS=64
        printf '  x86-32: build ready in out/x86_32, run manually via VMware\n'
        record "x86-32 run" "manual (VMware)"
    fi
    run_target "arm64" "$TIMEOUT" "$ROOT/out/arm64/serial.log" ARCH=arm64
fi

printf '\n'
printf '%-20s %s\n' "target" "result"
printf '%s\n' "--------------------------------------"
cat "$ROWS"
printf '%s\n' "--------------------------------------"
if [ "$REGRESSION_PASS" -eq 1 ]; then
    printf 'regression PASSED\n'
    exit 0
fi
printf 'regression FAILED\n'
exit 1