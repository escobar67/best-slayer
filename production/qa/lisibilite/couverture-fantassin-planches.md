# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-10 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1501 | 92 % | 4 % | 28 | tenu | @Node3D@3057/@MeshInstance3D×3 |
| combo 2 | 1439 | 92 % | 5 % | 39 | tenu | @Node3D@3095/@MeshInstance3D×3 |
| finisher | 1504 | 100 % | 0 % | 24 | tenu |  |
| finisher, fin | 1429 | 100 % | 0 % | 24 | tenu |  |
| compétence | 1368 | 80 % | 7 % | 159 | tenu | FxFlipbooksPool (Node3D) 55 %, FxBurstsPool (Node3D) 54 %, MeshInstance3D (MeshInstance3D) 19 %, Label3D (Label3D) 2 %, Node3D (Node3D) 54 %, OmniLight3D (OmniLight3D) 42 % |
| compétence, fin | 975 | 98 % | 3 % | 147 | tenu | FxBurstsPool/@GPUParticles3D×1, Arena/@MeshInstance3D×35 |
| ultime | 1291 | 100 % | 1 % | 67 | tenu | FxBurstsPool/@GPUParticles3D×3 |
| ultime, fin | 1279 | 100 % | 1 % | 63 | tenu | FxBurstsPool/@GPUParticles3D×3 |
| dash | 783 | 73 % | 14 % | 71 | tenu | DashTrail/@MeshInstance3D×4, FxFlipbooksPool/@GPUParticles3D×15, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 389 | 24 % | 17 % | 107 | tenu | DashTrail/@MeshInstance3D×4, FxFlipbooksPool/@GPUParticles3D×3, FxBurstsPool/@GPUParticles3D×3, Arena/@Label3D×1, Arena/@MeshInstance3D×1, Arena/@OmniLight3D×1 |

Pire capture : 17 %.
Héros le moins visible : 24 % de sa silhouette.
- `couverture-fantassin-planches-1.jpg` : attaque après dash (17 %)
- `couverture-fantassin-planches-2.jpg` : dash (14 %)
- `couverture-fantassin-planches-3.jpg` : compétence (7 %)
