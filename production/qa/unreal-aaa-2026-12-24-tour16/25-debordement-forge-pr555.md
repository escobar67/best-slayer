# Relecture de la PR 555 : forge du Débordement, sol de la cour, contour adverse, fin de partie

Tête 578bbe3d, base 8239523d. Lecture du code, tests hors moteur et trois aperçus de l'auteur. Rien n'a été vu dans Unreal.

## Verdict : fusion possible

Aucun défaut P0 ou P1. Aucune perte d'or, aucun double paiement et aucun effet notable sur le solo trouvés. Trois écarts nouveaux : U105 et U106 (P2) à corriger dans la foulée, U107 (P3).

Conflits avec la tête `e021979f` (PR 553 déjà fusionnée) : `build_kit.py`, `BSFonderieKitTest.cpp`, `kit_fonderie.glb.gz`, DECISIONS et HANDOFF. Le kit est un fichier binaire : après avoir réuni les deux versions de `build_kit.py`, le reconstruire. Garder un seul des deux fichiers perdrait la poche et les dalles de porte, ou le sol du Débordement.

Condition après fusion : relancer `unreal/tools/arena/build_fonderie.py` sur le PC. Tant que `sol_debordement` n'est pas importé, tout le Débordement retombe sur l'ancien décor (dit dans HANDOFF). La Fonderie solo n'est pas concernée.

Tests relancés, tous verts : pvp 72/72, progression 32/32, hub_forge 19/19, aaa 14/14, fonderie 5/5.

## Suivi des écarts

| Écart | État | Preuve |
|---|---|---|
| U77 contour adverse | **Tenu par la mesure**, capture à faire | `vfx_aaa.json > team_outline.enemy_tint` = `#F593AC`, lu par `BSPvpOutlineLook.h:49`, posé par `BSPvpTeamOutline.cpp:48`. ΔE2000 recalculé : 33,6 au feu `#FF8A1F` (9,2 avant, selon mon calcul), 45,8 à l'or. Critère de 25 dépassé. Le GDD (D6, l. 473) demandait un contour rose. Reste le critère « reconnu en moins d'une seconde » sur capture. Réserve : 15,5 seulement avec le magenta épique `#FF3FA4`, que V-64 ne cite pas ; le GDD l'accepte, car ce magenta ne sert que sur les objets. |
| V80 restes du Contremaître | **Tenu dans le code**, non observé | `BSAaaWorldBoss.cpp:174` ignore un boss caché : plus de chaîne, de crochet ni de masse. `BSDangerZoneDecals.cpp:102` ne nourrit plus ses zones ; la dernière s'éteint en 0,4 s au plus (`BSAaaZone.h:44`). `ClearCourt` cache bien `Boss` et `Leaving`. |
| R53 sol de 64 m | **Tenu dans le code et sur l'aperçu** | Module `sol_debordement` : dalles jusqu'à 40,05 m du centre, fond jusqu'à 48 m (`kit_fonderie.json`). Choisi par `FloorOf`, posé à l'échelle 1. `sol-bord.png` montre des dalles à la bonne taille jusqu'au muret. |
| R51 réglages du nouveau décor | **Tenu dans le code** (déjà corrigé dans la base, conservé ici) | `BSPvpArenaActor.cpp`, `BuildCourt` : les deux jeux, `Light` et `Fallback`, reçoivent les teintes calmées de la porte et des alcôves. `CalmFonderie` remplace la lueur du soleil de la porte par du fer. |

## Nouveaux écarts

- [P2][certain] **U105 — Flèches de danger cachées par la forge** — forge ouverte, un ennemi, un coup qui se prépare ou un tir venant de la droite n'est plus signalé, alors que la partie continue et que le joueur lit la forge. Preuve : `BSPvpVitals.cpp:505-510` pose la flèche de droite à 82 % de la largeur (x = 1574 en 1920, 1181 en 4:3) ; la forge occupe x 1488 à 1880 (1008 à 1400 en 4:3) (`BSPvpForgeBand.cpp:10-13`) et se dessine après, avec des plaques opaques à 70-96 % (`BSPvpScreens.cpp:1003` puis `:1006`). Toute direction à moins de 26° environ de la droite est couverte en 16:9, 43° en 4:3 ; rien en 21:9. Le test « la bande ne couvre rien du HUD » ne dessine pas `DrawWorld`, donc ne le voit pas. Godot : sans équivalent, la forge n'y existe pas en Débordement ; les flèches viennent de `src/ui/hud_danger.gd`. Correction attendue : ramener les flèches à gauche du panneau quand la forge est ouverte, ou les dessiner par-dessus, et ajouter `DrawWorld` au test. Critère de réussite : forge ouverte, une menace à droite reste visible en 16:9 et en 4:3.
- [P2][certain] **U106 — Clic molette : achat immédiat, jamais annoncé** — la molette sert à choisir ; l'enfoncer par mégarde dépense aussitôt or, os ou sève, sans retour possible. L'aide n'annonce que « F TENU forger ». Les chiffres 1, 2, 3 achètent aussi d'un seul appui, alors que leur pastille ne le dit pas. Preuve : `BSPvpScreens.cpp:354` (`MiddleMouseButton` vers `Buy`, sans tenue) ; `BSPvpForgeBand.cpp:648` (aide sans cette touche) ; seul garde-fou, un verrou de 0,45 s à l'ouverture et de 0,3 s après un achat. Godot : `src/ui/levelup_ui.gd:526` prend bien une carte au clic molette, mais l'aide l'affiche (`:682`) et une carte ne coûte rien. Correction attendue : retirer le clic molette de la forge ou lui demander la même tenue ; faire choisir par les chiffres, ou écrire qu'ils achètent. Critère de réussite : aucun achat sans tenue ou sans touche annoncée comme achat.
- [P3][certain] **U107 — Touches du héros confisquées par la forge** — un joueur qui a réglé ses déplacements sur les flèches (choix courant des gauchers) ne peut plus bouger, forge ouverte : les flèches changent de carte. Même problème pour une compétence réglée sur 1, 2, 3, sur le clic molette ou sur la croix : elle achète ou change de carte au lieu de partir. Les touches de départ ne sont pas touchées. Preuve : `BSPvpScreens.cpp:334-362` ne ménage que le dash (`IsDash`) ; ces touches sont réglables (`BSSettingsModel.cpp`, table `Names`) ; V-61 et `BSPvpForgeBand.h:7` promettent que les autres touches vont au héros. Godot : sans équivalent. Correction attendue : laisser passer toute touche réglée sur une action de déplacement ou de combat, sauf la molette et Interagir. Critère de réussite : déplacements sur les flèches, forge ouverte, le héros avance.

## Fidélité et règles de la forge

Godot n'a pas de forge en Débordement. La référence est la règle du GDD (l. 289 : or et forge par joueur, dans sa moitié seulement) et la forge du solo.

- **Prix, rangs, mutations, enchantements** : même session et même `forge.json` que le solo. Bourse de départ comprise (40 or, 1 ferrite).
- **Ouverture** : sa moitié seulement, vivant, 1,5 s sans coup. Un coup la ferme, même arrêté par la garde ; pas les dégâts continus. Fermée à terre et en fin de partie.
- **Achat** : l'accès est revérifié au moment de payer. Fermée entre-temps, la forge refuse et rien n'est dépensé. L'appui qui ouvre n'achète pas.
- **Butin** : moitié lue avant que le monstre quitte la liste. Un lot n'est ramassé que par son propriétaire, attend s'il est à terre et le rejoint en fin de vague. Prime payée une seule fois, même si la vague suivante arrive avant.
- **Remise à zéro** : progression, sièges et primes recréés avec chaque partie. Le Débordement n'a pas de manches.
- **Bots** : mêmes prix, un achat au plus toutes les 4 s, chez eux et au calme. Ils reçoivent leur butin aussitôt, le joueur doit le ramasser : léger avantage, assumé par V-62.
- **Manette** : X bref (suivante), X tenu (forger), croix gauche et droite (pages), Start (fermer) correspondent aux touches réelles. B ferme et esquive, sans être écrit.
- **Limite assumée (V-61)** : seul l'objet le plus rare à enchanter est proposé. Le solo laisse choisir.

## Effets de bord sur le solo

- `OnStruck` est un signal ajouté : `OnHurt` ne change pas. `LootParty` vaut 0 hors PvP. `DropLoot` n'est appelé que par le PvP.
- Sol solo : dalles et joints identiques au sommet près, 82 760 triangles avant et après. Seules la tôle et la fonte, en petite quantité, ont été recalculées. Les nouveaux paramètres reprennent les anciennes valeurs, la dérive de teinte vaut 0.
- Îlots solo : cotes égales à celles du modèle, donc échelle 1.
- `IsHidden` sur le Contremaître : seul ajout qui touche une partie solo, et seulement quand une mise en scène le cache.

## Notes par bloc

## Forge du Débordement : 7/10 (aperçu hors moteur)
Règles solides, étal lisible, héros et visée dégagés. Retenue par U105 et U106.

## Butin et économie PvP : 7/10 (lu dans le code)
Répartition juste et sans perte. Le rythme réel de l'or reste à éprouver en partie.

## Sol de la cour : 7/10 (aperçu hors moteur)
Échelle des dalles juste, bords couverts. Les « futs » gardent un modèle de caisses, ce que V-66 dit.

## Contour adverse et fin de partie : 7/10 (lu dans le code)
Écarts de couleur bien au-dessus du seuil, restes d'attaque coupés à la source.

## Ce qui n'est pas vérifié

- Compilation MSVC et import du nouveau sol dans Unreal.
- Coût du nouveau sol : 181 664 triangles contre 82 760, quatre nappes de cendres au lieu d'une, cinq appoints de lumière au lieu de trois par côté éclairé. Aucune mesure sur la RTX 4060.
- Contour rose en mouvement, avec explosion, Sévère et butin à l'écran.
- Fin de match pendant un crochet, puis pendant un tourbillon.
- Forge en plein combat, souris puis manette ; son « un achat est à portée » ; vibrations.
- Partie en réseau : l'invité n'est pas encore branché (dit par la PR).
