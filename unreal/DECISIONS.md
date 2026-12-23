# Décisions de game design : version Unreal

Ce journal fait foi quand le code Godot et le GDD divergent, ou quand un portage pose une question de règle.
Il ne modifie ni le GDD, ni le code Godot.

**Règle par défaut** : Unreal reprend le comportement actuel de Godot (`main`), sauf bug évident.
**Bug évident** : le jeu contredit ses propres données, ce qu'il affiche à l'écran ou un choix écrit de Juan David, ou un coup visé au centre de l'écran passe à travers sa cible.
**Priorité** : choix de Juan David, puis ce journal, puis Godot, puis le GDD.
Juan David peut renverser n'importe quelle ligne : on barre l'ancienne et on ajoute la nouvelle, sans l'effacer.

État vérifié sur `claude/project-thread-4xk2a2-cloud`, commit `c84fbae5` (2026-12-22). Rien n'a été vu en jeu pour ce journal.

## 1. À appliquer dans le code

D-01, D-02, D-03, D-05 et D-07 sont codés (2026-12-22, PR 494), testés au cloud, **jamais compilés par MSVC ni vus en jeu**. D-06 est codé par le fil de l'interface (2026-12-23). Reste D-04.
La colonne « Où » décrit le code d'avant correction.

| N° | Correction | Où | Preuve attendue |
|---|---|---|---|
| D-01 | **Codé, sans test du directeur.** Éteindre le minuteur de phase en partie complète : `Spawned->bAllowPhaseTimer = false;` | `Private/Match/BSMatchDirector.cpp:882` (aujourd'hui `= Order.bFinal`) | Test : Contremaître final créé par `ABSMatchDirector`, `bAllowPhaseTimer` faux et armure active |
| D-02 | **Codé.** La Faille ouvre une offre « rare ou mieux », les autres récompenses restent épiques | Voir le détail en section 3 : la rareté se perd à quatre endroits | Tests : Faille = « rare », y compris après une relance et une offre retenue ; boss, autel et convoi = « épique » |
| D-03 | **Codé.** Les deux premiers croissants de Sévère touchent une cible droit devant : `CastControlLateral` 3,05 → 1,0 | `Public/Hero/Severe/BSSevereConfig.h:258` | Test : cible immobile dans l'axe, de 1 à 6,5 m, les deux croissants de base la touchent (2 sur 2) |
| D-04 | Porter Fissureur, Soigneur et Volant, puis les remettre dans le tirage des vagues | `Enemies/`, puis `BSWaveWorld.cpp:122` (`SpawnableTypes`, `ClassFor`), versions Élite comprises | Tests du tirage comparés à Godot, puis chaque ennemi vu en jeu |
| D-05 | **Codé.** Porter les contres adaptatifs du Contremaître, le seul boss qui en a | `BSBossBase.h:79` (noté « pas encore repris ») | Test : 12 esquives observées, une habitude au-dessus de 55 % change le poids de l'attaque-contre et le boss dit sa réplique |
| D-06 | **Codé.** Allumer les « Niveaux en réserve » : touche `open_offer` (C, Souris 4, LB) et repère à l'écran | `BSProgressionSubsystem`, `BSMatchDirector.cpp:384, 389, 926, 930`, HUD, entrées | Un niveau gagné en plein combat n'ouvre rien sans la touche, y compris après la mort d'un premier boss |
| D-07 | **Codé.** Demain-9 : gel et secousse sur le retour marqué, les appuis et les échos de l'ultime | `Hero/Demain9/` | Coups visibles et lisibles depuis la caméra de jeu, gel plafonné à 160 ms par seconde |

D-04 : fil « Porter les élites et vagues ». D-06 : fil de l'interface.

À vérifier au retour du PC : contre du Contremaître qui sort plus souvent après 12 esquives du même côté, sa réplique affichée tout de suite avec sa voix, minuteur éteint en partie complète, cartes de la Faille « rare ou mieux », croissants de Sévère à 1 m, secousse de l'ultime de Demain-9.

**D-05, limites** : seul le Contremaître a des contres. La partie courte garde un boss scripté pur. La mémoire des esquives n'est pas encore gardée quand on suspend une partie. Avec le seuil de 55 %, deux habitudes ne peuvent pas être actives ensemble (pareil dans Godot).
Écart voulu avec Godot : la voix du boss accompagne sa réplique, comme le GDD le demande.

## 2. Choix de Juan David (à ne pas rouvrir)

| N° | Choix | Date | État dans Unreal |
|---|---|---|---|
| J-01 | Brèche : ses remparts abîment les cubes du Recycleur. Un cube protège toujours ce qui est derrière lui | 22/12 | Codé (PR 477), jamais vu en jeu |
| J-02 | Contremaître en boss final : armure à paliers active, minuteur de phase éteint | 21/12 | Armure correcte. Minuteur rallumé par erreur en partie complète : D-01 |
| J-03 | Tireur dès la vague 2 dans la partie courte | 21/12 | Fait |
| J-04 | Contremaître : apparence laissée telle quelle | 21/12 | Fait |
| J-05 | Unreal est le moteur du jeu complet | 22/12 | Fait : le jeu s'ouvre sur l'accueil et la partie complète |
| J-06 | Sévère : un clic lance un croissant, nombre de croissants sans limite | 12/11 | Un clic, un croissant : fait. « Sans limite » : contredit par Godot depuis le 22/11, voir D-28 |
| J-07 | Enchantement « Renforcer un pouvoir » : 3 bonus de la famille, même force à toute rareté, 1 Sève et pas d'or | 14/12 | Règles dans `forge.json` ; écran à porter (fil du hub) |
| J-08 | Radôme au crépuscule doré | 14/12 | Fait (`time_of_day = dusk`). La version de nuit n'est plus une question ouverte |
| J-09 | PvP : on garde le Débordement, les Manches de la Faille viennent en plus | 20/12 | Voir D-27 |
| J-10 | Coop : chaque joueur voit ses propres dégâts | 12/2026 | À respecter par le fil réseau |
| J-11 | Aucun cercle plat ni éclair « en racine » au sol | 10/12 | S'applique à tous les effets et télégraphes |
| J-12 | Sol : « Je veux le sol qui correspond à cette image » : grandes dalles sombres, usées, fissurées, un peu humides | 21/12 | Remplace le « centre mat » de l'art-bible. L'image est dans le fil « Tester Unreal Engine face à Godot ». Reflets toujours plus faibles que les télégraphes |

## 3. Décisions prises ici

### Bugs évidents : Unreal s'écarte de Godot

**D-01. Minuteur de phase du Contremaître : éteint partout.**
Dans Godot il ne marche pas, car `boss_base.gd` lit `phase_timer` à la racine de `bosses.json`. Unreal lit la bonne clé, donc il s'allume en partie complète.
Raison : Juan David l'a voulu éteint (J-02). Couper dans le code plutôt que dans `bosses.json`, qui est partagé avec Godot.

**D-02. Offre de la Faille : rare ou mieux.**
Les données (`arena_waves.json > rift.reward_min_rarity`), le GDD Multijoueur PVE (22/11) et le texte affiché au joueur disent « rare ». Seul `wave_manager.gd > _on_rift_rewarded` ignore la valeur et ouvre une offre épique.
Raison : le jeu annonce une chose et en donne une autre, et l'équilibrage a été calculé avec « rare ».
Boss de mi-parcours, Autel et Convoi restent épiques, comme dans Godot. Lignes périmées des GDD : Événements aléatoires 135 et 154, Multijoueur PVE 161 (« offre épique »).
À coder ensemble, sinon une récompense change de rareté par erreur :
- `BSMatchEvents.cpp:724` : le Convoi passe une rareté vide ; lui passer « epique » ;
- `BSMatchDirector.cpp:1257` et `:384` : `HeldOffers` n'est qu'un compteur ; garder la rareté de chaque offre retenue ;
- `UBSProgressionSubsystem::OpenReward` et `FQueuedOffer` : porter la rareté ;
- `BSRunProgression.cpp:215, 287, 354` : la relance et la carte de remplacement repassent par « boss = épique » ; elles gardent la rareté de l'offre.
Le reste du traitement d'une récompense (priorité, relances, malchance) ne change pas.

**D-03. Croissants de Sévère : ils touchent ce qu'on vise.**
Mesure sur le vrai code du kit Unreal, cible immobile dans l'axe : entre 2,5 et 4,5 m, **aucun** croissant ne touche, sur 24 départs différents à chaque distance. La courbe s'ouvre trop et passe à côté. Avec un écart de 1,0 m au lieu de 3,05 m, les deux croissants touchent de 1 à 6,5 m, et les 34 tests de Sévère restent verts.
Raison : rater un ennemi au centre du viseur, à distance de combat, est un bug de lisibilité. Godot a le même défaut. L'équilibrage compte d'ailleurs tous les croissants comme touchés.
Contrepartie : la courbe est plus serrée et balaie moins les côtés. À juger en jeu ; la valeur se règle seule. `CastControlLateralPerRank` (0,3) et `CastSpreadPerRank` (0,45) ne changent pas : à partir du 5e croissant, l'éventail s'élargit exprès et vise les côtés.
Le finisher garde sa règle : il ne touche une cible seule qu'à partir de 5,5 m environ. C'est sa distance idéale, donc la part de maîtrise du héros.

**D-07. Demain-9 frappe aussi.**
Dans Godot, l'écho du combo a déjà son gel (50 ms) et le départ de l'ultime sa secousse : on n'y touche pas.
Il manque le retour marqué, les appuis et les échos de l'ultime. Le GDD Feedback (R-F2) a déjà corrigé le même oubli pour Sévère et Brèche.
Gel et secousse de `feedback.json` : retour marqué = `heavy` ; appuis et échos de l'ultime = petite secousse `projectile`, sans gel ; dernier appui réellement porté = `ultimate`. Le budget de gel (160 ms par seconde) se garde ainsi pour le coup final.
Une cible morte est sautée (`TickUltimateTravel`) : si le dernier appui prévu n'a pas lieu, le palier `ultimate` va au dernier écho. `BSDemain9Config.cpp:200` ne charge pas encore ces paliers. Présentation seule, aucun dégât ne change.

**D-08. Souffles du combo de Demain-9 : joués.** Le son `demain_swing` existe dans les données, mais Godot ne le lance jamais. Déjà fait.

**D-09. Étourdissement pendant l'Élan de Demain-9 : la ruée s'arrête.** Le GDD Contrôleur dit « étourdi : aucune action ». Godot la laisse finir. Déjà fait.

**D-10. Carte de kit déjà possédée : elle ne promet plus l'Éveil.** Godot l'annonce à tort. Déjà fait.

**D-11. Annonce des Orbites de l'Astrarique : la vraie largeur du danger.** Unreal montre ±1,2 m, là où Godot dessine ±0,25 m. Règle générale : un télégraphe montre toujours la zone qui blesse, ni plus, ni moins. Vaut aussi pour le Recycleur. Déjà fait.

### Contenu de Godot à reprendre

**D-04. Fissureur, Soigneur et Volant font partie du jeu.** Godot les tire à partir des vagues 5, 7 et 8, avec scènes et scripts complets. Unreal les a retirés du tirage faute de portage. Tant qu'ils ne sont pas portés, ils restent hors du tirage : pas d'ennemi de remplacement.

**D-05. Boss adaptatifs : à porter.** `bosses.json > adaptive.enabled` vaut `true` dans Godot. Seuls les poids des attaques changent, jamais les dégâts. Reprendre aussi ce qui le rend lisible et juste : la réplique du boss, le profil figé à chaque phase, l'oubli (180 s) et les esquives comptées par joueur en coop.

**D-06. Niveaux en réserve : allumés, comme dans Godot.** Les cartes ne coupent plus la mêlée. Rester éteint tant que la touche et le repère manquent, sinon les cartes sont introuvables.
- `bHoldLevelOffers` sert aujourd'hui à deux choses. Séparer le réglage du joueur et la retenue pendant la chute d'un boss, que le directeur remet à faux.
- Comme Godot : les récompenses (boss, Faille, Autel, Convoi) attendent aussi dans la réserve, la mort du héros l'ouvre, et l'option `offer_reserve` peut la couper.

### Boss : on suit Godot, sauf D-12

- **D-12. Armure à paliers : Contremaître final seulement.** Elle vient de J-02 ; dans Godot, elle est inactive pour la même raison que le minuteur. Ni le Recycleur ni la Mère-Crachat n'ont ce bloc dans les données. Le Recycleur a déjà beaucoup de PV.
- **D-13. Boss final au hasard : Contremaître ou Mère-Crachat.** Le Recycleur reste le final nommé du mode `complete` (20 vagues). Son absence de `final_boss_pool` est voulue.
- **D-14. Astrarique : pas dans les parties normales.** Il reste dans la Cour des Astres morts, l'Entraînement et le choix explicite. Avec 850 PV, il n'est pas calibré pour finir une partie.
- **D-15. Gorgée de la Mère-Crachat : nombre d'orbes arrondi au supérieur** (4 flaques = 2 orbes, de 1 à 4). Le GDD dit « 1 par tranche de 3 » ; les deux donnent 2 orbes pour 6 flaques.
- **D-16. Ondes de la Fonte du Recycleur : pas de type « feu ».** Godot ne le donne qu'aux broyeurs du bord. Les effets restent orange.
- **D-17. Durée des entrées : `intro_time` de chaque boss.** La durée imposée par la partie courte ne vaut que pour la porte du Contremaître et ne coupe jamais une apparition.

### Héros, objets et combat : on suit Godot

- **D-18. Pas de mémoire d'entrée pour la compétence et l'ultime.** Le GDD (F7) la limite au saut et au dash ; Godot l'ajoute au clic. À revoir seulement si une touche paraît perdue en jeu.
- **D-19. Aller-retour de Demain-9 : plancher de recharge de 1,4 s gardé.** Il annule souvent la remise du retour marqué, et c'est voulu : sans lui, la boucle est infinie (audit du 05/12).
- **D-20. Coup entièrement absorbé par un bouclier : c'est un coup reçu.** Son et éclair joués, garde de Brèche remplie. La jauge d'ultime ne compte que les dégâts passés. Côté code, tester `bLanded`, jamais `Taken > 0`.
- **D-21. Gant de Surcharge : la percée et l'Estoc ne le chargent pas, le Bélier oui.**
- **D-22. Caméra : elle ne se fige pas pendant l'arrêt sur image.** Choix du 04/12, plus récent que l'ADR-0005.
- **D-28. Croissants de Sévère : 8 au plus (2 de base et 6 en bonus), comme Godot aujourd'hui. Exception provisoire à J-06.** Le choix du 12/11 disait « sans limite ». Le plafond date du 22/11, avec les freins de puissance du GDD Multijoueur PVE (Q1, option A), qui ne nomme pas les croissants. À confirmer par Juan David à son retour. Pour l'enlever : `stats.json:188`, `forge.json:106` et `BSHeroCommonTest.cpp:247` ; les deux JSON changent aussi Godot.

### Interface de partie (fil « Porter le reste de l'interface vers Unreal », 2026-12-23)

- **D-29. Réserve d'offres : tout s'ouvre d'affilée.** C, Souris 4 ou LB ouvre la première offre, les suivantes s'enchaînent. La mort du héros l'ouvre aussi. Le pilote automatique n'a pas de touche : ses cartes s'ouvrent seules.
- **D-30. Relance : R au clavier, Y à la manette. Fiche du héros : Tab ou Vue, tenue.**
- **D-31. Une carte montre le gain réel, une seule fois.** Quand chaque bonus chiffré du texte a sa ligne « avant → après », les phrases qui ne font que l'annoncer se taisent : « +30 % » à côté d'un gain réel de 27 % avait l'air faux. Un effet spécial garde toujours son texte.
- **D-32. En combat, la rangée d'objets portés s'efface.** Elle revient 4 s à chaque gain et reste affichée au calme. La fiche montre tout, à tout moment. Godot l'affiche en permanence.
- **D-33. Vie des héros et des coéquipiers : vert au-dessus de 60 %, ivoire au milieu, rouge sous 30 %** (seuils de `hud.json`), sur le HUD, la pause et la fiche.

### Partie, son et PvP

- **D-23. Équilibrage : aucune valeur ne change sans vraie partie.** Le pilote automatique gagne en étant remis en vie 31 à 37 fois, donc ses victoires ne prouvent rien. Les PV ennemis ne baissent pas : Juan David trouve le jeu trop facile.
- **D-24. Chrono arrêté à la mort du boss final.**
- **D-25. Son : on suit le code Godot, pas le GDD** (volume ±1 dB ; à la limite globale, on coupe la voix la moins importante, puis la plus ancienne, jamais une priorité 1).
- **D-26. Convoi : solo seulement**, avec les règles du 03/12. En coop, il n'apparaît pas.
- **D-27. PvP : on ne porte que ce qui est dans `main`.** Les Manches de la Faille (PR 455) attendent : Juan David a refusé cette version et la refonte n'est pas validée. La Cape de fumée (PR 452) attend sa fusion.

## 4. Poser une question

Écrire au fil « Trancher le game design de la version Unreal » : ce que fait Godot (fichier et fonction), ce que dit le GDD, ce qui bloque.
En attendant la réponse, coder le comportement de Godot. Pas de carte de décision à Juan David pour une question de règle.

## 5. Reste du héros (caméra, visée, commandes, mises en scène)

Tranché le 2026-12-23 par le fil « Finir le héros vers Unreal ». Code dans `Hero/Control/`.

- **H-01. Un ennemi collé se vise aussi.** Godot repasse sur l'axe de la caméra sous 2 m : la frappe part alors à côté d'un ennemi au contact. Unreal vise le milieu du corps touché jusqu'à 0,5 m ; la limite de 2 m ne vaut plus que pour le décor.
- **H-02. Le rayon de visée part à la hauteur du héros**, pas de l'objectif : un ennemi entre la caméra et son dos ne retourne plus la visée. Un corps qui recouvre déjà ce départ (ennemi collé sur le côté) est ignoré, comme dans Godot : sinon la visée partirait de travers. Un allié, un mort ou une orbe ennemie ne la dévie pas ; les œufs et les cubes des boss se visent, comme dans Godot.
- **H-03. Aimant de mêlée : celui des kits, réservé à la frappe.** Il n'est pas ajouté à la visée générale : une compétence lancée après un coup part vers le viseur.
- **H-04. L'arrivée se passe avec l'attaque ou le dash**, comme Godot. Un appui trop tôt est oublié : le clic du menu ne passe pas l'arrivée.
- **H-05. Après une mort, le joueur retrouve la hauteur de son regard**, en douceur, sans jamais lutter contre sa souris ; la direction, elle, reste celle choisie par la partie (vers le boss ou le centre). Le plan de mort du volant laissait la caméra plongeante.
- **H-06. Poses calculées en direct**, pas de clip cuit : mêmes données, et le fondu part toujours de la pose affichée.
- **H-07. Cape du Fantassin : simulation prête, endormie.** Le modèle en jeu n'a pas d'os de cape, dans Godot non plus. Seul le bras tenu sous la cape agit.
- **H-08. Bots : le motif de Godot, sans rien de plus.** C'est un outil d'essai ; l'équilibrage ne s'y mesure pas.
- **H-09. Coup de lentille de l'ultime (`screen_punch`)** : pas dans ce lot, il revient au fil des effets AAA avec les autres effets d'écran.
- **H-10. Touche gardée enfoncée pendant un menu (H39)** : elle ne compte plus à la reprise, il faut la relâcher puis la presser. Vaut pour toutes les actions du héros.

## 6. PvP Débordement

Tranché le 2026-12-23 par le fil « Porter la fin du PvP vers Unreal ». Code dans `PvP/`. Les règles et les chiffres sont ceux de Godot ; seuls les points ci-dessous s'en écartent ou restent provisoires.

- **V-01. Le duel tourne contre des bots, salon et partie dans la même carte.** Adresse : `L_Fonderie?game=/Script/BestSlayer.BSPvpGameMode`. Le jeu en ligne revient au fil réseau.
- **V-02. Cartes en réserve, jamais de pause.** C ou LB les ouvre, la mort aussi. Les cartes propres au PvP de Godot ne sont pas reprises : ce sont celles du solo.
- **V-03. Mini-boss envoyé : un Tank Élite plus grand.** Il attend le vrai Fissureur dans cette vague.
- **V-04. Un monstre ne voit que les héros de sa moitié**, le boss commun les voit tous. Une Brèche ouverte ne laisse passer que les héros.
- **V-05. Coup de héros sur héros : dégâts jugés par le directeur**, puis subis par le kit de la victime (esquive, garde et armure restent les siennes). Le bonus « coup après une esquive » ne compte pas en duel : le paquet de dégâts ne le dit pas.
- **V-06. Fin de partie publiée « Pause », jamais « Victoire » ni « Défaite ».** Sinon la musique et l'écran de fin du solo s'ouvriraient. Accueil, pause et fin automatiques du solo sont éteints pendant le PvP, puis rendus.
- **V-07. Échap ouvre « Quitter la partie ? » sans arrêter le jeu.** Quitter donne la victoire à l'équipe adverse.
- **V-08. Une touche prise par un menu du PvP n'arrive pas au héros** : A ne fait pas sauter en confirmant un envoi.
- **V-09. « Rejouer » garde les mêmes quatre héros**, bots tirés au sort compris, avec une nouvelle graine. « Salon » rend les choix d'origine.
- **V-10. Pas d'or dans la barre de vie et les envois** (l'or est aux récompenses) ; il ne sert qu'aux meilleures valeurs de l'écran de fin.
- **V-11. Bot encore tiré au sort : silhouette** faite avec la matière du héros, noircie, liseré à la couleur de son équipe. Révélé au lancement.
- **V-12. Fanal : la flèche du modèle `prp_fanal.glb` est posée au sol** dans le fichier (visible aussi dans Godot). Unreal la remet en haut de la tour ; le fichier est à corriger.
- **V-13. XP partagée à 15 m sans regarder l'équipe**, comme la progression du solo. Le mur sépare les moitiés : l'effet est limité à la Brèche ouverte.
