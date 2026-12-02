# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-02 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

| Capture | Silhouette (px) | Couverte | Effets | Seuil |
|---|---|---|---|---|
| combo 1 | 1484 | 4 % | 149 | tenu |
| combo 2 | 1249 | 4 % | 160 | tenu |
| finisher | 1377 | 1 % | 138 | tenu |
| finisher, fin | 1189 | 1 % | 138 | tenu |
| compétence | 1106 | 11 % | 260 | tenu |
| compétence, fin | 1093 | 9 % | 252 | tenu |
| ultime | 1194 | 5 % | 164 | tenu |
| ultime, fin | 1185 | 1 % | 158 | tenu |
| dash | 775 | 77 % | 162 | dépassé |
| attaque après dash | 295 | 69 % | 196 | dépassé |

Pire capture : 77 %.
- `couverture-fantassin-vk-1.jpg` : dash (77 %)
- `couverture-fantassin-vk-2.jpg` : attaque après dash (69 %)
- `couverture-fantassin-vk-3.jpg` : compétence (11 %)
