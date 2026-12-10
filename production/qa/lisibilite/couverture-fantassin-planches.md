# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-10 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|
| combo 1 | 1271 | 96 % | 0 % | 28 | tenu | @Node3D@3108/@MeshInstance3D×3 |
| combo 2 | 1227 | 94 % | 0 % | 39 | tenu | @Node3D@3146/@MeshInstance3D×3 |
| finisher | 1440 | 100 % | 0 % | 24 | tenu |  |
| finisher, fin | 1386 | 100 % | 0 % | 24 | tenu |  |
| compétence | 1225 | 92 % | 4 % | 164 | tenu | FxBurstsPool/@GPUParticles3D×1, @Node3D@3224/@MeshInstance3D×3, Arena/@MeshInstance3D×18 |
| compétence, fin | 954 | 96 % | 0 % | 152 | tenu | FxBurstsPool/@GPUParticles3D×1, Arena/@MeshInstance3D×38 |
| ultime | 1281 | 100 % | 1 % | 67 | tenu | FxBurstsPool/@GPUParticles3D×3 |
| ultime, fin | 1275 | 100 % | 0 % | 63 | tenu | FxBurstsPool/@GPUParticles3D×3 |
| dash | 809 | 75 % | 12 % | 71 | tenu | DashTrail/@MeshInstance3D×4, FxFlipbooksPool/@GPUParticles3D×15, FxBurstsPool/@GPUParticles3D×14 |
| attaque après dash | 899 | 65 % | 62 % | 107 | dépassé | DashTrail (Node3D) 70 %, FxFlipbooksPool (Node3D) 33 %, FxBurstsPool (Node3D) 64 %, Node3D (Node3D) 41 %, Label3D (Label3D) 71 %, MeshInstance3D (MeshInstance3D) 78 %, OmniLight3D (OmniLight3D) 69 % |

Pire capture : 62 %.
Héros le moins visible : 65 % de sa silhouette.
- `couverture-fantassin-planches-1.jpg` : attaque après dash (62 %)
- `couverture-fantassin-planches-2.jpg` : dash (12 %)
- `couverture-fantassin-planches-3.jpg` : compétence (4 %)
