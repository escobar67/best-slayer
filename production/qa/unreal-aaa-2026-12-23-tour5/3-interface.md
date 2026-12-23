# Tour 5 — Interface (commit 27d5b90f, lot depuis b537f72e)

Méthode : lecture du code de bout en bout, 24 aperçus hors moteur (`/mnt/project-files/unreal/interface-2026-12-22/`), comparaison à Godot. Rien n'a été vu dans Unreal et je n'ai lancé aucun test : « corrigé dans le code » veut donc dire « à revoir en jeu », et les notes sont plafonnées à 7. Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/Private/`.

## Verdict par numéro

Branchement commun vérifié : les deux widgets sont ajoutés à l'écran par le HUD de la partie complète (`Match/BSMatchHud.cpp:81-104`), pas seulement par les tests.

| N° | Verdict | Preuve |
|---|---|---|
| E01 | corrigé dans le code | `UI/Hud/BSRunHudWidget.cpp:206-272` : barre dès le premier dégât, jusqu'à 32 m (`:27`), retirée à la mort et en fin de partie. Visible à travers le décor, comme Godot (`assets/shaders/health_bar.gdshader:3`). Lisibilité à 60 ennemis non vérifiable ici : aucun désencombrement. |
| E10 | corrigé dans le code | `BSRunHudWidget.cpp:233-267` : l'Élite a sa barre même à pleine vie et à toute distance. |
| E12 | corrigé dans le code | `BSRunHudWidget.cpp:237, 266` : le texte 3D est masqué, le nom d'affixe est dessiné dans le HUD, donc jamais derrière le décor. |
| U01 | corrigé dans le code | `UI/Hud/BSRunHudGauges.cpp:53-95` : chiffre au-dessus de la barre, sur plaque sombre. |
| U02 | corrigé dans le code | `Match/BSMatchHud.cpp:954` : titre borné entre 66 et 80 px, sur bande sombre. |
| U03 | corrigé dans le code | `UI/Menus/BSMenuOptions.cpp:96-103, 161-162` : bornes lues dans `hud.json`. |
| U04 | corrigé dans le code | `UI/Hud/BSRunOfferBoard.cpp:255` et `UI/Hud/BSRunHudStats.cpp:214` : l'emblème remplace les losanges. Le critère « trois objets = trois images » n'est pas tenu partout : suivi en U23. |
| U05 | corrigé dans le code | `BSRunHudWidget.cpp:141-155`, `BSRunOfferBoard.cpp:136-155` : valeur avant, flèche, valeur après, mention du plafond. |
| U06 | corrigé dans le code | `UI/Hud/BSRunOfferBoard.cpp` : rangée recentrée, détail sous les cartes seulement si le texte est coupé. |
| U07 | corrigé dans le code | `UI/BSOfferScreenWidget.cpp:46` : périphérique repris du contrôleur à l'ouverture. |
| U08 | corrigé dans le code | `UI/Menus/BSMenuOptions.cpp:43-55` : lignes conformes à `Match/BSMatchPlayerController.cpp:85-130`. Table recopiée à la main : elle peut diverger. |
| U09 | corrigé dans le code | `Match/BSMatchDirector.cpp:621` remplit l'emblème ; `UI/Menus/BSMenuPause.cpp:363-370` montre emblème, nom et effet. Les objets au-delà de la place restent illisibles : U25. |
| U14 | corrigé dans le code | `UI/Menus/BSMenuOptions.cpp` : flèches renforcées, une aide par réglage. Audio et Vidéo restent assez vides. |
| U19 | corrigé dans le code | `BSRunHudWidget.cpp:151-155` (`BSRunHudFill::Extra`) : « Recharge 2/3 → Horloger » sur la carte. |
| U20 | corrigé dans le code | `BSRunHudWidget.cpp:328`, `UI/Hud/BSRunHudSheet.cpp:77-90` : nom et effet dans la fiche Tab / Vue, dès que la partie tourne, hors pause et cartes. |
| **U21** | **rouvert (en partie)** | Les transformations sont dans la fiche Tab (`BSRunHudWidget.cpp:333`), mais aucune trace dans `UI/Menus/BSMenuPause.cpp`. La fiche Tab se cache en pause (`:362`). Le critère écrit (« lisible en pause ») n'est pas tenu. Correction : même liste nom + effet dans la pause, avec les mutateurs. |
| H05 | corrigé dans le code | `Match/BSMatchHeroRig.cpp:321`, `UI/Hud/BSRunHudGauges.cpp` : à lancer n / m, déployés, en retour, finisher prêt. |
| H09 | corrigé dans le code | `BSMatchHeroRig.cpp:302-308` → `BSMatchHud.cpp:562` → `BSRunHudGauges.cpp:159-170` : « Retour », case allumée, temps qui fond. |
| H14 | corrigé dans le code | Même chemin, `BSMatchHeroRig.cpp:313` : « Lancer les remparts ». |
| **U22** | **confirmé, ouvert** | Voir « Pause et fiche ». |
| **U23** | **confirmé, ouvert** | Voir « Écran des cartes ». |

## HUD de combat et de partie : 6,5/10 (aperçu hors moteur, lu dans le code)
Hiérarchie nette, centre libre, vie lisible, style sobre conforme à l'art bible § 7. La seconde pression est signalée pour deux héros, pas pour le Fantassin, ce qui empêche le 7.

- [P1][certain] U24. « Rappeler la lame » jamais affiché — le Fantassin lance sa lame et la case Compétence s'assombrit comme en recharge, alors qu'une seconde pression rappelle la lame. C'est le défaut H09 / H14, resté sur le Fantassin. Preuve : `Match/BSMatchHud.cpp:560` passe le mot comme nom de case, or ce nom n'est dessiné que si l'icône manque (`UI/Hud/BSRunHudGauges.cpp:158`) ; `BSMatchHeroRig.cpp:302-319` ne traite que Demain-9 et Brèche ; lame dehors, la recharge vaut 1 (`Combat/BSFantassinKit.cpp:166-171`). Godot : `src/ui/hud.gd:700`, `src/gameplay/player/hero_skill.gd:193-199`. Correction attendue : traiter le Fantassin dans `GetSkillAgain`. Critère de réussite : lame dehors, case allumée et « Rappeler la lame » lisible ; tout s'éteint quand la lame est rattrapée.
- [P3][certain, par calcul] U26. En 4:3 avec le HUD à 125 %, la rangée d'objets passe sur la case Dash — à partir de six objets, hors combat ou à chaque gain. Preuve : la rangée finit vers 1 066 px avec sept objets et 1 001 px avec six, la case commence vers 974 px, même bande verticale (`UI/Hud/BSRunHudBoard.cpp:12-13, 276-304` ; `BSRunHudGauges.cpp:96-106` ; `assets/data/hud.json:16, 29`). Aucun recouvrement en 16:9. Godot : non comparé. Correction attendue : limiter le nombre d'objets à la place restante. Critère de réussite : aucun recouvrement en 1440×1080 à 125 %.
- [P3][certain] U27. HUD à 75 % : textes trop petits — les libellés de 18 px tombent à 13,5 px (touches, « Lancer les remparts », niveaux). Preuve : le zoom réduit aussi le texte (`BSRunHudGauges.cpp:100`, `BSRunHudBoard.cpp:208-222`), aperçu du HUD à 75 %. Godot : non comparé. Correction attendue : plancher de taille pour le texte. Critère de réussite : aucun texte sous 16 px à 1080p, au plus petit réglage.

Ce qui est déjà bon : chiffre de vie détaché de la barre ; barres d'ennemis discrètes ; HUD effacé sous la fiche, les cartes et l'écran de fin.

## Écran des cartes : 7/10 (aperçu hors moteur, lu dans le code)
C'est l'écran le plus abouti : choix clair, avant → après, progression de transformation, rareté lisible sans la couleur seule. Le 7 est le plafond sans vue en jeu ; les images répétées restent le point faible.

- [P2][certain] U23. Emblèmes répétés et de styles mêlés — sur 90 objets, des objets différents partagent la même image : « Lame de renfort », « Tranche dévorante » et « Tranchant de retour » ; « Puissance brute », « Œil du Chasseur » et « Cœur de Réacteur Maudit » (même poing). Tous les Uniques ont une seule image. La botte, la hache et la triple lame sont des pictogrammes plats à côté d'emblèmes peints ; l'emblème de compétence est un losange lumineux, motif exclu par l'art bible § 7 (« aucun losange ni halo »). Preuve : `assets/ui/cards/card_art.json` croisé avec `assets/data/loot_items.json` ; `UI/Hud/BSRunHudStats.cpp:214-217` ; aperçus des cartes et de la fiche. Godot : même table, ce n'est pas un écart de portage. Correction attendue : une image peinte par objet, en commençant par les Uniques, les légendaires et les pièces de kit. Critère de réussite : trois cartes différentes montrent toujours trois images différentes, reconnaissables à 32 px.

Ce qui est déjà bon : avant → après immédiat ; bonne aide manette dès l'ouverture ; tient en 4:3 et en 21:9 sur les aperçus.

## Pause et fiche : 6/10 (aperçu hors moteur, lu dans le code)
La fiche Tab est riche et bien rangée. Mais elle et la pause ne disent pas la même chose, et les longues parties ne se relisent plus.

- [P2][certain] U22. Même statistique, deux écritures — la pause affiche « Dégâts +24 % », « Vitesse 0 % », « Recharge compétences −12 % » ; la fiche affiche ×1,35, 7,7 m/s, 2,87 s (exemples pris sur des aperçus distincts). Impossible de rapprocher les deux. « Vitesse » ne dit pas s'il s'agit du déplacement ou de l'attaque. Les deux écrans s'appellent aussi « Fiche du héros », et Tab ouvre l'un en jeu, les combos en pause. Preuve : `UI/Menus/BSMenuPause.cpp:254, 319, 331` ; `Match/BSMatchDirector.cpp:626` ; `UI/Hud/BSRunHudStats.cpp:22-69, 272`. Godot : la pause a le même format (`src/ui/pause_sheet_model.gd:29`), à corriger quand même. Correction attendue : une seule fonction de mise en forme et les mêmes libellés. Critère de réussite : au même instant, valeur et nom identiques dans les deux écrans.
- [P2][certain] U25. Effets illisibles sur une longue partie — avec six augments, la pause en 16:9 ne montre que quatre objets puis « +N », sans défilement ni sélection, et l'effet tient sur une ligne. La fiche Tab retire tous les effets d'une liste dès que ses objets ne tiennent plus en grand, puis ajoute « +N autres ». Au moment où la construction compte le plus, on ne peut plus la relire. Preuve : `UI/Menus/BSMenuPause.cpp:348-374, 395-398` ; `UI/Hud/BSRunHudSheet.cpp:121-161`. Godot : non comparé. Correction attendue : liste défilante ou objet sélectionnable en pause. Critère de réussite : avec 20 objets différents et 8 augments, chaque nom et chaque effet lisibles, à la souris et à la manette.
- U21 reste ouvert pour la pause (voir le tableau).

Ce qui est déjà bon : sources de chaque bonus nommées ; emblèmes, noms et effets réels en pause ; Cormorant et Source Sans 3 tenues partout.

## Non vérifié
Rendu et vitesse dans Unreal, foule de 60 ennemis, manette en main, jeu en anglais (plusieurs textes du lot sont écrits en dur en français). Les couleurs d'Élite des aperçus ne sont pas celles du jeu (`Enemies/Elites/BSEliteComponent.cpp:140-143`) : à juger sur capture réelle.
