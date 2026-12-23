# Relecture t6 : intégration du héros et reprises du Fantassin (commit 0ea4a6a3)

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`, sauf mention contraire. Rien n'a été compilé ni vu dans le moteur : code lu, tests hors moteur, planche d'effets regardée.

## Verdicts

| N° | Verdict | Preuve |
|---|---|---|
| C03 | tenu | `Private/Match/BSMatchPlayerController.cpp:543-547` appelle SolveAim ; `Private/Hero/Control/BSHeroViewComponent.cpp:149-190`, secousse exclue `:128-143` |
| C09 | tenu | `BSMatchPlayerController.cpp:524-531` : sensibilité et inversion une seule fois, puis aide, puis AddLook ; `BSHeroViewComponent.cpp:192-219` |
| C11 | tenu | `BSHeroViewComponent.cpp:277-307`, composant posé par `Private/Match/BSMatchGameMode.cpp:105` |
| C14 | tenu | une seule garde : `Private/Hero/Control/BSHeroLensGuard.cpp:5-13`, `BSHeroLensComponent.cpp:258-298` ; n'annule pas la secousse |
| C15 | tenu | `BSHeroViewComponent.cpp:309-342` ; `Private/Match/BSMatchDirector.cpp:727` |
| C18 | tenu | `Private/Hero/Control/BSHeroLean.cpp`, `BSHeroEntranceComponent.cpp:309-318` ; activé dans `assets/data/feedback.json` (6,5° et 9°) |
| C19 | tenu | `Private/Presentation/BSClipAnimInstance.cpp:148-207` (fondus empilés, 6 couches) |
| C21 | **partiel** | calage branché (`Private/Combat/BSHeroCombat.cpp:1090-1098,1142-1146`, `BSFantassinKit.cpp:345`) mais valable un seul pas : voir C37 |
| C22 | tenu | poussière grise dans `Private/Vfx/BSVfxRecipes.cpp` (~921, ~961), `unreal/BestSlayer/Data/vfx.json:15` ; aucune tache bleue sur la planche |
| C23 | tenu (non vu) | `Private/Vfx/BSVfxWorld.cpp:825-839`, `BSVfxRecipes.cpp:649-676` ; la planche est antérieure à cette reprise |
| C24 | tenu | `Private/Animation/BSHeroAnimator.cpp:267-275` |
| C25 | tenu | `Private/Presentation/BSModelPresenter.cpp:280-287`, `BSBossAnimator.cpp:99-102` |
| C26 | tenu | `Public/Hero/Control/BSHeroInputComponent.h:41` (Source = None) et garde IsFed : un seul chemin de commande |
| C27 | tenu (partie complète) | `Private/UI/Menus/BSMenuSubsystem.cpp:611` ; partie courte : voir C41 |
| C28 | tenu | `BSMatchPlayerController.cpp:268,278,288,293,298,303` |
| C29 | tenu | `Private/Hero/Control/BSHeroKeyWatch.cpp` (verrou vidé si l'appli perd la main), `BSHeroKeyGate.cpp` |
| C30 | tenu | `Private/UI/Menus/BSMenuOptions.cpp:241,364`, `BSMenuDataLoader.cpp:60`, `Private/Match/BSMatchHud.cpp:250-263` ; relue au départ `:553-557` |
| C31 | tenu (non vu) | `BSVfxRecipes.cpp:2607-2680`, abonnement unique `BSVfxWorld.cpp:308-322` |
| C32 | tenu | `Private/Presentation/BSRosterPresenter.cpp:501-512` |
| C33 | tenu | `BSMatchDirector.cpp:1142-1149` |
| C34 | tenu | `BSMatchPlayerController.cpp:548`, `Private/Match/BSMatchHeroRig.cpp:559` |
| H07 | tenu | `BSMatchDirector.cpp:475-481,758-764`, `BSHeroEntranceComponent.cpp:228-247`, `BSMatchHeroRig.cpp:654` |
| H12 | tenu | mêmes branchements que H07 |
| H16 | **partiel** | GetWalls branché (`BSRosterPresenter.cpp:466`) mais pas le décalage du corps : voir C35 |
| H39 | tenu | porte `BSMatchPlayerController.cpp:264-304,455` ; reprise `BSMenuSubsystem.cpp:611,1029` |
| B23 | tenu | `Private/Presentation/BSCombatFx.cpp:328-344` |
| B24 | tenu | `Private/Presentation/BSBossCamera.cpp:19-49` |
| E23 | tenu | `Private/Game/BSPlayerController.cpp:216-230`, `Public/UI/Menus/BSMenuSubsystem.h:44` |

Aucun point rouvert, aucun non traité.

## Caméra et commandes branchées : 7/10 (lu dans le code)
Une seule commande, une seule sensibilité, une seule garde des murs ; aucun chemin trouvé qui laisse le héros verrouillé ou la caméra retenue.
Retenu par deux ratés visibles nés du branchement (C35, C36) et par le réglage « mouvements réduits » ignoré (C39). Plafond de 7 : jamais vu dans le moteur.

- [P2][certain] **C35. Remparts de Brèche suspendus au-dessus du sol** — à l'arrivée et à la réapparition, son corps est jusqu'à 1,9 m sous le sol pendant que ses deux boucliers flottent seuls à environ 1,3 m. Preuve : `BSRosterPresenter.cpp:470-489` part de GetRempartPose (pieds de la capsule) sans GetBodyOffsetM ; les croissants de Sévère l'ajoutent (`:501-512`). Godot : `src/gameplay/player/roster_animator.gd:405-444`, placement par `_visual.to_global`, donc avec le corps. Correction attendue : ajouter le décalage du corps aux boucliers tenus, pas à ceux en vol. Critère de réussite : image par image, les remparts sortent du sol avec elle.
- [P2][certain] **C36. Deux mises en scène superposées à la réapparition** — le trait de lumière commun de 14 m et ses éclats se dessinent par-dessus la séquence propre au héros. Preuve : `BSMatchDirector.cpp:729-732` le pose sans condition ; `Private/Match/BSMatchMarker.cpp:266-276,361-372`. Godot : `src/gameplay/player/hero_life.gd:95-99`, pilier commun seulement sans séquence, car il cachait le relevé. Correction attendue : pas de trait quand la séquence joue ; garder au plus les éclats qui signalent la protection. Critère de réussite : relevé lisible du début à la fin, une seule mise en scène.
- [P2][certain] **C39. « Mouvements réduits » n'agit pas sur les plans du héros** — un joueur qui coche seulement cette option garde les plans complets à l'arrivée et à la mort du héros. Preuve : `BSMatchHud.cpp:261` lit `Options.Cinematic` brut, alors que `BSMenuOptions.cpp:58-62` (CinematicOf) impose le plan réduit et sert à la fin et au Recycleur (`BSEndStage.cpp:131`, `BSRecyclerShow.cpp:223`). La secousse, elle, est bien réduite (`BSHeroLensComponent.cpp:199`). Le texte de l'option (`BSMenuOptions.cpp:132`) ne cite que les boss. Godot : même lacune (`sequence_camera.gd:114`) ; c'est une incohérence interne à Unreal, pas un écart. Correction attendue : passer par CinematicOf et citer le héros dans le texte. Critère de réussite : option cochée, « complets » choisi, aucun plan complet du héros.
- [P3][probable] **C38. Entrée de boss couverte par le plan du héros** — si le héros meurt ou réapparaît pendant l'entrée d'un boss, son plan peut prendre la vue et la cacher. Preuve : `BSBossStage.cpp:784-816` tourne la caméra du héros sans prendre de vue propre ; `BSHeroLensComponent.cpp:135-139` (MayTakeView) ne voit donc rien d'occupé, contrairement à ce que suppose le commentaire `:341`. Godot : ordre de priorité non comparé. Correction attendue : MayTakeView interroge aussi la mise en scène du boss. Critère de réussite : réapparition pendant une entrée, le boss reste cadré.
- [P3][certain] **C40. Pilote de contrôle : maintien perdu au départ** — un tir maintenu demandé pendant le verrou d'arrivée n'est pas renvoyé avant le changement suivant ; la partie `-BSAutoPlay` n'est pas bloquée, seule la mesure est faussée. Preuve : `Private/Match/BSMatchPilot.cpp:328-332`. Godot : sans objet. Correction attendue : renvoyer l'état à la levée du verrou. Critère de réussite : premier coup du pilote juste après l'arrivée.
- [P3][certain] **C41. Partie courte sans verrou de touche ni réglage d'aide** — la touche qui ferme un menu peut déclencher une action, et l'option « aide à la visée » n'y change rien. Preuve : `Private/Game/BSPlayerController.cpp` sans KeyWatch ; SetAimAssist appelé seulement par `BSMatchHud.cpp:256`. Godot : une seule partie, réglage commun. Correction attendue : mêmes appels dans la partie courte. Critère de réussite : fermer la pause sur la touche d'attaque ne frappe pas.

## Fantassin, combat et effets : 7/10 (aperçu hors moteur)
Poses, fondus, charge et couleurs sont corrigés dans le code ; la planche montre un turquoise cohérent, sans tache bleue, anneau ni éclair au sol.
Il reste un calage de lancer fragile en course (C37) et des cœurs trop blancs. Plafond de 7 : la planche date de 484b8ecf, donc d'avant 6e53bfa8 ; charge et dalles ne sont jugées que dans le code.

- [P2][certain] **C37. Lancer en courant : le corps part vers la course, pas vers le viseur** (reste de C21) — dès que deux pas de simulation tombent dans une même image (60 i/s ou moins, à-coups compris), la compétence part au bon endroit mais le corps se cale net dans la direction de course. Preuve : le calage ne dure qu'un pas (`BSHeroCombat.cpp:1090-1098,1142-1146`) ; le second remet la direction de course avant sa lecture (`BSHeroCombatComponent.cpp:209-218,402-406,918-931`). Godot : le corps est orienté au lancer, puis lissé (`src/gameplay/player/hero_tick.gd`, update_body_rotation). Correction attendue : garder la direction du calage jusqu'à sa lecture par l'image. Critère de réussite : à 30 i/s, en course latérale, corps face au viseur dès la première image.
- [P3][probable] **C42. Effets trop blancs et ruban à facettes** — les cœurs de Tempête, du Moulinet de lame et du croissant montant masquent le héros ; le ruban de Tranche en Moulinet montre des segments droits. Preuve : `production/qa/evidence/unreal-fantassin-competence-2026-12-23/effets-fantassin.jpg` (Moulinet, images 3 et 4). Godot : non comparé image à image. Correction attendue : baisser l'intensité des cœurs, plus de points sur le ruban, planche à refaire après 6e53bfa8. Critère de réussite : silhouette lisible à chaque image, courbe lisse.

Aucun nouveau défaut B25+ ni E31+ trouvé avec preuve.

## Ce qui est déjà bon
- La réunion n'a laissé ni double commande, ni double sensibilité, ni double garde des murs, ni son d'arrivée en double.
- Le verrou d'arrivée est levé à la mort, à la fin et à la destruction ; le plan rend la main.
- L'aide à la visée est relue au départ de la partie et à chaque fermeture de menu.

## Contrôles et limites
- `unreal/tools/cloud-tests/run.sh` : 583 tests sur 583 réussis en 1 min 11 s. Ils ne couvrent ni l'ordre des mises à jour, ni les menus, ni la fin, ni BSBossStage.
- `check-engine` n'a pas été lancé dans cette relecture ; aucune compilation Unreal.
- À voir en jeu, non compté comme défaut : à la défaite finale, CancelShot (`BSMatchDirector.cpp:1146`) peut couper le plan de mort du héros.
