#!/usr/bin/env bash
# Fixture du module net_debordement : celles du Débordement et du réseau.
set -euo pipefail
bash "$BS_HERE/modules/pvp.fixture.sh"
bash "$BS_HERE/modules/net.fixture.sh"
