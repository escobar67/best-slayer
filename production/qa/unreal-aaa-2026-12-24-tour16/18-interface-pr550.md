# Vérification PR 550 (tête fc763026, changement b8ec0f455) : interface, U84 à U96

Lu dans le code (racine : `unreal/BestSlayer/Source/BestSlayer/`), comparé à Godot, images hors moteur regardées. Rien n'a été vu dans Unreal.
Tests hors moteur relancés : interface 14/14, menus 26/26, hud 19/19, match 37/37. Aucun ne couvre la pause ouverte par-dessus les cartes ni la fermeture de l'étal par la touche tenue (moteur requis).

## Verdict par numéro
- **U84 : tenu.** Bouton à l'accueil (`Private/UI/Menus/BSMenuHome.cpp`, `BuildMain`, entrée « bug ») et en pause (`BSMenuPause.cpp`, `Rebuild`) ; adresse avec `0.2.0-b4-d287` (`BSMenuCatalog.cpp`, `BugUrl`), même identifiant que `build_info.gd:version_id` ; absent sans adresse https. Vu sur accueil.png et pause_suspendre.png.
- **U85 : partiel : manque chez l'invité en ligne** (déclaré ; `Private/Net/BSNetGuestRunWidget.cpp` ne remplit ni n'appelle `ShowKeys`). Solo et hôte : `BSRunHudWidget.cpp`, `LoadData` (moins de 3 parties, 25 s, fondu 0,6 s, haut 96 px lus dans hud.json), touches relues à chaque image dans `FillView`, donc à jour après un remappage ; le temps ne court pas en pause.
- **U86 : tenu dans le code, à voir en jeu.** `BSOfferScreenWidget.cpp:285-295` puis `BSMenuSubsystem.cpp:736` ; la pause des cartes n'est pas levée (`Push` ne prend la pause que si le jeu ne l'est pas déjà), et `GiveInputBack` rend la main aux mêmes cartes (`HoldOfferInput`, `BSCombatHud.cpp:80`). Échap tenu ne rouvre rien ; Entrée tenue ne choisit pas. « Suspendre » est refusé avec sa raison (`BSMatchDirectorSuspend.cpp:50`).
- **U87 : partiel : la vague de Faille n'est pas nommée (U100) ; rien chez l'invité** (déclaré ; `BSNetGuestHud.cpp:896` et `:907`). Le reste est là : `BSWaveFlow.cpp:90-93` (absent entre deux vagues et à la dernière), `BSMatchHud.cpp`, `PaintTop` (« 12 ennemis · reste 0:42 », « Vague 3 / 20 · HORDE ! »).
- **U88 : partiel : rien chez l'invité** (déclaré ; `BSNetGuestHud.cpp:868-884`, lieux seulement). Solo et hôte tenus : `BSMatchDirector.cpp:1405-1417`, `BSHudGuides.cpp`, `PaintGate` ; même géométrie que `hud_gates.gd`, repère retiré à la fermeture (`DropMarks` et `RemoveAt`). Voir U103.
- **U89 : tenu.** `BSMerchantStage.cpp` ouvre l'écran par `OpenGuest`, qui met la partie en pause ; Interagir, Échap ou B referment ; 0,2 s de garde à l'ouverture, 0,35 s après achat. Coop sans arrêt : décision D-49.
- **U90 : tenu (solo, hôte).** Ligne au-dessus des offres et ligne « Relances de cartes » de la fiche (`BSRunHudBoard.cpp`, `PaintOffer` ; `BSRunHudSheet.cpp`). Absent chez l'invité, déclaré, alors que sa valeur `RerollsLeft` est déjà reçue (`BSNetGuestRunWidget.cpp:275`).
- **U91 : tenu (solo, hôte).** Étoile et « dont 1 de boss » (hub_partie_hud.png). Absent chez l'invité, déclaré.
- **U92 : partiel : l'invité garde la barre à 35 %** (déclaré ; `BSNetGuestHud.cpp:797`). Ailleurs : `BSMatchHud.cpp`, `SkillsK`, fondus 0,25 s et 0,35 s lus dans hud.json.
- **U93 : partiel : le panneau de l'invité n'a ni rareté en mots, ni remise, ni « Maudit : »** (`BSNetGuestHud.cpp:1007-1060`). **Non déclaré** : voir U101. Solo (écran) et hôte (`BSMatchHud.cpp`, `PaintStall`) tenus.
- **U94 : partiel : le plafond est toujours là, l'usage disparaît bien plus souvent que « vu en 4:3 »** : voir U102. Valeurs prises dans currencies.json (`BSRunHudFill.cpp:91-94`).
- **U95 : tenu.** `BSMenuDataLoader.cpp`, `CheckData` relit chaque fichier du manifeste ; l'accueil s'ouvre et nomme les fichiers (accueil_abime.png).
- **U96 : tenu.** Section moteur remplacée (`BSMenuCatalog.cpp`, `UnrealEntry`), plus de mention de Godot, trois textes OFL lisibles en entier. La page de l'EULA m'est aussi inaccessible (hôte bloqué) : la formulation reste à confirmer par une personne avant diffusion, comme l'auteur le dit. Les notices tierces du moteur restent aussi à joindre.

## Dires de l'auteur
- Reste chez l'invité U87, U88, U92, aide, relances, offres de boss : vrai, mais **incomplet** : U93 y manque aussi.
- U94 « vu en 4:3 » : vrai mais **sous-estimé** : arrive aussi en 16:9 et 21:9.
- U96 : l'aveu est honnête ; vérification externe impossible ici.
- D-50 écrit que le temps restant est « à côté du temps de partie » ; le code le met sous la ligne de vague, et près de l'horloge seulement si une barre de boss est affichée. Décision à corriger, sans effet pour le joueur.

## Nouveaux écarts
- [P3][certain] **U100 — Vague de Faille sans nom pendant la vague** — le joueur qui accepte la Faille voit « Vague 7 / 20 » comme d'habitude ; l'annonce passée, rien ne rappelle que cette vague est plus dure. Preuve : `Private/Match/BSMatchHud.cpp`, `PaintTop` (`!Flow.IsRiftWave()` exclut le nom). Godot : `src/gameplay/waves/wave_manager.gd:818-820` émet `special_wave` avec « VAGUE DE FAILLE », que `src/ui/hud_extra.gd:303` garde affiché. Correction attendue : passer `WaveLabel` de la Faille (`FBSRiftConfig`) comme nom de vague. Critère de réussite : pendant une vague de Faille, son nom reste lisible jusqu'à la fin de la vague.
- [P2][certain] **U101 — Étal de l'invité en ligne : rareté, remise et mot « Maudit » absents** — l'invité ne lit que la couleur, et l'inconvénient s'affiche sans avertissement, alors que l'hôte a les mots. Preuve : `Private/Net/BSNetGuestHud.cpp:1007-1060` ; la remise n'est même pas transmise (`Public/Net/BSNetMessages.h`, `FBSNetShop::FItem`, sans champ de remise). Non déclaré par l'auteur. Correction attendue : `BSMerchantWords::RarityAndDiscount` et « Maudit : » dans ce panneau, remise ajoutée au message. Critère de réussite : même panneau chez l'hôte et l'invité pour le même article.
- [P3][certain] **U102 — Fiche : l'usage des ressources disparaît en bloc en fin de partie, en 16:9 aussi** — plus on a de ressources différentes, moins on sait à quoi elles servent. Preuve : `Private/UI/Hud/BSRunHudSheet.cpp:62-74` (tout ou rien) ; sonde sur une copie, avec les 1 ou 2 mutateurs d'une partie complète : en 16:9 l'usage tombe dès 4 ressources avec une transformation et deux mutateurs, et toujours à 6 ressources ; en 4:3 dès 2 ressources avec une transformation et deux mutateurs. Godot l'écrit toujours (`src/ui/hud_sheet.gd:137-139`). Correction attendue : usage sur une ligne courte, ou texte retiré ressource par ressource en commençant par l'or, ou place prise dans la colonne libre des statistiques. Critère de réussite : 6 ressources, une transformation, deux mutateurs, en 16:9 et 4:3 : chaque usage se lit.
- [P3][certain] **U103 — Repère de porte posé sur le fil des objets ramassés** — une porte derrière à gauche met sa pastille sur l'emblème et le nom de l'objet qui vient d'être pris. Preuve (1080p) : pastille au centre (123, 780), rayon 42 (`Private/Match/BSMatchPlay.cpp`, `GateEdge`) ; ligne du fil de y 716 à 774, x 54 à 480 (`BSRunHudBoard.cpp:378-404`, visible sur hub_partie_hud.png). Durée courte (3 s). Correction attendue : remonter le repère au-dessus du fil quand une ligne y est montrée. Critère de réussite : objet ramassé dos à une porte à gauche : aucun recouvrement en 16:9 et 4:3.
- [P3][certain] **U104 — Carte visée de l'étal délavée** — la lueur de sélection couvre l'intérieur : fond gris, « COMMUN » et « −45 % » moins contrastés que sur les cartes non visées, donc la carte qu'on lit est la moins nette. Preuve : hub_partie_etal.png (carte de gauche), `Private/UI/Hud/BSMerchantScreen.cpp`, fin de `PaintRow` (`C.Glow` dessiné après le texte). Correction attendue : lueur dessinée avant le fond, seul le cadre dessus. Critère de réussite : fond de la carte visée aussi sombre que les autres, textes au même contraste.

## Images
- Étal (16:9, 4:3, 21:9) : hiérarchie nette, prix lisible de loin, aucun débordement, Cormorant et Source Sans 3 respectés ; beaucoup de vide au milieu des cartes, et U104. « Acheter » et « Il manque 140 or » à 18 px : limite basse au canapé.
- Aide des touches (16:9, 4:3) : claire, hors du centre, bon alignement.
- Crédits : lisibles à courte distance ; 18 px sur 1 190 px de large, acceptable pour un texte légal.
- Accueil abîmé (16:9, 4:3) : avis discret et lisible, ne touche pas le logo.
- Pause à neuf entrées : tient, sections séparées ; dense mais propre.

## Notes (plafond 7 sans image du moteur)
## Étal du marchand : 6,5/10 (aperçu hors moteur)
Pause et mots en solo ; U101 et U104.
## HUD de vague, portes et K.O. : 6/10 (lu dans le code)
Solo et hôte quasi fidèles ; invité en ligne non traité, U100 et U103.
## Fiche et offres : 6,5/10 (aperçu hors moteur)
Offres claires ; U102.
## Accueil, pause, crédits, signalement : 7/10 (aperçu hors moteur)
Complet et sobre ; mentions d'Epic à confirmer.
## Pause par-dessus les cartes : 6,5/10 (lu dans le code)
Chemin cohérent, aucun test ni image du moteur.

## Fusion
Conseillée : aucun P0 ni P1, aucune régression bloquante trouvée. Garder ouverts U85, U87, U88, U92, U93 (invité), U94, et U100 à U104.
