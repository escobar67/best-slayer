# Décisions de game design : version Unreal

Ce journal fait foi quand le code Godot et le GDD divergent, ou quand un portage pose une question de règle.
Il ne modifie ni le GDD, ni le code Godot.

**Règle par défaut** : Unreal reprend le comportement actuel de Godot (`main`), sauf bug évident.
**Bug évident** : le jeu contredit ses propres données, ce qu'il affiche à l'écran ou un choix écrit de Juan David, ou un coup visé au centre de l'écran passe à travers sa cible.
**Priorité** : choix de Juan David, puis ce journal, puis Godot, puis le GDD.
Juan David peut renverser n'importe quelle ligne : on barre l'ancienne et on ajoute la nouvelle, sans l'effacer.

État vérifié sur `claude/project-thread-4xk2a2-cloud`, commit `c84fbae5` (2026-12-22). Rien n'a été vu en jeu pour ce journal.

## 1. À appliquer dans le code

D-01, D-02, D-03, D-05 et D-07 sont codés (2026-12-22, PR 494), testés au cloud, **jamais compilés par MSVC ni vus en jeu**. D-06 est codé par le fil de l'interface (2026-12-23). D-04 est codé (2026-12-23, fil des élites et vagues) : les sept ennemis sont dans le tirage.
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
- ~~**D-13. Boss final au hasard : Contremaître ou Mère-Crachat.** Le Recycleur reste le final nommé du mode `complete` (20 vagues). Son absence de `final_boss_pool` est voulue.~~ Remplacée par Q-25.
- ~~**D-14. Astrarique : pas dans les parties normales.** Il reste dans la Cour des Astres morts, l'Entraînement et le choix explicite. Avec 850 PV, il n'est pas calibré pour finir une partie.~~ Remplacée par Q-25.
- **D-15. Gorgée de la Mère-Crachat : nombre d'orbes arrondi au supérieur** (4 flaques = 2 orbes, de 1 à 4). Le GDD dit « 1 par tranche de 3 » ; les deux donnent 2 orbes pour 6 flaques.
- **D-16. Ondes de la Fonte du Recycleur : pas de type « feu ».** Godot ne le donne qu'aux broyeurs du bord. Les effets restent orange.
- **D-17. Durée des entrées : `intro_time` de chaque boss.** La durée imposée par la partie courte ne vaut que pour la porte du Contremaître et ne coupe jamais une apparition. Complétée par Q-26 : entrée plus courte pour un boss déjà vu.

### Héros, objets et combat : on suit Godot

- ~~**D-18. Pas de mémoire d'entrée pour la compétence et l'ultime.** Le GDD (F7) la limite au saut et au dash ; Godot l'ajoute au clic. À revoir seulement si une touche paraît perdue en jeu.~~ Remplacée par Q-03.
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
- ~~**D-33. Vie des héros et des coéquipiers : vert au-dessus de 60 %, ivoire au milieu, rouge sous 30 %** (seuils de `hud.json`), sur le HUD, la pause et la fiche.~~ Remplacée par Q-44.
- **D-34. Pause d'une longue partie : une liste à parcourir.** Tant que tous les effets tiennent en clair, rien ne change ; sinon objets, augments, transformations et mutateurs deviennent des cases nommées, et l'effet entier de la case choisie s'écrit dessous (souris, molette, clavier, manette). Godot coupe la liste.
- **D-35. La pause écrit les stats comme la fiche du héros** : mêmes libellés, mêmes valeurs, prises au même endroit. Les pourcentages de Godot (« +24 % ») disparaissent de la pause.
- **D-36. Réaffectation des touches : une page de deux colonnes, sans défilement**, clavier et manette côte à côte. Avant un échange, l'écran dit ce que chaque action recevra (« Saut prendra E. Ultime prendra J. ») ; « Remplacer » au lieu d'« Échanger » quand une action y perd sa touche, et sa case passe au rouge. Tab ou Y rend sa touche d'origine à une seule case (absent de Godot).
- **D-37. L'adresse publique reste masquée** à la porte comme au salon, sauf si le joueur demande « Afficher ». La copier ou la coller ne la montre pas. Un joueur qui diffuse son écran ne la donne pas à tout le monde. Les adresses privées restent en clair. Godot affiche tout.
- **D-38. Adresse à la manette : un pavé à l'écran** (chiffres, point, deux-points). Godot demandait un clavier.
- **D-39. Quitter un salon à plusieurs, ou la partie pendant une coupure, demande confirmation.** Seul dans son salon, on part sans question.
- **D-40. En ligne, seuls les modes joués à plusieurs sont proposés** : partie complète et tranche. Le même héros peut servir à plusieurs joueurs, comme dans Godot.
- **D-41. Signal de coop : une cible près d'une autre ne cache jamais sa marque.** Les marques et leurs légendes s'empilent, puis se décalent. Un boss dont la tête sort de l'image garde sa marque au bord, sans pastille.
- **D-42. Une case de touche peut rester vide** : Retour arrière au clavier, X à la manette. Elle passe au rouge si l'action en avait une au départ.
- **D-43. Vider la touche d'attaque, de saut, de dash ou de déplacement demande confirmation**, sauf si une autre touche fait encore l'action. Les autres se vident d'un appui.
- **D-44. En ligne, la pause ne suspend rien** et le dit. « Suspendre », « abandonner » et le hub disparaissent ; « Quitter la partie » et « Quitter le jeu » préviennent le réseau. L'hôte confirme, car son départ finit la partie de l'équipe.
- **D-45. Fin de session en pleine partie** : la raison s'affiche 1,6 s, puis l'accueil s'ouvre sur la porte de la coop. Sur l'écran de fin, le bilan reste lisible et la raison attend à l'accueil.
- **D-46. L'hôte peut retirer un joueur du salon**, après confirmation. L'adresse ne change pas : le joueur peut revenir. Pas de liste noire.
- **D-47. Le nom en ligne est facultatif**, 24 caractères au plus. Sans nom : J1 à J4.
- **D-48. Un ennemi montré par plusieurs joueurs garde une seule marque**, avec tous les noms, et un seul cadre dont les coins se partagent leurs couleurs. Rien ne se pose sur la barre de boss, une annonce ou le viseur ; les marques glissent de 15 px par image au plus.
- **D-49. En solo, l'étal du marchand s'ouvre en écran, partie en pause**, avec la touche Interagir, comme dans Godot. À plusieurs, rien ne s'arrête : l'étal reste dans le HUD. Après un achat, 0,35 s sans nouvel achat possible : un double appui ne paie pas l'article suivant.
- **D-50. Le temps restant de la vague s'affiche sous la ligne de vague** (devant l'horloge quand une barre de boss prend sa place), sauf entre deux vagues et à la dernière, qui ne finit pas à l'horloge. Une vague spéciale ou de Faille est nommée jusqu'à sa fin.
- **D-51. Les crédits citent Unreal, plus Godot.** Les deux mentions d'Epic sont dans le code (`BSMenuCatalog.cpp`), en anglais et mot pour mot ; `assets/ui/credits.json` reste celui de Godot. Les trois licences de polices se lisent en entier.
- **D-52. Un fichier de données abîmé ne ferme plus l'accueil** : il est nommé en haut à droite. Le contrôle se fait une fois par lancement.
- **D-53. « Signaler un bug » n'ouvre qu'une adresse https** ; sans adresse, le bouton n'existe pas, à l'accueil comme en pause.
- **D-54. L'usage de chaque ressource reste écrit sur la fiche.** Quand la colonne du héros est pleine, les mutateurs, puis les transformations, passent sous la défense. La liste « Sans bonus » de la défense cède ensuite sa place ; l'usage ne se tait, l'or d'abord, que si tout est plein.
- **D-55. Une barre d'ennemi qui couvre le héros s'efface à 10 %**, valeurs de `feedback.json > hero_readability.bars`. Une porte signalée au bord de l'écran remonte au-dessus des objets ramassés.

### Partie, son et PvP

- **D-23. ~~Équilibrage : aucune valeur ne change sans vraie partie.~~ (remplacé par Q-01)** Le pilote automatique gagne en étant remis en vie 31 à 37 fois, donc ses victoires ne prouvent rien. Les PV ennemis ne baissent pas : Juan David trouve le jeu trop facile.
- **D-24. Chrono arrêté à la mort du boss final.**
- **D-25. Son : on suit le code Godot, pas le GDD** (volume ±1 dB ; à la limite globale, on coupe la voix la moins importante, puis la plus ancienne, jamais une priorité 1).
- **D-26. Convoi : solo seulement**, avec les règles du 03/12. En coop, il n'apparaît pas.
- **D-27. PvP : on ne porte que ce qui est dans `main`.** Les Manches de la Faille (PR 455) attendent : Juan David a refusé cette version et la refonte n'est pas validée. La Cape de fumée (PR 452) attend sa fusion.
- **D-36. Jauge de déséquilibre des boss : l'étiquette du coup passe devant l'énumération du Fantassin.** Comme dans Godot, `bosses.json > stagger > tag_gains` compte pour Brèche, Sévère et Demain-9, et un orbe renvoyé vaut `gain_reflect`. Rien ne change pour les coups du Fantassin.

### Cour des Astres Morts et observatoire (fil de l'arène)

- **A-01. Observatoire : une entrée de l'accueil, pas une arène de partie.** Comme dans Godot (`main_menu.gd`, « Cour des Astres Morts »), elle ouvre l'observatoire et l'Astrarique, sans vagues, par le mode Entraînement. Écart voulu avec Godot, qui la garde aussi une fois exporté : elle est absente de la version publiée, car c'est un duel d'essai sans vagues ni récompenses. `-BSMap=astres_morts` marche toujours. (Corrigé le 24/12 : la première version disait à tort que Godot ne le proposait pas.)
- **A-02. Ordre des arènes : Cour, Cour de jour, Radôme, Fonderie.** La Cour est l'arène par défaut de Godot.
- **A-03. Points de porte de l'observatoire : les huit points intérieurs.** Ceux du bord tombent dans ses murs, plus proches.
- **A-04. Pas de dalle gravée là où le relief couvre un point de porte.** Le point reste valable.
- **A-05. Le socle peut tomber sur l'axe Est pour certaines graines, comme dans Godot** : les boss avancent tout droit et peuvent donc croiser un socle.
- **A-06. Décor enrichi par rapport à Godot** : galeries voûtées, portail et couloir de forge, statues, flèches, châteaux du vide,
  anneaux de l'observatoire qui tournent lentement. Aucune collision ajoutée : ce qui bloque reste celui de Godot.
- **A-07. Observatoire ramené du mauve au gris-bleu** (lune, ambiante, brume, nébuleuse) : le violet est réservé à la Faille.
- **A-08. Murs à l'ombre éclaircis par un appoint sans ombre ni reflet** (nuit et jour) et des lueurs froides au fond des galeries la nuit. Le ciel seul blanchissait le sol mouillé.
- **A-09. Désaturation progressive du décor au fil de la partie (1 à 0,72 en 25 minutes) : portée le 30/12, voir Q-103.**
- **A-10. Distance de sortie du boss donnée par l'arène** (`FBSArenaStage::BossExitM`) ; à défaut, `presentation.json > exit_m`.
- **A-11. Porte de forge à l'échelle 1, pas 0,76.** Les gestes de l'arrivée (coups, battants, éclats) sont réglés à cette taille dans `Presentation/`.
  La galerie s'y adapte : le plancher haut s'arrête de part et d'autre du portail, la voûte passe sous un caisson.
- **A-12. Halo du ciel de nuit du côté de l'astre qui éclaire** (sud-est) : ombres et ciel concordent, et la vraie lune s'y voit. Le croissant du nord est une pièce de l'astrolabe, éclairée plus faiblement.
- **A-13. Soleil de la Cour de jour à 48° au lieu de 32°** : ombres plus courtes, combat plus lisible. Le point noir du profil de jour est foncé pour cette carte seulement.
- **A-14. Bord des bassins ondulé et margelle disjointe : à l'œil seulement.** La collision reste celle de Godot, à 5 cm près. L'eau est peinte, elle ne ralentit personne.
- **A-15. Étoffes sans ombre portée** : elles bougent, et forceraient le recalcul des ombres de toute la galerie à chaque image.
- **A-16. Décor en maillage procédural (environ 600 000 triangles, sans Nanite).** À convertir en Static Mesh Nanite dans l'éditeur, bloc par bloc, sauf « Relief » qui suit la graine. Attend le PC, avec la mesure du temps d'image.
  À faire AVANT tout réglage de lumière : sans carte de surface Lumen, ce décor ne rebondit pas la lumière comme dans l'aperçu.
- **A-17. Le boss suit le sol en sortant de la forge.** Sur la Cour, sa sortie fait 15,7 m au lieu de 7,5 : 7 pas au lieu de 4, même foulée, cadence plus vive (7,2 m/s en moyenne au lieu de 5,3, 9,1 au plus vif), 0,6 s de plus.
  La Fonderie ne change pas.
  Il combat au pied de la terrasse (x = 23,6 m), plus sur ses marches.
  Ce qui est posé sur sa sortie est retiré (voir A-22).
- **A-18. Reflet de l'astre à 20 %.** Entier, il blanchissait le sol face au sud, à contre-jour.
- **A-19. Galerie sud : ombre portée par un toit bas et un mur invisibles.** L'intérieur reste à l'ombre, la cour n'est assombrie que sur 3 m.
- **A-20. Anneaux de l'astrolabe sans ombre portée** : ils tournent, et leur ombre tombe dans le vide.
- **A-21. Ambiante de jour réchauffée** : le ciel bleu peignait toute la pierre à l'ombre. Des lueurs chaudes sous les voûtes tiennent lieu de rebond.
- **A-22. Sortie du boss toujours libre, place de combat toujours à 23,6 m.** Socle, fût, estrade ou bassin tiré sur son passage (2,55 m de rayon) est retiré : 9 parties sur 200, le reste du relief est celui de Godot.
- **A-23. Ciel, brume et pierre de la Cour de jour ramenés du mauve au gris**, comme l'observatoire (A-07) : le violet est réservé à la Faille.
- **A-24. Astrolabe descendu** (6,5 m au lieu de 15 dans la Cour, 6,5 m au lieu de 12 et 4 m plus loin à l'observatoire) : le croissant se voit depuis la caméra de jeu.
- **A-25. Dessus des obstacles bas éclaircis**, surtout la nuit : on les distingue du sol en se battant.
- **A-26. Braseros et astrolabe presque sans reflet sur le sol mouillé** : une tache orange ou cyan au sol se lirait comme une attaque.
- **A-27. Filets des dalles de porte en bronze gris**, plus en doré : l'or est réservé aux récompenses.
- **A-28. Socles de l'observatoire au dessus sombre et sans rayons** : clairs et rayonnants, ils passaient pour une zone de danger.
- **A-29. Eau des bassins où l'on voit le fond** : on y marche, ils ne doivent pas ressembler à des trous mortels.
- **A-30. La « Nuit Néon » assombrit aussi le ciel de la Cour** et ses lumières d'appoint (`BSMatchNight`, repérés par étiquette).
- **A-31. Un grand repère par côté de la Cour** : rosace à l'ouest, astronome colossal au sud, astrolabe au nord, porte de forge à l'est. Tentures propres à chaque façade : festons à l'ouest, bannières au sud, les deux à l'est. Décor seul, aucune collision.
- **A-32. Braseros sans ombre portée**, comme Godot (`brazier_shadows` dans `arena_render_cour.json`).
- ~~**A-33. Contre-lumière des personnages à 7 lux la nuit** dans la Cour et l'observatoire (2 en commun, 12 à la Fonderie, dont le sol est plus noir) ; de jour, valeur commune. À juger en jeu.~~ Remplacée par Q-53.
- **A-34. Sol de jour : grandes plages usées et coulées de pluie**, dont le bord suit les dalles. Jamais de tache ronde, qui passerait pour une zone de danger.

### Hub et forge

- **HF-1. La forge s'ouvre avec F, en préparation et entre deux vagues, jamais en combat.** Une carte, un pacte ou une porte à portée garde la touche. Pas de réouverture par la même pression.
- **HF-2. L'enchantement suit Godot** (coûts, tirages, refus) ; l'écran suit la maquette « fer forgé » v3 validée par Juan David.
- **HF-3. Au hub, on incarne le dernier héros joué.** Le vestiaire change le personnage sur place, sans recharger. Godot faisait de même au vestiaire.
- **HF-4. Le mannequin est en paille** (bois dans Godot) : c'est la cible, elle doit se détacher des poteaux. L'onde d'entraînement ne sert que pour Brèche, part seulement atelier ouvert, montre sa portée (éclats rouges, corps à corps) et ne coûte aucun PV.
- **HF-6. Au hub, l'ultime est toujours prêt** : jauge pleine dès l'arrivée, après un échange de héros et dès qu'il est parti, comme Godot.
- **HF-7. Un pacte refusé garde la touche d'interaction** : devant l'autel, F dit pourquoi le pacte est refusé et n'ouvre pas la forge. La phrase de l'onglet Objets dit « même force pour toutes les raretés » : c'est la règle codée, le texte de Godot (`fr.po`) promettait le contraire.
- **HF-8. Natte de paille sous le mannequin** au lieu du tapis rouge : le rouge reste au corps à corps, l'onde d'exercice s'y lit.
- **HF-9. Des cartes gardées en réserve n'empêchent pas de forger** ; seul l'écran des cartes affiché bloque (comme Godot).
- **HF-10. La touche Interagir du joueur ferme la forge avant tout raccourci de menu**, sauf flèches, Entrée, Échap et leurs pareils à la manette.
- **HF-11. L'atelier se range seul 5 s après le dernier objectif** ; le guide propose aussi « Arrêter l'entraînement ». Ses consignes citent les touches réglées.
- **HF-12. Allée de six vasques et filets de bronze** du départ à la Porte, qui s'ouvre sur une nuit étoilée : la cour vide manquait d'un axe.
- **HF-13. Le panneau « Maîtrise » de Godot est dans la stèle des Records** (onglet Progression) : objectifs en cours du profil, titre porté et son bouton, trois derniers déblocages. L'onglet Statistiques garde les totaux et le tableau par héros ; ses défaites ne comptent pas les abandons, affichés à part.
- **HF-14. Prix hors de portée écrits en rouille sur la ligne** (icône et montant manquant), pour ne plus ouvrir chaque fiche.
- **HF-15. Feux du hub vivants** : langues et braises redessinées à chaque image, foyer de forge près de l'établi. ~~Pas de crépitement : aucun son de feu dans le jeu.~~ (remplacé par les feux sonores des lieux, `audio_cues.json > audio_overlay > places`)
- **HF-16. Le hub joue l'ambiance de la Cour des Astres**, quelle que soit l'arène chargée dessous.
- **HF-17. Le hub a sa propre nuit** (lune, ciel étoilé, brume, exposition), posée par `ABSHubNight` d'après `hub.gd` : celle de la carte chargée dessous est éteinte. Valeurs dans `BSHubNightLook.h`.
- **HF-18. Rien ne se vend si rien ne change** : une ligne fermée (arme au rang maximal, mutation trop tôt) montre un cadenas et la raison, sans prix ; un renfort sans effet est refusé. Godot l'encaissait : écart voulu.
- **HF-19. L'Établi reste la porte des réglages**, comme Godot, mais son étiquette le dit : « Image, son, touches, confort ». Le foyer à côté est un décor.
- **HF-20. Interagir referme une station du hub**, sauf la Porte (la touche y confirmerait un départ). Le temps du hub s'arrête sous un panneau.
- **HF-21. Au vestiaire, le nouveau héros fait son arrivée** (celle du début de partie) au lieu d'apparaître d'un coup.
- **HF-22. Confort : avec « flashs réduits », la forge et le mannequin s'éclairent moins fort** et jamais plus de deux fois et demie par seconde.
- **HF-23. L'état de la forge suit la partie suspendue** : rangs, mutations, renforts et propositions reviennent, rien n'est repayé ni retiré au sort.
- **HF-24. Bannières et auvent du hub en drap bleu ardoise** au lieu du rouge : le rouge ne dit plus que le corps à corps, l'onde d'exercice comprise.
- **HF-25. La forge se referme seule dès qu'elle n'est plus permise** (vague lancée, héros à terre, partie finie). En coop, la vague attend celui qui forge (N-40).
- **HF-26. Étiquettes du hub** : seule la station à portée affiche son nom et sa touche ; les autres se taisent de près et se croisent sans se chevaucher, en fondu. Atelier ouvert, plus rien ne passe devant le mannequin, mais toute station rejointe garde son nom et sa touche.
- **HF-27. Forge à plusieurs** : chaque joueur a sa forge et son or, l'hôte juge et encaisse. Branchement en ligne et attente de la vague : voir N-40.
- **HF-28. La forge encaisse avant de monter le rang** : un refus de paiement ne donne jamais rien, et un achat refusé après paiement serait remboursé et signalé. La forge du Débordement encaisse par la même caisse. La console `bs.Forge` n'existe pas dans la version livrée.
- **HF-29. Chaque bonus d'objet a son icône** ; « dégâts » (lame à l'étoile), « cadence » (trois coups d'affilée) et « vitesse » (grève ailée) sont modelées pour lui, « recharge » est le cadran qui se remplit, les deux « critiques » partagent un œil : anneau entier et violet (plus fréquents), anneau qui éclate en feu (plus forts), et tous les textes prennent l'apostrophe typographique à l'affichage.
- **HF-30. Vingt meubles modelés pour le hub** (`unreal/tools/blender/hub_props.py`), faits pour être vus à deux mètres. Les anciens volumes simples restent le repli si un modèle manque. Nanite est demandé à l'import pour tous, sauf le mannequin (sa surcouche d'éclair).
- **HF-31. Flammes du hub peintes** : planches animées dressées face à la caméra, au lieu de 4 500 triangles recalculés à chaque image. Brasier et bougie ont leurs propres planches (`unreal/tools/hub_flames.py`), qui bouclent sans saut. Leur matière couvre ce qu'elle cache (`M_AaaFlipFire`) : seulement additif, le feu virait au rose devant une dalle claire. Chaque feu et chaque bouquet de bougies a son composant : le moteur les trie par distance. Le brasier est calculé (`hub_flames.py`) : chaque point remonte un courant d'air chaud jusqu'au lit de braises, d'où des langues qui s'étirent, se fourchent et se détachent, en boucle exacte. Sa lumière reste mesurée et presque sans bleu : trop forte, l'écran la décolore en saumon. Les étincelles ont leur planche (`hub_ember`), en points fins, et une gerbe plus basse sous la hotte. Les lampes ont la teinte d'une bougie, plus claire : l'acier et le bois gardent leur couleur. Les lampes perdent un tiers de leur force : la nuit reste une nuit.
- **HF-32. Le mannequin s'éclaire à l'impact** par une lampe brève posée du côté frappé, et par une surcouche légère (trop forte, elle voilait le métal) ; la lampe touche aussi la natte et le héros. « Flashs réduits » divise les deux par plus de trois. La paille vole du côté frappé.
- **HF-33. Trois lampes à ombres dans le hub** (forge, vestiaire, entraînement), pas une de plus ; les autres n'en portent pas.
- **HF-34. Décor du hub en maillage importé** (`unreal/tools/hub_decor.py`), tiré du même plan C++. Un test échoue si le plan change sans que le maillage soit refait ; le jeu revient alors au décor procédural.
- **HF-35. Vitrine de la forge** : l'épée est celle que le Fantassin porte vraiment, dans sa source fine. Le croissant de Sévère garde son arc et ses braises, taillé en éclat d'obsidienne : celui du jeu compte 126 triangles. Dette notée le 2026-12-24 : en combat, Sévère porte désormais une version allégée de l'éclat de la vitrine (R80, `unreal/tools/blender/hero_weapons.py severe` : la lame lisse en 2 556 triangles, ses enlèvements et sa lave cuits depuis la fine ; mêmes nœuds, axe, place et longueur de 0,56 m, plus cambrée comme la vitrine : 0,27 m de large, 9 cm d'épaisseur, sans collision). Brèche suit (R83 à R85) : son Rempart en coque avait été refusé ; il est repris en blocs de grès sculptés sur le contour de la vitrine (`rempart_profile.py`), creusé côté héros pour qu'il se lise en C de dos à la caméra du jeu (recouvrement du contour 0,86, validé par le contrôle avant texture), deux arcades percées dans l'axe de cette caméra (une pièce gauche et une droite distinctes), doublure de fer foncé presque neutre à traverses, gemme taillée, grès accordé à la tenue crème. Dans la vitrine, le Rempart de Brèche est l'image du concept v2 validé, détourée et mise en relief (`forge_weapon_breche.py`) : agrandi, le modèle Tripo avait l'air d'un masque triste, et une reconstruction pierre par pierre perdait l'objet (U48). Le coup de marteau pose une chaleur orange par-dessus l'arme, sans la teinter (une lame bleue virait au vert, réservé aux tirs).
- **HF-36. Braises peintes sur leur forme** (`unreal/tools/blender/hub_embers.py`) : charbons, lit et bûches du foyer et des vasques portent leurs propres cartes de couleur, de relief et de chaleur.
  La chaleur naît dessous et dans les gerçures ; presque pas de bleu dans la rampe, sinon l'image vire au saumon. Remplace la lueur découpée face par face (R78).
- **HF-37. Près du mannequin, la station où l'on va garde son nom** : il monte au-dessus du mannequin et de son nom, en douceur, au lieu de se cacher ou de couvrir la cible (U109, complète HF-26).
  Une station hors du cadre ne compte plus comme la plus proche : elle faisait taire celle que l'on regarde. Pendant l'atelier, rien ne passe devant la cible.
- **HF-38. Emplacements sans texture déclarés** : `bare_slots` dans `models.json` dit lesquels sont voulus (le décor, dont le jeu pose les matières). Tout autre est signalé par `setup_materials.py`,
  et refusé avant le PC par `check_models.py`, comme une lueur sans texture d'émission : le maître la rendrait noire (R77, R79).
- **HF-39. Tour du hub au retour du PC** (`ABSHubTour`, `-BSHubTour`, lancé par `matin.ps1 -Retour`) : onze vues, celles de `hub_preview.py`, plus le départ sans ombres.
  La différence entre les deux départs donne le coût des trois lampes. Images et temps dans `hub/` des preuves.
  Il attend les shaders avant de mesurer, garde la fenêtre 1920 × 1080 de sa ligne de commande et note taille et qualité : sans cela, deux jours ne se comparent pas.
- **HF-5. Historique : 20 parties gardées, 5 affichées**, avec « Copier » et « Rejouer » la graine.

### Sauvegarde, réglages et touches

Base : `src/core` de Godot. Le fichier `profile.json` garde le même format et la même somme de contrôle. Écarts voulus :

- **S-01. Deux jeux ouverts : le second ne touche pas au profil tant que le premier est ouvert**, puis il le relit et y ajoute ses parties. (Les options n'ont pas de verrou : le dernier qui écrit gagne.) Dans Godot, il efface le repère de partie du premier et peut lui prendre sa partie suspendue. Bug évident.
- **S-02. Coupure pendant une écriture : le fichier `.tmp` complet est repris.** Godot perdait la dernière sauvegarde.
- **S-03. Une partie suspendue ne se rejoue pas deux fois.** Si son fichier ne peut pas être supprimé, la reprise est refusée. Une partie déjà comptée ne l'est pas une seconde fois après un plantage.
- **S-04. Partie suspendue de Godot : jamais reprise dans Unreal.** Le hasard et le contenu diffèrent. Le profil Godot, lui, est repris une fois, au premier lancement, sans être modifié. Les réglages Godot ne le sont pas.
- **S-05. Échange de touches : chaque action touchée reçoit l'ancienne touche si elle est libre.** Si une action y perd sa seule touche, l'écran le dit avant de confirmer. Godot pouvait laisser deux actions sur la même touche.
- **S-06. Touches gardées par position.** Sur un clavier AZERTY, avancer reste sous le même doigt et s'affiche Z.
- **S-07. Échap, F11 et Menu (manette) ne se remappent pas** ; les menus gardent des touches fixes. Le bouton B reste un second dash tant qu'aucune action ne le prend.
- **S-08. Réglages Godot non repris** : style de rendu, MSAA, style d'interface. Ils n'ont pas de sens dans Unreal.
- **S-09. Quitter une partie en cours compte un abandon ; fermer le jeu ou planter aussi.** Un boss final déjà vaincu compte une victoire, même si on quitte pendant sa chute.
- **S-10. ~~Seules les parties complètes comptent dans le profil.~~** (remplacé par Q-34) La partie courte compte aussi : gains et statistiques. Son temps ne bat jamais celui d'une partie complète, chaque longueur tient son propre record. Ni le hub, ni le pilote automatique ne comptent.
- **S-11. Une partie compte dès sa préparation**, comme dans Godot : la quitter avant la première vague est un abandon.
- **S-12. Fichier tenu par un autre programme : jamais réécrit.** Le jeu réessaie 0,15 s, ouvre la copie de secours en lecture seule et le dit, puis reprend le vrai fichier dès qu'il est libre. Godot le prenait pour un fichier abîmé.
- **S-13. Mise à jour qui ajoute une action : les touches choisies ne bougent pas.** La nouvelle action prend la touche libérée, sinon aucune.
- **S-14. À la manette, l'attaque du hub passe de X à RT**, et les stations s'ouvrent avec le bouton « Interagir » (X). Un seul jeu de touches partout.
- **S-15. Une victoire ne revient jamais en défaite.** Sauvegarde refusée (fichier tenu, disque plein) : le jeu réessaie chaque minute hors combat, avant la partie suivante et à la fermeture, puis reprend au lancement la copie en attente, ou le résultat noté dans le marqueur de partie. Godot comptait un abandon.
- **S-16. Jeu resté figé (veille) pendant qu'un autre jouait : il n'écrase plus rien.** Ses propres parties et choix s'ajoutent au profil de l'autre, et l'autre ne compte pas sa partie figée comme un abandon. Godot écrasait la partie de l'autre.
- **S-17. Options en cinq onglets** : « Confort » regroupe HUD, daltonisme, cinématiques, animations et flashs. Seuls les réglages qui agissent ont une ligne.
- **S-18. Profil Godot illisible au premier lancement : repris plus tard**, tant qu'aucune partie n'a été jouée sous Unreal.
- **S-19. Profil et secours tous abîmés : la copie d'attente, si elle est bonne, est reprise** avant de créer un profil neuf.
- **S-20. Chiffres du haut sur un AZERTY : la touche marquée « 1 & » vaut 1** à l'étal et pour les cartes, sans Maj.
- **S-21. Suspendre : en solo, entre deux vagues, comme Godot.** « Suspendre et quitter » reste visible pendant un combat, avec « Disponible à la fin de la vague ». Une partie suspendue ne sert qu'une fois ; en lancer une neuve la compte comme un abandon, après confirmation. Le refus dit sa raison (vague, boss, K.O., carte à choisir). La partie quitte le disque au premier pas de la reprise : un échec, un plantage ou une sortie pendant le chargement ne la perd pas.
- **S-22. Ce qu'une reprise ne rend pas**, comme Godot : série d'éliminations en cours, portail ou Faille acceptée mais pas finie, étal du marchand. Les cartes en attente se rouvrent 1,2 s après la reprise.
- **S-23. Reprise ratée au chargement : la partie est rendue**, pas perdue. Godot la détruisait dès l'ouverture.
- **S-24. Stick partiellement remappé : les sens restés sur le stick gardent leur progressivité** (marche lente, visée fine). Dans Godot aussi, chaque sens est lu à part.
- **S-25. La molette ne sert pas aux actions qui se tiennent** (se déplacer, tourner la caméra, fiche, relance). Un échange qui l'y mettrait laisse la case vide et le dit.
- **S-26. Viseur, arrêt sur image et taille des chiffres ont leur ligne et leur effet**, comme Godot. Le viseur existe dans la partie complète et à l'Entraînement, pas dans la partie courte, amenée à disparaître.
- **S-27. Trois réglages de Godot abandonnés sous Unreal**, gardés dans le fichier mais sans ligne. *Échelle d'interface* : « Taille du HUD » suffit, les menus suivent la hauteur de l'écran. *Plafond de dégâts* : essai de comparaison, éteint par défaut. ~~*Langue* : tous les textes d'Unreal sont en français ; la ligne reviendra avec la traduction.~~ (remplacé par Q-52)
- **S-28. Les parties jouées sous Unreal avant la sauvegarde ne sont pas reprises.** L'ancien compteur ne gardait ni mode, ni héros, ni date : l'importer aurait faussé records et maîtrise. Le profil Godot, lui, est repris en entier.
- **S-29. L'écran de fin montre la maîtrise gagnée** (points, objectifs, rang, déblocages) après une partie complète. La partie courte et l'Entraînement ne comptent pas.
- **S-30. Une partie suspendue d'une ancienne version ne compte pas comme un abandon.** L'accueil la montre grisée et dit pourquoi ; la partie suivante l'efface sans confirmation. Godot la comptait comme une défaite. Un fichier abîmé reste un abandon, annoncé lui aussi avant tout appui.
- **S-31. Suspendre avec un événement ou un portail ouvert demande confirmation** et nomme ce qui aura disparu (S-22). Godot ne disait rien.
- **S-32. La forge entre dans la partie suspendue par `UBSProfileSubsystem::OnRunSuspending` et `OnRunResuming`** : le directeur ne dépend pas du dossier Hub/. À brancher par la PR 492.
- **S-33. Souris deux fois plus rapide que Godot à 100 %** : 0,005 rad par point au lieu de 0,0025 (`presentation.json > camera.mouse_rad_per_px`). Juan David l'a jugée beaucoup trop lente sur PC le 2026-12-30. Valeur choisie sur ce ressenti, pas mesurée, à juger en jeu. Options > Sensibilité souris va de 10 à 300 % (0,0005 à 0,015) ; un réglage déjà enregistré garde son pourcentage, donc double aussi. Godot ne change pas.
- **S-34. Les réglages d'image agissent aussi dans le Play de l'éditeur**, où Juan David joue. Avant, luminosité, qualité, finesse et limite d'images n'y changeaient rien. L'éditeur retrouve son image à l'arrêt du Play. La fenêtre reste la sienne : ces lignes y sont grisées et le disent. La mesure du PC n'y part que sur demande.
- **S-35. Dans le Play, Échap ouvre le menu et Maj+Échap arrête le Play** (`Config/DefaultEditorKeyBindings.ini`). Unreal coupait la partie sur Échap. Un raccourci déjà choisi dans l'éditeur passe devant.
- **S-36. Six onglets d'options : Jeu, Écran, Graphismes, Audio, Confort, Commandes.** Souris et luminosité sont sur les deux premiers. La luminosité se règle sur les silhouettes de quatre ennemis, tirées de leurs modèles : la deuxième se devine, la première reste invisible. Elle n'agit que sur la 3D. En partie, la plaque se range à gauche et le voile s'allège sur Écran et Graphismes pour juger le jeu à côté. « Valeurs par défaut » ne touche que l'onglet ouvert, jamais la langue.
- **S-37. Flou de mouvement et netteté : coupés au départ**, au choix du joueur. « Moins d'animation » coupe toujours le flou. Le son se tait en arrière-plan sauf choix contraire.

### Décor de la Fonderie (visuel, aucune règle de jeu changée)

- **F-01. Sol : grandes dalles irrégulières sombres, fissurées, satinées, flaques rares vers les bords (J-12).** Le centre reste sombre, mais n'est plus mat. Les reflets restent sous les télégraphes.
- **F-02. Machines sans collision propre, toutes derrière le muret.** Les tours d'angle, socles et îlots gardent les collisions de Godot. Un test vérifie que rien ne dépasse à hauteur d'homme.
- **F-03. Deux machines voisines ne sont jamais du même modèle** ; quatre familles (presse, chaudière, cuves, machine à volant), et des pièces uniques pour casser le rythme : engrenages géants, voûte effondrée, herses, haut-fourneau, porte du boss.
- **F-04. Lampes des arcades ambre pâle, jamais de barre blanche** : l'ambre franc de Godot jaunissait toutes les voûtes et l'orange doit rester au feu. Chaque lumière a une source visible.
- **F-08. Un feu ne brûle jamais devant une chaudière** (cuves ou presse à la place) et des bannières gris-bleu marquent la porte du boss : aucune couleur réservée sur les toiles.
- **F-09. Reflets directs de la lune presque coupés, à 4 %** (`moon_specular_scale`) : le satiné vient du ciel et des feux, et chaque dalle a son dévers et son poli, donc les reflets se cassent d'une dalle à l'autre : pleins et uniformes, ils blanchissaient le sol satiné à contre-jour et noyaient ennemis et télégraphes.
- **F-10. Une lampe sur quatre environ est morte** (voûtes effondrées et une machine par côté) et les feux n'ont pas la même taille : le rythme des arcades se casse. L'appoint froid évite le noir.
- **F-11. L'appoint froid de la cour porte ombre**, contre le mur qui cache la lune : sans lui, ni ombre ni jambes lisibles au pied du mur. ~~La contre-lumière des personnages passe de 2 à 9 lux à la Fonderie seulement (`arena_render.json > character_fill_lux`) ; les autres arènes gardent la valeur commune.~~ (remplacé par Q-53)
- **F-13. Lune à l'est (75°) dans Unreal, au lieu de 35° dans Godot** (`moon_yaw_deg`) : les ombres tombent de côté et ancrent héros et ennemis quand la caméra regarde le nord ou le sud. Ciel peint, lumière et contre-lumière suivent. Hauteur de la lune inchangée (50°).
- **F-14. Pierre des murs assombrie d'un quart et patinée** (coulures, mousse) : sous la lune, les arcs clairs attiraient l'œil avant les ennemis.
- **F-15. Trois feux de forge sur huit couvent sous leurs braises** (sud, est, ouest) : les vasques du jeu restent à leur place, sans flamme ni lumière. Un brasero devant chaque machine faisait vitrine. Haut-fourneau et porte gardent les leurs.
- **F-16. Gueule du haut-fourneau agrandie d'un tiers et évents de braise sur la cuve** : pièce maîtresse visible depuis le centre. Collisions et données du jeu inchangées.
- **F-17. Un repère par côté, collé au mur** : cheminée du four au nord, deux cheminées à l'est, tours aux fenêtres éclairées au sud, nef effondrée à l'ouest. Les quatre côtés se ressemblaient.
- **F-18. Porte du boss : un soleil de fer en deux moitiés sur les battants**, fendu par la lueur de la forge, sous un pignon à engrenage. Les moitiés bougent avec les battants. Lueur sourde, sous les télégraphes. Modèle et animation du jeu inchangés.
- **F-19. Le mur ouest est crevé sur deux travées** (nef en ruine visible derrière) et une grue dépasse du mur est : on devine où l'on regarde sans voir le ciel. Le muret et ses collisions restent entiers.
- **F-24. Deux verrières gothiques crevées ferment deux arcades du mur sud**, sans machine ni feu : troisième repère à hauteur d'arche, et fond calme derrière les ennemis. Un appoint de 5 lux dans le sens de la lune (`character_key_lux`), réservé aux personnages, les détache quand la caméra regarde l'ouest ; la brèche est en pierre plus sombre qu'eux.
- **F-25. En Débordement, la porte du boss est éteinte** : la teinte calmée de `decor_tame` prime, et sans décor modélisé l'ancien garde ses lumières. Le sol a son propre modèle (V-66).
- **F-26. Le héros commence 9 m au sud, face à la porte de forge**, comme dans Godot (R66). Le Débordement garde ses départs d'équipe.
- **F-27. Huit dalles gravées marquent les points de porte du bord** (`arena_waves.json > gate_slabs`, R67) : pierre à peine plus claire que le sol, incrustations de bronze, moins de 10 cm, sans collision. Seulement avec le décor modélisé. Quatre grilles du sol déplacées pour ne pas être recouvertes.
- **F-28. Repère de l'est : une poche de coulée géante**, basculée vers la cour devant le pilier du milieu, à plus de 5,5 m du sol, sans collision. Ses fentes sont ambre fixe : ni le rouge du corps à corps, ni la braise animée de la porte du boss.
- **F-29. Repère du sud : une grande roue de fonte brisée** de neuf mètres, dépassant de la crête devant le pilier du milieu, sur un chevalet de fer à plus de 4,4 m du sol, sans collision. Elle est arrêtée et froide : le nord a le feu, l'est la poche de coulée, l'ouest la brèche, le sud une silhouette sur le ciel. Deux appoints de plus, sans reflet.
- **F-30. Nuages à ventres sombres et bords clairs** (`fonderie_look.py > SKY`) : bruit en bourrelets, octaves tournées, assombrissement par l'épaisseur. Toujours couvert et désaturé, comme `arena_fonderie.json > sky`.
- **F-20. Deux jeux de valeurs de lumière** : l'objet `kit` d'`arena_render.json` ne vaut que si le décor modélisé est importé. Sinon l'ancien décor garde ses réglages d'avant. Une matière manquante est une erreur, dite par `matin.ps1`.
- **F-21. Feux et porte plus ambre que dans Godot** (`fire_color`, `door_color`) : ils viraient la pierre au saumon et le seuil au rouge, couleur du corps à corps. Tubes des arcades ambrés jusqu'au cœur.
- **F-22. Coût du sol : pas touché avant une mesure sur le PC.** La formule est écrite dans trois nœuds ; la fusionner ou cuire les fissures sans profileur serait un pari. Seuil : 60 images/s avec une vague sur la RTX 4060.
- **F-23. Étalonnage laissé neutre exprès** (`grade_curve` 0) : ciel et matières portent déjà la palette, une seconde courbe la doublerait.
- **F-12. Brume de profondeur peinte dans les matières du château** (au-delà de 31 m) : remparts, château et ciel font trois plans, sans épaissir le brouillard de la cour.
- **F-05. Ciel peint (lune voilée, nuages, lueur basse, château) sur un dôme**, sans atmosphère ni nuages volumétriques du moteur : rendu fixe, moins cher et réglable.
- **F-06. Les noirs se débouchent par le ciel et un appoint froid**, pas par une exposition plus forte : l'orange reste réservé au feu.
- **F-07. Sonde de navigation : héros, effets et décor sans collision ne percent plus la navigation**, le héros est garé hors de la cour pendant le contrôle des trajets. Cause probable des 13 trajets refusés, à confirmer sur le PC.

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
- ~~**H-07. Cape du Fantassin : simulation prête, endormie.** Le modèle en jeu n'a pas d'os de cape, dans Godot non plus. Seul le bras tenu sous la cape agit.~~ Remplacée par Q-14.
- **H-08. Bots : le motif de Godot, sans rien de plus.** C'est un outil d'essai ; l'équilibrage ne s'y mesure pas.
- **H-09. Coup de lentille de l'ultime (`screen_punch`)** : pas dans ce lot, il revient au fil des effets AAA avec les autres effets d'écran.
- **H-10. Touche gardée enfoncée pendant un menu (H39)** : elle ne compte plus à la reprise, il faut la relâcher puis la presser. Vaut pour toutes les actions du héros.

## 6. Tutoriel et Entraînement

Décidé par le fil « Porter le tutoriel et l'entraînement » (2026-12-23), codé dans `Tutorial/`, jamais vu en jeu.

- **T-01. Une action que le héros n'a pas est retirée de la liste**, au lieu de la bloquer. Depuis que le Fantassin a sa compétence et son ultime, les quatre héros ont la liste complète.
- **T-02. Protection : des classes de héros protégées, pas un réglage de dégâts.** `damage_taken_mult` a un plancher de 0,25, donc un réglage à 0 laisse passer un quart des dégâts. Le coup est annulé à sa réception. Les récompenses d'une esquive parfaite ne se déclenchent donc pas sous protection.
- **T-03. Ultime toujours plein** dans le tutoriel, et à l'Entraînement quand « Invincible » est allumé. C'est la jauge du kit qui est remplie, sans toucher aux données.
- **T-04. Un repère montre où aller** (mannequin, autel, Faille), au bord de l'écran quand la cible est hors champ. Il n'existe pas dans Godot, où l'on cherche la station.
- **T-05. Les dix crans de la liste prennent la couleur de ce que l'action apprend** : rouge pour la zone à esquiver, or pour la carte, violet pour la Faille, acier pour les gestes du héros.
- **T-06. Le nom d'un mannequin n'apparaît que lorsqu'on le frappe**, avec le dernier coup et les dégâts par seconde.
- **T-07. Changer de héros au vestiaire recommence la liste**, parce que les gestes changent.
- **T-08. Manette : X pour interagir, Vue pour ouvrir le panneau d'Entraînement.** Godot n'a pas de touche de manette pour ce panneau.
- **T-09. Le panneau d'Entraînement tient le héros, le monde continue** (`LocalInput.hold` dans Godot). F1 ou Vue le referme, et Ctrl 1 à 4 appellent un boss même panneau ouvert.
- **T-10. Entraînement absent des versions publiées** (Shipping) : l'adresse y ramène à l'accueil. Il reste dans les paquets de développement, pour que les testeurs l'aient ; Godot le réserve à l'éditeur.
- **T-11. Une enclume et un brasero marquent la station de forge.** Dans Godot, la station n'a qu'un nom.
- **T-12. L'Entraînement a ses propres alertes de danger** (bords rouges du côté du coup, vie basse, flèches vers ce qui menace hors de l'image, carte du boss, bandes de cinéma) : `ABSMatchHud` ne dessine rien sans directeur de partie. Valeurs lues dans `feedback.json > boss_show`, teintes adaptées au mode daltonien.
- **T-13. La barre de vie du boss attend que sa carte de nom s'efface**, sinon le nom s'affiche deux fois.
- **T-14. Retirer ou remplacer un boss** le fait disparaître dans les éclats de la Faille, sans butin ni mise en scène de mort.
- **T-15. Renforts de boss à l'Entraînement** : annoncés au sol 0,9 s, jamais à moins de 5 m du héros.
- **T-16. L'ultime du tutoriel remonte en 1,6 s** au lieu d'être plein d'un coup : la jauge se voit se remplir et le signal « prêt » veut dire quelque chose. Précise T-03.
- **T-17. L'Entraînement publie ses moments à la musique** (préparation, boss) mais jamais une fin de partie : rien n'est enregistré. `bs.Menu.Auto` est mis à 0 le temps de lancer cette carte, sinon l'accueil s'ouvre par-dessus.
- **T-18. L'étape de la Faille se valide à la fermeture de son panneau.** Dans Godot, « Entraînement réussi ! » s'affiche derrière le texte et passe inaperçu.
- **T-19. À terre, le héros revient dos au boss, à 9 m au moins.**
- **T-20. Taille et opacité du HUD suivent les options**, mais l'opacité n'efface pas les alertes (coup reçu, reproche de la zone rouge, réussite).
- **T-21. Quelques textes restent dans le code** (« À terre… », « Terrain vidé », sous-titre du vestiaire, « Mannequin », « Autre héros », « Rester ici ») : `assets/i18n/fr.po` est hors du périmètre de ce fil. À y ajouter quand Unreal chargera une autre langue.
- **T-22. Ce qui est caché attend.** La réussite d'une carte ou d'une Faille se valide quand son panneau est fermé ; un niveau demandé à terre est donné à la relance ; le HUD s'efface pendant l'entrée du boss, sauf panneau ouvert.
- **T-23. Le rouge de danger est celui des options de couleurs** partout (zone, cran, bandeau « TOUCHÉ », vie basse, barre du boss).
- **T-24. Le tutoriel a un écran de fin** (absent de Godot) : portrait, actions apprises, « Retour à l'accueil », « Autre héros », « Rester ici ». Il vient après la bannière et n'écoute pas la première demi-seconde et vise « Rester ici » d'abord.
- **T-25. Les consignes et l'interaction suivent les touches réglées par le joueur** (`BSTutorialKeys`, `UBSInputBinder`), dans sa disposition ; F1, Ctrl 1 à 4 et Échap restent fixes. Action laissée sans touche : « à régler » ; l'interaction garde F (X à la manette), sinon l'autel et la Faille seraient hors d'atteinte.
- **T-26. Les cartes de niveau passent avant le panneau d'Entraînement**, qui se retire. Sans la matière des zones, la zone rouge du tutoriel est montrée par une lumière et le journal le dit.
- **T-27. À l'Entraînement, la dépouille d'un boss suit sa mise en scène** (dissolution après 8 à 10 s) au lieu de s'enfoncer à 4,4 s. Un nouveau boss la retire aussitôt, sans choc ni secousse.
- **T-28. Le troisième coup lancé vers un mannequin à moins de 8 m finit l'étape « combo »**, qu'il touche ou non, pour les quatre héros, une fois « Frapper un mannequin » validé. Dos tourné, il ne compte pas. Le finisher de Sévère s'écarte et rate la cible de près (portée gardée, D-03) : l'étape restait bloquée, et la zone rouge derrière elle.
- **T-29. La leçon des cartes suit le réglage « niveaux en réserve »** : touche à presser (C, LB ou celle du joueur) s'il est allumé, pause s'il est éteint.
- **T-30. Quelques textes propres à Unreal** (`BSTutorial::Phrase`) : « Tutoriel · héros », « Tutoriel terminé ! », récompense de la Faille, « dégâts/s · 5 s ». `fr.po`, commun avec Godot, ne change pas.
- **T-31. Les épaves du Recycleur restent toute la séance d'entraînement** (T12), comme dans Godot, aux mêmes places à chaque séance (graine fixe, comme les cartes). Le renvoyer les fait retomber autour de lui, comme à sa mort. Si un boss est appelé avant la fin de cette retombée, elles reprennent d'un coup leurs places de départ : elles ne tombent pas sur lui. Un héros pris dans une épave qu'on pose est décalé à côté.
- **T-32. À l'Entraînement, rien n'est posé à moins de 4 m du bord** : un boss, à 18,5 m du centre au plus en Fonderie, 16 m au Radôme, 23 m dans la Cour ; un héros relancé, 18,5, 24,5 et 23 m. Le Contremaître, lui, arrive par sa porte.
- **T-33. Un coup qui touche plusieurs mannequins du tutoriel porte partout le même nom** d'enchaînement (T13).

## 7. Effets visuels (`Vfx/BSAaa*`)

Tranché du 2026-12-22 au 2026-12-23 par le fil « Finir les effets AAA restants ».

- **FX-01. Images fantômes du dash : éteintes.** Juan David les a retirées de Godot le 14/12. Rien n'est porté, pas même en réserve.
- **FX-02. Aucun anneau dessiné.** Les anneaux des planches Godot deviennent une déformation de l'air, sans trait ni aplat au sol.
- **FX-03. Occultation : le héros se voit à travers l'obstacle, le décor ne se perce pas.** Godot faisait les deux ; percer le décor clignotait dans la foule.
- ~~**FX-04. Lumière clé et liseré du héros : portés mais éteints**, comme dans les données Godot. Seules les lames et les gemmes éclairent.~~ Remplacée par Q-53.
- **FX-05. Zone de danger : la limite est exacte, tout ce qui déborde est de la lumière.** Bord rongé, jamais un trait parfait. Une zone annulée s'efface sans éclat : l'éclat veut dire « le coup est parti ».
- **FX-06. Les objets quittent les couleurs de danger.** Turquoise pour l'onde du héros, acier pour la lame, fer mat pour la garde, ivoire pour le soin. Le second souffle n'est plus doré : l'or reste aux récompenses.
- **FX-07. États vitaux du héros : toujours montrés** (garde brisée, garde prête, second souffle), même quand la foule d'effets allège le reste.
- **FX-08. Coups et morts : chair, métal ou pierre, et quatre poids.** Remplace la même gerbe pour tous. Un coup élémentaire garde la couleur de son élément.
- **FX-09. Coup paré : la parade seule**, sans effet de blessure.
- **FX-10. Mode photosensible : aucun battement au-dessus de 1,5 par seconde**, et pas d'éclat plein écran.
- **FX-11. Vagues de la presse et du Bélier : les gravats restent entre les secteurs**, parce que la bande y frappe encore.
- **FX-12. Sons de boss : jamais doublés.** L'animateur joue déjà ceux des attaques ; ce lot n'ajoute que le crochet, la vapeur, la scie, la ferraille et la bouche du laser.
- **FX-13. Brume de chaleur autour du laser : pas dessinée.** Elle troublait la limite de la zone qui touche.
- **FX-14. Foule : deux effets d'objet complets à la fois, six visibles.** Au-delà, l'effet est réduit puis retiré. Les états vitaux passent toujours.
- **FX-15. Tour complet de lame : un arc de 190° en tout, presque la moitié du tour reste ouverte, jamais un anneau fermé.** Le mouvement se lit et le sol reste libre.
- **FX-16. Dégâts qui durent : un éclat au plus toutes les 0,22 s par ennemi.** Sinon la gerbe devient continue.
- **FX-17. L'éclat d'une zone tombe au début du coup.** Pour le laser, le couloir reste ensuite allumé tant qu'il touche.
- **FX-18. Coulées du fourneau : une nappe de lave continue**, croûte sombre et veines vives, au lieu de rochers alignés.
- **FX-19. Atterrissage de la Mère-Crachat : un seul choc, un seul son.** Le disque commun donne le choc, ce lot n'ajoute que la boue projetée. L'aura des transformations reste celle de `Match/BSMatchAura`.
- **FX-20. Flaque d'Élite : sa limite reste au sol tant qu'elle blesse.** Godot l'effaçait dès le coup ; le joueur prenait des dégâts dans un vide apparent.
- **FX-21. Arrêt sur image : les effets déjà nés se figent, l'éclat du coup joue.** Zones, ondes et alertes continuent, parce qu'elles disent ce qui touche.
- **FX-22. Corps du héros : tassé 0,25 s à la ruée et à l'atterrissage**, comme Godot. Sévère, qui lévite, ne s'écrase pas en se posant. Affichage seul.
- **FX-23. Vague de l'ultime de Sévère : basse au centre, haute sur les flancs**, pour voir ce qu'elle touche.
- **FX-24. Coup final : plus fort à l'image qu'un critique.** Trois traits sortent de l'autre côté de la cible.
- **FX-25. Objets : os et argent, jamais le turquoise du Fantassin.** On distingue l'effet d'un objet du coup du héros.
- **FX-26. Zones de danger : la lumière est échancrée, la surface qui blesse ne l'est pas.** La limite exacte reste visible en pierre assombrie, sans anneau tracé.
- **FX-27. Chaîne du Contremaître : acier à arête rouge chaude, crochet et poids agrandis.** Elle blesse au contact, donc rouge.
- **FX-28. Un coup paré ne montre plus de blessure**, et les anciennes étincelles s'éteignent quand la nouvelle matière d'impact est là. Une seule réponse à l'image par coup.
- **FX-29. Coups des héros : chacun sa couleur d'éclat, comme Godot. L'esquive lue garde l'or**, seule exception à « or = récompense », parce que Godot la traite comme une récompense.
- **FX-30. Coup paré : tous les bloqueurs de l'image sont retenus.** Deux Tanks qui bloquent le même balayage ne montrent ni l'un ni l'autre une blessure.
- **FX-31. Flaque de la Mère-Crachat : la matière reste entière jusqu'au dernier dégât**, puis sèche en 0,7 s sans plus rien blesser.
- **FX-32. Zones de danger : le bord est fait de plaques de pierre cassées qui débordent de 2 à 26 cm vers l'extérieur.** Jamais vers l'intérieur : tout ce qui paraît propre l'est.
- **FX-33. Coups venus d'un objet : acier neutre**, sans l'entaille du héros. Les objets de foudre restent bleus.
- **FX-34. Mort : la matière du corps donne la couleur** (12 % seulement du héros). La chair, le fer et la pierre ne meurent pas pareil.
- **FX-35. Crochet et masse du Contremaître rouges de chaleur**, comme sa chaîne : ils blessent.
- **FX-36. Près d'un danger ennemi, la lame du héros baisse d'éclat.** Le rouge et le vert gardent la priorité à l'œil.
- **FX-37. Orbe du Tireur grossie de loin (jusqu'à 1,5 fois), à l'image seulement, et toujours plus grande à l'écran en approchant.** Le rayon qui touche ne change pas.
- **FX-38. Écrasement du corps au saut, au piqué et à l'ultime ; les remparts de Brèche gardent la taille au repos.**
- **FX-39. Faille de partie : la déchirure des boss à taille de héros (environ 4 m), tournée lentement vers le joueur.** Violette, sans rien à plat au sol. Les deux corps simples ne servent que si le dessin des effets est absent.
- **FX-40. Onde de choc des boss : le rang de pierres du front est complet, aucun trou de plus de 80 cm.** Tout l'anneau blesse, l'image ne promet pas de passage. Test `BestSlayer.Vfx.Wave.NoFalseGap`.
- **FX-41. Un balayage dans une foule : un éclat plein, les suivants réduits de moitié.** On garde les ennemis et le sol lisibles.
- **FX-42. Limite des zones de danger : une braise cassée qui ne s'éteint jamais**, et les creux se referment à l'approche du coup.
- **FX-43. La lame du héros ne s'efface qu'à moins de 2,2 m du danger, mesuré à sa vraie forme** (disque, couloir, couronne, cône du Tank). À 3 m d'un couloir elle reste pleine. Test `BestSlayer.Aaa.Coups.Regles`.
- **FX-44. Les coups physiques des boss sont rouges** (masse, pince, bélier, onde, mur). L'orange reste au feu : coulée du four, fonte. La Faille reste violette, la bile verte. Écart avec Godot, où la forge et la ferraille étincellent en orange. Test `BestSlayer.Vfx.Boss.PhysicalBlowsAreRed`.
- **FX-45. Brèche frappe avec de la pierre.** Balayage, bélier, lancer et Citadelle : des dalles se dressent dans l'ordre du geste, l'améthyste n'est que l'arête. Plus de nappe crème lisse.
- **FX-46. Objets : plus d'ivoire presque blanc.** Soin et second souffle en jade, compétence prête en bronze, garde brisée en bleu acier. Une mort en foule lance des éclats de fer, plus de gouttes. Un objet frappe en acier, éclat et lumière compris.
- **FX-47. Disques et couronnes de danger : le sol éclate en éventail**, par quartiers de force inégale qui se remplissent à l'approche du coup. La limite qui blesse ne change pas.
- **FX-48. Coulée du four : la nappe dessinée couvre toute la largeur qui brûle** et ne déborde que vers l'extérieur.
- **FX-49. Le corps accompagne les ultimes de Sévère et de Demain-9** (il se tend à la préparation, s'écrase au lâcher).
- **FX-50. Impacts élémentaires : feu, foudre et Faille à la même taille** (`vfx_aaa.json > flip.effects`).
- **FX-51. L'onde de Brèche est un mur de dalles qui avance** (`BrecheWave`). Plus aucun croissant : trois rangs de pierre, une arête d'améthyste une dalle sur deux.
- **FX-52. Le coup du Tank se lit par ses deux côtés** (`BossSector`, employé par lui seul). Dalles serrées de la pointe au bout, flammèches tirées depuis la pointe, rien ne vole hors du secteur.
- **FX-53. Aucun bout coupé droit.** Lances et traînées finissent en pointe des deux côtés ; le laser s'éteint avant l'impact et sa boule s'étale au-dessus du sol. Gaine large du laser à 36 % (65 % avant), largeur qui frappe inchangée.
- **FX-54. Un ennemi de chair éclate en gros morceaux rouge sombre** emportés par le dernier coup, qui retombent. Plus de gouttes ni de filets clairs.
- **FX-55. L'ultime de Demain-9 a deux temps** : une aiguille géante tombe du ciel, puis le sol se lève en rayons jusqu'au bord exact ; l'aiguille reste en éclats suspendus.
- **FX-56. Objets : l'acier remplace l'ambre** pour Résonance, Frappe armée et recharge. L'or reste aux récompenses.
- **FX-57. Une zone retient son souffle puis s'embrase** (`ZONE_LIGHT`). Surface assombrie de 76 à 90 % de l'annonce, bord toujours allumé, puis pleine lumière jusqu'au coup.
- **FX-58. Coups élémentaires en volume** (`BSAaaRecipes::ElementHit`) : langues de feu, traits de foudre brisés, cristaux de Faille ; la planche animée n'en est plus que la lueur.
- **FX-59. Aimant du Grand Recycleur : limaille d'acier** qui file vers le noyau et rougit en arrivant, à la place des rubans.
- **FX-60. Tous les blocs sont brisés** (`Block`). Flancs cassés à mi-hauteur, coins déplacés par la graine, facettes inégales, pied sombre au contact du sol. La hauteur des pierres d'onde ne change pas.
- **FX-61. Chair touchée : rouge sombre derrière la cible**, l'entaille seule garde la couleur du héros ; un coup lourd est deux fois plus long qu'un léger.
- **FX-62. Brèche sans croissant flottant** : proue du Bélier, départ du rempart et appui du Bond sont en pierre, l'améthyste vit sur la tranche.
- **FX-63. Moulinets ouverts côté œil** : le second tour du Fantassin passe de 356 à 224 degrés, la Danse des lames de trois lames à deux.
- **FX-64. Éventail de Sévère : des langues séparées**, plus ouvertes que les éclats qui frappent, et un départ de tir orienté vers la cible.
- **FX-65. Onde de boss : rang de front épaule contre épaule, braise continue au pied.** Les dalles se recouvrent, la hauteur à sauter ne change pas.
- **FX-66. Quatre silhouettes de pierre** (fût, dalle de champ, fourche, aiguille), toutes enfoncées dans le sol.
- **FX-67. Tempête du Fantassin : vide autour du héros.** Lances et souffle partent à 1,5 m du corps, éclair et étincelles réduits ; les lames s'effacent à moins de 7,6 m de l'œil.
- **FX-68. Laser : cœur étroit déjà teinté d'acide**, filaments à longue ondulation, lissés près du héros. La largeur qui frappe ne change pas.
- **FX-69. Plus de croissant d'améthyste sur les remparts de Brèche ni au-dessus de Sévère.** L'améthyste est portée par les dalles, la Vague part en langues de feu.
- **FX-70. Limaille de l'aimant en acier opaque** (`MagnetLines`, maillage plein) ; seule la tranche rougit en arrivant.
- **FX-71. Atterrissage piqué : la dalle éclate depuis la lame**, pierres plus hautes vers le bord ; les éclats clairs restent sur le rayon qui touche.
- **FX-72. Coup du Tank : les deux côtés restent rouges tant que la pierre est debout**, dalles basses au centre, moins de gravats.
- **FX-73. Brèche : le sol suit le coup.** Balayage, coup porté et Citadelle lèvent des dalles depuis la dalle ; l'arête de charge est brisée en quatre éclats. Plus aucun croissant lisse.
- **FX-74. Tempête du Fantassin : moitié moins de lances, un seul souffle, brume réduite de 60 %.** Les ennemis touchés restent visibles.
- **FX-75. Demain-9 : le talon du coup final reste au-dessus du sol, les aiguilles du piqué sont plantées** et fendent la pierre.
- **FX-76. La Fonte du Recycleur et le four du Contremaître restent orange** (`SignatureFor`, matière « fonte » comme Godot). Griffes, pilon, masse et pinces restent rouges. Précise FX-44. Test `BestSlayer.Vfx.Boss.MeltStaysOrange`.
- **FX-77. Une pierre du héros n'efface jamais une pierre ennemie.** Budget plein, on retire d'abord celle du héros la plus proche de sa fin. Test `BestSlayer.Vfx.Sim.FoeStonesStay`.
- **FX-78. Pierres allégées au loin** (`SeenSmall`). Vue à plus de treize fois sa taille, une pierre garde ses coins et sa hauteur mais perd sa cassure : 10 triangles au lieu de 18. Au pic, depuis la caméra de jeu : onde de boss 4770 puis 2650, disque de boss 1260 puis 724, disque de Brèche 2358 puis 2182 (chiffre du contrôle, avant FX-91). Aucune mesure en ms avant le PC. Test `BestSlayer.Vfx.Sim.FarStonesAreLight`.
- **FX-79. Objets : acier bleui, plus d'étoile blanche.** Couleurs plus sombres, cœur sans blanc ; en foule, un objet n'a plus d'éclair. Les étincelles de tout le jeu naissent à la couleur du coup (moitié moins de blanc).
- **FX-80. Danger annoncé près du héros : éclairs et poussière des coups baissent de 40 %**, comme les lames (`BladeCalm`). La zone et les corps passent devant.
- **FX-81. Au moment du coup, la zone reste cassée** : quartiers et baies ne se referment plus. Précise FX-57. La limite exacte ne change pas.
- **FX-82. Aucune pierre du Tank, de l'onde de Brèche ni de l'ultime de Demain-9 à plus de 15 cm de la forme qui frappe, pointe comprise** (`FBSVfxKeepIn`). Précise FX-55. Test `BestSlayer.Vfx.Zone.StonesStayInside`.
- **FX-83. Option photosensible : le souffle des zones garde un quart de son amplitude** (paramètre `Breath` de `M_DangerZone`).
- **FX-84. Limaille de l'aimant presque noire**, tranche rouge dans le dernier cinquième de la course seulement. Précise FX-70.
- **FX-85. Le coup du Tank passe devant ceux du héros.** Pendant une demi-seconde, la lumière du héros (étincelles, éclairs, traits, lames, flammes, planches d'impact) tombe à 30 % autour du coup (`FBSVfxFoeBlow`) ; ses deux bords s'ouvrent au rouge jusqu'à la portée exacte. Seul le Tank le fait : les boss ont déjà la taille pour se lire. Tests `BestSlayer.Vfx.Sim.FoeBlowStaysOnTop`, scène d'aperçu `foule_coup_du_tank`.
- **FX-86. Des coups tombés ensemble au même endroit partagent leur lumière** (`FBSVfxShare` : 2,6 m, 0,14 s). Le premier reste entier, un quart au moins pour les suivants. Dix coups éclairent moins que quatre. Test `BestSlayer.Vfx.Sim.CloseHitsShareLight`.
- **FX-87. Objets en acier gris à peine vert**, saturation sous 0,2, sans blanc ajouté : le bleu acier avait la teinte de la foudre. Seuls `dash_through` et `overcharge_chain`, qui sont de la foudre, restent bleus.
- **FX-88. L'atténuation près d'un danger compte une seule fois et ne touche que le héros.** Effets ennemis et signaux « charge prête » gardent toute leur force (`FBSVfxSignal`). Précise FX-80.
- **FX-89. Une pierre garde toute sa vie le détail choisi à sa naissance** : la caméra qui avance ne la change plus. Précise FX-78.
- **FX-90. Avant le coup, la montée finale ne remplit que les quartiers déjà levés** ; le bord, lui, monte partout. Précise FX-81.
- **FX-91. Plus d'étoile blanche sur l'onde de Brèche, l'ultime et les éclats de temps de Demain-9** : leur teinte de héros, en plus petit. Onde de Brèche côté caméra : deux fois moins de pierres.
- **FX-92. Serrées, les flammes gardent la couleur du feu.** Près d'un danger ou d'un coup de Tank, le cœur des flammes, traits, lames et planches du héros se teinte au lieu de seulement baisser ; l'onde de Sévère a un cœur moins clair partout. Scène `foule_coup` : 3330 pixels brûlés au pic, puis 1023 au plus aux quatre instants rendus. `sheet.py` affiche désormais ce compte.
- **FX-93. En coop, les effets d'un allié cèdent aussi devant le Tank** : son monde relit à chaque image les coups notés par le meneur (`FollowFoeBlows`).
- **FX-94. Signal du héros et effet ennemi gardent toute leur force, flammes, lames et traits compris** : charges, Fissureur, Soigneur, Volant. Complète FX-88. Test `BestSlayer.Vfx.Sim.SignalsAndFoesKeepTheirForce`.
- **FX-95. Avant le coup, à peu près un quartier de dalle sur deux s'allume ; le coup en lève d'autres.** Remplace la montée de FX-90. La limite exacte ne change pas.
- **FX-96. Dalles d'onde plus légères** : gravats, rang de traîne et pierres de moins de 35 cm n'ont jamais de cassure. Onde de boss au pic : 3268 triangles, puis 3028.
- **FX-97. Un quartier éteint porte quand même la couleur du danger.** Il frappe autant que les autres : un voile teinté le couvre pendant toute l'annonce, sinon on y voit une allée sûre. Précise FX-95. Scènes d'aperçu `avant_le_coup`.
- **FX-98. Au dernier instant, une zone gagne en couleur, jamais en blanc** : la lumière de la surface plafonne pendant la montée finale. Sur la couronne et le disque d'aperçu, aucun pixel brûlé à 97 % de l'annonce.
- **FX-99. Une couleur de danger se traduit à l'affichage, une seule fois** (U78, `BSVfxDanger`). Le jeu et le réseau gardent la couleur d'origine ; l'option daltonienne change donc tout en pleine partie, zones déjà posées comprises. L'orbe en vol suit aussi la palette, alors que Godot la laisse verte ; le laser de la Mère-Crachat reste vert, comme dans Godot (sa zone au sol, elle, change).
- **FX-100. La détonation de l'Astrarique éclate quartier par quartier** (B30), à la taille exacte des quartiers qui frappent. Une seule secousse, ressentie depuis le boss. Pendule et alignement n'ont plus de disque : leurs propres tracés montrent déjà où ils frappent.
- **FX-101. La marque d'arrivée dit le genre d'attaque** (V84) : tirs vert acide, explosions orange, soin nacre, corps à corps rouge, comme Godot. Une vague de Faille arrive toute en violet. Rouge par défaut.
- **FX-102. Le chiffre prend la couleur du type, gris quand la cible réduit le coup** (V82, `feedback.json > numbers`). La part gardée se calcule sur la résistance, l'armure et le bouclier de la cible, pas sur les PV retirés : un coup de grâce n'est donc jamais gris à tort.
- **FX-103. Les dégâts des objets ont leur chiffre** (V81), chez l'hôte comme chez l'invité, jamais en double.
- **FX-104. Le corps du héros touché s'éclaire brièvement** (V83), par la présentation et sous la limite photosensible commune ; la brûlure pulse au rythme lent de cette limite.
- **FX-105. La montée de niveau se voit sur le héros** (V85) : colonne de jets cyan et souffles bas irréguliers jusqu'à 3 m. L'onde de Godot n'est pas reprise en cercle (règle : aucun cercle plat au sol), et le côté caméra reste dégagé pour ne pas cacher le héros.
- **FX-106. Les chiffres de dégâts se placent comme dans Godot** (V86, `hero_readability`) : ils s'écartent les uns des autres et du héros, fusionnent plus longtemps en pleine mêlée, et un chiffre fusionné garde sa hauteur.
- **FX-107. Les effets vitaux ne comptent plus dans le budget** (V87), comme Godot : priorité 0 ou 1 toujours jouée et jamais comptée.
- **FX-108. La mort d'un Élite est 1,6 fois plus large** (V88, `death_burst.elite_mult`) et ne se fond jamais avec une autre mort.
- **FX-109. Les faces cachées des pierres ne sont plus envoyées** (V63) : un quart de triangles en moins sur l'onde et le disque des boss, image inchangée. Les débris en vol gardent toutes leurs faces.
- **FX-110. Sous le coup d'un Tank, les effets du héros gardent 20 % de leur lumière** (V69, avant 30 %) : un quart de pixels brûlés en moins dans la foule.
- **FX-111. Au soleil, une zone se dit par son pigment** (V79, profil « day » de `feedback.json`) : sol teinté plus dense, lumière et blanc réduits. Cour de jour et Radôme, comme `telegraph_profile` dans Godot ; Fonderie et Cour de nuit inchangées. Les valeurs du matériau sont réglées à l'œil sur l'aperçu, pas recopiées.
- **FX-112. La couronne reste lue comme une couronne** (V30) : c'est la forme exacte qui frappe. Des baies décalées sur le bord intérieur ont été essayées, sans gain mesurable à l'image floutée, donc retirées. À juger en jeu.
- **FX-113. De jour, une zone bleue s'assombrit au lieu de briller** (V92) : bleu profond, plus couvrant ; le violet de la Faille perd son vert et reste loin du bleu (V98). Il se détache du gris de la Cour comme d'une dalle bleutée claire.
- **FX-114. Un chiffre réserve à sa naissance la place d'un total à trois chiffres** (V93), s'écarte jusqu'à la limite permise au lieu de renoncer, et glisse sans saut s'il devient encore plus large. Il reste à 90 px au plus de sa cible et préfère son côté (V99). Mieux que Godot, qui ne place qu'une fois.
- **FX-115. Les coups du héros comptent dans la charge comme dans Godot** (V94) : éclat et entaille en priorité 3 à leurs durées, plus un chiffre par nouvelle cible. L'élément et la langue de feu de Sévère ne comptent pas en double.
- **FX-116. Plusieurs niveaux gagnés à la même image font un seul effet** (V95), plus haut et plus long, pas plus blanc.
- **FX-117. Le niveau d'un allié se voit, plus bas et plus doux** (V96) : `ABSAaaWorld::LevelUp(acteur, niveaux)`, à appeler par le réseau chez l'invité.
- **FX-118. Sous un danger annoncé, le cœur des lames et des entailles du héros blanchit moins** (V69). Leur force et leur couleur ne changent pas.

## 8. PvP Débordement

Tranché le 2026-12-23 par le fil « Porter la fin du PvP vers Unreal ». Code dans `PvP/`. Les règles et les chiffres sont ceux de Godot ; seuls les points ci-dessous s'en écartent ou restent provisoires.

- **V-01. Le duel tourne contre des bots, salon et partie dans la même carte.** Adresse : `L_Fonderie?game=/Script/BestSlayer.BSPvpGameMode`. Le jeu en ligne revient au fil réseau.
- **V-02. Cartes en bande, jamais de pause.** Portage de la bande du multijoueur Godot : en bas de l'écran, sans voile ni souris, le héros continue de courir et de frapper. C, Souris 4 ou LB ouvre puis prend ; molette, flèches ou stick droit changent ; 1, 2, 3 prennent ; R ou croix haut tenue relance ; Échap remet en réserve avec les mêmes cartes. Elle s'ouvre seule 0,8 s après une chute. Les cartes propres au PvP de Godot ne sont pas reprises : ce sont celles du solo.
- **V-03. Mini-boss envoyé : un Tank Élite plus grand.** Il attend le vrai Fissureur dans cette vague.
- **V-04. Un monstre ne voit que les héros de sa moitié**, le boss commun les voit tous. Une Brèche ouverte ne laisse passer que les héros.
- **V-05. Coup de héros sur héros : dégâts jugés par le directeur** (échelle, armure, plafonds, ténacité, garde), puis subis tels quels par le corps de la victime. Un kit décrit son état (`FBSHeroDuelState`), il ne décide rien.
- **V-06. Fin de partie publiée « Pause », jamais « Victoire » ni « Défaite ».** Sinon la musique et l'écran de fin du solo s'ouvriraient. Accueil, pause et fin automatiques du solo sont éteints pendant le PvP, puis rendus.
- **V-07. Échap ouvre « Quitter la partie ? » sans arrêter le jeu.** Quitter donne la victoire à l'équipe adverse.
- **V-08. Une touche prise par un menu du PvP n'arrive pas au héros** : A ne fait pas sauter en confirmant un envoi.
- **V-09. « Rejouer » garde les mêmes quatre héros**, bots tirés au sort compris, avec une nouvelle graine. « Salon » rend les choix d'origine.
- **V-10. Pas d'or dans la barre de vie et les envois** (l'or est aux récompenses) ; il ne sert qu'aux meilleures valeurs de l'écran de fin.
- **V-11. Bot encore tiré au sort : silhouette** faite avec la matière du héros, noircie, liseré à la couleur de son équipe. Révélé au lancement.
- **V-12. Fanal : la flèche du modèle `prp_fanal.glb` est posée au sol** dans le fichier (visible aussi dans Godot). Unreal la remet en haut de la tour ; le fichier est à corriger.
- **V-13. XP partagée à 15 m sans regarder l'équipe**, comme la progression du solo. Le mur sépare les moitiés : l'effet est limité à la Brèche ouverte.
- **V-14. Les protections du solo ne valent rien face à un héros** (`hero_hurt.gd`) : 6 ticks de dash, aucune pendant la percée, ultime borné à 0,4 s, 2 s au retour au jeu, rompues par la première attaque. Aucune invulnérabilité après un coup reçu. Un coup léger ne coupe pas l'attaque.
- **V-15. Pas repris de Godot en duel :** recharge du Second souffle par vie, et ralentissements d'objets réduits entre héros.
- **V-16. Lancement impossible (arène, héros ou écran manquant) : retour à l'accueil**, la cause est au journal.
- **V-17. À reprendre dans `fr.po`, hors du périmètre de ce fil :** « Votre équipe » et « Ton équipe » se côtoient, « Meute envoyé » n'est pas accordé.
- **V-18. Couleurs d'équipe : bleu et rouge au salon** (choix de Juan David du 19/12), **acier et ambre en partie**, où le rouge reste au danger.
- **V-19. Le boss commun se lève dans la fosse**, jamais à la porte de la forge. Sa mise en scène ne prend la caméra que des héros qui sont dans la fosse : les autres se battent encore.
- **V-20. Les effets des trois autres héros se voient et s'entendent**, en retrait : réduits de moitié quand l'écran est chargé, sans secousse ni vibration ni chiffre de dégâts. Les sons « du joueur » (vie basse, mort, ultime prêt) ne viennent que de son héros.
- **V-21. Musique :** thème propre au salon, puis thème de l'arène dont les couches suivent la pression des deux moitiés, les Brèches, la vie du joueur et la mort subite (règles de `music_service.gd`). Thème du boss commun tant qu'il vit.
- **V-22. Les touches affichées et lues sont celles des réglages du joueur** (envois, cartes, relance, capacités).
- **V-23. « Victoire » ou « Défaite » reste seul à l'écran** pendant que le HUD s'efface, jusqu'au bilan.
- **V-24. Barre de vie des Élites :** visible jusqu'à 48 m, 32 m pour les autres, et jamais à travers le décor.
- **V-25. Un coup sur un Fanal sonne la pierre** (`wall_slam`) : il n'a pas de son à lui dans Godot.
- **V-26. Un coup sur le Fanal frappe son mur et projette de la pierre.** L'effet se pose sur la surface touchée, du côté du héros, jamais au cœur de la tour (`IBSHittable::GetStrikePoint`, `IsStone`).
- **V-27. Les secousses du boss commun se sentent dans la fosse et s'éteignent autour.** Entières à l'intérieur, nulles à une fois et demie son rayon du bord : celui qui défend son Fanal garde une image stable. Le solo ne change pas.
- **V-28. Barre du boss commun : ivoire, avec son nom au-dessus.** Le rouge du solo se confondait avec la vie du joueur et les dangers. Son annonce ne dit que son arrivée ; la règle est dans la consigne.
- **V-29. En 4:3, le fil des événements passe sous la jauge adverse** au lieu de la couvrir.
- **V-30. Une mise à terre se dit et s'entend.** « Vous mettez Sévère à terre » au centre, avec un gong bref et une légère secousse, pour celui qui porte le coup ; les autres lisent une ligne dans le fil. Absent de Godot, comme les phrases.
- **V-31. Les renforts du boss commun se partagent un sur deux entre les deux moitiés**, annoncés et comptés comme les autres monstres. Ils restent quand le boss se retire. Aucune équipe n'en reçoit plus que l'autre.
- **V-32. La visée et l'aide à la manette prennent l'adversaire, jamais l'allié ni son propre Fanal** (`IBSHittable::CanReceiveHitFrom`). Le viseur s'allume aussi sur le Fanal adverse quand ses Brèches sont ouvertes. Le solo ne change pas.
- **V-33. Écran de fin : cadres et jauges aux couleurs des équipes.** L'or est gardé pour les meilleures valeurs et la victoire.
- **V-34. Le partage du boss n'apparaît qu'au premier coup**, et le chrono comme les pourcentages ont des chiffres de hauteur égale.
- **V-35. Bots moins mécaniques en duel.** Ils esquivent de côté environ 4 coups annoncés sur 10 (héros adverse ou boss), et frappent un héros par séries de 3 à 6 avant un souffle où ils tournent autour de lui. Contre les monstres, rien ne change. Écart volontaire avec Godot ; réglages dans `FBSPvpBotConfig`, clés `bots.duel` prévues.
- **V-36. Le brouillard gêne aussi les bots.** Dans leur moitié embrumée, ils frappent deux fois moins souvent et n'esquivent presque plus. Dans Godot, cet envoi ne leur faisait rien : le joueur payait pour rien.
- **V-37. Un coup annulé se voit.** Dash, ultime ou protection au retour : la même gerbe grise que le coup plafonné. Les éclats du retour durent exactement le temps de la protection.
- ~~**V-38. Trois phrases de `fr.po` sont corrigées à la lecture** (`BSPvpText::Complete`) : « Votre équipe » partout, « Envoi dans leur moitié : Meute ». Sans effet dès que le fichier sera repris (V-17).~~ Remplacée par Q-51.
- **V-39. « Votre Fanal est attaqué »** s'affiche au centre avec le son de danger, au plus toutes les 10 s, quand un héros adverse le frappe. Le bruit du coup ne porte pas jusqu'à la fosse. Texte actuel : « Ton Fanal est attaqué » (Q-51).
- **V-40. La fin du Débordement joue la musique de victoire ou de défaite**, silence à égalité, et le boss figé se tait. Godot laissait courir la musique de combat.
- **V-41. Bande de cartes d'un tiers moins haute**, cartes non choisies plus transparentes : le héros et le sol restent visibles pendant le choix, puisque la partie continue.
- **V-42. Chaque coup sur le Fanal répond.** Au-delà de 3 coups par seconde, les dégâts restent nuls (F-P10), mais la pierre fait une gerbe grise et un choc sourd. Dans Godot, ces coups étaient muets.
- **V-43. L'ambre adverse brûle vers la braise dans le monde** : coffre piégé, arrivée du mini-boss. Le HUD garde l'ambre clair. L'arrivée du mini-boss suit V-59 ; les dalles du sol s'y soulèvent. L'ambre clair passait pour l'or d'un butin légendaire.
- **V-44. Rouge de la jauge de pression : seulement pour sa propre moitié.** Quand l'adversaire déborde, sa crémaillère bat dans sa couleur. Godot rougissait les deux.
- **V-45. Barres, noms et viseur ignorent la partie invisible des murs.** Les murs se voient à 1,4 m mais arrêtent jusqu'à 6 m : dos au mur, tout s'éteignait. L'allié reste repéré à travers le décor.
- **V-46. Les éclats de retour prennent la couleur de l'équipe** : on sait si le héros protégé est un adversaire.
- **V-47. Les objets des autres héros ne secouent pas l'écran** et leurs effets passent après ceux du joueur.
- **V-48. Remplacée par V-61 et V-62** (2026-12-24) : la forge est dans les moitiés, l'or et les matériaux tombent de nouveau.
- **V-49. Les bots voient les gros coups** : estoc chargé, piqués, compétences et ultimes, au départ du geste et non à l'appui. Le viseur suit la même règle.
- **V-50. Le nom de chaque envoi est écrit sur sa case**, plus seulement celui de la case choisie.
- **V-51. Salon : cliquer un visage choisit ce héros**, le chevron de gauche recule. Godot avançait d'un cran quel que soit l'endroit cliqué. Lampes, halo et silhouettes du décor passent au bleu et au rouge des panneaux.
- **V-52. Flèches de danger en encre, rouge pour le boss commun.** Quatre au plus, comme en solo : barre derrière la pointe pour un coup qui se prépare, boule pour un tir. L'orange se lirait comme l'équipe adverse. Un monstre de l'autre moitié ne se signale pas : il ne peut rien au héros.
- **V-53. Citadelle inversée et Ressac ne tirent que les monstres** (H60) : ni Fanal, ni héros adverse, ni boss, comme `enemy_base.gd`. Le boss commun montre son déséquilibre et son étourdissement sous sa vie, en ivoire puis en blanc.
- **V-54. « Débordement » juste sous « Jouer », comme dans l'accueil Godot.** Quitter le salon ou le bilan ramène l'accueil avec cette ligne choisie ; un démarrage raté le dit en une phrase au lieu de laisser un écran vide. La version courte ne montre pas l'entrée. Les héros choisis au salon restent jusqu'à la fermeture du jeu. La règle se lit sous la liste (à droite si une partie est suspendue), avec une ligne de plus que Godot : allié et adversaires sont des bots pour l'instant.
- **V-55. Contour d'équipe autour des autres héros** (U62) : trait fin d'acier pour l'allié, trait épais rose clair pour l'adversaire (`enemy_tint`, voir V-64). L'épaisseur suffit à les distinguer sans la couleur. Jamais à travers un mur : voir un adversaire caché changerait le duel. Sous la Brume, il n'en reste qu'un quart : l'adversaire l'a payée pour vous aveugler. Votre héros garde son propre contour. À terre, un héros perd le sien jusqu'à son retour : il n'est plus une menace.
- **V-56. Une mise à terre revient à l'auteur du coup fatal, et à lui seul** (E60), comme Godot : pas au dernier héros qui a visé la victime. Achevée par un monstre, elle ne rapporte à personne.
- **V-57. Brèche ouverte, le duel vaut à toute portée** (H61) : plus de limite à 14 m, un tir lointain compte comme un coup d'épée.
- **V-58. ~~Tous les textes du Débordement vouvoient le joueur~~ (remplacé par Q-51)**, comme le reste du jeu. Une flèche au bout de « Votre Fanal est attaqué » pointe vers lui (U65).
- **V-59. Le mini-boss envoyé arrive dans une colonne de nuit** (V60), bordée de deux filets fins à la couleur de l'envoyeur (ambre brûlé, V-43, ou acier), sous son signe (losange adverse, écusson allié). Peu de lumière autour : le feu reste aux explosions.
- **V-60. L'écran de fin est une scène devant VOTRE Fanal** (U64). Victoire : vos deux héros face à vous, flamme haute, lumière chaude. Défaite : flamme soufflée (tour tombée si elle l'est), les deux adversaires la regardent, de dos, vos héros à terre. Égalité : les deux camps se font face, de profil, lumière basse. Signe d'équipe et nom au-dessus de chacun. La scène paraît sans un mot (0,6 s), puis le titre et les noms ; à 2,2 s le tableau entre et l'image s'élargit pour garder les héros et la tour entiers, flèche comprise ; tout appui le fait venir plus tôt, sans rien choisir. Un stick encore penché depuis le combat ne compte pas : il doit d'abord revenir au neutre. Mouvements réduits : image déjà redressée, fixe. Après une victoire serrée, la flamme remonte sous vos yeux. Défaite au temps : la tour reste debout mais éteinte, alors qu'il lui reste des PV ; le tableau garde le vrai chiffre. Les vainqueurs font leur geste l'un après l'autre, chez moi comme chez l'adversaire ; les braises retombent de la tour abattue. Fanal abattu : l'écran attend la fin de sa chute, ralenti compris (environ 3 s) ; sinon 2 s, comme Godot. Réglages : `BestSlayer/Data/pvp_fin.json`.
- **V-61. La forge s'ouvre partout dans sa moitié, dans un étal étroit contre le bord droit, sans que la partie s'arrête** (GDD D5, jamais codé dans Godot). L'arène, la vie, le Fanal et ses alertes restent visibles : l'écran plein du solo cachait le combat, et une bande au bas de l'écran aurait caché les pieds du héros et les zones de danger. Trois pages au plus : l'arme, ses mutations, l'enchantement de l'objet le plus rare qui n'en a pas (le choix de l'objet, possible en solo, prendrait trop de temps en combat). Le HUD montre « Forge », sa touche et la bourse dès que quelque chose est à votre portée ; le repère passe au gris quand la forge est fermée. Un coup reçu ferme l'étal, même arrêté par la garde de Brèche (pas les dégâts continus), et il faut 1,5 s de calme pour la rouvrir : forger est un pari, pas un refuge. Hors de sa moitié, une phrase dit pourquoi elle reste fermée. Elle rouvre là où l'on en était. Molette ou haut et bas pour choisir, gauche et droite pour changer de page ; Interagir tenu forge ; bref, il ferme au clavier comme en solo, et passe à la carte suivante à la manette, sans quitter les sticks ; le stick droit reste à la caméra, et B esquive en fermant l'étal, Start le ferme sans esquiver. Un achat se voit de tous : gerbe d'étincelles sur l'arme. Pas d'étal à rejoindre : le terrain n'en a pas, et la traversée se paierait deux fois. Réglages : `Data/pvp_forge.json`.
- **V-62. Le butin d'un monstre va à l'équipe qui défend cette moitié**, quel que soit celui qui l'abat. Un renfort envoyé rapporte donc un peu à celui qui le reçoit et le bat. Mêmes tables que le solo, partagées entre les coéquipiers seulement ; prime de vague courte et part du boss comprises ; l'or du cadeau redevient de l'or. Un joueur ramasse le sien au sol, un bot le reçoit aussitôt. La prime de vague est versée aux deux équipes même si la vague suivante est déjà là : un retard la ferait perdre à qui en a le plus besoin. La cendre et la poussière d'astre ne tombent pas : elles ne servent qu'entre les parties.
- **V-63. Les bots forgent** : un achat toutes les 4 s au plus, chez eux et au calme. Mutation d'abord, puis enchantement d'un objet, puis la voie déjà commencée. Sans cela, un joueur qui forge prendrait l'avantage à chaque vague.
- **V-64. Le contour adverse est rose clair** (`#F593AC`, U77), plus orange brûlé : l'orange se perdait près d'une explosion. Le GDD (D6) demandait déjà un contour rose. Écart ΔE2000 mesuré : 34 au feu, 46 à l'or, 27 au rouge du danger, 32 à l'acier allié. Le losange, le nom et le HUD restent ambre : chaud pour l'adversaire, froid pour l'allié.
- **V-65. Une transformation d'arme vaut pour les quatre combattants**, bots compris, une seule fois chacun ; la vôtre se fête comme en solo (secousse, vibration, « Éveil » ou « Transformation » au HUD), celle des autres se voit sur leur corps.
- **V-66. Le Débordement a son propre dallage** (`sol_debordement`, 80 m ; R53). Mêmes dalles que la Fonderie, à la même taille, posées jusqu'aux murs ; grilles et plaques dans l'anneau du bord, loin des Fanaux et des rails. Eau et mousse sont repoussées de même : le sol du solo, agrandi, les mettait au milieu de chaque moitié, où l'on se bat. Les îlots prennent la taille de leur collision (les quatre « futs » gardent le modèle de caisses : pas encore de modèle à eux) et les cendres couvrent toute la cour.
- **V-67. À la forge, tenir Interagir est la seule façon d'acheter** (U106). Le clic molette et les chiffres 1 à 3 achetaient d'un appui, sans que rien ne l'annonce : le clic molette ne fait plus rien ici, un chiffre choisit sa carte. Un appui long commencé sous le verrou d'un achat ne ferme plus la forge. Interagir ne peut donc plus être réglé sur la molette, qui ne se tient pas (U111) : un ancien réglage revient à F et la carte reprend la molette. Si F sert ailleurs, Interagir prend une touche voisine libre au clavier : aucun échange ne le laisse sans touche, et la vider demande confirmation. À la manette, l'écran prévient seulement. Réglé sur B à la manette, il achète au lieu de fermer ; Start ferme.
- **V-68. Une touche réglée sur un déplacement, un coup ou la caméra reste au héros, forge ouverte** (U107). Un gaucher qui marche aux flèches change donc de page à la molette. L'aide de la forge ne montre que les touches qui agissent encore. Même règle pour la bande de cartes et le menu d'envois : là, la molette déplace le curseur et son clic change l'affixe, s'il n'est pas lui-même réglé sur le héros. Exception : à la manette, la croix et A servent le menu d'envois tant qu'il est ouvert, faute d'une autre touche. Entrée valide un envoi, sauf si le joueur l'a réglée : Retour arrière la remplace alors (puis Inser, puis Fin), et l'écran montre cette touche (U112). Les touches du signal d'équipe, elles, servent à la forge tant qu'elle est ouverte (croix bas).
- **V-69. Un renfort s'annonce à la couleur de l'équipe qui l'envoie**, acier pour les vôtres et ambre pour l'adversaire, au lieu de la couleur de son type (V97, comme Godot). Ajout propre à Unreal : son signe flotte au-dessus des éclats, écu pour les vôtres et losange pour l'adversaire, parce que l'ambre adverse se confond avec l'orange d'un Pétard de vague. Le mini-boss n'a que sa colonne.
- **V-70. Ni vapeur à moins de 48 m d'un Fanal, ni feu à moins de 34 m** (R76, valeurs de `decor_tame`). Fours, vasques et coulées de ce rayon passent au charbon froid, et les néons de toute la cour au gris chaud (`neon_mult`, `neon_color`, comme Godot) : leur ambre était celui de l'adversaire. Les escarbilles partent avec la flamme : des braises sans feu n'auraient pas de sens.
- **V-71. Un bouclier d'objet prive la victime de la jauge d'ultime qu'il absorbe** (H65, comme Godot). L'attaquant, lui, est toujours payé pour le coup entier.
- **V-72. Un monstre sorti de la cour depuis 2 s revient dans sa moitié** (E106). La limite est la vraie cour du Débordement (40 m de demi-côté, plus `escape_margin`). Godot garde ici le carré de 28,5 m des vagues, qui ramènerait un monstre encore en jeu près d'un Fanal.

## 9. Réseau et coop (`Net/`)

Tranché le 2026-12-22 et le 2026-12-23 par le fil « Porter le réseau et la coop vers Unreal ». Référence : `src/net`, ADR-0015 et ADR-0016.

- **N-01. Liaison UDP maison** (`FBSNetUdpLink`, port 24680), pas la réplication d'Unreal ni ENet. Chaque joueur garde son propre monde, la liaison survit aux chargements et tout se teste sans moteur. Pas de chiffrement, comme dans Godot. Un relais Steam ou EOS pourra remplacer la prise derrière `IBSNetTransport`.
- **N-02. Protocole du jeu Unreal : ~~106~~ 116 le 26/12/2026.** Il monte à chaque changement de message. Le jeu Unreal et le jeu Godot (protocoles 1 à 6) ne se parlent pas. Contenu différent : connexion refusée, avec la phrase qui dit pourquoi.
- **N-03. L'hôte décide de tout.** Un invité n'envoie que ses commandes et ses choix. Emplacement, dégâts et gains lui viennent de l'hôte.
- **N-04. Le héros d'un invité joue son vrai kit chez lui**, sans attendre l'hôte. Position, PV et jauge suivent l'hôte ; enchaînement et préparation de l'ultime ne sont pas corrigés : ses gestes touchent aussi chez lui (N-34), l'enchaînement reste donc d'accord.
- **N-05. Pas de pause, de gel ni de ralenti** tant qu'un invité est là. L'hôte resté seul retrouve la pause.
- **N-06. Règles de coop de Godot pour tout le monde, hôte compris** : relève par un allié ou retour après un délai, défaite quand tous sont à terre. Vagues, événements et boss suivent le nombre de joueurs présents (`arena_waves.json`, `bosses.json > coop`).
- ~~**N-07. Le nombre de joueurs d'un boss est lu à son apparition.** Un départ en plein combat ne change pas ses PV, comme dans Godot.~~ Remplacée par Q-39.
- **N-08. Marchand, autel, coffres et portail : chaque joueur**, aux mêmes règles. L'hôte vérifie portée, prix et bourse. Forge en partie : N-40.
- **N-09. L'offre d'un boss va à chaque joueur.** Chacun choisit la sienne, sans arrêter les autres. Un joueur coupé à cet instant trouve la sienne à son retour.
- **N-10. Chacun voit ses propres dégâts et son butin**, plus le butin partagé.
- **N-11. L'hôte qui part ou relance ferme la partie des invités**, avec un message. Leur résumé garde la dernière vague reçue.
- **N-12. Reconnexion : 60 s**, héros immobile et intouchable. Le secret de reprise (128 bits, aléa du système) n'est jamais écrit au journal.
- **N-13. Ouverture du port (UPnP)** : durée finie renouvelée à mi-vie, supprimée en quittant. Le jeu ne parle qu'à la box qui a répondu, sur le réseau local. Un salon ouvert par une option de lancement ne touche pas à la box.
- **N-14. Débordement refusé en ligne** tant que son miroir chez l'invité n'est pas écrit (suite de la PR 520).
- **N-15. Fissures montrées chez l'invité par le même code que chez l'hôte** (`ABSFissureur::OpenFissure`), sans dégâts.
- **N-16. Cibles du signal d'équipe** : ennemi, puis objet, puis point au sol, comme `team_signal_rules.gd`.
- **N-17. Bonus de série à toute l'équipe, soin d'élimination à l'auteur du coup.** La série se compte ensemble ; le pacte et le soin sont personnels.
- **N-18. La pause entre deux vagues attend les choix de cartes de tous**, hôte compris, jusqu'à la limite de `arena_waves.json`. Un joueur coupé ou à terre ne retient personne.
- **N-19. Achat, coffre, pacte et transformation ne s'affichent que chez leur joueur.** Vagues, événements, Faille et boss s'affichent chez tous. Les autres voient l'aura d'une transformation, sans le bandeau.
- **N-20. Les boss apprennent des esquives de chaque joueur.** La réplique n'apparaît que chez celui qu'elle vise.
- **N-21. À la reconnexion, l'hôte renvoie la liste des objets.** Elle fait foi : un choix dont la réponse s'est perdue n'est ni doublé ni oublié.
- **N-22. Changer les options du salon garde le « prêt » des invités**, comme dans Godot : ils voient la nouvelle carte et peuvent se retirer.
- **N-23. Une partie finie pendant qu'un joueur y revient lui rend le salon.** Il voit le résultat s'il a déjà l'arène, sinon il retrouve le salon à l'accueil.
- **N-24. Au retour refusé, le joueur lit le vrai motif** (place plus gardée, version différente), pas « l'hôte a quitté ». Ses gains restent.
- **N-25. Une partie en ligne compte dans le profil de chaque joueur, une seule fois.** Points de maîtrise et objectifs, sur les mesures de l'hôte bornées par `meta.json > run_limits` ; ni statistiques, ni historique, ni record solo, chez l'hôte comme chez l'invité. Les gains sont notés à chaque vague et à chaque boss vaincu : jeu coupé ou hôte perdu, la partie compte comme une défaite avec sa dernière vague notée. Un billet de retour encore frais la garde ouverte ; si elle finit pendant que le joueur revient, il reçoit le vrai résultat. L'hôte se mesure comme ses invités, avec ses propres éliminations ; relèves et retours n'y comptent pas comme des réapparitions. Quitter de soi-même est un abandon : aucun gain. Rejouer la même graine est une autre partie (`FBSNetSetup::RunKey`). Il n'y a pas de suspension en ligne.
- **N-26. « Rejouer » en ligne ramène au salon, à l'accueil**, comme dans Godot : chacun peut changer de héros. « Lancer la partie » y sert au groupe : l'invité prend son héros et se dit prêt, l'hôte part au dernier « prêt ». Si tous les invités s'en vont, l'hôte n'est pas lancé seul.
- **N-27. Un salon ouvert ne touche jamais à la partie solo suspendue.** Seul un lancement hors ligne la remplace.
- **N-28. Après la fin, « Hub » quitte la session**, comme dans Godot. Quitter l'accueil pour un tutoriel ou une partie reprise retire le « prêt ».
- **N-29. Un boss qui tire ou pousse un héros agit aussi sur les invités**, contre le même décor que l'hôte.
- **N-30. Les invités partis, un menu resté ouvert chez l'hôte refige sa partie.**
- **N-31. L'entrée « Coop en ligne » est ouverte** depuis que ses écrans sont corrigés (U34, U35, E42, E43, PR 532). « Rejouer ensemble » ramène l'équipe au salon.
- **N-32. Un joueur peut avoir un nom** (24 caractères au plus, « J2 » à défaut). Chaque poste le nettoie : ni retour à la ligne, ni caractère invisible ou qui retourne le texte.
- **N-33. L'hôte peut retirer un invité du salon**, prêt ou non ; il lit « Refusé par l'hôte. ». Pas en pleine partie. Il peut revenir avec l'adresse : pas de liste noire.
- **N-34. Un invité sent son coup au contact, pas après l'aller-retour.** Éclat, son, vibration et percée partent tout de suite ; le chiffre et le critique viennent de l'hôte, seul à compter les dégâts. Objets, échos et ultimes attendent l'hôte. La jauge d'ultime aussi : jamais de faux « prêt ».
- **N-35. Les coups d'un boss sont redits, plus devinés.** L'hôte envoie chaque impact, coulée, charge et presse qu'il montre ; l'invité rejoue le même effet. La jauge de déséquilibre suit, dix fois par seconde au plus.
- **N-36. L'hôte ne part jamais seul par accident.** Si tous les invités quittent pendant le chargement, le leur ou le sien, le salon rouvre et le dit. Pendant l'attente, le salon dit combien sont prêts ; tout geste au salon annule le départ demandé. S'il part jouer autre chose, il quitte la partie en ligne.
- **N-37. À la fin de la partie, les alliés restent debout** dans le décor de l'écran de fin, chez l'hôte aussi.
- **N-38. De retour après une coupure, un héros est intouchable un instant** : la même durée qu'après une relève (`arena_waves.json > respawn_invulnerability`).
- **N-39. Le nom choisi est gardé d'un lancement à l'autre** (`Saved/Net/nom.txt`), sur ce PC seulement.
- **N-40. Chaque joueur en ligne a sa forge.** L'hôte tient les forges, tire les renforts, encaisse et pose ; l'invité garde le même écran, calculé sur ses propres chiffres. La pause attend celui qui forge ou choisit une carte, dans la limite déjà fixée par les vagues. Une coupure referme l'écran sans rien perdre.
- **N-41. L'invité voit et entend la même partie que l'hôte.** L'hôte envoie les lieux (autel, marchand, Faille : nom, place, temps restant, ouvert ou fermé) et les sons d'équipe (portes, dernier ennemi, lieux, boss) ; montée de niveau, ramassage et carte se jouent chez celui qui les vit. Flèches, distances et compte à rebours sont dessinés par le même code dans les deux HUD (`UI/BSHudGuides`). Protocole 102 : deux versions différentes du jeu ne se joignent pas.
- **N-42. L'esquive tardive compte.** Un coup porté à un invité attend chez l'hôte le temps du trajet et de l'affichage (son aller-retour plus cinq ticks environ, davantage si les envois ralentissent), dans la limite de `rewind_max_ms` : s'il esquive ou garde entre-temps, le coup se joue contre ce geste ; s'il saute à temps une onde, une scie ou la chaîne, il est sauf ; s'il se débranche, le coup reste porté. Réglage : `unreal/BestSlayer/Data/coop.json`. Les brûlures continues et le harpon n'attendent pas. Zones fixes : N-51. Garde parfaite : N-52. Restent jugés chez l'hôte : l'éclat d'une orbe et la secousse d'une charge, joués même si l'invité esquive au dernier moment.
- **N-43. Un seul abri de retour toutes les 15 s** (`coop.json`). Se couper exprès ne rend pas intouchable.
- **N-44. Le retard d'affichage suit la liaison sans à-coup** : il change de 6 ticks par seconde au plus, jamais d'un bond.
- **N-45. Le nom d'un allié flotte au-dessus de lui**, à la couleur de sa place ; sa vie n'apparaît que s'il est blessé. Deux noms qui se toucheraient s'empilent. Il s'estompe au loin et sous le viseur, et disparaît derrière un menu ou à l'entrée d'un boss. Pas de contour d'équipe : il gênerait la lecture des ennemis.
- **N-46. Le nom choisi remplace « J2 »** dans la liste d'équipe et sur les signaux ; sans nom, « J2 » reste. Un signal d'allié s'entend chez tous.
- **N-47. IPv6 sous Windows : parade.** Si la prise « toutes les adresses » est refusée parce qu'IPv4 tient déjà le port, l'hôte lie une prise à chacune de ses adresses IPv6 publiques (6 au plus) et répond à chaque joueur par celle où il est arrivé.
- **N-48. L'hôte qui quitte termine la partie** : l'écran dit « Partie terminée » ; « Connexion perdue » reste pour les vraies pannes. À terre, un invité lit la même phrase que l'hôte. Le bilan de fin tutoie (`fr.po` vouvoie encore, à corriger côté Godot).
- **N-49. Les coups des alliés se voient et s'entendent, en retrait.** Lames, dash, ultimes, étoiles d'impact et sons, chez l'hôte comme chez l'invité, par les mêmes acteurs qu'au Débordement. Ils passent après les effets du joueur et ceux des ennemis quand l'écran est chargé ; deux lumières au plus par allié ; ni secousse, ni vibration, ni chiffre. Le relevé de fin ne compte que les dégâts du joueur de ce poste. Réglages : `coop.json > ally_fx_share` (0,6) et `ally_sound_db` (−6 dB). Au Débordement aussi, l'éclat d'un monstre prend la couleur du héros qui le frappe. Les gestes de l'hôte partent tels qu'il les a faits, dans la même trame que ceux d'un invité ; ils ne sont plus devinés. Les effets visibles des objets d'un allié (lames d'orage, orbites, traînées) se voient aussi, comme sa vitesse et sa cadence ; ils ne blessent rien chez celui qui regarde. Ceux qui partent à l'élimination attendent la mort annoncée par l'hôte. Tué par un effet d'objet, un ennemi n'en déclenche pas d'autre à l'écran : le réseau ne dit pas lequel a frappé.
- **N-50. Un allié à terre se retrouve de loin.** Stèle teintée et faisceau à la couleur de sa place (7 m), nom gardé avec « à relever » et la distance ; hors de l'image, une flèche pleine porte les mêmes mots. Un allié debout hors de l'image n'a qu'un chevron discret, sans mot, effacé face à un boss. Un joueur à terre n'a pas de repères. Les lieux fléchés gardent leur place, les alliés se rangent autour ; deux noms ne se couvrent jamais. Pas de cercle au sol autour de la stèle, à la différence de Godot (règle « aucun cercle plat ») : l'invite de relève dit quand on est à portée.
- **N-51. Sorti à temps d'une zone fixe, un invité n'est pas blessé.** Disques, couloirs et quartiers annoncés au sol (boss, Pétard, Fissureur, zones d'Élite) : à la fin de l'attente, le coup est annulé si le héros a quitté la zone. Pour un rayon qui dure (Alignement, jet de la Mère-Crachat), cela vaut à l'allumage ; y revenir blesse. Les ondes, scies, chaîne, charges, tirs et corps à corps gardent la règle de N-42.
- **N-52. La garde parfaite de Brèche garde la même fenêtre en ligne qu'en solo**, mesurée jusqu'à l'impact que l'invité voit. Une garde levée trop tôt bloque sans être parfaite. Contre Brèche, un coup attend donc tout le retard (50 ms de plus que pour les autres, `coop.json > guard_hold_max_ms`). Au-delà de 220 ms d'aller-retour environ (185 quand des paquets se perdent), l'attente plafonne : la fenêtre garde sa durée, mais il faut lever plus tôt.
- **N-53. Un allié se voit dans l'ordre où l'hôte l'a joué.** Geste, ultime, coup porté et mise à mort attendent la même image d'affichage : l'impact ne précède plus la lame. Un ultime se joue une fois, même si le paquet de sa jauge arrive avant ou après son geste. Ses propres coups restent immédiats, ceux qu'on reçoit aussi. La barre de vie d'un ennemi frappé par un allié baisse dès réception, un peu avant l'impact.
- **N-54. Seul un boss vaincu ouvre une offre à toute l'équipe.** Un joueur coupé à cet instant trouve la sienne à son retour. Autel, convoi et Faille ne servent que ceux que la partie désigne.
- **N-55. Une brûlure ne retarde pas une relève en ligne** ; un coup direct la met toujours en pause.
- **N-56. Le butin et l'XP des ennemis se divisent entre les joueurs de la vague en cours**, ceux qui ont servi à la composer : un joueur coupé cesse d'y compter dès la vague suivante.
- **N-57. La Nuit Néon tombe aussi chez l'invité**, après la même annonce ; à un retour en cours de partie, elle tombe tout de suite.
- **N-58. L'hôte seul décide qu'une Cape du Dernier Souffle sauve un héros.** L'invité montre le sauvetage (1 PV, onde, invulnérabilité) quand l'hôte l'annonce, pour lui comme pour ses alliés.
- **N-59. L'invité lit la même partie que l'hôte** : temps restant et nom de la vague, portes et coffres hors de l'écran, trajet du convoi, rareté et remise de l'étal, relances, offres de boss, touches des trois premières parties. La vague et le convoi viennent de l'hôte (protocole 106) ; portes et coffres se lisent sur ses propres repères. L'aide des touches suit le nombre de parties de son profil à lui.
- **N-60. L'invité qui relance le jeu retrouve l'horloge de l'équipe**, et son entrée ne se joue pas en plein combat. L'XP d'une bourse pleine lui est dite. Les vies ne s'affichent qu'en solo : à plusieurs, relèves et retours n'en consomment pas.
- **N-61. En ligne, le dernier coup d'une vague ne fige que son auteur.** Le temps est commun : personne ne l'arrête. Celui qui a vidé la vague sent la secousse entière, le recul de caméra et sa pose tenue 0,15 s (`feedback.json > last_kill`), les autres 40 % de la secousse. Chaque poste le juge pour son joueur.
- **N-62. Une récompense de boss passe devant les niveaux chez l'invité aussi**, sans jamais remplacer l'offre qu'il lit. Une relance offerte par un bonus n'y sert pas, comme en solo.
- **N-63. Un ennemi a la même apparence chez tous** : l'hôte annonce sa variante (teinte, carrure). Il recule autant sous les coups lourds de Sévère et de Brèche, et sous les coups renforcés du Fantassin, vus de loin que chez l'hôte.
- **N-64. Débordement en ligne : la partie est celle de l'hôte, l'invité la suit.** Il reçoit l'état (Fanaux, Brèches, vagues, Rancune), les faits et les monstres ; son directeur garde l'image, le son, le HUD et la fin, sans aucune règle. Son horloge vise le tick où l'hôte jouera sa trame : une Brèche s'ouvre pour lui quand elle s'ouvrira pour son coup.
- **N-65. Un coup d'invité sur un héros adverse est jugé là où il le voyait** : aller-retour, retard d'affichage et deux ticks, 150 ms au plus (fenêtre de duel : N-74). Tous les coups que son héros porte dans sa trame, échos de Demain-9 compris (Godot juge ces échos au présent : écart gardé, borné aux mêmes 150 ms, car l'invité les voit éclater sur cette place), pas ceux des projectiles. Hôte, bots et monstres jouent au présent.
- **N-66. Un joueur coupé est remplacé par un bot, et rien ne le protège.** Il retrouve son héros en l'état ; ni abri ni invulnérabilité, au contraire de la coop. Parti pour de bon, le bot garde sa place, ses cartes, sa forge et ses envois.
- **N-67. Personne ne bouge tant qu'un joueur charge.** L'horloge du Débordement attend ; en coop, la partie part sans attendre.
- **N-68. Ce que montre un joueur reste dans son camp.** Signaux, noms et flèches ne vont qu'à l'allié, et l'hôte ne transmet pas les signaux adverses. Écart voulu avec Godot, qui les envoie à tous.
- **N-69. Au salon, J1 et J3 affrontent J2 et J4**, rangés par camp, bots aux places libres. Deux amis seuls sont donc adversaires, comme dans Godot. À revoir : choisir son camp.
- **N-70. Difficulté et carte du Débordement vont avec le mode** : dites au salon, pas proposées.
- **N-71. L'hôte qui abandonne donne la victoire au camp d'en face** ; l'invité qui quitte laisse un bot. Au bilan, « Rejouer » et « Salon » ramènent au salon du groupe, « Menu » quitte la session.
- **N-72. Le titre d'une offre suit les cartes montrées** (U108) : après un refus, il ne dit plus « boss » au-dessus de cartes de niveau.
- **N-73. Un joueur parti pendant le chargement du Débordement devient un bot, avec le même héros** : les autres l'ont déjà assis.
- **N-74. Entre héros, la Brèche est jugée au présent, à deux ticks près** : l'horloge de l'invité vise déjà ce tick. Personne n'est blessé longtemps après la fermeture. Seule la place des héros est rembobinée (N-65).
- **N-75. Rancune et envoi en attente des deux camps restent dans l'état envoyé à tous.** Rancune et menu y étaient déjà dans Godot, et l'écran normal ne montre que les siens. À séparer par camp avant toute partie classée.
- **N-76. Un coup reçu sans étourdissement porte un drapeau** (`FBSNetHit::Plain`) : son, étincelles et flèche partent chez l'invité à la réception. Avec étourdissement, c'est l'accusé qui les joue. Jamais les deux, jamais aucun : chaque étourdissement a un numéro que l'accusé répète (`BSNetHurtTale.h`), et à fort délai celui d'un étourdissement déjà fini joue le bruit seul. Vaut aussi en coop, sous super-armure, vibration comprise.
- **N-77. Un bot qui remplace un joueur se voit chez tous** : ni nom ni flèche de joueur, et « bot » au bilan. L'hôte qui abandonne est prévenu qu'il arrête la partie de tous.
- **N-78. Un monstre ramené dans la cour se pose d'un coup chez l'invité**, coop comprise : au-delà de `coop.json > enemy_snap_m` par tick au sol, l'ancienne place tient jusqu'à la nouvelle. Même règle pour un héros relevé (`net.json > replica_snap_m`). Une chute ou un saut de boss continue de se voir.

## 10. Alignement final sur Godot

Tranché le 2026-12-24 par le fil « Réécrire Best Slayer sous Unreal », à partir de la comparaison du contrôle AAA (E73 à E89, B29 à B36, C50 à C55, H62, H63).

- **G-01. Les héros traversent les ennemis, pas les cubes du Grand Recycleur** (E73).
- **G-02. Un boss change de cible comme un ennemi** (B29) : distance, coups récents, dégâts, garde de Brèche. Jamais pendant une préparation ou un coup.
- **G-03. Un mur arrête toute zone de dégâts** (E75, C52), ondes de choc comprises. Seules passent les attaques listées dans `area_cover.exempt_tags` : le pilon du Contremaître et sa chute en font partie, comme dans Godot (B37).
- **G-04. Le crochet du Contremaître traverse le décor** (B32), comme dans Godot : il frappe tout le couloir annoncé.
- **G-05. Les deux boss d'un Double Boss entrent ensemble** (B31). Le second sort de terre ; la porte et la caméra restent au premier.
- **G-06. Un objet déjà au maximum ne s'achète pas** (E88) : refus, or gardé.
- **G-07. La manette vibre de la force de la secousse**, une fois par coup et non par cible (C50). Règle étendue aux quatre héros.
- **G-08. L'XP d'un ennemi est arrondie avant le multiplicateur d'Élite** (E82), comme Godot.
- **G-09. Fin de vague par un allié : 40 % de la secousse, sans arrêt sur image** (E89).
- **G-10. L'Astrarique fermée le dit dans sa barre de vie** (B34) : voile violet, hachures, « PROTÉGÉE · DÉGÂTS ×0,1 », puis « OUVERTE ! FRAPPE ». Le mot sous la jauge de déséquilibre disparaît.
- **G-11. La musique de combat a trois couches** (S08), au-delà de Godot qui joue une piste unique. ~~Les dix thèmes CC0 sont séparés en fond, batterie et brillance ; réunies, elles redonnent la piste d'origine.~~ (remplacé par Q-62) La batterie et la brillance montent en continu avec le combat ; la vague la plus calme reste plus vive que la pause, l'entrée d'un boss coupe la batterie. Réglages : `audio_cues.json > audio_overlay > music_score`, à la place des seuils d'`audio.json`, que Godot n'a jamais fait entendre. Retour en arrière thème par thème : supprimer ses trois fichiers de `unreal/BestSlayer/Audio/music/`.
- **G-12. Les matières de combat sont préparées au lancement de la carte** (R05), derrière l'accueil ou l'entrée du héros. Toute nouvelle matière posée en combat s'ajoute à `presentation.json > warmup`.

## 11. Passe de qualité sans PC (24 au 26/12/2026)

Rien ici n'a été vu en jeu : mesures, calculs et aperçus du cloud seulement. Sauf mention, les fichiers sont dans `unreal/BestSlayer/Data/` ; `reglages/` s'ajoute par-dessus les données de Godot, et `-BSSansReglages` le coupe.

### Règle générale
- **Q-01. Unreal a ses propres réglages, sans toucher Godot.** La copie fidèle était finie ; le jeu devait gagner en qualité sans perdre sa référence. Remplace D-23. `reglages/README.md`.
- **Q-02. « Ton tueur » est retiré à la demande du créateur** ; ne pas le reproposer.

### Commandes et caméra
- **Q-03. Le dernier appui reste en mémoire 11 ticks (0,18 s), compétence et ultime compris.** Assez pour couvrir une réception, trop court pour jouer un geste oublié. Remplace D-18. `reglages/hero_controller.json > input`.
- **Q-04. Une charge relâchée trop tôt donne le coup suivant du combo.** Un clic un peu long ne perd plus son tour. Même fichier.
- **Q-05. Un pas vers la cible, arrêté à 0,9 m**, devant un mur, un vide ou une zone qui blesse. Pas pour la Sévère, qui se bat de loin. `hero_controller.json > aim`.
- **Q-06. Frappe au rebond** : recliquer 2 à 9 ticks après l'impact chauffe l'arme, trois crans au plus, puis le finisher devient la Trempe. Facultatif : marteler marche comme avant. `hero_controller.json > rebound`.
- **Q-07. Verrouiller une cible : A en AZERTY, R3 à la manette.** Le verrou tourne le regard, jamais le tir contre un joueur. Son repère est une pince de forge ivoire, sans couleur réservée. `hero_controller.json > lock`.
- **Q-08. À la manette, les envois du Débordement passent sur L3 tenu.** R3 sert au verrou, comme ailleurs. Une touche déjà choisie par le joueur est gardée.
- **Q-09. Face à un géant, la caméra recule, puis descend, puis élargit le champ en dernier**, car le champ déforme (option « Cadrer les géants »). Un corps collé à l'objectif s'efface de cette vue seulement.

### Coups et corps
- **Q-10. Le coup fort garde tout son arrêt ; les coups légers se partagent 90 ms par seconde**, 290 au total, contre les saccades. La cible recule de 7 cm et la secousse suit l'axe du coup. `reglages/feedback.json > hitstop_tiers`.
- **Q-11. Un coup reçu allume le point touché, pas tout le corps** (0,015 partout, 0,03 en critique, éclat sur 90 cm). `feedback.json > rim`.
- **Q-12. Les pieds suivent la vitesse réelle et le corps plie par la colonne.** C'est la seule façon de ne pas glisser. `animation.json > body_motion`.
- **Q-13. L'annonce d'un coup monte le long de l'arme** et atteint la pointe quand il part : on lit ce qui frappe et quand. `animation.json > strike_glow`.
- **Q-14. Cape du Fantassin, pans de Sévère et voile de Demain-9 simulés.** Rien pour Brèche, dont la tunique est une plaque, ni pour la foule, trop chère. Remplace H-07. `etoffes.json`.

### Ennemis
- **Q-15. Un ennemi touché sursaute 0,16 s, ou 0,42 s sur un coup final.** Un coup léger ne casse jamais une attaque annoncée ; la répétition endurcit. `reglages/enemies.json > ai.hit_reaction`.
- **Q-16. Tanks et Élites ont quatre plaques d'acier à faire tomber**, puis restent étourdis 1,5 s ou 1,1 s. On compte des plaques, pas une barre de plus.
- **Q-17. Chaque type apprend une deuxième attaque, une nouveauté par vague** : 9 Faucheur, 11 Tank, 12 Pétard, 13 Tireur, 14 Fissureur, 16 Volant, 18 Soigneur. `enemies.json`.
- **Q-18. Trois ennemis nouveaux retournent une habitude** : l'Arpenteur vise ton esquive, le Bourdon ton rythme, le Glaneur l'ordre de tes victimes. Vagues 3, 10 et 15, mélangées par la graine ; 3 et 6 en partie courte. Pris sur le budget de la vague : plus de variété, pas plus d'ennemis. `reglages/arena_waves.json`.
- **Q-19. Quatre affixes d'Élite changent une règle, pas un pourcentage** : Permutant, Rémanent, Parasite, Galvanisant. Pas proposés au Champion du Débordement. `enemies.json > elite.affixes`.
- **Q-20. Une Élite porte dans le dos les armes de Slayers tombés.** Le signe tient à la silhouette, pas à la lumière. `trophees_elite.json`.

### Boss
- **Q-21. Rester collé à un boss, ou dans son dos, n'est plus un abri.** Après 1,8 s, il répond par une riposte annoncée, une devant et une derrière pour chacun. `reglages/bosses.json > contact`.
- **Q-22. La phase 2 ajoute une règle** : les Rigoles se rallument pour le Contremaître, l'Écho rejoue l'attaque pour l'Astrarique.
- **Q-23. Difficile et Cauchemar rendent les boss plus pressants, pas seulement plus solides** : PV ×1,1 et ×1,15, dégâts ×1,2 et ×1,4, patience ×0,7 et ×0,35. En Cauchemar, les attaques s'enchaînent. `arena_waves.json > difficulties`.
- **Q-24. Un seul coup de boss ne prend jamais plus de 60, 65 ou 70 % des PV max** selon la difficulté. La presse du Recycleur tuait à pleine vie.
- **Q-25. Le boss final se tire parmi les quatre**, 95 000 à 149 000 PV selon lui (voir Q-67). L'Astrarique peut aussi venir à mi-parcours, à 65 % de ses PV. Remplace D-13 et D-14. `arena_waves.json > modes.complete`.
- **Q-26. À l'arrivée d'un boss, les survivants fuient en laissant leur XP.** L'entrée dure 2,5 à 2,7 s s'il est déjà connu, et le regard se rend au premier geste. Complète D-17. `bosses.json > arrival_short, retreat`.
- **Q-27. Jouer à plusieurs ouvre des bonus contre les boss, jamais des conditions** : libérer un allié, prendre en tenaille. `bosses.json > coop`.

### Partie, forge et Foyer
- **Q-28. La difficulté suit l'horloge ou les vagues, la plus avancée des deux** (1,06 min par vague), et la rage part 5 min après l'entrée du boss final, plus à 30:00. Aller vite ne vide plus l'arène, être lent n'est pas puni deux fois. `arena_waves.json > modes.complete`.
- **Q-29. 24 mutations de geste à la forge, en paires « l'une ou l'autre », deux par partie.** Chacune change un geste, pas un chiffre. `reglages/forge.json`.
- **Q-30. Le Brasier brûle une carte contre un geste ; la Dette efface un coup mortel contre 12 % de PV max.** Cendre et poussière servent enfin à quelque chose. `forge.json > burn, debt`.
- **Q-31. L'or paie des relances de cartes, 50 puis ×1,2 à chaque fois (voir Q-77).** Il en restait toujours trop. `forge.json > reroll`.
- **Q-32. 12 cartes croisées, proposées seulement si le joueur a déjà les deux familles.** `reglages/loot_items.json`.
- **Q-33. Un objet n'arrête pas deux fois un ennemi en 2 s**, et les dashs offensifs ont leur propre délai. Sinon, dasher en boucle battait le combo.
- **Q-34. Le Foyer : ce qui te tue donne une braise de sa couleur.** 72 paliers, trois au plus par partie, aucune puissance brute. Les braises suivent les vagues terminées, sinon mourir exprès payait ; une graine rejouée paie moitié moins. La partie courte en donne aussi et compte au profil, avec son record à elle : l'ancien record reste à la partie complète (S-10). `foyer.json`.
- **Q-35. Banc d'épreuve : huit épreuves choisies par le joueur**, qui changent des règles. Au salon, l'hôte coche et chacun gagne ses poinçons. `reglages/mutators.json`.
- **Q-36. Après trois défaites, la première offre contient une carte de survie.** `foyer.json > secours`.
- **Q-37. Le K.O. nomme le tueur et dit comment le battre.** La leçon revient au chargement et avant la vague où il ressort.
- **Q-38. En coop, un joueur à terre garde 50 % de l'XP ramassée par les autres** : il ne décroche pas. `reglages/progression.json`.
- **Q-39. Les PV du boss se recalent si un joueur part ou revient**, à la même part de barre. Remplace N-07. `bosses.json > coop`.
- **Q-40. Pas de suspension en coop** : la sauvegarde vit chez l'hôte, et des gains pourraient compter deux fois.

- **Q-65. L'arène se transforme après chaque boss** (choix de Juan David, 2026-12-26). Chaque boss vaincu en milieu de partie laisse son piège jusqu'à la fin :
  marteaux du Contremaître, fosses de la Mère-Crachat, pylônes de l'Astrarique. Places tirées de la graine, sans toucher aux autres tirages. Les pièges ne frappent
  que pendant les combats, annoncent leurs coups, et blessent bien plus les ennemis que le héros. Un ennemi poussé dedans compte pour celui qui l'a poussé
  et y perd 3 fois plus de vie (une Élite 1,5 fois, un boss pas plus), avec un éclat d'or et un son à part : c'est la poussée qui paie, pas l'attente ;
  un ennemi attiré compte une fois sur deux pour le héros qu'il poursuivait. Les trois pièges ont un rythme : annonce, coup, repos. La fosse déborde 2 s puis se
  calme, et prend au plus 16 % de la vie d'un ennemi par débordement, 48 % s'il a été poussé. Tous pièges confondus, un boss perd au plus 5 % de sa vie par combat. Attendre à côté
  d'un piège rapporte toujours moins que combattre (test `ArenaShift.WaitingNeverBeatsFighting`). Une partie reprise retrouve les mêmes pièges aux mêmes places.
  Valeurs : `Data/arena_mue.json` (`on: false` : l'arène ne change jamais). Écarté : changer la lumière générale (à juger d'abord sur le PC).

### Débordement et réseau
- **Q-41. Rejoindre un ami par un code court**, sans serveur ni compte. Un code Internet reste masqué, car il contient l'adresse de la maison.
- **Q-42. 15 objets de duel sur 19 en jeu, une attaque, une défense et une spéciale par offre.** Trois sont écartés faute d'effet visible ou en double, un l'était déjà dans Godot. Chaque prise adverse affiche son nom et sa parade ; tenir Tab montre la liste. `reglages/pvp_items.json`.
- **Q-43. Un envoi s'annonce 2 s au lieu de 0,6 s**, pour laisser le temps de se placer. Il se choisit en deux temps : trois familles, puis quatre envois au plus. `reglages/pvp.json > sends`.

### Interface et textes
- **Q-44. La vie est une lame d'acier à droite du héros**, ivoire puis rouge, jamais verte : le vert est réservé aux tirs ennemis. Remplace D-33. `UI/Hud/BSRunHudGauges.h`.
- **Q-45. Le HUD s'efface après 4 s de calme, et une seule annonce passe à la fois**, par priorité, jamais au centre pendant un boss. `reglages/hud.json > comfort, announce_queue`.
- **Q-46. Sept barres d'ennemis au plus**, neuf le temps d'en finir une. À 30 ennemis, plus rien ne se lisait. `hud.json > foe_bars`.
- **Q-47. Confort** : textes de 100 à 150 %, appuyer au lieu de maintenir, sons écrits, jeu ralenti jusqu'à 80 % en solo.
- **Q-48. Chaque écran a sa matière et son lieu** : ardoise, bois, fer, drap, cuir, un seul bouton de cuivre. Pas de papier ni de crème, choix du créateur.
- **Q-49. Les cartes montrent l'objet au moment où il agit** : le nom et la rareté sont déjà écrits. `reglages/ui/cards/`.
- **Q-50. Super rare devient #cc9eff** : distinct de Rare, même en vision rouge-vert, et assez loin d'Unique. `loot_items.json > rarities`.
- **Q-51. Le jeu dit « tu » partout.** Remplace V-58 et V-38. `reglages/i18n/fr/`.
- **Q-52. Le jeu se lit en français ou en anglais**, selon la langue de Windows, au choix dans Options, Confort. En ligne, chacun garde la sienne. Remplace la fin de S-27. `reglages/i18n/en/`.

### Image
- **Q-53. Le contour des personnages suit la caméra, et sept types sombres ont leur lampe de face.** Une lumière fixe laissait la moitié des vues à contre-jour ; le contour seul laissait les corps sombres noirs. Remplace A-33, FX-04 et la fin de F-11. `contour_personnages.json`.
- **Q-54. Trois étages d'effets : danger, frappe, ambiance.** L'ambiance perd la moitié de sa lumière à moins de 4 m d'un danger ; un danger n'est jamais retiré. `vfx.json > hierarchy`.
- **Q-55. Chaque boss a sa matière de près**, collée au corps. En qualité Basse, elle s'éteint. `matieres.json`.
- **Q-56. Le sol raconte l'arène** : moule du Contremaître dans les dalles de J-12, méridienne de la Cour, « 12 » du Radôme, centre calme pour les zones de danger. La Faille violette reste dans le ciel de nuit : au sol, le violet annonce un danger.
- **Q-57. L'image se règle sur le PC au premier lancement**, puis la finesse 3D baisse seule si la cadence chute, jamais les textes. `profils_machine.json`.
- **Q-58. Au loin, un ennemi perd du détail à 12 puis 22 m, mais garde toutes ses images quand il frappe.** `foule_lointaine.json`.

### Son et musique
- **Q-59. Le pas sonne quand le pied se pose, et chaque héros a sa voix sans mots.** Sévère flotte : on entend sa robe. Pas de répliques parlées. `audio_cues.json > audio_overlay > bodies, voices`.
- **Q-60. Le reste s'écarte devant une annonce : 10 dB, 3 dB pour les coups du joueur.** Une annonce qui vise le joueur ne baisse jamais. `audio_overlay > fx_push, danger`.
- **Q-61. Chaque ennemi et chaque attaque de boss a son registre** : on sait qui frappe, et quoi, sans regarder. `audio_overlay > enemy_telegraphs`.
- **Q-62. Entre deux vagues, la batterie s'arrête et le morceau reste clair.** Remplace le découpage de G-11. `audio_overlay > music_score`.
- **Q-63. Un motif de sept notes, « le Rallumage », relie le hub, les boss et les fins** ; à la défaite, la dernière note manque. Chaque boss a aussi sa musique de dernière phase (`music_score > finale`).
- **Q-64. Mode nuit et mono dans Options, Son** ; les sous-titres de sons sont proposés à la première visite.

### Équilibre
- **Q-66. Un seul banc joue les vrais kits**, coup par coup ; plus de formule à part. Entre deux héros, 1,25 au plus en moyenne de partie, 1,3 aux vagues 1, 5 et 10 ou quand dix ennemis poursuivent. `BSBalanceSimTest.cpp`, `BSKitBench.h`.
- **Q-67. Une partie dure 13 à 25 min, le boss final 150 s (110 à 210).** Mieux vaut finir à 13 min qu'allonger les pauses, 8 s. Boss final : 95 000 à 149 000 PV (corrige Q-25). `arena_waves.json > modes.complete`.
- **Q-68. Une vague garde ses 65 s, les PV montent de 0,62 par vague.** À 46 s, le joueur lent n'en finissait qu'une sur quatre et l'arène débordait. `arena_waves.json > health_growth_per_wave`.
- **Q-69. Une seule attaque de dash entière toutes les 3 s**, les suivantes s'essoufflent, et cela se voit et s'entend. Dasher en boucle battait le combo ; esquiver reste gratuit. `reglages/heroes/*.json > dash_attack.tire_*`.
- **Q-70. L'écho de Demain-9 mûrit à la moitié du délai** : faible trop tôt, fort au bon moment, entre les deux si l'ancre est oubliée. Le joueur lent y gagne sans dépasser le bon rappel. `demain_9.json > skill.departure_echo, sweet_mult, early_mult, lost_mult`.
- **Q-71. Sévère a une bonne distance, 5,2 à 8,2 m** : son tranchant s'allume, +15 %. Ailleurs, elle reste entre -13 et +8 % de sa moyenne. `severe.json > attack.edge_*`.
- **Q-72. Lancer sa compétence ne fait jamais perdre un joueur lent** : l'ancre oubliée rentre seule, et Brèche lance ses remparts d'un clic en garde. Test `Equilibre.JoueurLent`.
- **Q-73. Les bonus de compétence s'arrêtent à ×1,5.** Au-delà, ils écrasaient l'arme et les objets. `stats.json > skill_damage_mult.soft_cap`.
- **Q-74. Finir une voie d'arme donne +12 % de dégâts.** Trois plans d'achat se valent à 10 % près ; acheter au hasard rend le boss final au moins 5 % plus long. `forge.json > mastery`.
- **Q-75. Chaque mutation a un prix écrit, et une paire oppose boss et foule.** La deuxième coûte 330 or : on choisit, on n'empile pas. `forge.json > mutations`.
- **Q-76. Dette de la Faille ou Dette de l'ombre, jamais les deux.** L'ombre prend 15 % des PV max tout de suite, contre +12 % de dégâts et un poing d'ombre tous les 8 coups. `forge.json > debt.pact`.
- **Q-77. La relance de cartes coûte 50 or, puis ×1,2** (corrige Q-31). À ×1,5, l'or restait. `forge.json > reroll`.
- **Q-78. En duel, 27 % d'avance au plus, 30 % de retard au plus**, approche comptée. Les correctifs restent entre 0,85 et 1,25 : au-delà, c'est le kit qu'il faut changer. `pvp.json > hero_damage_dealt, hero_damage_taken`.
- **Q-79. Banc court à chaque suite, banc long pour régler.** Sur 12 parties, un héros varie de 10 % : le court juge les quatre ensemble. `BS_BANC_LONG=1`, puis `BS_ESSAI="clé=valeur"` pour essayer sans recompiler.

### Dernière passe d'image (audit du 25/12 : 7,6/10)
- **Q-80. Les gestes s'écrivent dans les données, par-dessus les clips.** Aucun import à réussir de plus. L'ultime du Fantassin devient un vrai geste ; Sévère, Brèche, Demain-9 et les boss engagent bassin et buste. Aucun dégât décalé. `gestes.json`, `boss_gestures.json`.
- **Q-81. Aucun coup ne peut redevenir une pose fixe** : 100 coups contrôlés (ampleur, instant, corps, silhouette noire à 15 m). `BestSlayer.Body.Amplitude*`.
- **Q-82. Un danger au sol, ce sont des dalles qui se lèvent**, taillées à la limite qui blesse. Un disque peint reste un disque. La part levée dit le temps restant. `vfx.json > broken_ground`.
- **Q-83. L'annonce reste tant que le coup blesse** : Volant, bélier, crochet, aimant, scies. Le bond du Faucheur n'a sa bande que chez l'Élite : une par Faucheur saturerait le sol.
- **Q-84. Demain-9 a une nacre rose, mauve et pêche**, prise à son pan de tissu. Chaque ennemi laisse ses propres débris. `vfx.json`.
- **Q-85. Les pièges d'arène récompensent la poussée** (suite de Q-65) : un ennemi poussé y perd trois fois plus, attendre au bord rapporte peu, un boss y perd 5 % de sa vie au plus. `arena_mue.json`.
- **Q-86. En foule, trois rangs de lumière** : qui attaque, puis boss et Élites, puis ceux qui attendent. Rien ne change jusqu'à 12 ennemis. `contour_personnages.json > rangs`.
- **Q-87. Un grand corps qui attend devant le boss s'efface.** Jamais s'il attaque, vient d'être frappé ou est à moins de 4 m du héros.
- **Q-88. Un boss ne s'éclaire que dans une limite propre à lui** : trop clair, le Contremaître perdait ses teintes validées. Sa taille et sa place visible comptent plus que sa clarté.
- **Q-89. Turquoise au seul Fantassin, violet à la seule Faille.** Liens d'Élites en laiton, aura de Brèche en ivoire. Le Pétard est orange, le Faucheur vraiment rouge. Un contrôle refuse une couleur d'écran servie comme linéaire : `check_couleurs.py`.
- **Q-90. Tank, Tireur et Pétard resculptés en Blender**, mêmes os, mêmes clips, même silhouette. Aucun service payant. `tools/blender/enemy_trio.py`.
- **Q-91. Cour des Astres Morts : un vrai après-midi le jour, et au sud le registre des astres**, un mur de lampes mortes dont une seule brûle encore. Radôme : ombres bleues, pour que le feu ressorte.
- **Q-92. Deux zones qui se croisent : la première à tomber garde le terrain commun.** L'autre garde au moins 70 % de sa force ailleurs. À moins de 0,08 s d'écart, aucune ne s'efface. `BSBrokenGround.cpp`.
- **Q-93. Le bord d'un danger est cassé, inégal, avec des dents de pierre au pied des corps.** Un cercle régulier trahissait le calcul. La surface qui blesse reste toute couverte.
- **Q-94. L'ultime du Fantassin a deux temps** : une grande lame suit l'épée, puis la pierre éclate au retour au sol. Moins de lances, plus grosses.
- **Q-95. En foule, la carrure compte autant que la lumière.** Tank en acier bleu, Mère-Crachat verte, moins de rouge : chacun garde sa teinte de danger. Un ennemi qui attaque reste plus net que celui qui attend.
- **Q-96. Les petits corps comptent ensemble devant le boss.** Seuls, ils ne le cachent pas ; à trois, si. Ils s'ouvrent alors tous. Un attaquant garde toujours 60 % de son corps. Un ennemi qui attend n'en garde que 30 %, ou 45 % à moins de 4 m du héros. `BSCrowdRank.cpp`.
- **Q-97. La bannière du Glaneur Élite s'assourdit tant qu'il attend.** Elle attirait l'œil avant les vraies menaces. Elle reprend toute sa force dès qu'il attaque.
- **Q-98. Le contrôle `horde` reste rouge, aucun seuil baissé.** 38 dépassements sur 56 vues. Le juge en voit peu à l'œil, mais la mesure reste stricte jusqu'au PC. À reprendre : boss à 52 % dans un coin de la Cour, foule peu détachée au Radôme, Tank vitreux en Fonderie ouest.

### Parité avec Godot (30/12)

- **Q-99. Un boss mort tombe de son poids, par un calcul à nous.** Le moteur physique d'Unreal demanderait des réglages faits à la main dans l'éditeur, et la chute changerait d'un PC à l'autre. `BSBodyFall` est pur et sans hasard : la même mort donne la même chute partout, et le cloud la teste. Réglages : ceux de Godot, plus des blocs rigides.
- **Q-100. Le fracas suit le corps, pas l'horloge.** Poussière, secousse, cratère et flaque attendent que le corps touche vraiment le sol. Une chute qui n'en finit pas ne retient jamais la fin de partie plus de 4 s.
- **Q-101. Le grappin lance la vraie chaîne.** Ses maillons s'allongent avec des copies du même modèle, et la pointe du crochet se tourne vers le sol pour mordre. Au moulinet, elle va devant.
- **Q-102. Le Contremaître bascule plus fort que dans Godot** (6,5 m/s au lieu de 3,5). Sinon il s'effondre plié sur ses genoux ; là, il s'étale face contre terre avec deux chocs nets.
- **Q-103. Le décor perd ses couleurs dans toutes les arènes.** Godot ne le fait qu'à la Cour. Ici la Fonderie, le Radôme, la Cour et le Débordement suivent la même rampe (1 à 0,72 en 25 minutes), pour que les coups ressortent dans les longues parties. Héros, ennemis, effets et interface gardent leurs couleurs. Le hub n'est pas touché.
- **Q-104. Retenu par un mur, un boss mort ne frappe qu'une fois.** Le second fracas prévu devient un affaissement à 35 % de sa force.
- **Q-105. En partie rapide, les quatre boss finaux durent à peu près autant.** Godot leur laisse leur vie de base : Astrarique tombait en 13 s et le Grand Recycleur tenait plus de 7 minutes. Visé : 60 à 90 s. Vies posées dans `reglages/arena_waves.json` (17 000 Mère-Crachat, 13 000 Recycleur, 15 000 Astrarique, après trois mesures sur le PC ; la troisième, avec 16 000 et 17 500, à 51-87 s, 64 s et 104 s ; Contremaître inchangé). La partie complète ne bouge pas.
- **Q-120. Le Fantassin d'Unreal n'a plus de cape soudée.** Demande de Juan David du 31/12 : partir de son modèle sans cape, la cape se modélisera par-dessus. Le corps, ses 42 000 triangles et ses cartes 4K dépassent la norme des héros, en connaissance de cause (un seul à l'écran, vu de près). L'épée passe dans la paume (6 cm plus bas que dans Godot, qui la tenait dans le dos de la main) : traînée et aura suivent. En attendant la cape, rien n'est simulé et le bras gauche n'est plus bridé.
- **Q-121. Vulcain n'est plus un robot forgeron** (Juan David, 31/12 : « horrible », et plus de forge hors de l'arène de la Fonderie). C'est un vieux demi-dieu déchu, peint façon splash art, qui veille sur les armes et grave une entaille par ennemi. Sa lueur est blanc lunaire : le turquoise reste au Fantassin. Ses phrases ne parlent plus d'acier. `Data/lieux/vulcain*.png`, `tools/vulcain_buste.py`.

### Plaisir de jeu (1/1/2027)

- **Q-130. L'arène se remplit dès les premières secondes.** 15 ennemis au plus au départ, renforts sous 70 % du plafond, jamais plus de 60 vivants ; les petits ennemis portent moins de PV, de dégâts, d'XP et d'or. La vague s'achève quand il en reste cinq. Pauses : 3,5 s en partie rapide, 4 s en complète, 5 s avant un nouvel ennemi, 8 s en coop. Interagir pendant une vague réserve le Forgeron. Partie complète visée : 12 à 25 min. Le Débordement garde ses anciennes valeurs. Met à jour Q-67, Q-68, HF-1, HF-25, N-18 et N-40. `reglages/arena_waves.json > modes.*.rhythm`.
- **Q-131. L'étourdissement d'un boss est rare et se récompense.** Premier seuil 160, +45 % à chaque fois, plafond ×2,4 ; jauge figée pendant l'étourdissement. Le boss s'effondre, et le joueur a droit à une exécution avec la touche d'attaque : 5 % des PV max, héros intouchable, 15 % de l'ultime rendus, décidé par l'hôte. Le coup frappe le torse, l'image s'arrête 70 ms puis ralentit 0,47 s. Ni or ni XP. Vies ajustées : 6 000 / 16 500 / 14 000 / 14 000 en rapide, 160 000 / 126 000 / 147 000 / 104 000 en complète (Contremaître, Mère-Crachat, Recycleur, Astrarique ; remplace Q-105). Écart voulu avec Godot. Le Débordement ne change pas. `reglages/bosses.json > execution`.
- **Q-132. Le violet est réservé à la Faille.** Brèche est ivoire, Demain-9 citron, l'Astrarique vert-de-gris, chiffres et contours compris. Le signe d'exécution est ivoire : l'or reste aux récompenses. L'orange reste au feu, les étincelles de métal sont blanc chaud. Un type de dégâts propre à un héros garde sa couleur (`impact.hero_own_type`), et la rareté « super rare » garde son violet, sur les cartes seulement.
- **Q-133. Un effet ne cache jamais le combat.** Il s'efface à moins de 330 cm de la caméra, une lame dure 0,55 s au plus. Un balayage montre au plus deux coups pleins. Près d'un danger, l'ambiance tombe à 20 % sur 5 m. Seule la fin de combo a sa propre lame. Un ultime se dessine en lames, lances ou pierres, jamais en particules, et sa lumière reste autour du coup. `vfx.json > clear_view`.
- **Q-134. Une transformation se voit à l'arme et au coup.** Les quatre éveils et l'Arcaniste ont chacun leur arme, leur coup et un geste. Le geste est payé par des valeurs retirées : jamais plus de 105 % de l'ancien total, testé. `formes_armes.json`.
- **Q-135. Dès le niveau 9, toute offre normale contient une carte à effet.** Elle remplace la carte ordinaire la moins rare sans décaler les tirages suivants. La carte dit en une phrase ce qui change. Le bilan n'attribue à un objet que ce que son propre effet a infligé.
- **Q-136. Un boss ne s'efface qu'autour du héros.** Effacé en entier, il disparaissait au corps à corps et pendant son exécution. Le trou suit le corps que l'on voit, bond compris. `FBSAaaHole`, Le trou est franc, et ce qui est derrière le héros reste plein. `M_AaaFade > HoleX, HoleY, HoleW, HoleH, HoleZ`.
- **Q-137. Boss à genoux : la caméra revient vers le héros.** Elle cadre le buste du boss, ne suit plus son arme ni sa taille debout, et garde 30 % du recul de combat. Le héros passe de 18 à 25 % de l'image. `FBSBossFraming::Kneel`.
- **Q-138. Un boss étourdi se lit à terre, et sa fenêtre se vide.** Contremaître : genou, poing et marteau au sol, hors du passage du héros. La jauge « Étourdi » descend avec le temps qu'il reste ; les marques d'Emprise s'effacent devant le signe d'exécution. Le morceau de vie arraché brille 1,4 s. Les 5 % de PV de l'exécution ne bougent pas : à 8 %, les combats sortaient de la durée voulue.
- **Q-139. Le héros passe avant tout ce qui l'entoure.** Ses pieds restent dans l'image même quand le torse à frapper est très haut : le boss cède. La poussière d'un coup de boss s'éclaircit entre la caméra et lui, et reste pleine autour. Le trou ouvert dans le boss suit la profondeur du corps en plein bond. Les fissures d'Emprise ne se tracent plus sur un boss (les marques au-dessus de lui restent). La chaîne d'un boss à terre s'affale sans fouetter ; elle ne compte plus comme son corps quand la caméra décide de l'effacer.
- **Q-140. Rien d'opaque ne se pose sur le héros.** Débris et dalles sans danger rentrent quand ils passent devant lui ; les dangers, eux, restent pleins. L'ouverture dans un boss a un bord net et coupe jusque derrière le héros. Boss à terre : l'image redescend s'il le faut pour garder ses pieds, même si le joueur regarde haut. Exécution du Fantassin : lame presque blanche et étincelles de métal chaud, pour ne plus se confondre avec son turquoise. Le Contremaître ne perd plus de cerclage.
- **Q-141. Un boss a du poids.** À la fin de l'étourdissement il se relève presque une seconde avant de bouger ou de frapper (`selection.rise_time`, 0,9 s). Mort, le Contremaître tombe plus vite et plus lourd, avec de la poussière à chaque impact au sol (`model.ragdoll.gravity_mps2`, `landing_fall_mps`) ; sa chaîne tombe sans fouetter (`shatter.chain_ground.most_mps`). Les boss sombres (Contremaître, Grand Recycleur) reçoivent la même lampe de visage que les Élites sombres. La blessure d'exécution dure deux fois moins longtemps. Aucune marque d'Emprise sur un boss mort.
