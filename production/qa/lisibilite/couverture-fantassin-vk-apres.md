# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-02 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)

| Capture | Silhouette (px) | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|
| combo 1 | 1477 | 4 % | 149 | tenu | @Node3D@3136/@MeshInstance3D×3, Arena/@MeshInstance3D×6 |
| combo 2 | 1266 | 5 % | 160 | tenu | Arena/@MeshInstance3D×9, @Node3D@3177/@MeshInstance3D×3 |
| finisher | 1380 | 1 % | 138 | tenu |  |
| finisher, fin | 1178 | 1 % | 138 | tenu |  |
| compétence | 1117 | 7 % | 260 | tenu | @Node3D@3263/@MeshInstance3D×3, Arena/@MeshInstance3D×25 |
| compétence, fin | 1104 | 7 % | 252 | tenu | Arena/@MeshInstance3D×45 |
| ultime | 1183 | 5 % | 164 | tenu | FxBurstsPool/@GPUParticles3D×2, Arena/@MeshInstance3D×3 |
| ultime, fin | 1186 | 2 % | 158 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 777 | 36 % | 162 | tenu | @Node3D@2946/@MeshInstance3D×11, @Node3D@2964/@MeshInstance3D×14, DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×17 |
| attaque après dash | 283 | 34 % | 196 | tenu | @Node3D@3018/@MeshInstance3D×14, DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×4, Arena/@Label3D×1, Arena/@MeshInstance3D×1 |

Pire capture : 36 %.
- `couverture-fantassin-vk-apres-1.jpg` : dash (36 %)
- `couverture-fantassin-vk-apres-2.jpg` : attaque après dash (34 %)
- `couverture-fantassin-vk-apres-3.jpg` : compétence, fin (7 %)
