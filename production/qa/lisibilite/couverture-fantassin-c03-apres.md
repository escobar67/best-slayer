# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-09 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1364 | 88 % | 6 % | 25 | tenu | Node3D (Node3D) 57 %, Label3D (Label3D) 45 %, FxBurstsPool (Node3D) 16 %, OmniLight3D (OmniLight3D) 23 % |
| combo 2 | 1313 | 92 % | 2 % | 33 | tenu | @Node3D@3092/@MeshInstance3D×3 |
| finisher | 1436 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1384 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1379 | 74 % | 4 % | 134 | tenu | @Node3D@3155/@MeshInstance3D×3, Arena/@MeshInstance3D×15 |
| compétence, fin | 980 | 97 % | 4 % | 122 | tenu | FxBurstsPool (Node3D) 63 %, MeshInstance3D (MeshInstance3D) 32 %, Node3D (Node3D) 54 %, Label3D (Label3D) 33 % |
| ultime | 1281 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1275 | 100 % | 0 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 816 | 76 % | 12 % | 42 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 1102 | 56 % | 52 % | 73 | dépassé | DashTrail (Node3D) 78 %, FxBurstsPool (Node3D) 55 %, Node3D (Node3D) 78 %, Label3D (Label3D) 42 %, MeshInstance3D (MeshInstance3D) 56 %, OmniLight3D (OmniLight3D) 69 % |

Pire capture : 52 %.
Héros le moins visible : 56 % de sa silhouette.
- `couverture-fantassin-c03-apres-1.jpg` : attaque après dash (52 %)
- `couverture-fantassin-c03-apres-2.jpg` : dash (12 %)
- `couverture-fantassin-c03-apres-3.jpg` : combo 1 (6 %)
