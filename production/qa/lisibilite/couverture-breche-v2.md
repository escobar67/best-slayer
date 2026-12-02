# Couverture du héros par ses propres effets — breche

- Date : 2026-12-02 ; 30 ennemis ; rendu gl_compatibility (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

| Capture | Silhouette (px) | Couverte | Effets | Seuil |
|---|---|---|---|---|
| combo 1 | 2240 | 1 % | 48 | tenu |
| combo 2 | 1752 | 2 % | 75 | tenu |
| finisher | 1544 | 1 % | 76 | tenu |
| finisher, fin | 2018 | 6 % | 69 | tenu |
| compétence | 1903 | 0 % | 82 | tenu |
| compétence, fin | 1870 | 0 % | 73 | tenu |
| ultime | 1878 | 0 % | 64 | tenu |
| ultime, fin | 2065 | 0 % | 61 | tenu |
| dash | 1621 | 24 % | 81 | tenu |
| attaque après dash | 910 | 11 % | 94 | tenu |

Pire capture : 24 %.
- `couverture-breche-v2-1.jpg` : dash (24 %)
- `couverture-breche-v2-2.jpg` : attaque après dash (11 %)
- `couverture-breche-v2-3.jpg` : finisher, fin (6 %)
