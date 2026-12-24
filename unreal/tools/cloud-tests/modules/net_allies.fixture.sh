#!/usr/bin/env bash
# Fixture du module net_allies : celles du réseau et des héros.
set -euo pipefail
bash "$BS_HERE/modules/net.fixture.sh"
bash "$BS_HERE/modules/heros_commun.fixture.sh"
