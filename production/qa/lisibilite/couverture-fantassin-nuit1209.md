# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-09 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1582 | 85 % | 3 % | 25 | tenu | @Node3D@3055/@MeshInstance3D×3 |
| combo 2 | 1451 | 99 % | 2 % | 33 | tenu | @Node3D@3090/@MeshInstance3D×3 |
| finisher | 1588 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1411 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1375 | 72 % | 3 % | 134 | tenu | @Node3D@3153/@MeshInstance3D×3, Arena/@MeshInstance3D×15 |
| compétence, fin | 1110 | 98 % | 0 % | 122 | tenu | Arena/@MeshInstance3D×35 |
| ultime | 1309 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1315 | 100 % | 0 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 919 | 84 % | 14 % | 42 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 489 | 28 % | 36 % | 73 | tenu | DashTrail (Node3D) 35 %, FxBurstsPool (Node3D) 82 %, Node3D (Node3D) 80 %, Label3D (Label3D) 54 %, MeshInstance3D (MeshInstance3D) 68 %, OmniLight3D (OmniLight3D) 74 % |

Pire capture : 36 %.
Héros le moins visible : 28 % de sa silhouette.
- `couverture-fantassin-nuit1209-1.jpg` : attaque après dash (36 %)
- `couverture-fantassin-nuit1209-2.jpg` : dash (14 %)
- `couverture-fantassin-nuit1209-3.jpg` : compétence (3 %)
