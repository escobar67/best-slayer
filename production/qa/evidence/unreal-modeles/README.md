# Preuves — import des 5 modèles de la mini-version Unreal (21/12/2026)

Unreal 5.9.0 (5.9.0-61469031+++UE5+Release-5.9), Visual Studio 2026 / MSVC 14.44, RTX 4060 (pilote 610.88).

- `import-modeles.json` : rapport de `unreal/tools/import_models.py` **après** la correction de pose du Fantassin
  (`glb_rest_pose.py`). Pour le Fantassin, la boîte du SkeletalMesh contient l'épée, qui pend sous les pieds en pose
  de référence : `echelle` et `pivot` y sont « a_verifier » pour cette raison (corps seul : 0 → 170,5 cm, mesuré
  dans le GLB en pose de repos).
- `materiaux-modeles.json` : rapport de `setup_materials.py` (maître `M_BS_Personnage` corrigé, 6 instances).
- `captures-1846-avant-correction-pose/` : 1re série de captures (1280×720, sans ray tracing/Lumen/Nanite), prise
  AVANT la correction de pose : le Fantassin y est enfoncé de 86 cm, la mise en scène (cadrage, contre-jour, sol absent
  sous les plans 3 et 4) est celle de l'ancien script. Gardées comme preuve du défaut.
- `journal-plantage-gpu.txt` : extrait du journal du plantage GPU de 18:38 (ray tracing actif, compilation du path
  tracing, DXGI_ERROR_DEVICE_REMOVED) et de la capture sans plantage de 18:45 (`-dpcvars` sans ray tracing).
