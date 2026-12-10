# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-10 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1318 | 98 % | 0 % | 25 | tenu | @Node3D@3113/@MeshInstance3D×3 |
| combo 2 | 1211 | 93 % | 2 % | 33 | tenu | @Node3D@3148/@MeshInstance3D×3 |
| finisher | 1438 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1387 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1218 | 92 % | 4 % | 139 | tenu | @Node3D@3211/@MeshInstance3D×3, Arena/@MeshInstance3D×18 |
| compétence, fin | 943 | 96 % | 2 % | 127 | tenu | Arena/@MeshInstance3D×38 |
| ultime | 1281 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1275 | 100 % | 0 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 821 | 76 % | 13 % | 42 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×16 |
| attaque après dash | 933 | 62 % | 51 % | 73 | dépassé | DashTrail (Node3D) 64 %, FxBurstsPool (Node3D) 74 %, Node3D (Node3D) 68 %, Label3D (Label3D) 78 %, MeshInstance3D (MeshInstance3D) 76 %, OmniLight3D (OmniLight3D) 73 % |

Pire capture : 51 %.
Héros le moins visible : 62 % de sa silhouette.
- `couverture-fantassin-sans-planches-1.jpg` : attaque après dash (51 %)
- `couverture-fantassin-sans-planches-2.jpg` : dash (13 %)
- `couverture-fantassin-sans-planches-3.jpg` : compétence (4 %)
