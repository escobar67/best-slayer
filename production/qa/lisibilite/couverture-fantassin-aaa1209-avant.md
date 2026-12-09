# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-09 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1573 | 97 % | 0 % | 25 | tenu | @Node3D@3051/@MeshInstance3D×3 |
| combo 2 | 1479 | 99 % | 5 % | 33 | tenu | Label3D (Label3D) 28 %, FxBurstsPool (Node3D) 61 %, Node3D (Node3D) 27 %, OmniLight3D (OmniLight3D) 53 % |
| finisher | 1587 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1411 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1579 | 58 % | 10 % | 134 | tenu | @Node3D@3149/@MeshInstance3D×3, Arena/@MeshInstance3D×15 |
| compétence, fin | 1150 | 88 % | 1 % | 122 | tenu | Arena/@MeshInstance3D×35 |
| ultime | 1327 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1309 | 100 % | 1 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 919 | 84 % | 14 % | 42 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 472 | 32 % | 17 % | 73 | tenu | DashTrail (Node3D) 45 %, FxBurstsPool (Node3D) 37 %, Node3D (Node3D) 62 %, Label3D (Label3D) 49 %, MeshInstance3D (MeshInstance3D) 52 %, OmniLight3D (OmniLight3D) 74 % |

Pire capture : 17 %.
Héros le moins visible : 32 % de sa silhouette.
- `couverture-fantassin-aaa1209-avant-1.jpg` : attaque après dash (17 %)
- `couverture-fantassin-aaa1209-avant-2.jpg` : dash (14 %)
- `couverture-fantassin-aaa1209-avant-3.jpg` : compétence (10 %)
