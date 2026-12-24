# T-11 : contrôle AAA du mode PvP Débordement (PR 497, tête 0b261f3e)

Rien n'a tourné dans Unreal : toutes les notes sont plafonnées à 7. Les écrans ont été jugés sur des aperçus hors moteur, le reste dans le code. Chemins Unreal relatifs à `unreal/BestSlayer/Source/BestSlayer/`.

**Bloquant pour la fusion : oui, à cause de H60** (petite correction). U60 est à corriger avant la fusion ou juste après. Le reste ne bloque pas.

## Règles et équilibre : 7/10 (lu dans le code)
Portage fidèle à Godot : envois, débordement, Fanal, brèche, victoire, égalité, temps, réapparition. Les valeurs viennent de `pvp.json`, `arena_waves.json` et `enemies.json`.
Seule exception vue : les réglages `bots.duel.*` ont leurs valeurs par défaut dans le code (annoncé en V-35).

- [P3][probable] E60 Crédit de K.O. un peu généreux — un monstre qui achève un héros moins de 0,25 s après un coup adverse donne le K.O. à l'adversaire. Preuve : `Private/PvP/BSPvpDirector.cpp:56, 587` (`KoCreditS`, `LastFoe`). Godot : seul l’auteur réel du coup fatal est crédité (`debordement_director.gd:585-592`). Correction attendue : garder l'auteur réel du coup fatal. Critère de réussite : coup adverse, puis coup fatal d'un monstre 0,2 s plus tard, aucun K.O. crédité.

## Lisibilité et effets, héros et combat : 6/10 (aperçu hors moteur + lu dans le code)
Le Fanal, les cadeaux, le joug et la brume se lisent bien. Mais deux ultimes déplacent ce qui ne doit pas bouger.

- [P1][certain] H60 Deux ultimes légendaires font glisser le Fanal et les héros adverses — pendant la Brèche, « Citadelle inversée » (héros Brèche) et « Ressac » (Fantassin) attirent tout ce qui est touchable. La tour, objectif central, se décale d'environ 4,3 m ou 3,3 m par lancement (calcul : 16 et 14 m/s, freinage 30 m/s²). L'adversaire est traîné aussi, sans passer par la Ténacité ni ses protections.
  Preuve : `Private/Hero/Breche/BSBrecheKit.cpp:1639-1653` et `Private/Combat/BSFantassinKit.cpp:773-785` appellent `PullToward` sur tous les résultats de `QueryDisc`. `BSBrecheComponent.cpp:1309-1339` et `BSHeroCombatWorld.cpp:315-343` n'écartent que l'étiquette « Boss ». `StepPulls` et `StepKitPulls` déplacent ensuite l'acteur. Le Fanal est touchable en Brèche (`Private/PvP/BSPvpFanalActor.cpp:166`) et sa racine est un simple composant mobile (vers la ligne 62), donc rien ne l'arrête. Forces : `assets/data/loot_items.json:1100-1114`.
  Godot : seul `enemy_base.gd:584` possède `pull_toward`, et les appels vérifient `has_method` (`roster_kit.gd:732`, `hero_ultimate.gd:211`). Ni héros ni Fanal ne bougent.
  Correction attendue : n'attirer que les monstres (`ABSEnemyBase`) ; refuser la pierre et les héros PvP.
  Critère de réussite : test ajouté ; après chaque ultime près du Fanal et d'un héros, leur position est inchangée, et un Faucheur est toujours attiré.
- [P2][certain, gêne probable] U62 Pas de contour d'équipe sur les héros — quatre Fantassins identiques sont possibles. Seule la petite étiquette au-dessus de la tête (écusson ou losange, plus le nom) dit qui est qui. Elle ne dépend pas de la couleur, ce qui est bien, mais la silhouette elle-même ne dit rien. Preuve : GDD PvP D6 (l.473) et CA-P21 (l.840) demandent losange ET contour ; aucun contour de partie dans `Private/PvP`. Godot : la fonction existe (`player.gd:1509`), mais je n'ai pas prouvé qu'elle s'affiche en Débordement ; c'est donc un écart au document, pas un écart de portage certain. Correction attendue : contour fin acier (allié) et ambre (adverse), en plus du losange. Critère de réussite : capture à quatre Fantassins et 30 monstres, équipe reconnue en moins d'une seconde, aussi en niveaux de gris.
- [P3][probable] H61 Coup sans effet au-delà de 14 m — un héros adverse n'est touchable que si un ennemi est à moins de 14 m. Une compétence de Fantassin (13 m, plus avec bonus de portée) peut le traverser. Preuve : `BSPvpDirector.cpp:59, 608-624`, `BSPvpHeroes.cpp:40-43`. Godot : pas de limite. Correction attendue : utiliser la plus grande portée réelle, ou retirer la limite. Critère de réussite : boomerang à portée augmentée, 15 m, dégâts reçus.
- [P3][probable] V60 L'arrivée du mini-boss envoyé ressemble à du feu — haute colonne orange, alors que l'orange est réservé au feu ; la couleur voulue est l'ambre adverse (V-18). Preuve : aperçu « mini_boss » de la planche 03. Godot : non comparé en image. Correction attendue : colonne plus sombre, bord ambre et signe losange, sans texture de flamme. Critère de réussite : personne ne la confond avec une zone de feu.

## HUD : 6/10 (aperçu hors moteur)
Fidèle à la maquette validée et propre en 1080p et 4:3. Il perd pourtant deux informations que la partie solo Unreal affiche.

- [P1][certain] U60 Aucune flèche de danger hors écran — le joueur est frappé dans le dos sans prévenir, dans le mode le plus chargé. L'arc rouge n'arrive qu'après le coup. Preuve : `Private/PvP/BSPvpHudActor.cpp`, `BeginPlay` saute le HUD solo, donc ses flèches (`Private/Match/BSMatchHud.cpp:474-512`, 4 au maximum) ; aucun remplacement dans `Private/PvP`, et aucune décision V-xx ne l'annonce. Godot : `src/ui/hud_danger.gd`, gardé exprès en PvP (`debordement_hud.gd:517-520`) et visible sur `/mnt/project-files/hud-pvp-v2/apres-debordement.png`. Correction attendue : réutiliser ce calcul solo dans le HUD PvP, en couleur encre. Critère de réussite : un Tireur puis un projectile dans le dos donnent chacun une flèche avant le coup, en 1080p, 4:3 et 21:9.
- [P2][certain] U61 Jauge de déséquilibre du boss absente — on ne sait pas quand le boss commun va s'ouvrir, ni qu'il est étourdi. Preuve : la valeur est reçue (`BSPvpScreens.cpp:656-657, 679-680`) mais jamais dessinée (`BSPvpVitals.cpp:336`, `DrawBoss`) ; le solo la dessine (`BSCombatHudWidget.cpp:842-867`). Godot : `hud_extra.gd:162+`. Correction attendue : trait fin sous la vie et état étourdi. Critère de réussite : la jauge monte à chaque coup, puis l'étourdissement se voit.
- [P3][certain] U65 Textes incohérents — « Notre moitié déborde : notre Fanal… » côtoie « Votre Fanal est attaqué ». L'alerte ne dit pas non plus où aller. Preuve : aperçus hud_debordement et hud_alerte. Godot : pas de repère non plus. Correction attendue : une seule personne partout et une petite direction vers le Fanal. Critère de réussite : même tournure sur toutes les annonces.

## Salon et fin de partie : 6/10 (aperçu hors moteur + lu dans le code)
Le salon suit la maquette validée. La fin fonctionne, mais elle ne célèbre rien.

- [P2][certain] U64 Écran de fin générique — fond noir et deux tableaux ; ni héros, ni Fanal, ni décor, alors que le salon est une scène 3D. Victoire et défaite se ressemblent trop. Preuve : aperçus fin_victoire et fin_defaite. Correction attendue : reprendre la scène « Veillée d'armes », l'équipe gagnante debout, le Fanal allumé ou éteint. Critère de réussite : victoire ou défaite comprise sans lire le titre.
- [P3][certain] U63 Lancement impossible sans explication — si la partie ne peut pas démarrer, le joueur revient à l'accueil sans un mot ; la cause n'est qu'au journal. Preuve : V-16 et `BSPvpGameMode.cpp`, `Tick` (`bBroken`, puis `GoHome`). Correction attendue : une phrase courte à l'accueil. Critère de réussite : données volontairement cassées, message visible.

## IA adverse : 6/10 (lu dans le code)
Elle paie les mêmes prix, avec les mêmes recharges et plafonds. Elle esquive avec un délai et sait se débloquer. Aucune triche trouvée.
Limites observées, sans numéro car le ressenti est à juger en jeu : elle tourne instantanément, ne vise jamais en hauteur et n'esquive ni les monstres ni les zones.

## Ce qui est déjà bon
- Fanal plein, sous pression, débordé et tombé : quatre états bien différents, proches des planches validées ; aucun cercle plat au sol vu.
- Équipes distinguées par la forme, pas seulement par la couleur ; envois et cartes lisibles, y compris en 4:3.
- Bots annoncés « (bot) » au salon et à la fin : l'absence de réseau est honnête.

## Beauté, écran par écran
| Écran | AAA ? |
|---|---|
| HUD de combat | Presque : sobre et propre, il manque U60 et U61 |
| Cartes et menu d'envois | Oui sur aperçu ; menu dense mais lisible |
| Salon | Prometteur ; le décor 3D n'est pas rendu dans l'aperçu, donc non jugé |
| Fanal et effets | Bon niveau de formes ; matières et lumière non jugées |
| Écran de fin | Non (U64) |

## Partie solo
Aucune régression certaine trouvée à la lecture des fichiers partagés. Le double comptage des impacts du Fantassin, déjà pris en charge, n'est pas relevé.

## Performance (non mesurée)
À mesurer en jeu : jusqu'à 30 monstres par moitié, donc 60, quatre gestionnaires d'effets, les formes du Fanal reconstruites à chaque image et cinq lampes par Fanal. Je ne donne aucun chiffre d'images par seconde.

## Tests lancés
| Suite | Résultat |
|---|---|
| pvp | 52/52 |
| combat | 45/45 |
| severe | 36/36 |
| demain9 | 32/32 |
| breche | 38/38 |
| match | 32/32 |
| vfx | 23/23 |
| check-engine | 400 fichiers, 0 erreur, 0 alerte (en-têtes factices, pas une compilation) |

Aucun test ne couvre H60 : les suites sont vertes malgré ce défaut.
API Unreal : noms et en-têtes nouveaux relus un par un, de mémoire et sans les sources du moteur ; aucun nom faux repéré. Seule une vraie compilation le prouvera.

## Limites de ce contrôle
- Aucun aperçu 21:9 du HUD ni du salon : seules les cartes en ont un.
- Points connus non comptés comme défauts : mode absent de l'accueil, partie non arrêtée sur Échap (V-07), bots seulement (V-01).
