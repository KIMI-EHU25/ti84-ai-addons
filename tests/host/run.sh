#!/usr/bin/env bash
# Host-side unit tests (no ESP32 needed). Run from the repo root.
set -e
cd "$(dirname "$0")/../.."
c++ -std=c++17 -Wall -Wextra -Isrc tests/host/test_batch.cpp -o /tmp/test_batch
/tmp/test_batch
c++ -std=c++17 -Wall -Wextra -Isrc tests/host/test_ti_text.cpp -o /tmp/test_ti_text
/tmp/test_ti_text
