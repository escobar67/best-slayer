# Équilibrage de Best Slayer — 30 novembre 2026

Mesure de départ sur les données v86, avec Godot 4.7.2 en mode headless. Les neuf tests de `tests/balance/` passent. Les mesures de héros et de boss couvrent 40 graines par héros et politique de choix. Le test d’XP en utilise 12 et celui du nettoyage des vagues une seule. Les durées de boss et les temps de nettoyage ci-dessous sont des estimations de ces modèles.

## Héros

Le build « moyen réel » prend toutes les Failles, dépense à la forge et prend une fois sur deux la carte au meilleur DPS. Le P90 ci-dessous est le 90e centile du DPS à 20 minutes. L’EHP mesure les PV effectifs contre les dégâts physiques selon le modèle. La bande visée pour la moyenne de DPS à 20 minutes est de 85 à 115 % de la moyenne des quatre héros. [Tests de puissance](../../tests/balance/power_curve_test.gd) · [GDD Multijoueur PVE, B10](../../design/gdd/multijoueur-pve.md)

| Héros | DPS à 5 min | DPS à 10 min | DPS à 15 min | DPS à 20 min | P90 à 20 min | EHP à 20 min | DPS à 25 min |
|---|---:|---:|---:|---:|---:|---:|---:|
| Fantassin | 141 | 243 | 426 | 632 (92 %) | 871 | 296 | 871 |
| Brèche | 144 | 276 | 469 | 669 (97 %) | 1 130 | 692 | 935 |
| Sévère | 164 | 290 | 527 | 747 (108 %) | 1 032 | 190 | 1 123 |
| Demain-9 | 150 | 274 | 500 | 713 (103 %) | 1 147 | 237 | 1 067 |

À 20 minutes, les quatre moyennes sont dans la bande. Le P90 vaut de 1,38 à 1,69 fois la moyenne selon le héros. Le build optimisé atteint 852 / 1 108 / 1 120 / 1 122 DPS dans l’ordre du tableau, soit 1,35 à 1,66 fois le build moyen réel. Brèche atteint 692 EHP en build moyen contre 190 pour Sévère, soit 3,64 fois sa capacité à encaisser dans ce modèle. Il faut mesurer les dégâts effectivement subis et le temps de frappe de chaque rôle pour interpréter cet écart. [Modèle de partie et calcul de l’EHP](../../tests/balance/balance_model.gd)

Au niveau 1, le calcul F1 du GDD donne un score de 1,000 pour le Fantassin, 1,357 pour Brèche, 1,024 pour Sévère et 1,020 pour Demain-9. Brèche est l’exception déjà consignée dans le GDD et le test. À PV, armure et vitesse constants, la ramener par le seul DPS au plafond de 1,05 ferait passer sa rotation de référence de 63,3 à 33,3 DPS (−47 %). Cet ordre de grandeur justifie un arbitrage sur le rôle avant toute modification des dégâts de base. L’exemple du GDD à 180 PV et 35 d’armure donne 243 EHP avec la formule F1. [GDD Héros & compétences](../../design/gdd/heros-et-competences.md) · [Calcul du score](../../src/gameplay/player/hero_power.gd) · [Test de la bande](../../tests/unit/heroes/heroes_balance_test.gd)

La rotation de test additionne le combo continu et une compétence par recharge. Elle suppose notamment l’Emprise remplie au lancer du Fantassin, les deux touches de Brèche, toutes les pulsations et une détonation par lancer de Sévère, et un retour marqué réussi pour Demain-9. Les ultimes, les attaques de déplacement, le soin, le recul et les interruptions sont hors du calcul. L’Emprise du Fantassin réduit aussi la recharge en jeu de 0,3 s par marque, dans la limite de 2,4 s par lancer, ce que la rotation omet. Il faut mesurer le taux de réussite des touches et des retours avant de retoucher les dégâts de base. [Rotation du modèle](../../tests/balance/balance_model.gd) · [Emprise en jeu](../../src/gameplay/player/player.gd) · [Compétences des trois autres héros](../../src/gameplay/player/roster_kit.gd)

## Boss

Le test divise les PV par le DPS moyen du héros multiplié par 60 % de temps de frappe. Il prend le build à 10 min 30 s, 20 min 30 s et 26 min. La colonne de PV compatibles donne l’intersection des fenêtres de durée pour les quatre moyennes, calculée à partir des DPS affichés et arrondie. [GDD Boss scriptés, F1](../../design/gdd/boss-scriptes.md) · [Test des durées](../../tests/balance/boss_ttk_test.gd)

| Combat | PV actuels | Cible | Fantassin | Brèche | Sévère | Demain-9 | PV compatibles au temps de frappe fixé |
|---|---:|---:|---:|---:|---:|---:|---:|
| Premier boss | 11 500 | 60–90 s | 79 s | 69 s | 66 s | 70 s | ≈ 10 440–13 122 |
| Deuxième boss | 30 500 | 60–90 s | 80 s | 75 s | 67 s | 70 s | ≈ 27 288–34 344 |
| Grand Recycleur | 94 000 | 120–180 s | 167 s | 156 s | 128 s | 135 s | ≈ 87 984–101 196 |

En coop, les hypothèses de 60 % de frappe pour le héros visé et 80 % pour ses alliés donnent des durées de ×1,01 à ×1,03 par rapport au solo sur les équipes modélisées de deux à quatre héros différents (cible ×0,90 à ×1,10). À quatre joueurs moyens, une disponibilité de 70 % chez les trois alliés porte le rapport à ×1,12 avec les mêmes PV. En solo, le Fantassin à 937 DPS a besoin d’environ 56 % de frappe pour finir le Grand Recycleur en trois minutes. Le test calcule la durée à partir du DPS moyen. Il reste à mesurer la dispersion des durées par graine et les effets des transitions de phase, des invocations, du déséquilibre et du ciblage réel. [Test coop et déséquilibre](../../tests/balance/boss_ttk_test.gd) · [Ciblage et phases](../../src/gameplay/bosses/boss_base.gd) · [GDD Multijoueur PVE, B1–B7](../../design/gdd/multijoueur-pve.md)

**Calibrage retenu pour la mesure de départ.** Les PV 11 500 / 30 500 / 94 000 et les coefficients de PV et de déséquilibre coop à 1,35 respectent les cibles dans les hypothèses actuelles. Après toute modification des cartes, il faut recalculer les durées et vérifier la marge du Fantassin au final. Les données de parties devraient distinguer le premier et le deuxième boss de leur identité, puisque le Contremaître et la Mère-Crachat peuvent échanger leur ordre. [Données des vagues](../../assets/data/arena_waves.json) · [Données des boss](../../assets/data/bosses.json) · [Programme des boss](../../src/gameplay/waves/wave_manager.gd)

## Ennemis, vagues et XP

En Normal solo, le budget progresse de 12 à 46,5 entre les vagues 1 et 20. Le multiplicateur de PV monte à ×6,54 en vague 10 et ×15,94 en vague 20. Celui des dégâts atteint ×1,36 puis ×1,76. En vague 20, un Faucheur a donc environ 478 PV (2 391 en Élite), et un Tank environ 1 116 PV bruts, soit 1 562 PV effectifs face aux dégâts physiques après ses 40 points d’armure, avant le bouclier. Le GDD consigne la courbe actuelle en F1b. Sa table de réglage et son exemple CA-11 utilisent encore 0,12 de croissance linéaire et annoncent 66 PV pour un Faucheur en vague 11. Les données à 0,58 et leur terme quadratique donnent 219 PV, ou 1 095 en Élite. [GDD Vagues & apparitions](../../design/gdd/vagues-et-apparitions.md) · [Courbe des vagues](../../src/gameplay/waves/wave_composer.gd) · [Données des ennemis](../../assets/data/enemies.json)

| Vague | PV bruts composés | DPS utile estimé | Part des 65 s pour nettoyer |
|---|---:|---:|---:|
| 1 | 360 | 105 | 5 % |
| 5 | 1 288 | 171 | 12 % |
| 10 | 4 447 | 272 | 25 % |
| 15 | 7 368 | 372 | 31 % |
| 20 | 17 279 | 507 | 52 % |

Le test de nettoyage vérifie une cible de 15 à 60 % sur les vagues 10 à 20 avec le Fantassin, sans forge ni Faille, sur la graine 4242. Il applique 60 % de temps de frappe et 2,5 cibles par coup à chaque vague. Le niveau est estimé par `1 + arrondi(1,25 × vague)`, soit 26 en vague 20 contre 22 environ à 25 minutes dans le modèle de référence. Le test additionne les PV bruts, sans armure, bouclier ou effet des affixes. Une Faille ajoute 40 % de budget et 25 % de PV, soit ×1,75 de charge brute à composition identique. Ce calcul indique l’ampleur du cas à couvrir. Le chronomètre réel, le plafond d’ennemis et les apparitions par groupes peuvent changer l’accès aux cibles. [Test de nettoyage](../../tests/balance/boss_ttk_test.gd) · [Bouclier du Tank](../../src/gameplay/enemies/tank.gd) · [Données des Failles](../../assets/data/arena_waves.json)

| Niveau | Temps moyen estimé | Temps visé |
|---|---:|---:|
| 5 | 2,4 min | 2,4 min |
| 10 | 8,8 min | 8,3 min |
| 15 | 14,5 min | 15,3 min |
| 20 | 20,7 min | 22,7 min |

Les quatre temps sont dans la tolérance de ±15 %. Le modèle de puissance fixe ses montées de niveau à la table du GDD, indépendamment de ce test d’XP. Le test d’XP suppose chaque ennemi tué avec un retard de 20 s après une apparition uniformément répartie. Il ajoute ensuite des récompenses de boss à 10 et 20 minutes à un cumul qui contient déjà des gains de vague parfois datés plus tard, puis trie les points. À proximité d’un boss, le cumul ainsi trié peut décroître artificiellement. En jeu, un boss de mi-parcours arrive dès la fin de la pause après la vague 8 ou 16, ou à 10 ou 20 minutes si l’horloge y arrive d’abord. Une vague peut aussi se terminer avant 65 s. [Test d’XP](../../tests/balance/xp_pacing_test.gd) · [GDD XP et niveaux](../../design/gdd/xp-et-niveaux.md) · [Calendrier en jeu](../../src/gameplay/waves/wave_manager.gd)

**Mesures à ajouter pour recalibrer les vagues.** Calculer le cumul d’XP à partir des gains horodatés et triés, déclencher la récompense de boss à sa mort, puis utiliser cette chronologie pour mesurer les builds. Pour le nettoyage, reprendre les quatre héros sur les 40 graines du modèle de puissance et relever les médianes et P90 en vagues 10, 15 et 20, en distinguant vague normale, Faille et variantes spéciales. Relever le temps de frappe, les ennemis éliminés avant la fin et les dégâts reçus en jeu avant de modifier la croissance des PV ou le budget des vagues.

## Refonte jouable v87

Le catalogue initial contenait 38 cartes réservées à un héros. Le Sablier fêlé universel et les dégâts de compétence des Uniques utilisaient « lame » pour tous les kits. Le Sablier est retiré à la demande de Juan David, qui ne le choisissait jamais. Son gain dépendait d'une élimination et perdait sa valeur contre un boss seul. La carte d'armure rare à +10 doublonnait celle à +27. Le Cœur de fournaise donnait un bonus de détonation déjà disponible à la forge. Ces trois cartes sortent des offres. Les libellés génériques utilisent « compétence » et le texte des cartes précise les vrais effets, limites et prérequis.

### Revue du catalogue avant retouche

| Kit | Cartes existantes et décision |
| --- | --- |
| Fantassin, 9 | Boomerang jumeau et Lame de renfort restent cumulables. La carte Lame de renfort est limitée à quatre exemplaires nouveaux. Rallonge d’énergie (2 rangs) reste liée à la portée du combo et à sa lame visible. Emprise profonde et Tranche dévorante (2 rangs) récompensent les marques et le rappel. Tempête élargie et Tempête d’Emprise restent des variantes de volume et de gestion des marques. |
| Brèche, 8 | Bélier résonant (2 rangs) modifiait seulement le rayon. Chaque rang associe maintenant dégâts du Bélier et rayon de l’onde. Acier vivant, Blindage réactif (2 rangs), Parade parfaite (2 rangs) et Citadelle chargée gardent la chaîne garde → armure ou stock → riposte. |
| Sévère, 12 | Cœur de fournaise quitte les offres. Éclat d’obsidienne affiche son plafond commun avec la forge. Flammèches (2 rangs), Gerbe de tessons (2), Soufflet ardent (2), Chute ardente et Double couronne conservent leurs attaques respectives. Braise contenue (2 rangs) précise que les flammèches doivent être débloquées. Braise royale est un nom de passif dans les données. Il n'existe pas de mécanisme de passif autonome à amplifier. |
| Demain-9, 9 | Mesure d’avance (2 rangs) précise le plancher de recharge, Premier pas (2) distingue marquage et dégâts de base, Boucle temporelle (2) et Temps rendu (2) soutiennent le retour marqué. Trois temps garde son effet sur les échos du nouvel ultime et sa remise à zéro de l’Aller-retour. |

Les familles générales gardent des rôles distincts. Puissance et Cadence soutiennent la rotation. Canalisation et Recharge donnent deux axes aux compétences. Armure et Vitalité ont des valeurs différentes selon les rôles et alimentent les transformations. Les effets à déclenchement conservent la prise de risque, par exemple la Cape du Dernier Souffle et le Cœur de Réacteur Maudit. Le retrait s'est concentré sur les doublons et le légendaire signalé.

| Héros | Commun | Super rare | Légendaire |
| --- | --- | --- | --- |
| Fantassin | Pointe plongeante renforce la pointe et l'onde de l'Estoc plongeant. | Tranchant de retour renforce le retour du boomerang et le coup de rappel. | **Ressac d’acier** ajoute quatre lames qui convergent depuis l’extérieur. Une cible prend au plus une touche de Ressac et les lames s'arrêtent aux murs. |
| Brèche | Bélier de siège renforce la collision et l’onde. | Ligne de remparts allonge les attaques de remparts et élargit l’onde du Bélier. | **Citadelle inversée** attire les ennemis, puis lance la vague 0,4 s après. Les boss ignorent l’attraction. |
| Sévère | Éruption ardente renforce la frappe aérienne. | Fournaise royale ajoute une réplique de la Couronne et renforce la détonation de base du Sceau. | **Couronne des bûchers** laisse jusqu’à trois pièges aux points touchés. Ils explosent après 0,55 s et une cible ne prend qu’une touche de bûcher par lancer. |
| Demain-9 | Contrebas renforce le Piqué et son bonus de rebond. | Repli anticipé allonge la fenêtre de l'Aller-retour et rend une part du dash au retour marqué. | **Point zéro** fait exploser le point d’incantation après les échos. La puissance augmente avec le nombre de téléportations, quatre au plus. |

Chaque légendaire est limité à un exemplaire et à son héros, avec un budget de 8 points. Les effets des Uniques générés continuent d'être plafonnés à 3 points et leur budget total à 8. Les cartes de kit peuvent désormais apparaître dès le commun pour les quatre héros. Pour une offre sans carte de kit, le tirage tente une substitution de même rareté à 42 %, contre 30 % avant. Le poids des Uniques baisse de 1,5 à 1. Dans la distribution brute à Chance 0, les communs passent de 54,2 % à 50,5 %, les rares et super rares réunis de 37,4 % à 41,6 %, et les Uniques de 1,5 % à 1,0 %. Les poids d’épique et de légendaire restent 5 et 2. Les offres finales dépendent aussi du stock, du héros, de la Chance et des minima de récompense.

La première calibration du nouveau catalogue donnait 185 s au Fantassin sur le boss final et un DPS moyen de 786 pour Sévère à 20 minutes, à +18 % de la moyenne. La recharge de la Lame boomerang passe de 4 à 3,5 s, et celle du Sceau de braise de 4,8 à 5,5 s. Les PV des boss restent calibrés sur les plages du GDD. Les PV supplémentaires des ennemis après la vague 6 progressent un peu moins vite, de 0,02 à 0,017 par carré de vague au-delà du seuil. À la vague 20, la file de référence passe de 17 279 à 16 642 PV bruts et son nettoyage estimé de 52 % à 41 % de la vague. Ce dernier écart comprend aussi l’effet du nouveau catalogue et du Fantassin retouché. Le code d’XP est inchangé. Le test additionne désormais les gains dans l'ordre chronologique. Le modèle de Demain-9 applique le vrai plancher de recharge et ne compte les dégâts de l’aller qu’au deuxième rang de Premier pas.

| Héros | DPS moyen v86 → v87 à 20 min | Part de la moyenne v87 | Boss 1 / 2 / final, v87 |
| --- | ---: | ---: | ---: |
| Fantassin | 632 → 592 | 90 % | 79 / 84 / 174 s |
| Brèche | 669 → 700 | 106 % | 72 / 71 / 143 s |
| Sévère | 747 → 736 | 111 % | 70 / 68 / 133 s |
| Demain-9 | 713 → 612 | 93 % | 73 / 82 / 178 s |

La baisse modélisée de Demain-9 inclut la correction de calcul du simulateur. Aucun chiffre de dégâts de son kit de base n’a baissé. Les douze durées moyennes sont dans la cible. Le final de Demain-9 s’en approche à 178 s pour une limite de 180 s. Les simulations omettent les ultimes, les déplacements et la coordination entre joueurs. Ces chiffres ne valident donc pas à eux seuls la force réelle de chaque légendaire.

### Vérification des rôles ennemis v87

| Ennemi | Rôle et arrivée | PV de base → PV en vague 20 (Normal, hors Élite) | Dégâts de référence en vague 20 |
| --- | --- | ---: | ---: |
| Faucheur | Pression proche, vague 1 | 30 → 461 | 26,4 |
| Tireur | Projectile et espace à fermer, vague 2 | 20 → 307 | 17,6 |
| Pétard | Explosion à éviter, vague 4 | 12 → 184 | 52,8 |
| Tank | Armure et bouclier, vague 6 | 70 → 1 075 | 35,2 |

Ces dégâts appliquent la croissance de vague aux chiffres de référence du type. Les attaques spécifiques, affixes, résistances et difficultés les modifient. Le Tank à 40 d’armure atteint environ 1 504 PV physiques effectifs avant bouclier. À composition comparable, le poids brut d’une vague en Difficile ou en Cauchemar vaut environ 1,61× ou 2,50× celui de Normal (budget × PV). Les dégâts valent 1,20× ou 1,35× et les réapparitions passent de 2 en Normal à 1 ou 0. Les plages de nettoyage mesurées concernent Normal. En Tranche rapide, le Contremaître et la Mère-Crachat ont respectivement 6 000 et 5 500 PV. Les tests des trois paliers de la partie complète ne prédisent pas leur durée de combat dans ce mode.

Les [captures Forward+](2026-11-30-equilibrage/) montrent le composant d'offre et les variantes d’ultime lancées dans le hub. Les cas d’intégration vérifient les quatre variantes avec les vraies cartes du catalogue, et l’attraction d’un Faucheur par Brèche. L’apparence des nouveaux effets chez l’invité en coop et le ressenti d’une partie complète restent à vérifier. Les longues descriptions restent sur les cartes. Le texte flottant affiche le nom quand la première ligne est trop longue.

La suite Windows complète Godot 4.7.2 passe 2 155 cas sur 2 155, sans échec. Les attentes de PV du Faucheur en coop ont été alignées sur le coefficient v87 ; les lignes de la fiche Tab ont été ajoutées au catalogue de traduction. Les deux nouveaux effets d'annonce de Brèche et Sévère utilisent une lueur et une tache de braises sans anneau fissuré. Les captures de ces deux ultimes ont été reprises après la correction. Le test d'or solo Linux attend une régénération et une vérification sur Linux après ce changement volontaire de catalogue ; le job GitHub Actions de la PR n'a pas démarré à cause de la facturation du compte.
