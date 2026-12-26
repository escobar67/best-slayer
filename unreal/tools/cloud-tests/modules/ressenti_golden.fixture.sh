#!/usr/bin/env bash
# Module ressenti_golden : données des modules match (arena_waves, progression, enemies) et vfx (feedback.json).
set -euo pipefail
bash "$BS_HERE/modules/match.fixture.sh"
bash "$BS_HERE/modules/vfx.fixture.sh"
