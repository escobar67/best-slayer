#!/usr/bin/env bash
# Fixture du module demain9 : les JSON du jeu aplatis (BSHeroJsonFixture.h), générés par la fixture de heros_commun.
set -euo pipefail
if [ ! -f "$BS_OUT/BSHeroJsonFixture.h" ]; then bash "$BS_HERE/modules/heros_commun.fixture.sh"; fi
