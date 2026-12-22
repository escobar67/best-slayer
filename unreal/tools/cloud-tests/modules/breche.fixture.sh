#!/usr/bin/env bash
# Fixture du module breche : mêmes JSON aplatis que heros_commun (BSHeroJsonFixture.h), générés par sa fixture.
set -euo pipefail
bash "$BS_HERE/modules/heros_commun.fixture.sh"
