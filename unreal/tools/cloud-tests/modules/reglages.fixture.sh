#!/usr/bin/env bash
# Module reglages : contrôle Data/reglages (fautes de frappe, types) et écrit les JSON réglés dans $BS_OUT/reglages.
set -euo pipefail
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
