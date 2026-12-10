# Couverture du héros par ses propres effets — fantassin

## Conclusion (2026-12-10)

**Non : sur aucune des 10 images le héros n'est couvert à plus de 50 % par ses propres effets.** Pire image : « dash »,
13 % (traîne de dash : le groupe `Node3D`, les images rémanentes, seul 12 %). « Attaque après dash » : 7 % (3 passages :
7,6 / 6,3 / 6,0 %), dont 5 % pour des `MeshInstance3D` et 4 % pour une `OmniLight3D` de l'arène. Les gerbes `FxBurstsPool`
pèsent 1 % (ultime) ou moins de 5 % partout. Les planches d'effets de la PR 292 ne sont pas dans `main` (PR ouverte,
non fusionnée au moment de la mesure) : mesure faite sans elles, à refaire après fusion avec la même commande.

Les « 50 à 62 % » de l'audit étaient un défaut de l'outil, pas du jeu. Sur les mêmes rendus de « attaque après dash », la
règle d'avant donnait 56,0 % et la règle corrigée 7,1 % (colonne « ancienne règle » du journal du script).

## Cause

Le héros est derrière un Tank que la PR 290 rend translucide. La comparaison « avec / sans effets » comptait comme
« effet sur le héros » tout pixel de la silhouette qui changeait d'une image à l'autre, y compris :
1. ce qui change sur l'ennemi translucide posé devant le héros (la lumière `OmniLight3D` d'un effet qui l'éclaire, son
   liseré, le chiffre de dégâts `Label3D` vu à travers lui) : le héros, lui, n'est pas touché ;
2. les pixels qui bougent tout seuls entre deux rendus (shaders au TIME des ennemis, fondu de transparence) : 92 à
   176 px instables sur 740 à 790 de silhouette sur cette image. D'où le bruit de ±5 points et le `Label3D` « seul » à
   71-78 % (il ne couvrait rien : le bruit était compté pour lui).
Geler le temps (point 2) ne suffit pas : avec le temps figé la règle d'avant donne encore 56 %, c'est le point 1 qui pèse.

## Correction de l'outil (`tools/qa/mesure_couverture_heros.gd`, `tools/qa/coverage_rules.gd`)

- `Engine.time_scale = 0` pendant la mesure : TIME des shaders, particules et fondus figés.
- Deuxième rendu de `m0` (`m0b`) : tout pixel qui diffère entre les deux est écarté (silhouette et couverture), compté dans
  la colonne « Instables ».
- Rendu `mf1` (sans ennemis, effets visibles) : un pixel n'est « couvert » que si l'effet y change aussi cette image sans
  ennemis, donc si l'effet est peint sur le héros lui-même.
- Part de chaque groupe d'effets mesurée dès 5 % (et non seulement au-dessus du seuil) ; argument facultatif 3 = nom d'une
  capture pour une repasse rapide. Tests : `tests/unit/qa/coverage_rules_test.gd` (+2).

## Déterminisme

« Attaque après dash », 3 passages indépendants (`...-passage1|2|3.md`) : 7,6 / 6,3 / 6,0 % (écart 1,6 point ; avant :
50 à 62 %). Le reste de l'écart vient de l'arène (silhouette sans ennemis 1 486 à 1 562 px d'un lancement à l'autre), pas
des rendus d'un même lancement ; l'outil n'a pas de prise dessus. Les passes de masque de plusieurs lancements ne sont pas
au pixel près identiques ; ±2 points est ce que la mesure garantit.

## Correction à faire sur les effets
Aucune n'est nécessaire pour le critère M1 (50 %). Si l'on veut quand même réduire : la traîne de dash (12-13 % sur « dash »)
est le seul poste notable ; `dash_trail.gd > near_fade_from/to` (déjà 2 m / 0,9 m) peut être augmenté. Pas touché ici.
Lecture : « Visible » 53 % sur « attaque après dash » (Tank devant le héros) est le vrai point faible, pas la couverture.

- Date : 2026-12-10 ; 30 ennemis ; rendu forward_plus (llvmpipe (LLVM 20.1.2, 256 bits))
- Seuil de la feuille de route (M1) : au plus 50 % de la silhouette couverte sur chaque capture
- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros ; temps du rendu figé ;
  pixels qui bougent seuls écartés, effet compté seulement s'il est aussi peint sur le héros sans les ennemis)

- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de
  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)

| Capture | Silhouette (px) | Instables (px) | Visible | Couverte | Effets | Seuil | Part par effet (dès 5 %), sinon effets à moins de 1,5 m |
|---|---|---|---|---|---|---|---|
| combo 1 | 1284 | 14 | 96 % | 0 % | 25 | tenu | @Node3D@3122/@MeshInstance3D×3 |
| combo 2 | 1294 | 0 | 99 % | 3 % | 33 | tenu | @Node3D@3157/@MeshInstance3D×3 |
| finisher | 1438 | 0 | 100 % | 0 % | 18 | tenu |  |
| finisher, fin | 1386 | 0 | 100 % | 0 % | 18 | tenu |  |
| compétence | 1164 | 111 | 87 % | 0 % | 139 | tenu | @Node3D@3220/@MeshInstance3D×3, Arena/@MeshInstance3D×18 |
| compétence, fin | 948 | 13 | 97 % | 0 % | 127 | tenu | Arena/@MeshInstance3D×38 |
| ultime | 1281 | 0 | 100 % | 1 % | 42 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| ultime, fin | 1275 | 0 | 100 % | 1 % | 38 | tenu | FxBurstsPool/@GPUParticles3D×2 |
| dash | 821 | 0 | 76 % | 13 % | 42 | tenu | Node3D (Node3D) 12 % |
| attaque après dash | 747 | 92 | 53 % | 7 % | 73 | tenu | MeshInstance3D (MeshInstance3D) 5 %, OmniLight3D (OmniLight3D) 4 % |

Pire capture : 13 %.
Héros le moins visible : 53 % de sa silhouette.
- `couverture-fantassin-2026-12-10-1.jpg` : dash (13 %)
- `couverture-fantassin-2026-12-10-2.jpg` : attaque après dash (7 %)
- `couverture-fantassin-2026-12-10-3.jpg` : combo 2 (3 %)
