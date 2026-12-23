#!/usr/bin/env bash
# Cohérence des modèles (sans Unreal) : un écart arrête run.sh.
set -euo pipefail
python3 "$BS_REPO/unreal/tools/check_models.py"
# Matières (sans Unreal) : rugosité/reflet comme painted_look.gd, saturation, détails chauds, normales soudées.
python3 "$BS_REPO/unreal/tools/check_materials.py"
