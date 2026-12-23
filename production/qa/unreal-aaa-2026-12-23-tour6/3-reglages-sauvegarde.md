# T6 — Core : réglages, commandes, sauvegarde

Arbre jugé : `wt-core` (0daced1b + `branchement.patch`). Chemins abrégés : sauf mention, sous `unreal/BestSlayer/Source/BestSlayer/Private/`.

| N° | Verdict | Preuve |
|---|---|---|
| U08 | **Tenu dans le code**, à voir en jeu | Page Commandes construite sur les vraies liaisons : `BSMenuSubsystem.cpp:516-526` → `BSCoreMenuBridge.cpp:142-171` ; mêmes liaisons posées en partie, `BSMatchPlayerController.cpp:186-191`. L'aperçu fourni vient d'une table fixe (`BSMenuOptions.cpp:39-52`) : il ne prouve rien |
| U12 (touches de jeu) | **Partiel** | HUD et hub suivent l'appareil (`BSMatchHud.cpp`, `BSMenuSubsystem.cpp:920-934`). Mais ouvrir la pause avec Start affiche encore Entrée/Échap/Tab : `BSMenuSubsystem.cpp:534-545` ne reprend l'appareil que d'un écran déjà ouvert |
| U16 | **Tenu dans le code**, à entendre en jeu | Volumes appliqués dans chaque monde, sans HUD : `BSCoreWorldLink.cpp:31-37` → `BSSettingsSubsystem.cpp:226-252` |
| C12 | **Tenu dans le code**, à voir en jeu | Champ de vision relu à chaque image (`BSMatchHeroRig.cpp:849`, `BSPlayableHero.cpp:89-93`), secousses (`BSMatchHeroRig.cpp:474-481`), vibration (`:459`) |
| C13 | **Partiel : rien pour le joueur** | Moteur de changement de touches prêt (`BSSettingsStore.cpp:213-330`), mais aucun écran ne l'appelle : seuls Core et les tests l'utilisent |
| C30 | **Tenu en partie complète**, à voir en jeu | `BSMatchHud.cpp:236-266` et `:316` : aide à la visée transmise à l'ouverture et à la fermeture du menu. Partie courte et hub : aimant de mêlée seulement (C41, déjà ouvert) |

**Le patch s'applique-t-il tel quel ?** Techniquement oui sur la branche d'intégration `claude/project-thread-4xk2a2-cloud` (0ea4a6a3), et aussi sur `kamcbt` (38d5e201) et `c3ifx5` (33417912). Non sur `pkzpds` (be1c2425 : conflit `BSMatchHud.cpp:567`) ni `m6mdkg` (ec468bba : `BSMatchHud.cpp:567`, `BSMatchPlayerController.cpp:85`, `BSHeroKeyWatch.cpp` absent) : si l'une passe avant, reprise à la main. Contrôle fait dans un index temporaire, sans toucher au dépôt.
**Recommandation : ne pas livrer tel quel.** Corriger d'abord C43 (régression) et U28, et décider d'E31.

**Contrôles exécutés** : tests `core` 66/66, `menus` 14/14, `heros_controle` 25/25 ; `check-engine.sh` 317 fichiers, 0 erreur. Essais ajoutés par le relecteur (`q/fuzz6/`), sur disque simulé : 6 000 parcours avec coupures au hasard, 2 000 avec fichiers effacés ou tronqués, 4 000 avec écritures refusées : 0 partie perdue ou comptée deux fois.
**Non fait** : suite complète, compilation MSVC, lancement dans le moteur, vrai disque Windows.

## Réglages et commandes : 6/10 (lu dans le code ; menus en aperçu hors moteur)
Chaque réglage affiché a un effet, un seul propriétaire, et survit au redémarrage. La sensibilité n'est appliquée qu'une fois.
Mais le patch affiche de fausses touches chez le marchand et le joueur ne peut toujours pas changer une touche.

- [P1][certain] **C43. L'étal du marchand montre les mauvaises touches** — le joueur lit « & », « É », « " » au lieu de 1, 2, 3 ; sur QWERTY, « É » n'existe pas. Preuve : `BSMatchPlayerController.cpp:228-232` prend la première touche clavier (`BSInputBinder.cpp:55-70`), or `:112-121` pose les touches AZERTY en premier ; noms dans `BSSettingsModel.cpp:44-48`, libellés confirmés à l'exécution. Avant le patch : « 1 2 3 ». Régression, sans test. Godot : sans objet, la référence est l'affichage d'avant le patch. Correction attendue : afficher 1, 2, 3. Critère de réussite : 1, 2, 3 à l'étal en AZERTY et en QWERTY, avec un test sur `KeyOfBuy`.
- [P1][certain] **C13. Impossible de changer ses touches** — page Commandes en lecture seule ; seule voie : modifier `settings.json` à la main. Preuve : aucun appel à `FBSRebindSession` hors Core et tests. Godot : `src/ui/options_menu.gd:142-160`, avec retour aux touches d'origine. Correction attendue : lignes cliquables, écoute d'une touche, conflits, bouton « rétablir ». Critère de réussite : changer l'esquive, relancer, la nouvelle touche agit et s'affiche partout.
- [P2][certain] **U12. Start ouvre la pause avec des touches de clavier** — à la manette, l'aide dit Entrée/Échap/Tab jusqu'à la première action. Preuve : `BSMenuSubsystem.cpp:534-545`. Godot : non comparé. Correction attendue : transmettre l'appareil du HUD à l'ouverture. Critère de réussite : Start montre A/B dès la première image.
- [P2][certain] **U28. Deux anciens choix du joueur oubliés** — s'il avait coupé l'aide à la visée ou la réserve d'offres, elles reviennent activées, une fois, sans message. Preuve : `BSCoreMenuBridgeEngine.cpp:40-71` s'arrête à `InvertY` et ne lit ni `AimAssist` ni `OfferReserve`. Godot : sans objet (ancien fichier Unreal). Correction attendue : lire ces deux clés. Critère de réussite : un ancien `.ini` avec les deux à faux donne deux options coupées.
- [P2][certain] **U30. Options de Godot absentes** — arrêt sur image, taille des chiffres, échelle d'interface, curseur de visée, langue, plafond de dégâts : gardées sur disque, sans ligne ni effet (admis par le README de Core). Godot : `options_menu.gd`, `_build_gameplay`. Correction attendue : les brancher, ou écrire lesquelles sont abandonnées. Critère de réussite : chaque réglage gardé a une ligne et un effet visible.
- [P3][certain] **U29. Boutons « View » et « Menu » en anglais** — l'aperçu dit « Vue » et « Start ». Preuve : `BSSettingsModel.cpp:56`. Godot : non comparé. Correction attendue : un seul vocabulaire français. Critère de réussite : mêmes noms dans la page, la fiche et le HUD.
- [P3][certain] **U31. Page Commandes incomplète** — manquent les touches de l'étal, P (pause) et Souris 4 (réserve). Preuve : `BSCoreMenuBridge.cpp:142-171`. Godot : `options_menu.gd`, `_build_controls`. Correction attendue : ajouter ces lignes. Critère de réussite : toute touche active en jeu figure dans la page.
- [P3][certain] **C44. Certaines touches ne changent pas l'affichage clavier/manette** — LB, Vue, E, F ou Maj n'y suffisent pas. Preuve : listes fixes, `BSMatchPlayerController.cpp:434-453`, `BSCombatHudWidget.cpp:299-316`. Godot : non comparé. Correction attendue : réagir à toute touche de l'appareil. Critère de réussite : LB seul fait passer le HUD en manette.

**Ce qui est déjà bon** : verrou des touches (`BSHeroKeyWatch.cpp:26-35`) fidèle aux touches du joueur ; plein écran et Alt+Entrée sans conflit.
Premier lancement raisonnable (plein écran fenêtré, V-Sync, 3D limitée à 1080 lignes), sans détection du matériel.
Cinq pages lisibles et alignées sur les aperçus, y compris Vidéo et ses 12 lignes.

## Sauvegarde : 6,5/10 (lu dans le code, essais sur disque simulé)
Le stockage est très solide : aucun chemin trouvé où un profil vide écrase un profil lisible.
La note baisse pour ce que le joueur perd ou ne voit pas : partie en cours, anciennes statistiques, maîtrise gagnée.

- [P1][certain] **E33. Pas de reprise d'une partie en cours** — quitter compte comme un abandon. Preuve : `SaveSuspend`, `TakeSuspend` et `BSRunSave` n'ont aucun appelant hors tests (admis par le README). Godot : `src/ui/pause_menu.gd:97-101` (« Suspendre »), puis « Reprendre » au menu. Correction attendue : brancher les deux boutons. Critère de réussite : suspendre à la vague 5, relancer, retrouver vague, or, objets et niveau.
- [P2][certain] **E31. Statistiques déjà acquises sous Unreal perdues** — parties, victoires, éliminations et records repartent de zéro ou du profil Godot, sans message. Preuve : la section `BestSlayer.Profil` du `.ini` n'est plus lue nulle part (retrait à `branchement.patch:407`). Les données restent dans le `.ini`, donc récupérables. Godot : sans objet. Correction attendue : les importer une fois, ou écrire la décision de les abandonner. Critère de réussite : un `.ini` à 12 parties donne 12 parties au premier lancement, puis plus jamais d'import.
- [P2][certain] **E32. Maîtrise gagnée jamais montrée** — les points sont comptés, l'écran de fin n'en dit rien. Preuve : aucun abonné à `OnMatchRecorded` ; `BSMenuEnd.cpp:562` garde le bloc caché tant que `bKnown` est faux. Godot : non comparé. Correction attendue : transmettre le résultat à l'écran de fin. Critère de réussite : points gagnés et niveau visibles après une partie.
- [P3][certain] **E34. « Rien n'est gardé » dit une seule fois** — avec un profil d'une version plus récente, le message n'apparaît qu'au lancement. Preuve : `Core/BSProfileStore.cpp:1065-1068`. Godot : non comparé. Correction attendue : le rappeler en fin de partie. Critère de réussite : message visible à chaque fin de partie non gardée.
- [P3][certain] **E35. Réglages perdus après deux pannes de suite** — si le renommage échoue, puis que le disque est plein à l'essai suivant, tout revient par défaut. Preuve : `Core/BSSaveDisk.cpp:44-60` ; reproduit (`q/fuzz6/e35.cc` : champ de vision 95 relu à 70). Très rare ; le profil n'est pas touché. Godot : non comparé. Correction attendue : garder l'ancien en `.prev`, comme le profil. Critère de réussite : le même essai relit 95.

À savoir, sans défaut ouvert : réglages Godot non repris, partie courte hors profil, deux jeux ouverts = le dernier réglage écrit gagne.

**Ce qui est déjà bon** : écriture relue avant remplacement, trois secours tournants, fichier abîmé mis de côté, version plus récente en lecture seule.
Disque plein : un message, puis nouvel essai chaque minute et à la fermeture. Second jeu ouvert : lecture seule, puis fusion.
Import du profil Godot vérifié contre de vraies sorties de Godot ; plantage compté comme défaite, abandon comme abandon.
