# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-10 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros ; temps du rendu figé ;
  pixels qui bougent seuls écartés, effet compté seulement s'il est aussi peint sur le héros sans les ennemis)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Instables (px) | Visible | Couverte | Effets | Seuil | Part par effet (dès 5 %), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|---|
| combo 1 | 1236 | 39 | 92 % | 0 % | 29 | tenu | @Node3D@3140/@MeshInstance3D×3 |
| combo 2 | 1184 | 57 | 93 % | 0 % | 34 | tenu | @Node3D@3176/@MeshInstance3D×3 |
| finisher | 1414 | 0 | 100 % | 0 % | 19 | tenu |  |
| finisher, fin | 1503 | 0 | 100 % | 0 % | 19 | tenu |  |
| compétence | 1082 | 4 | 91 % | 0 % | 150 | tenu | FxBurstsPool/@GPUParticles3D×1, @Node3D@3248/@MeshInstance3D×3, Arena/@MeshInstance3D×18 |
| compétence, fin | 1251 | 32 | 96 % | 2 % | 143 | tenu | FxBurstsPool/@GPUParticles3D×1, Arena/@MeshInstance3D×38 |
| ultime | 1405 | 0 | 100 % | 3 % | 68 | tenu | FxBurstsPool/@GPUParticles3D×3 |
| ultime, fin | 1281 | 0 | 100 % | 0 % | 64 | tenu | FxBurstsPool/@GPUParticles3D×3 |
| dash | 921 | 0 | 92 % | 14 % | 72 | tenu | Node3D (Node3D) 14 % |
| attaque après dash | 616 | 242 | 53 % | 18 % | 108 | tenu | DashTrail (Node3D) 4 %, FxBurstsPool (Node3D) 5 %, Node3D (Node3D) 6 %, Label3D (Label3D) 5 %, MeshInstance3D (MeshInstance3D) 16 %, OmniLight3D (OmniLight3D) 4 % |

Pire capture : 18 %.
Héros le moins visible : 53 % de sa silhouette.
- `couverture-fantassin-lot2-avant-1.jpg` : attaque après dash (18 %)
- `couverture-fantassin-lot2-avant-2.jpg` : dash (14 %)
- `couverture-fantassin-lot2-avant-3.jpg` : ultime (3 %)
