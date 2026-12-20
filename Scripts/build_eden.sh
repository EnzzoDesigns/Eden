#!/usr/bin/env bash
# Fast, low-noise incremental build + headless test runner for Eden: Thread & Ash (UE 5.9).
# Designed to minimize AI token/credit usage by combining build, editor check, and tests
# into one command with compact output (errors + summary only).
#
# Usage:
#   ./Scripts/build_eden.sh                  # Incremental build only
#   ./Scripts/build_eden.sh --test           # Build + run Eden.Magic tests (if Editor closed)
#   ./Scripts/build_eden.sh --test Eden      # Build + run all Eden.* tests

set -euo pipefail

UE_ROOT="/Users/Shared/Epic Games/UE_5.9"
PROJ_DIR="/Users/enzzodesigns/Documents/Unreal Projects/EdenThreadAndAsh"
UPROJECT="$PROJ_DIR/EdenThreadAndAsh.uproject"
BUILD_SH="$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh"
EDITOR_CMD="$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd"

RUN_TESTS=0
TEST_FILTER="Eden.Magic"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --test)
      RUN_TESTS=1
      if [[ $# -gt 1 && "$2" != --* ]]; then
        TEST_FILTER="$2"
        shift
      fi
      ;;
    --no-test)
      RUN_TESTS=0
      ;;
    *)
      echo "Unknown option: $1" >&2
      exit 2
      ;;
  esac
  shift
done

EDITOR_OPEN=0
if pgrep -q "UnrealEditor"; then
  EDITOR_OPEN=1
  echo "[eden-build] Note: UnrealEditor is open (UBT will produce a hot-reload dylib)."
fi

LOG_FILE="/tmp/eden_build_last.log"
set +e
"$BUILD_SH" EdenThreadAndAshEditor Mac Development "$UPROJECT" -WaitMutex >"$LOG_FILE" 2>&1
BUILD_RC=$?
set -e

if [[ $BUILD_RC -ne 0 ]]; then
  echo "[eden-build] BUILD FAILED (exit $BUILD_RC):"
  grep -E "Error:|error:|fatal error:|Unhandled|Result:" "$LOG_FILE" | tail -n 30 || tail -n 30 "$LOG_FILE"
  exit $BUILD_RC
fi

echo "[eden-build] BUILD SUCCEEDED"
grep -E "^\[[0-9]+/[0-9]+\]|Total time|Result:" "$LOG_FILE" | tail -n 8 || true

if [[ $RUN_TESTS -eq 1 ]]; then
  if [[ $EDITOR_OPEN -eq 1 ]]; then
    echo "[eden-build] Skipping headless tests while UnrealEditor is open (close editor for clean test run)."
    exit 0
  fi

  TEST_LOG="/tmp/eden_test_last.log"
  set +e
  "$EDITOR_CMD" "$UPROJECT" \
    -ExecCmds="Automation RunTests $TEST_FILTER" \
    -TestExit="Automation Test Queue Empty" \
    -nullrhi -unattended -nosplash -nopause -stdout >"$TEST_LOG" 2>&1
  TEST_RC=$?
  set -e

  echo "[eden-build] TESTS ($TEST_FILTER):"
  grep -E "Test Completed|Automation Test Queue Empty|No automation tests matched" "$TEST_LOG" | tail -n 30 || true

  if grep -q "Result={Fail}" "$TEST_LOG" || grep -q "No automation tests matched" "$TEST_LOG" || [[ $TEST_RC -ne 0 ]]; then
    echo "[eden-build] TEST FAILURES DETECTED (exit $TEST_RC)"
    grep -E "Error:|Result=\{Fail\}" "$TEST_LOG" | tail -n 20 || true
    exit 1
  fi
fi
