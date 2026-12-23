# Relecture neuve de La Fonderie sur Unreal (PR 529, tête aa729757)

Rien n'a été compilé ni vu dans Unreal. Les 13 images viennent de Blender. Aucune note ne dépasse 7.
Chemins : `S` = `unreal/BestSlayer/Source/BestSlayer/Private`, `F` = `unreal/tools/arena/fonderie`, `D` = `unreal/BestSlayer/Data`.

## Verdict
- Aucun P0. Le décor est un très grand progrès sur la capture Unreal du 21 décembre et dépasse la version Godot.
- **Bloquant pour la fusion : oui, pour trois petites corrections sûres** : R35 (éclairage du Radôme changé), R36 (Nuit Néon) et R37 (dalles du Fissureur). Ce sont trois choses déjà faites que cette PR abîme.
- Le reste peut suivre après le premier passage sur le PC.

## Notes
| Bloc | Note | Base |
|---|---|---|
| Décor et composition | 7/10 | aperçu hors moteur |
| Lumière et ciel | 6/10 | aperçu hors moteur |
| Lisibilité du combat | 6/10 | aperçu hors moteur |
| Solidité technique | 6/10 | lu dans le code, contrôles du cloud |

## Contrôles lancés
- `run.sh fonderie` : 4 tests sur 4 verts.
- `check-engine.sh` : 360 fichiers, 0 erreur, 0 alerte. Il accepte un nom faux : ce n'est pas une compilation.
- `check_fonderie.py` : 45 matières, 40 modules, 0 erreur. Par défaut il dit « 26 nœuds HLSL NON compilés » ; avec slangpy installé à part, les 26 compilent.
- `check_models.py` : 0 écart, mais 7 modèles non contrôlés faute de Godot. `check_materials.py` : 0 écart.
- Aperçu recalculé par moi en changeant une seule ligne (reflets des lampes), voir R40.

## Numéros demandés
| N° | Verdict | Preuve |
|---|---|---|
| R01 ciel | tenu (code et aperçu) | Dôme peint `F/build_fonderie_kit.py:582-647`, atmosphère éteinte `S/Arena/BSArenaActor.cpp` BuildLighting. Saturation mesurée 0,15 à 0,18, sous 0,30. |
| R02 air | partiel | Cendres, escarbilles et vapeur animées `build_fonderie_kit.py:490-573`. Dans les images de jeu, les cendres ne se voient presque pas et la vapeur est à peine lisible (`steam_alpha` 0,30), loin de la planche d'ambiance. |
| R03 étalonnage | partiel | Branché mais neutre : `D/arena_render.json` saturation 1, contraste 1, `grade_curve` 0. La matière de post-traitement tourne pour ne rien changer (`build_fonderie_kit.py:664`). |
| R04 Lumen | partiel, non confirmable sans PC | Le décor est passé en StaticMesh instancié (`BSArenaActor.cpp` BuildKit) : la cause est traitée. |
| R06 grain | partiel, non confirmable sans PC | 48 lumières sans ombre sortent de MegaLights (AddPointLight) ; 9 y restent, plus la lune. |
| R07 modèles | tenu | Lingots, creuset, caisses, poutrelles repris des GLB du jeu (`F/build_kit.py:991-1022`), presse remodelée. |
| R08 flammes | tenu dans le code | `build_fonderie_kit.py:470-488`. 5 vasques brûlent, 3 couvent (choix F-15). Mouvement à voir sur PC. |
| R09 cylindres | tenu | Aucun bout ouvert ni facette gênante dans les 13 images. |
| R10 sol | tenu | 10 grilles (`build_kit.py:1029`), fissures, suie, gravats. Pas de tache répétée visible. |
| R11 alcôves | partiel | Une lampe visible partout où il y a une lumière, mais elle est blanche à l'image (R42). |
| R12 lointain | tenu | Créneaux, flèches, fenêtres, nef en ruine ; château reconnaissable. |
| R20 jambes | partiel | centre_sud : bottes à 34 sur 255, sol voisin à 26 ; centre_nord : 34 contre 46. Le liseré cyan aide le haut du corps, pas les pieds. |

## L'aperçu Blender est-il honnête ?
Plutôt oui : mêmes modules, mêmes poses (calculées par le vrai C++), mêmes couleurs, même bruit normalisé, même exposition.
Il en dit plus ou moins que le jeu sur ces points :
- Il **coupe les reflets des lampes** (`F/preview.py:483`), le jeu les garde (R40).
- La **porte du boss** y porte les matières du kit (`preview.py:452-454`) ; le jeu garde celles de `build_fonderie.py` build_door. L'image de la porte n'est pas une preuve.
- Les **personnages** y ont leurs matières d'origine, pas celles d'Unreal (désaturées, R17). Leur lisibilité est donc flattée.
- Halo et vignette sont dosés à la main (×0,35, `preview.py:707-708`) ; brouillard, rebonds et vapeur sont approchés, image débruitée.
- Il ne montre ni interface, ni télégraphe, ni foule, ni mouvement, ni grain.

## Défauts nouveaux
- **R35 [P1][certain] La contre-lumière à 7 lux change aussi le Radôme.** Le joueur y verra ses personnages éclairés plus fort par derrière que par le soleil. Preuve : `D/presentation.json` character_fill.lux passe de 2 à 7 et `S/Arena/BSArenaStage.cpp:136-163` l'applique à toute arène. Soleil du crépuscule : 1,95 × 3,14 = 6,1 lux. À la Fonderie, l'appoint vaut déjà 2,7 fois la lune (2,6 lux). Correction attendue : valeur par arène, 2 au Radôme. Critère de réussite : un test lit 7 à la Fonderie et 2 au Radôme. (Le fil d'intégration le demande déjà.)
- **R36 [P2][certain] Nuit Néon n'éteint plus le ciel de la Fonderie.** La cour devient noire sous un ciel resté clair et un château embrumé lumineux. Preuve : `S/Match/BSMatchNight.cpp:108` cherche un maillage procédural nommé « CielPeint » ; le nouveau ciel est un maillage instancié, sans paramètre de couleur (`build_fonderie_kit.py:582-647`). Avant, l'atmosphère suivait la lune ; elle est éteinte. La brume du château est émissive et fixe (`:282`). Correction attendue : paramètre d'intensité sur ciel et brume, piloté par la nuit. Critère de réussite : le ciel baisse du même rapport que `sky_mult`, au Radôme comme à la Fonderie.
- **R37 [P2][certain] Les dalles soulevées par le Fissureur perdent la pierre du sol.** Elles sortent en gris uni. Preuve : `S/Enemies/BSEnemySpecials.cpp:51` et `:250-270` ne lisent que les maillages procéduraux portant `MI_Fonderie_Sol` ; avec le kit, ce maillage est vide. Correction attendue : donner aux dalles une matière du kit ; le sol du kit utilise les UV de chaque dalle, ajouter son nom à la liste ne suffit pas. Critère de réussite : dalle levée de même teinte que le sol.
- **R38 [P2][certain] Le décor de repli n'est pas l'ancien décor.** Tant que `build_fonderie.py` n'a pas tourné, la cour est l'ancienne, mais avec les réglages du nouveau : feux de 156 à 36 cd, brume triplée, trois vasques sans lumière, lampes placées devant rien. Preuve : `D/arena_render.json`, et BuildLighting utilise FBSFonderieKit dans les deux cas. Le script ne tourne qu'avec `matin.ps1 -Retour` (`unreal/tools/matin.ps1:162-173`) ou `validate-fonderie.ps1`. Correction attendue : deux jeux de valeurs, ou lancer le script dès que le kit manque. Critère de réussite : sans kit, image identique à avant la PR.
- **R39 [P2][certain] Un échec des matières passe pour un succès.** Si une étape de matière échoue, les modules existent quand même : le jeu montre la matière par défaut ou celle de l'import, sans repli ni erreur en jeu. Preuve : BuildKit ne contrôle que les maillages ; `dress` note l'erreur dans le JSON seulement (`build_fonderie_kit.py:723-726`) ; `matin.ps1` copie `arena-build.json` sans en lire les erreurs. Correction attendue : contrôler aussi les matières et afficher ROUGE dans le bilan. Critère de réussite : une matière retirée donne une ligne rouge.
- **R40 [P2][certain] Reflets des lampes ni réglés ni montrés.** Preuve : `preview.py:483` ; aucun SpecularScale dans AddPointLight, alors que `arena_fonderie.json` donne `light_specular` 0,2 et 0,4 et que le Radôme pose le sien (`BSRadomeArenaActor.cpp:391`). Mon rendu avec reflets, vue est : bande du pied du mur 76 → 86 sur 255 (+13 %), nappe bleue sous le Tank ; sol proche inchangé. Correction attendue : reprendre ces valeurs, réduire l'appoint de cour (200 cd), corriger l'aperçu. Critère de réussite : écart sous 3 % entre aperçu avec et sans.
- **R41 [P2][certain dans l'aperçu] Vers la lune, le sol brille et mange les ennemis.** Preuve : centre_est, sol à 77 sur 255 contre 43 à 46 dans les trois autres vues ; Tank 74, Faucheur 73, sol voisin 82 : presque la même valeur. `F/fonderie_look.py` FLOOR : rugosité mouillée 0,21 et `wet_centre` 1. L'art-bible veut un centre mat ; la décision J-12 de Juan David autorise l'humide, mais avec des reflets toujours plus faibles que les télégraphes, ce qui n'est pas prouvé. Correction attendue : `wet_centre` plus bas ou rugosité mouillée vers 0,32 au centre. Critère de réussite : sol sous 55 en regardant l'est, télégraphes rouge et vert lisibles sur la même image.
- **R42 [P2][certain dans l'aperçu] Les tubes sont blancs.** Preuve : pixel (254, 251, 245) dans centre_nord ; `fonderie_look.py` EMISSIVES Tube à 8 nits, puis exposition +0,8. L'art-bible § 6 refuse les barres blanches et F-04 affirme qu'il n'y en a pas. Correction attendue : 2 à 3 nits, teinte plus soutenue. Critère de réussite : ambre visible au cœur du tube.
- **R43 [P2][certain] La porte du boss est la chose la plus nue du mur.** Un pan gris presque uni (moyenne 25 sur 255, écart 8), à côté d'un four superbe qui prend tout le regard. Correction attendue : ferrures, emblème, chaînes ou linteau sculpté, lueur aux joints. Critère de réussite : porte reconnue à 25 m sans son bandeau.
- **R44 [P2][certain dans l'aperçu] Rythme répété et nuages flous.** 24 travées de même hauteur et presque du même dessin (18 + 6), même crête partout ; vues est, sud et ouest se confondent en combat. Les nuages sont des taches molles, sans bord ni direction. Correction attendue : casser la crête sur deux côtés, une travée double ou effondrée visible ; nuages plus détaillés. Critère de réussite : orientation devinée sur une image sans le ciel.
- **R45 [P2][probable] Coût du sol jamais mesuré.** La même grosse formule (34 cellules de fissures, plusieurs lectures de bruit) est écrite dans trois nœuds (`build_fonderie_kit.py:414-418`) sur près de la moitié de l'écran. Le sol est aussi un seul maillage de 64 m et 18 cm d'épaisseur, défavorable à Lumen logiciel. Correction attendue : un seul nœud, fissures cuites en texture. Critère de réussite : passe de base mesurée au profileur GPU sur la RTX 4060, 60 images/s avec une vague.
- **R46 [P3][certain] Poids dans Git.** Le kit fait 8,2 Mo et n'est pas en LFS (la règle ne couvre que `.uasset` et `.umap`) ; ses 7 versions pèsent 48 Mo dans l'historique de la branche. Les fichiers créés sous `Content/` ne sont pas ignorés non plus : plus de cent fichiers non suivis après l'import. Correction attendue : fusion en un seul commit (squash), règle LFS pour ce fichier, dossier du kit ignoré. Critère de réussite : statut Git propre après l'import.
- **R47 [P3][certain dans l'aperçu] Chaud qui déborde.** Les piliers près des vasques virent au saumon (116, 82, 79) et le seuil de la porte au rouge orangé (183, 84, 56), proches du rouge de mêlée ; cuivres et rouille paraissent orange sous les lampes. En bordure seulement. Correction attendue : pierre moins rosée, seuil plus orange. Critère de réussite : aucune teinte rouge hors danger.
- **R48 [P3][certain] Textes en retard sur les valeurs.** F-09 dit reflets à 55 %, le fichier dit 0,46 ; `_kit_note` dit alcôve 9,5, le fichier dit 8,5. À aligner.

## Jouabilité
- Collisions inchangées : BuildCollisions garde sol, muret, 4 îlots, 2 socles. Le nouveau décor n'a aucune collision et ne compte pas pour la navigation.
- Rien ne dépasse dans la cour de plus de 6 cm à hauteur d'homme (test vert). Coins : la tour reste à 57 cm du coin, hors de portée d'un corps. La caméra ne peut pas être bloquée par le décor ajouté.
- Points d'apparition : aucun gravat à moins de 3,6 m. Porte du boss libre.
- Au-dessus de 60 cm dans la cour : lingots 80 cm, creuset 90, caisses 100. C'est le plan du jeu, pas une nouveauté.
- Les 13 trajets refusés par la sonde : la correction est plausible, à confirmer sur PC.

## Performance prévue sur RTX 4060
- 1,87 million de triangles au plus, 427 000 uniques, 229 instances de 40 modules ; très raisonnable avec Nanite.
- 57 lumières locales, dont 9 avec ombres (5 feux, four, 3 appoints de cour), plus la lune et l'appoint des personnages.
- Neuf jeux de textures 2K déjà présents dans le jeu, plus un bruit de 1 Mo. GLB : 36 Mo décompressé.
- Images par seconde inconnues : à mesurer.
- Licences : textures CC0 (`assets/textures/pbr/LICENCES.md`), modules faits par script, îlots repris du jeu. Rien d'inquiétant.

## Construction sur le PC
- Ordre bon : matières, puis modules, puis carte ; chaque étape est isolée et les dimensions importées sont vérifiées.
- Un seul module manquant ramène tout le décor de repli : sûr, mais voir R38 et R39.
- Les API employées me semblent réelles en 5.9 (AddInstances, SetFogInscatteringColor, SetFogCutoffDistance, LocalPosition, Transform, DepthFade), de mémoire seulement : aucun en-tête du moteur n'est disponible ici. `bAllowMegaLights` est cherché par son nom : s'il a changé, rien ne casse mais le grain revient.

## Beauté, franchement
Ce n'est pas encore AAA ; c'est un bon niveau « AA » soigné. Fort : machines en alcôve, haut-fourneau, château en trois plans, froid contre chaud, échelle crédible.
Faible : porte du boss nue, arcades métronomiques, nuages mous, peu de vapeur, aucune scène forte au sud. La planche d'ambiance reste plus riche en vapeur, mousse et tuyaux.

## Ce qui est déjà bon
Centre dégagé, aucun cercle plat au sol, silhouettes des quatre ennemis distinctes, vraies ombres portées, décor posé par la même logique que celle testée.
