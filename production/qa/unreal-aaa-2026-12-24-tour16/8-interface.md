# Comparaison Godot / Unreal : interface, sauvegarde et réglages

**Verdict : fidèle dans l'ensemble, avec 17 écarts.** Réglages, touches, sauvegarde, reprise, navigation, cartes et bilan de fin tiennent, sous réserve des écarts ci-dessous.
**P0 : 0 · P1 : 1 · P2 : 9 · P3 : 6.** Les trous sont surtout dans les Records, le chrono de vague et trois pauses ou repères perdus.
Tests relancés : menus 25/25, hud 18/18, interface 12/12, core 72/72, fin_partie 6/6. Aucun ne couvre les écarts ci-dessous. Rien n'a été vu en jeu.

Chemins abrégés : Godot depuis `wt-gd/`, Unreal depuis `wt-ue/unreal/BestSlayer/Source/BestSlayer/`.

## Écarts

- [P1][certain] **U80 — Records annonce de faux objectifs** — Le joueur lit toujours « Remporter une partie, vague 10, série de 30 », même quand ses objectifs actifs sont d'autres ; il vise des objectifs qui ne rapportent rien. Godot : `src/ui/meta_ui_model.gd:52-59` (boucle sur `meta.active`), `src/levels/hub/hub.gd` `_make_mastery_panel`. Unreal : `Private/UI/Menus/BSMenuHub.cpp:520-526` dessine les 3 premiers de `meta.json` (`Private/UI/Menus/BSMenuCatalog.cpp:~329`) ; `BSMetaModel::ActiveObjectives` (`Private/Core/BSMetaModel.cpp:299`) n'est appelé que par les tests. Correction attendue : passer les objectifs actifs du profil à l'écran, par le pont du menu. Critère de réussite : un profil dont les actifs sont les objectifs 4 à 6 affiche les objectifs 4 à 6, et un objectif accompli est remplacé dès le retour aux Records.

- [P2][certain] **U81 — Signal d'équipe introuvable dans Commandes** — L'action répond (clic molette, croix bas, G) mais n'a pas de ligne : on ne peut ni la voir ni la changer, et une autre action peut prendre sa touche sans avertissement. Godot : `src/core/settings_model.gd:47`. Unreal : `Private/Core/BSSettingsModel.cpp:340` (`bWired` faux), lue par `Private/Net/BSNetOverlayWidget.cpp:145`. S-17 (« seuls les réglages qui agissent ont une ligne ») ne la couvre pas : elle agit. Correction attendue : la déclarer branchée et passer par les liaisons du joueur. Critère de réussite : la ligne existe, un remappage change la touche en coop, un conflit est annoncé.

- [P2][certain] **U82 — Titre de profil impossible à équiper** — Le bilan annonce un titre gagné, puis rien ne permet de le voir ni de le choisir ; les déblocages récents manquent aussi. Godot : `src/ui/meta_hub_section.gd`, `src/levels/hub/hub.gd` (`title_change_requested`). Unreal : `FBSProfileStore::EquipTitle` (`Private/Core/BSProfileStore.cpp:860`) sans appelant. HF-13 écarte ce panneau car « la méta-progression n'existe pas encore sous Unreal » : ce fait est devenu faux (`BSMetaModel`, S-29). Correction attendue : titre courant, bouton de changement et déblocages récents dans Records ; réécrire HF-13. Critère de réussite : un titre gagné s'équipe et reste après relance.

- [P2][certain] **U83 — Records sans la moitié des statistiques** — Manquent : défaites, abandons, taux de victoire, dégâts infligés, temps de jeu et le tableau par héros. L'historique n'a ni date ni niveau. Godot : `src/core/launch_model.gd` (`records_lines`, `hero_records_lines`, `history_lines`), `src/levels/hub/hub.gd:389-420`. Unreal : `Private/UI/Menus/BSMenuHub.cpp:503` (5 tuiles), `Private/Core/BSCoreMenuBridge.cpp:212` (résultat, héros, durée). Le pont remplit pourtant `Defeats` et `Abandons`, jamais affichés. HF-5 décide 5 lignes affichées, pas la perte de ces données. Correction attendue : afficher les données déjà enregistrées. Critère de réussite : chaque chiffre des Records Godot se retrouve sous Unreal pour un même profil.

- [P2][certain] **U84 — Pas de bouton « Signaler un bug »** — Les testeurs n'ont aucun moyen de signaler depuis le jeu. Godot : `src/ui/main_menu.gd:207-210`, `src/ui/pause_menu.gd:249-251`, `src/core/build_info.gd:30`. Unreal : aucun lecteur de `alpha.json`, `bug_report_url` ignorée. Correction attendue : bouton à l'accueil et dans la pause, avec la version dans l'adresse ; masqué si l'adresse est vide. Critère de réussite : le bouton ouvre le formulaire avec la version du build.

- [P2][certain] **U85 — Aide des touches absente des premières parties** — Un nouveau joueur qui saute le tutoriel ne voit aucun rappel général des commandes. Godot : `src/ui/hud.gd:505-545` (3 premières parties, 25 s, touches réelles), `assets/data/hud.json` `controls_hint`. Unreal : aucun équivalent, clé jamais lue. Correction attendue : la même plaque, avec les liaisons du joueur. Critère de réussite : visible aux parties 1 à 3, absente à la 4e, à jour après un remappage.

- [P2][certain] **U86 — Échap ne fait rien devant les cartes** — En solo, cartes ouvertes, Échap et Start sont avalés : pas de pause, d'options ni de sortie avant d'avoir choisi une carte. Godot : `src/ui/pause_menu.gd:87-114` ouvre la pause par-dessus, puis rend l'écran des cartes. Unreal : `Private/UI/BSCombatHud.cpp` (`HoldOfferInput` met l'entrée en « interface seule », `HandleOfferOpenChanged` met le jeu en pause) ; `Private/UI/BSOfferScreenWidget.cpp:277-314` répond « traité » à toute touche ; `Private/UI/Menus/BSMenuSubsystem.cpp:1693` exige de plus un jeu non suspendu. Correction attendue : Échap et Start ouvrent la pause au-dessus des cartes ; le retour rend les mêmes cartes, jeu toujours arrêté (`HoldOfferInput` sert déjà à cela). Critère de réussite : clavier et manette, cartes, pause, options, retour : mêmes cartes, rien de relancé dessous.

- [P2][certain] **U87 — Temps restant de la vague et nom de la vague spéciale jamais affichés** — La vague s'arrête au bout de 65 s, mais le joueur ne voit que le temps total. « HORDE ! » passe en bannière puis disparaît. Godot : `src/ui/hud_extra.gd:300-310` (« HORDE ! · reste 0:42 · 7:15 »), `src/ui/combat_hud_model.gd:124`. Unreal : `Private/Match/BSMatchHud.cpp:787-790` (temps total seul) et `:855` (« Vague 3 / 20 ») ; annonce en `Private/Match/BSMatchDirector.cpp:905`. La limite existe bien : `Private/Waves/BSWaveFlow.cpp:145`. Correction attendue : temps restant et nom spécial près de la ligne de vague. Critère de réussite : décompte de 65 à 0 pendant la vague, absent entre deux vagues et face au boss final.

- [P2][certain] **U88 — Portes de la vague suivante sans repère hors écran** — Une porte qui s'annonce dans le dos du joueur n'est signalée par rien à l'écran. Godot : `src/ui/hud_gates.gd` (arche et chevron au bord, pulsé pendant l'annonce), ajouté en `src/ui/hud_extra.gd:71`. Unreal : `ABSMatchDirector::GetGuides` (`Private/Match/BSMatchDirector.cpp:1381-1413`) ne vise que coffre, lieu et portail ; les flèches de danger (`Private/Match/BSMatchHud.cpp:478-505`) ne visent que boss, ennemis et tirs. Correction attendue : ajouter les portes du groupe `MatchGateGroup` aux repères. Critère de réussite : dos à une porte annoncée, une marque au bon bord, effacée à la fermeture.

- [P2][certain] **U89 — Lire l'étal du marchand n'arrête plus la partie** — L'étal vit 60 s et la pause entre vagues 8 s : la vague suivante frappe le joueur pendant qu'il lit prix et malédictions. Godot : `src/ui/merchant_shop.gd:105` met le solo en pause, choix au focus, bouton « Reprendre la partie ». Unreal : `Private/Match/BSMatchDirector.cpp:1478` affiche l'étal selon la distance, sans pause ; achat direct par 1, 2, 3 ou la croix. Aucune décision ne le dit. Correction attendue : pause en solo à l'ouverture, ou décision écrite. Critère de réussite : étal ouvert en solo pendant une vague, ni dégât ni temps écoulé.

- [P3][certain] **U90 — Relances restantes invisibles hors des cartes** — Godot : `src/ui/hud_extra.gd:391`. Unreal : seulement sur l'écran des cartes (`Private/UI/Hud/BSRunOfferBoard.cpp`, `Reroll`). Correction attendue : compteur discret près des offres ou dans la fiche. Critère de réussite : le nombre baisse après une relance.

- [P3][certain] **U91 — Offre de boss confondue avec une offre de niveau** — L'indicateur dit « OFFRES ×3 » sans signaler la récompense de boss en réserve. Godot : `src/ui/offer_indicator.gd:61` (« ★ OFFRES ×3 … dont 1 de boss »). Unreal : `Private/UI/Hud/BSRunHudBoard.cpp:324`. Correction attendue : marque et nombre de boss. Critère de réussite : une offre de boss en réserve se voit sans ouvrir.

- [P3][certain] **U92 — Barre de compétences encore visible au K.O.** — Elle tombe à 35 % au lieu de disparaître. Godot : `src/ui/hud.gd:642` et `hud.json` `ko_skill_bar`, qui note une demande de Juan David du 26/11/2026 : ne rien laisser devant le corps filmé. Unreal : `Private/Match/BSMatchHud.cpp:774`. Correction attendue : fondu à zéro en 0,25 s, retour en 0,35 s. Critère de réussite : aucune icône pendant le plan de mort.

- [P3][certain] **U93 — Étal : remise et rareté non écrites** — On ne voit plus « −45 % » ni le nom de la rareté (la couleur seule la porte) ; seule la réplique du premier objet reste. Godot : `src/ui/merchant_shop.gd:195-210`. Unreal : `Private/Match/BSMatchHud.cpp:1010-1044`. Correction attendue : remise et rareté en mots. Critère de réussite : les deux se lisent sur chaque carte.

- [P3][certain] **U94 — Fiche du héros : plafond et usage des ressources absents** — On ne sait ni combien on peut en porter, ni à quoi elles servent. Godot : `src/ui/hud_sheet.gd:137-139` (« Ferrite : 12 / 40 » puis l'usage). Unreal : `Private/UI/Hud/BSRunHudSheet.cpp:62-70` (nom et nombre). Correction attendue : « 12 / 40 » et l'usage. Critère de réussite : valeurs égales à `currencies.json`.

- [P3][probable] **U95 — Données d'équilibrage abîmées : pas d'avis à l'accueil** — Godot nomme les fichiers en cause (`src/ui/main_menu.gd:1130`, `src/core/game_data.gd:101`). Unreal ne prévient qu'au lancement d'une partie (« La partie n'a pas pu démarrer », `Private/Match/BSMatchHud.cpp:1293`) ; les fichiers secondaires ne vont qu'au journal. Correction attendue : un avis à l'accueil. Critère de réussite : un JSON cassé est nommé avant de lancer.
- [P2][certain] **U96 — Les crédits Unreal annoncent « Godot Engine »** — `Private/UI/Menus/BSMenuDataLoader.cpp:24` charge `assets/ui/credits.json` de Godot tel quel, et `BuildCredits` (`BSMenuCatalog.cpp:336`) affiche toutes les sections sans filtre : le joueur lit « Ce jeu utilise Godot Engine… » et FreeType (section `moteur`, `credits.json:181`), et aucune mention d'Unreal Engine. De plus `license_files` (textes complets OFL des trois polices, affichés par `src/ui/credits_screen.gd` avec les licences du moteur) n'est lu nulle part dans `Private/UI`. Aucune décision ne le couvre. Correctif : section moteur propre à Unreal, et textes OFL accessibles.

## Couverture

| Fichier Godot | Unreal | État |
|---|---|---|
| `core/settings_model`, `settings_service`, `ui/options_menu` | `Core/BSSettingsModel`, `BSSettingsSubsystem`, `Menus/BSMenuOptions` | fidèle (valeurs, bornes, relecture en partie) ; écart U81 |
| Profil, suspension, copies de secours | `Core/BSProfileStore`, `BSCoreMenuBridge` | fidèle |
| `save_indicator(_model)` | `Core/BSSaveNoticeWidget` | fidèle |
| `main_menu`, `build_info` | `Menus/BSMenuHome`, `BSMenuSubsystem` | écarts U84, U95 |
| `levels/hub/hub` (Records, Maîtrise) | `Menus/BSMenuHub` | écarts U80, U82, U83 |
| `hub` (guide, vestiaire, options) | `Hub/`, `Menus/BSMenuHub` | fidèle ; vestiaire : HF-3 |
| `hero_lock_fx`, héros verrouillés | `Menus/BSMenuCatalog` | sans effet actuel (`unlock_all_heroes` vrai) |
| `pause_menu`, `pause_sheet(_model)` | `Menus/BSMenuPause` | écarts U84, U86 ; stats : D-35 |
| `levelup_ui`, `levelup_card`, `levelup_model` | `BSOfferScreenWidget`, `BSOfferModels`, `Hud/BSRunOfferBoard` | fidèle (verrou, comparaison, relance, manette, chiffres AZERTY) sauf U86 ; touche de relance : D-30 |
| `offer_indicator` | `Hud/BSRunHudBoard` | écart U91 |
| `hud`, `combat_hud_model`, `hud_forge_skin` | `Match/BSMatchHud`, `Hud/BSRunHudGauges` | écarts U85, U87, U92 ; compteur d'éliminations masqué des deux côtés |
| `hud_extra` | `BSMatchHud` | écarts U87, U90 |
| `hud_gates` | `BSMatchDirector::GetGuides` | écart U88 |
| `hud_danger`, `hud_alerts`, `hud_streak`, `hud_mutators`, `hud_announce_queue`, `hud_boss_show`, `hud_boss_bar`, `hud_pickup_feed` | `BSMatchHud`, `BSHudGuides`, `BSRunHudBoard`, `BSMatchDirectorBuild` | fidèle |
| `hud_sheet`, `hero_sheet_model`, `wallet_model` | `Hud/BSRunHudSheet`, `BSRunHudStats` | écart U94 ; objets effacés en combat : D-32 |
| `merchant_shop` | `BSMatchHud::PaintStall` | écarts U89, U93 |
| `forge_shop`, `forge_sheet`, `forge_shop_model` | `Hub/BSForgeScreen`, `BSForgeSheetModel` | lu : rangs, mutations, enchantements, refus et manette présents ; `forge_sheet.gd` et `BSForgeSubsystem` non lus en entier |
| `hud_end_screen`, `end_screen_model`, `end_recap_*`, `meta_end_panel` | `Menus/BSMenuEnd` | fidèle |
| `loading_model`, `loading_screen` | `Menus/BSMenuLoading` | modèle comparé en partie |
| `credits_*` | `Menus/`, `BSMenuCatalog` (`BuildCredits`) | écart U96 |
| `practice_panel` | Entraînement | non vérifié (T-10, T-12) |
| `hud_allies`, `hud_signals`, écrans réseau et `pvp_*` | — | hors périmètre |

## Clés JSON lues par Godot et ignorées par Unreal

Recherche par script du nom de chaque clé dans le code, hors tests ; un nom courant présent ailleurs peut masquer un oubli.

- **Avec effet pour le joueur** : `alpha.json` `bug_report_url`, `bug_report_version_param` (U84) ; `hud.json` `controls_hint.max_matches`, `show_s` (U85) ; `hud.json` `ko_skill_bar` (U92).
- **Dessin seulement, non compté** : `hud.json` `aim_cursor.heroes.*`, `ability_accent`, `boss_bar.color_*`, `end_recap.*_width`, `pause_sheet.portraits`, `loading_screen.load_share`, `xp_glow_time`.
- `ui_scale_min` / `ui_scale_max` : absentes par leur nom ; les bornes comparées dans les réglages sont les mêmes.
- `meta.json`, `tutorial.json`, `progression.json` : rien trouvé. `forge.json` : seuls les noms de mutation ressortent (identifiants).

## Non vérifié

- Tout l'effet à l'écran : aucun lancement possible ici. Les écarts viennent de la lecture du code.
- Panneau d'entraînement : non comparé ligne à ligne.
- Textes longs : ajustement et retour à la ligne présents dans le code, débordements réels non mesurés.
- U78 (daltonisme dans l'arène) et les autres écarts déjà ouverts au registre : non recomptés.
