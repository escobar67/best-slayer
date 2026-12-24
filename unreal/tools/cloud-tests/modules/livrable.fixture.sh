#!/usr/bin/env bash
# Le contrôle lui-même est éprouvé (oublis plantés), puis lancé sur le dépôt.
set -euo pipefail
python3 -B "$BS_HERE/../check_embarque.py" --autotest
python3 -B "$BS_HERE/../check_embarque.py"
