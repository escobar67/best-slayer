# Couverture du héros par ses propres effets — demain_9

- Date : 2026-12-02 ; 30 ennemis ; rendu gl_compatibility (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

| Capture | Silhouette (px) | Couverte | Effets | Seuil |
|---|---|---|---|---|
| combo 1 | 849 | 6 % | 32 | tenu |
| combo 2 | 830 | 7 % | 46 | tenu |
| finisher | 698 | 21 % | 66 | tenu |
| finisher, fin | 651 | 5 % | 65 | tenu |
| compétence | 329 | 3 % | 38 | tenu |
| compétence, fin | 396 | 0 % | 32 | tenu |
| ultime | 740 | 0 % | 26 | tenu |
| ultime, fin | 749 | 0 % | 21 | tenu |
| dash | 114 | 32 % | 36 | tenu |
| attaque après dash | 473 | 21 % | 54 | tenu |

Pire capture : 32 %.
- `couverture-demain_9-v2-1.jpg` : dash (32 %)
- `couverture-demain_9-v2-2.jpg` : finisher (21 %)
- `couverture-demain_9-v2-3.jpg` : attaque après dash (21 %)
