# Couverture du héros par ses propres effets — severe

- Date : 2026-12-02 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

| Capture | Silhouette (px) | Couverte | Effets | Seuil |
|---|---|---|---|---|
| combo 1 | 3072 | 11 % | 62 | tenu |
| combo 2 | 2823 | 3 % | 81 | tenu |
| finisher | 2612 | 3 % | 101 | tenu |
| finisher, fin | 2677 | 0 % | 90 | tenu |
| compétence | 2704 | 0 % | 91 | tenu |
| compétence, fin | 2662 | 0 % | 87 | tenu |
| ultime | 2625 | 3 % | 68 | tenu |
| ultime, fin | 2628 | 3 % | 60 | tenu |
| dash | 1533 | 1 % | 64 | tenu |
| attaque après dash | 1374 | 63 % | 130 | dépassé |

Pire capture : 63 %.
- `couverture-severe-vk-avant-1.jpg` : attaque après dash (63 %)
- `couverture-severe-vk-avant-2.jpg` : combo 1 (11 %)
- `couverture-severe-vk-avant-3.jpg` : finisher (3 %)
