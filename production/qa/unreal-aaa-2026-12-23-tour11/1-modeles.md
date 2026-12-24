# Autel, Marchand et coffre (PR 530, 26bf5ec5), relus par le fil de contrôle

Vérifié : diff lu, images de `production/qa/evidence/unreal-props-2026-12-23/` regardées, `run.sh match` 33/33, `check_models.py` 0 écart,
GLB mesurés (12 520, 12 380 et 3 112 triangles, un matériau chacun). Rien compilé avec MSVC ni vu dans Unreal.

| Modèle | Note | Avis |
|---|---|---|
| Autel du Pacte | 7 | silhouette de presse gothique lisible à 15 m, matière crédible |
| Coffre de la Faille | 6,5 | riche et clair ; fissures violettes timides |
| Marchand Louche | 6 | étal réussi, personnage en blocs |

- **E19 tenu** : les trois repères ont un vrai modèle ; sans fichier, retour propre aux formes simples (`BSMatchDirector.cpp`, `LoadModel`).
- [P2][certain] **E45. Meubles traversables.** `ABSMatchMarker::PutModel` coupe la collision. Le héros traverse la pierre et le comptoir. Attendu : boîtes simples qui bloquent le héros seul, sans gêner caméra, ennemis ni navigation. Critère : le héros fait le tour de l'autel et l'interaction reste à portée de chaque côté.
- [P2][certain] **E46. Marchand.** Corps en blocs, bras en grue. Attendu : posture penchée, manteau d'une seule masse, balance tendue devant lui, visage éclairé par les lanternes. Critère : à 15 m on lit « un homme derrière un étal ».
- [P3][certain] **E47. Coffre.** Deux zigzags identiques en miroir. Attendu : fissures irrégulières, plus larges au joint. Critère : violet visible à 15 m, or toujours dominant.
