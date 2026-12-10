# Couverture du héros par ses propres effets — fantassin

- Date : 2026-12-10 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros ; temps du rendu figé ;
  pixels qui bougent seuls écartés, effet compté seulement s'il est aussi peint sur le héros sans les ennemis)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Instables (px) | Visible | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|---|
| attaque après dash | 793 | 104 | 51 % | 8 % | 73 | tenu | DashTrail/@MeshInstance3D×4, FxBurstsPool/@GPUParticles3D×4, Arena/@Label3D×1, Arena/@MeshInstance3D×1, Arena/@OmniLight3D×1 |

Pire capture : 8 %.
Héros le moins visible : 51 % de sa silhouette.
- `couverture-fantassin-det1-1.jpg` : attaque après dash (8 %)
