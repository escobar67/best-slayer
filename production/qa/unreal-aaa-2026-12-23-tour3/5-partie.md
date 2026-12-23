# t3 — Partie complète sous Unreal : E15, E17, E18, U10, U13 (commit ca919721)

Limites : rien n'a été compilé par Unreal ni vu en jeu. Preuves = lecture du code, tests hors moteur, aperçus hors moteur. Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/` sauf mention. Pas de Godot sur la machine : le fichier de référence n'a pas été régénéré.

## Verdict par numéro

| N° | Verdict | Preuve |
|---|---|---|
| E15 mutateurs | corrigé dans le code | Pose : `Private/Match/BSMatchDirectorBuild.cpp:37` et suivantes, appelée par `BSMatchDirector.cpp:240`. Annonce après le voile : `BSMatchDirectorBuild.cpp:90-119` et retour sous voile `BSMatchDirector.cpp:466`. Double Boss : `BSMatchDirectorBuild.cpp:138-169`, `BSMatchDirector.cpp:993-1049` : première mort = expérience seule (l.1027), dernière = butin et offre une fois. Même règle que `src/` `wave_manager.gd:1834-1867, 2023-2055`. Gravité lue par les quatre héros (`BSMatchPlay.cpp:157`, `BSSevereKit.cpp:284`, `BSDemain9Kit.h:285`, `BSBrecheComponent.cpp:461`). |
| E17 transformations | corrigé dans le code | `BSMatchDirectorBuild.cpp:205-226` : statistiques, effet, aura, annonce, son, secousse. Une seule fois par partie, remise à zéro à la suivante. |
| E18 Uniques | corrigé dans le code | `BSMatchLoot.cpp:14-26`, `BSRunProgression.cpp:223`. Statistiques non comptées deux fois pour Brèche (`BSMatchHeroRig.cpp:665-680`). Étal du Marchand sans Unique : comme Godot (`event_director.gd`, `_roll_stock`). |
| U10 transitions | corrigé dans le code | Lancer, Rejouer, Hub, Accueil sous voile : `BSMenuSubsystem.cpp:746-830`, `BSMatchGameMode.cpp:167-177`. Commandes coupées puis rendues `BSMenuSubsystem.cpp:1009-1028`. Carte introuvable : main rendue après 6 s. Actif en pause (`BSMenuSubsystem.h:47`). Échap et Start ignorés sous voile. Aucun blocage trouvé ; écran de chargement réel, focus manette et fluidité à voir sur PC. |
| U13 choix du héros 4:3 | corrigé dans le code (aperçu hors moteur) | `BSMenuHome.cpp:149-160, 539-615`. Images 1440×1080 des quatre héros regardées : aucun texte ni bord de carte couvert. |

Cas cherchés sans trouver de rupture : premier boss tué pendant l'annonce du second, deux morts dans le même coup, victoire avant la chute des deux, butin ou expérience en double ou absents, héros jamais relâché, demande de menu pendant le voile.

## Graine et offres ; valeur du test `match_effets`

Relancé dans une copie : 5/5 verts.

- **Prouvé** : 16 parties (4 héros × graines 1, 7, 42, 987654321) de 30 offres : mêmes offres, mêmes Uniques, mêmes transformations au même rang, mêmes statistiques finales que le fichier de référence du dépôt.
- **Non prouvé** :
  - Les mutateurs en jeu. `CinqMutateurs` ne lit que les données et les formules ; `ABSMatchDirector` (bannière, jumeau, soin réel, nuit, cadence posée sur les ennemis) n'est pas compilé dans ce module.
  - Les offres hors mode « debordement » : pas de mutateur, de relance, de remplacement de carte ni de Marchand. L'égalité avec Godot en partie complète avec mutateurs reste donc lue, pas testée.
  - La référence recopie `_roll_offer` au lieu de l'appeler (`match_server.gd:1099-1116`) ; identique à la lecture, mais elle ne suivra pas un changement de Godot.
- Les règles du Double Boss ont leur propre test (`BSMatchRunTest.cpp`, module `match_deroule`), non relancé.

## `run.sh match` (lancé une seule fois, dans une copie)

**ÉCHEC, sortie 1, avant tout test** : `undefined reference to BSHeroTags::Name(EBSHitTag)`. `unreal/tools/cloud-tests/modules/match.txt` ne liste pas `Private/Combat/BSHeroCombat.cpp`. Antérieur au lot : ni `match.txt` ni `BSMatchPlay.cpp` ne changent depuis 3e915ce6. Le « 511/511 » du journal n'a pas été vérifié. `run.sh menus` : 14/14 verts.

## Nouveaux défauts

- [P1][certain] U19. La carte ne montre pas la progression vers une transformation — le joueur ne voit pas « 2/3 » et ne peut pas viser un trio : il gagne la transformation par hasard. Preuve : `GetCardProgress` (`Public/Match/BSMatchDirector.h:101`) sans appelant hors tests ; aucun champ dans `FBSOfferCard` (`BSOfferModels.h:26-43`) ; `BSRunProgression.cpp:361-385` ne le remplit pas. Godot : `src/ui/levelup_card.gd:275, 353`. Correction attendue : porter la progression jusqu'à la carte et la dessiner. Critère de réussite : avec 2 objets d'un trio, la carte du troisième affiche la progression et le nom de la transformation.
- [P2][certain] U20. Mutateurs impossibles à relire — une fois la bannière passée, plus rien ne rappelle les règles de la partie. Preuve : `GetMutatorNames` (`BSMatchDirector.h:99`) ne sert qu'au journal (`BSMatchDirectorBuild.cpp:77`). Godot : `src/ui/hud_sheet.gd:149-160`. Correction attendue : liste dans la fiche ou la pause. Critère de réussite : nom et effet de chaque mutateur lisibles à tout moment.
- [P2][certain] B23. Double Boss : l'éclat de mort sort du mauvais boss — si le premier apparu meurt d'abord, la gerbe jaillit du jumeau vivant. Preuve : `Private/Presentation/BSCombatFx.cpp:220, 328-331` (garde le dernier apparu). Godot : non comparé pour cet effet. Correction attendue : jouer l'éclat sur le boss qui meurt. Critère de réussite : dans les deux ordres de mort, l'éclat est sur le bon corps.
- [P2][certain] B24. Double Boss : la caméra ne cadre qu'un boss — recul et inclinaison suivent le premier trouvé à portée, même si l'autre est plus proche. Preuve : `Private/Presentation/BSBossCamera.cpp`, boucle de `Update`, `break` au premier. Godot : non comparé. Correction attendue : choisir le plus proche ou cadrer les deux. Critère de réussite : le boss au contact est toujours entier à l'image.
- [P2][certain] E21. Outil : `run.sh match` seul ne se lie pas — aucun effet pour le joueur, mais le module de la partie ne peut pas être contrôlé seul. Preuve : section ci-dessus. Godot : sans objet. Correction attendue : ajouter `Private/Combat/BSHeroCombat.cpp` à `match.txt`. Critère de réussite : `run.sh match` sort à 0.
- [P2][probable] U21. Transformations gagnées absentes de la pause et du HUD — après l'annonce, le joueur ne peut plus vérifier ce qu'il a. Preuve : aucun affichage trouvé à la lecture. Godot : `src/ui/hud.gd:81`. Correction attendue : les lister avec les mutateurs. Critère de réussite : chaque transformation gagnée est lisible en pause.
- [P3][probable] E22. Son d'arrivée du héros perdu sous le voile — lancé dans `BSMatchDirector.cpp:255`, avant le contrôle du voile (l.466), quand le volume est à 0. Godot : non comparé. Correction attendue : le jouer au lever du voile. Critère de réussite : son entendu en entier à chaque départ.
- [P3][certain] E23. Partie courte : Rejouer sans voile — coupure sèche, hors `ABSMatchGameMode`. Preuve : `BSPlayerController.cpp:214-229`, `BSGameMode.cpp:91-95`. Godot : non comparé. Correction attendue : passer par la même transition. Critère de réussite : même voile qu'en partie complète.

## Partie complète, cartes, progression, butin : 6,5/10 (lu dans le code)
Règles, tirage, butin et enchaînements sont solides à la lecture, sans don en double ni oubli trouvé.
Sous 7 : but des trios caché, règles de la partie non relisibles, Double Boss mal mis en scène ; jamais vu dans le moteur.

## Choix du héros (4:3, 16:10, 16:9, 21:9) : 7/10 (aperçu hors moteur)
Lisible dans tous les formats regardés ; 7 est le plafond sans image du moteur.
Reste : textes petits en 21:9 ; la fiche de Sévère annonce « Braise royale — pas encore actif en jeu ».

## Transitions et écran de chargement : 6,5/10 (aperçu hors moteur)
Voile complet et commandes rendues à la lecture ; lisible en 4:3, 16:9 et 21:9.
Grand vide sombre au centre de l'écran ; fluidité et chargement réels inconnus.

## Ce qui est déjà bon
- Butin et offre donnés une seule fois au Double Boss, règle identique à Godot.
- Même graine = mêmes offres que la référence, sur 480 offres.
- Le retour de carte introuvable ne laisse pas le joueur bloqué.
