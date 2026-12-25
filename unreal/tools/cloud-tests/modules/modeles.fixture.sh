#!/usr/bin/env bash
# Cohérence des modèles (sans Unreal) : un écart arrête run.sh.
set -euo pipefail
python3 "$BS_REPO/unreal/tools/check_models.py"
# Matières (sans Unreal) : rugosité/reflet comme painted_look.gd, saturation, détails chauds, normales soudées.
python3 "$BS_REPO/unreal/tools/check_materials.py"
# Matière de près, maillages denses et finition commune (V5, V12, V16) ; le HLSL n'est compilé que si slangpy est là.
python3 "$BS_REPO/unreal/tools/check_matieres.py"
