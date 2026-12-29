#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Puts the tracker engine, at the commit in engine.pin, into engine/.
set -eu
cd "$(dirname "$0")/.."
pin=$(cat engine.pin)
[ -d engine/.git ] || git init -q engine
git -C engine fetch -q --depth 1 https://github.com/one-2/TranceTracker.git "$pin"
git -C engine checkout -q --detach "$pin"
test "$(git -C engine rev-parse HEAD)" = "$pin"
echo "engine/ is at $pin"
