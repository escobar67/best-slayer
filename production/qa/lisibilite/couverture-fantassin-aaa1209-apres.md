# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-09 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1657 | 91 % | 1 % | 25 | tenu | @Node3D@3061/@MeshInstance3D×3 |
| combo 2 | 1430 | 90 % | 0 % | 33 | tenu | @Node3D@3096/@MeshInstance3D×3 |
| finisher | 1589 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1413 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1198 | 76 % | 7 % | 134 | tenu | @Node3D@3159/@MeshInstance3D×3, Arena/@MeshInstance3D×15 |
| compétence, fin | 1165 | 89 % | 4 % | 122 | tenu | FxBurstsPool (Node3D) 9 %, MeshInstance3D (MeshInstance3D) 12 %, Node3D (Node3D) 21 %, Label3D (Label3D) 28 % |
| ultime | 1327 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1309 | 100 % | 0 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 919 | 84 % | 14 % | 42 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 889 | 38 % | 49 % | 73 | tenu | DashTrail (Node3D) 80 %, FxBurstsPool (Node3D) 15 %, Node3D (Node3D) 36 %, Label3D (Label3D) 79 %, MeshInstance3D (MeshInstance3D) 80 %, OmniLight3D (OmniLight3D) 71 % |

Pire capture : 49 %.
Héros le moins visible : 38 % de sa silhouette.
- `couverture-fantassin-aaa1209-apres-1.jpg` : attaque après dash (49 %)
- `couverture-fantassin-aaa1209-apres-2.jpg` : dash (14 %)
- `couverture-fantassin-aaa1209-apres-3.jpg` : compétence (7 %)
