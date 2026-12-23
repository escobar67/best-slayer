#!/usr/bin/env bash
# Module boss_golden : réutilise la fixture du module boss (BSBossJsonFixture.h depuis assets/data/bosses.json).
set -euo pipefail
bash "$BS_HERE/modules/boss.fixture.sh"
