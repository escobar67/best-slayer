#!/usr/bin/env bash
# Fixture du module net_carriere : celles du profil et du réseau.
set -euo pipefail
bash "$BS_HERE/modules/core.fixture.sh"
bash "$BS_HERE/modules/net.fixture.sh"
