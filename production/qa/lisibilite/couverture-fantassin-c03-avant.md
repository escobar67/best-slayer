# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-09 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1533 | 94 % | 3 % | 25 | tenu | Node3D (Node3D) 25 %, Label3D (Label3D) 47 %, FxBurstsPool (Node3D) 29 %, OmniLight3D (OmniLight3D) 67 % |
| combo 2 | 1388 | 85 % | 3 % | 33 | tenu | @Node3D@3096/@MeshInstance3D×3 |
| finisher | 1504 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1427 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1192 | 77 % | 6 % | 134 | tenu | FxBurstsPool (Node3D) 72 %, MeshInstance3D (MeshInstance3D) 65 %, Label3D (Label3D) 21 %, Node3D (Node3D) 30 %, OmniLight3D (OmniLight3D) 61 % |
| compétence, fin | 958 | 88 % | 1 % | 122 | tenu | Arena/@MeshInstance3D×35 |
| ultime | 1291 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1279 | 100 % | 0 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 789 | 74 % | 14 % | 42 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 511 | 28 % | 24 % | 73 | tenu | DashTrail (Node3D) 80 %, FxBurstsPool (Node3D) 28 %, Node3D (Node3D) 74 %, Label3D (Label3D) 54 %, MeshInstance3D (MeshInstance3D) 56 %, OmniLight3D (OmniLight3D) 58 % |

Pire capture : 24 %.
Héros le moins visible : 28 % de sa silhouette.
- `couverture-fantassin-c03-avant-1.jpg` : attaque après dash (24 %)
- `couverture-fantassin-c03-avant-2.jpg` : dash (14 %)
- `couverture-fantassin-c03-avant-3.jpg` : compétence (6 %)
