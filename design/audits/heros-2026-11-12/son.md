# Audit du sound design des 4 héros — 2026-11-12

> Audit en lecture seule (aucun code, aucune donnée, aucun son modifié). Auteur : sound-designer (agent).
> Les choix de palette (section 5) et les réemplois de fichiers (section 4) sont des **propositions** : la direction
> audio et le créateur tranchent. Les volumes proposés sont des points de départ à régler à l'oreille.

## 0. Méthode et limites

- **Lu en entier** : `assets/data/audio.json`, `design/gdd/sons-et-musique.md`, `design/gdd/feedback-et-juice.md`,
  ADR-0013, `src/core/audio_service.gd`, `src/core/audio_voice_model.gd`, `player.gd`, `roster_kit.gd`,
  `severe_crescents.gd`, `boomerang.gd`, `demain_kicks.gd`, `hero_roster.gd`, `roster_animator.gd`, `hero_animator.gd`,
  `rust_marks.gd`, `ultimate_gauge.gd`, `enemy_base.gd`, `combat.gd`, `src/ui/hud.gd`, `default_bus_layout.tres`,
  `tools/audio/build_sfx.py`, `gen_severe_sfx.py`, `sfx_manifest.json`, `sfx_sources.json`, `assets/audio/CREDITS.md`,
  `tests/unit/audio/audio_coverage_test.gd`, les 4 fiches `assets/data/heroes/*.json`.
- **Limite d'outillage** : cette session n'avait pas de terminal (ni `grep`, ni `find`, ni `ls`). Conséquences :
  1. l'inventaire des `Audio.play` couvre les fichiers ci-dessus, pas tout `src/` (un appel dans `wave_manager.gd`,
     le hub ou un script d'objet a pu m'échapper) ;
  2. la présence des sons a été vérifiée un par un via leur `.wav.import` : 53 des 55 fichiers déclarés confirmés
     (`enemy_die_2/3` non sondés, hors héros) ; un fichier orphelin présent sur le disque mais cité nulle part
     n'a pas pu être détecté. À compléter par `find assets/audio -type f | grep -v _local | sort`.
- `demain_kicks.gd` ne contient **aucun** appel audio (poses d'animation seulement).
- Abréviations : P = `player.gd`, RK = `roster_kit.gd`, SC = `severe_crescents.gd`, BM = `boomerang.gd`,
  AS = `audio_service.gd`, VM = `audio_voice_model.gd`. « P:936 » = ligne 936.

## 1. Matrice par héros

« Partagé » = le même événement sert aussi à un autre héros (ou à un ennemi). AUCUN = aucune voix déclenchée.
Aucun ennemi n'a de son propre « je suis touché » (`enemy_base.gd:423-450`) ; `combat_events.crit` et les trois
`damage_types` de `audio.json` sont vides : la ligne « touche reçue » décrit donc le seul son de contact du héros.

### 1.1 Fantassin

| Action | Son joué aujourd'hui | Fichier(s) | Partagé |
|---|---|---|---|
| Coup 1 | Geste : aucun. Contact : `hit` (P:936) | `hit_1..4` | oui (percée des 4 héros) |
| Coup 2 | Comme le coup 1 (même réserve, tirage au hasard) | `hit_1..4` | oui |
| Finisher | Geste : aucun. Contact : `finisher` (P:936) | `finisher_1..3` | oui (plongeon réussi de Brèche et Demain-9) |
| Touche reçue par l'ennemi | Le son de contact ci-dessus ; critique : aucun | — | — |
| Attaque en dash | Départ : `dash` (P:615). Contact : `hit` (P:652) | `dash_1..3`, `hit_1..4` | oui |
| Plongeon | Départ : aucun (P:681). Atterrissage : `finisher` si touche, sinon `boss_slam` (P:736) | `finisher_1..3` / `boss_slam_1` | oui (son des boss) |
| Lancement de compétence | `blade_throw` (P:1034) | `blade_throw_1..2` | non |
| Effet de compétence | AUCUN : la lame touche sans son (BM:156-161), pas de sifflement de vol | — | — |
| Retour / rappel | Rappel manuel : aucun (P:1017). Rattrapage : `blade_catch` (P:1072) | `blade_catch_1..2` | non |
| Charge d'ultime prête | AUCUN (flash seul, P:197 ; HUD `hud.gd:350`) | — | — |
| Lancement d'ultime | `ultimate` au **début** de la préparation (P:1635) ; rien au déclenchement (P:1667-1685) | `ultimate_1` | oui (4 héros) |
| Impact d'ultime | AUCUN (lames `from_ult`, BM:156) | — | — |
| Passif (Rouille) | AUCUN : marque posée (P:1570), arrachement (P:1584), éclat de ferraille (P:1585-1593) | — | — |
| Dash | `dash` (P:497) | `dash_1..3` | oui (Brèche, Demain-9) |
| Dégâts subis | `hurt` (P:1182) ; dégâts « soft » : aucun (P:1169) ; Dernier Souffle : aucun (P:1151) | `hurt_1..2` | oui (4 héros) |
| Mort | AUCUN son propre (P:1224) : on n'entend que le `hurt` du coup fatal ; AS:81 exclut les héros | — | — |

### 1.2 Brèche

| Action | Son joué aujourd'hui | Fichier(s) | Partagé |
|---|---|---|---|
| Coup 1 | `breche_coup` **au lancer** du rempart, qu'il touche ou non (RK:384) | `breche_coup_1..3` | non |
| Coup 2 | Comme le coup 1 | `breche_coup_1..3` | non |
| Finisher | `breche_lance` au lancer (RK:384) ; onde de convergence : aucun (RK:466-469) | `breche_lance_1` | non (mais = relance et ultime) |
| Touche reçue par l'ennemi | AUCUN pour le combo, la compétence et les ondes (RK:512-522) ; `breche_coup` seulement pour le bélier (RK:400) | `breche_coup_1..3` | non |
| Attaque en dash (bélier armé) | Armement : aucun (P:568-572). Ennemi percuté : `breche_coup` (RK:400). Onde finale : `breche_coup` (RK:408) | `breche_coup_1..3` | non |
| Plongeon | Départ : aucun. Atterrissage : `finisher` (son d'épée) ou `boss_slam` (P:736) | `finisher_1..3` / `boss_slam_1` | oui |
| Lancement de compétence (garde) | `breche_garde` (RK:132) | `breche_garde_1` | non |
| Effet de compétence | Coup absorbé : `shield_block` (P:1165). Garde qui expire : aucun (RK:165-168) | `shield_block_1..2` | non |
| Retour / rappel (relance) | `breche_lance` (RK:127), identique chargé ou non ; retour des remparts aux bras : aucun | `breche_lance_1` | non |
| Charge d'ultime prête | AUCUN | — | — |
| Lancement d'ultime | `ultimate` à la préparation (P:1635) puis `boss_slam` + `breche_lance` (RK:278-279) | `ultimate_1`, `boss_slam_1`, `breche_lance_1` | oui |
| Impact d'ultime | Couvert par le son du déclenchement ; rien par cible | — | — |
| Passif (Acier résonant) | Sans objet : bonus permanent, aucun déclencheur dans le code | — | — |
| Dash (bélier) | `dash` (P:497) | `dash_1..3` | oui |
| Dégâts subis | `hurt` (P:1182), ou `shield_block` sous garde | `hurt_1..2` | oui |
| Mort | AUCUN son propre | — | — |

### 1.3 Sévère

| Action | Son joué aujourd'hui | Fichier(s) | Partagé |
|---|---|---|---|
| Coup 1 | Lancer du croissant : aucun (SC:114-130). Contact : `severe_coup` sur l'ennemi (RK:76) | `severe_coup_1..3` | non |
| Coup 2 | Comme le coup 1 | `severe_coup_1..3` | non |
| Finisher (scission) | `severe_couronne` (RK:82) + `severe_coup` par cible | `severe_couronne_1` | non (mais = détonation et ultime) |
| Touche reçue par l'ennemi | `severe_coup` (RK:76) ; couleur « feu » : aucune | `severe_coup_1..3` | non |
| Attaque en dash | Départ : `severe_glisse` (P:615). Contact : `hit`, son d'épée (P:652) ; braise du dash : aucun | `severe_glisse_1`, `hit_1..4` | oui (`hit`) |
| Attaque aérienne | Armement : `severe_outils` (RK:216). Onde : `severe_onde` (RK:237) | `severe_outils_1`, `severe_onde_1` | non |
| Lancement de compétence | `severe_braise` (RK:138) | `severe_braise_1` | non |
| Effet de compétence | Trois pulsations : aucun (RK:173-180). Détonation : `severe_couronne` (RK:254) | `severe_couronne_1` | non |
| Retour / rappel (croissants) | AUCUN (SC:188-192) | — | — |
| Charge d'ultime prête | AUCUN | — | — |
| Lancement d'ultime | `ultimate` à la préparation de 1 s (P:1635) puis `severe_couronne` (RK:283) | `ultimate_1`, `severe_couronne_1` | oui |
| Impact d'ultime | Couvert par le déclenchement ; rien par cible (RK:61-64 sort avant le son) | — | — |
| Passif (Braise royale) | Sans objet : la fiche ne contient que le nom | — | — |
| Dash | `severe_glisse` (P:497) | `severe_glisse_1` | non |
| Dégâts subis | `hurt` (P:1182) | `hurt_1..2` | oui |
| Mort | AUCUN son propre | — | — |
| (hors liste) Envol / pose | `severe_envol` (P:441), `severe_pose` (P:414) | `severe_envol_1`, `severe_pose_1` | non |

### 1.4 Demain-9

| Action | Son joué aujourd'hui | Fichier(s) | Partagé |
|---|---|---|---|
| Coup 1 | Geste : aucun. Contact : `demain_coup` (P:936) | `demain_coup_1..3` | non |
| Coup 2 | Comme le coup 1 | `demain_coup_1..3` | non |
| Finisher | Geste : aucun. Contact : `demain_coup`, **identique aux coups 1 et 2** (`HIT_SOUNDS` écrase le cas finisher, P:936) ; marque posée : aucun (RK:205) | `demain_coup_1..3` | non |
| Touche reçue par l'ennemi | `demain_coup` | `demain_coup_1..3` | non |
| Attaque en dash | Départ : `dash` (P:615). Contact : `hit`, son d'épée (P:652) ; marque : aucun (RK:262) | `dash_1..3`, `hit_1..4` | oui |
| Plongeon | Départ : aucun. Atterrissage : `finisher` (son d'épée) ou `boss_slam` (P:736) | `finisher_1..3` / `boss_slam_1` | oui |
| Lancement de compétence (aller) | `demain_dash` (RK:147) | `demain_dash_1..3` | non |
| Effet de compétence | Ennemis traversés au retour : aucun (RK:348-356) ; bonus sur cible marquée : aucun | — | — |
| Retour / rappel | `demain_echo` (RK:344) ; ancre qui expire : aucun (RK:169-172) | `demain_echo_1` | non (mais = son ultime) |
| Charge d'ultime prête | AUCUN | — | — |
| Lancement d'ultime | `ultimate` à la préparation (P:1635) puis `demain_echo` (RK:292) | `ultimate_1`, `demain_echo_1` | oui |
| Impact d'ultime | Un seul son au départ ; les 3 appuis (RK:181-190) et les 3 échos (RK:191-196) sont muets | — | — |
| Passif (Temps volé) | AUCUN : le soin n'a pas de son (RK:295-308) | — | — |
| Dash | `dash` générique (P:497) ; `demain_dash` ne sert qu'à la compétence | `dash_1..3` | oui |
| Dégâts subis | `hurt` (P:1182) | `hurt_1..2` | oui |
| Mort | AUCUN son propre | — | — |

### 1.5 Bilan

| Héros | Actions sans aucun son (sur 16) | Actions partielles (un seul temps sonorisé) |
|---|---|---|
| Fantassin | 5 : effet de compétence, ultime prête, impact d'ultime, passif, mort | 5 : coups 1-2-3 (contact seul), plongeon, rappel |
| Brèche | 2 : ultime prête, mort (passif sans objet) | 2 : touche reçue (bélier seul), plongeon |
| Sévère | 3 : retour des croissants, ultime prête, mort (passif sans objet) | 3 : coups 1-2 (contact seul), effet de compétence |
| Demain-9 | 3 : ultime prête, passif, mort | 5 : coups 1-2-3, plongeon, impact d'ultime |

Communs aux 4 : aucun son de geste dans le vide (sauf Brèche, qui n'a que le geste), aucun son de saut ni
d'atterrissage (sauf Sévère), aucun pas, aucune voix (le bus `Voix` existe et reste vide).

## 2. Problèmes de fiabilité

### 2.1 Sons qui peuvent ne pas se jouer, ou se jouer à tort

1. **`boss_slam` joué par les héros (grave).** Plongeon raté de n'importe quel héros (P:736) et ultime de Brèche
   (RK:278). Or `boss_slam` est en priorité 1 avec `"duck": true` (`audio.json` l.143-151) : il n'est jamais coupé,
   garde un plancher de −18 dB à distance, et **baisse la musique et les sons P4 de 4 dB** pendant toute sa durée
   (recette : couches de 2 à 3,2 s plus réverbération, AS:111-113). Un coup raté sonne donc comme une attaque de
   boss, plus gros que le coup réussi (`finisher`, court). Contredit le GDD Sons R2 (P1 réservé aux télégraphes et
   alertes de vie).
2. **Échec silencieux (grave).** `Audio.play` sort sans rien dire si la clé est inconnue ou si aucun fichier de
   l'événement n'a été chargé (AS:97-98, AS:39-42). Aucun `push_warning`. Le test `audio_coverage_test.gd` ne voit
   que le premier littéral d'un appel : il ne vérifie ni `HIT_SOUNDS` (P:936, valeur calculée), ni la seconde
   branche des ternaires (`dash` P:497 et P:615, `boss_slam` P:736, `breche_coup` RK:384), ni l'existence des
   fichiers sur le disque. Une faute de frappe dans `hero_roster.gd:16` rend un héros muet sans qu'aucun test tombe.
3. **Sons de contact dans la simulation (grave à terme).** `hit`, `demain_coup`, `severe_coup`, `breche_coup` du
   bélier sont joués dans `_physics_process`, derrière `Combat.hit(...) > 0` (P:652, P:936, RK:73-76, RK:397-400).
   `Combat.apply` renvoie 0 hors autorité (`combat.gd:27`) : sur un client, ces sons ne partiront jamais. C'est
   l'inverse de l'ADR-0013 (« aucun audio dans la simulation », contrainte ADR-0006) ; son critère de validation
   (« aucune mention de `AudioStreamPlayer` dans `src/gameplay/` ») ne détecte pas les `Audio.play`. Les signaux de
   présentation existent déjà (`attacked`, `special_attack`, `skill_used`, `ultimate_windup`, `ultimate_used`,
   `dashed`, `jumped`, `landed`, `plunge_landed`, `combo_cue`, `died`, `respawned`) et servent aux animateurs, pas au son.
4. **Anti-doublon qui avale un son utile.** Règle : même événement, moins de 40 ms, moins de 1,5 m (VM:124-132).
   Bélier de Brèche : si un ennemi est percuté au dernier tick (`breche_coup`, RK:400), l'onde finale jouée au même
   tick avec le même événement à moins de 1,5 m (RK:408) est supprimée : le plus gros coup du dash est muet. Même
   mécanisme sur la percée : deux ennemis traversés à 1 ou 2 ticks d'écart ne donnent qu'un `hit` (P:652).
5. **Doublon inverse sur le renvoi d'orbe à l'épée.** `projectile_reflected` est émis à la position de l'orbe
   (P:919, écouteur AS:70) **et** `reflect` est rejoué à la position du héros (P:938). L'orbe peut être à 3,3 m :
   hors rayon de 1,5 m, donc deux voix. À l'inverse, la lame boomerang renvoie les orbes **sans aucun son**
   (BM:144-150 n'émet pas le signal), alors que les croissants de Sévère l'émettent (SC:311).
6. **Limite de 4 instances : coupe sèche.** À la 5ᵉ instance, la plus ancienne est supprimée par `queue_free`
   sans fondu (VM:36-43, AS:188-193) : clic audible sur les queues longues. Exposés : `severe_couronne` (trois
   usages, environ 2 s), `severe_coup` (un par ennemi distant de plus de 1,5 m), `ultimate`. La limite globale de
   48 voix, elle, a peu de chances d'être atteinte.
7. **`ultimate` déclenché trop tôt.** Le fichier est un impact (`in_bigbang` à t = 0, `build_sfx.py` l.276-280)
   joué au début de la préparation : 0,25 s (Demain-9), 0,3 s (Fantassin), 0,48 s (Brèche), **1,0 s (Sévère)**
   avant l'effet. Le Fantassin n'a ensuite aucun son au moment où les lames partent.
8. **`severe_pose` en priorité 4** à −13 dB : premier volé, et encore baissé de 4 dB pendant un ducking (AS:115-116).
9. **Mort indétectable à l'oreille.** Coup fatal = `hurt` ordinaire ; sous garde = `shield_block` ; dégâts « soft »
   mortels = silence complet (P:1166-1173).
10. **Risque à confirmer** : les `.wav.import` sont versionnés mais pas `.godot/imported/`. Sur un dépôt fraîchement
    cloné et lancé sans import préalable, `ResourceLoader.exists` peut renvoyer faux et tout le jeu devient muet
    sans message (point 2). Je n'ai pas pu lancer Godot pour le vérifier.
11. **Entrées mortes** : `HIT_SOUNDS["breche"]` et `["severe"]` ne sont jamais lues (ces héros ne passent pas par
    `_deal_attack_hits`, P:797-806). Sans effet, mais trompeur.

### 2.2 Répétition

- **Variation uniquement globale** : `pitch_variation` 0,04 et `volume_variation_db` 2,0 pour tous les sons. La
  formule divise le volume par deux (VM:111-113) : la variation réelle est **±4 % et ±1 dB**, le GDD Sons R4 et
  ses réglages demandent ±5 % et ±2 dB. Écart à arbitrer (donnée, code ou GDD), je ne le tranche pas.
- **Aucune hauteur ni variation par événement** (AS:138-143) : impossible de rendre un finisher plus grave ou de
  faire monter un clic de marque 1 → 2 → 3 (GDD Sons R7) sans produire un fichier par cas.
- **Variante unique sur des sons très répétés** (GDD R4 : 3 à 5 variantes) : `breche_lance` (finisher de chaque
  combo + relance + ultime), `severe_couronne` (finisher + détonation + ultime), `demain_echo` (retour toutes les
  3,6 s + ultime), `severe_glisse` (chaque dash et chaque percée), `severe_braise`, `breche_garde`, `ultimate`,
  `reflect`, les 4 autres sons de lévitation.
- **Pas de progression dans le combo** : Demain-9 tire jab, crochet et talon dans la même réserve ; le finisher
  peut tomber sur la variante la plus aiguë. Fantassin : coups 1 et 2 indistincts (acceptable), finisher distinct.
- **Même son pour trois moments** chez Sévère (`severe_couronne`) et chez Brèche (`breche_lance`) : le joueur ne
  peut pas distinguer finisher, compétence et ultime à l'oreille.

### 2.3 Mixage

- **Pas de hiérarchie de niveau.** D'après `production/HANDOFF.md`, les `volume_db` compensent le niveau RMS de
  fichiers normalisés en crête, et n'ont jamais été validés à l'oreille. Tout tend vers la même force perçue : un
  jab pèse autant qu'un ultime. Le GDD veut le finisher comme « son le plus satisfaisant du jeu ».
- **Valeurs brutes à revoir en priorité** : `blade_throw` 0 dB et `demain_echo` 0 dB (les plus forts du jeu, au-dessus
  de `finisher` −3,1 et `ultimate` −3,7) ; `severe_braise` −10,2, `severe_outils` −11, `severe_glisse` −11,5,
  `severe_pose` −13, `severe_envol` −14 : tout le déplacement de Sévère est sous le reste du combat.
- **Sévère en 24 kHz** : ses 5 sons synthétiques (`gen_severe_sfx.py`) sont limités à 12 kHz, les 50 autres sont en
  48 kHz. Timbre plus terne, noté « provisoire » dans `CREDITS.md`.
- **Un seul bus `Effets`** pour héros, ennemis et objets ; pas de sous-bus héros, pas de compresseur (le GDD en
  demande un léger pour les explosions) : seul le limiteur dur de `Master` encaisse les empilements à 0 dB.
- **Priorités** : compétences et ultimes des héros sont en P2 alors que le GDD R2 réserve P2 aux coups reçus et
  place les compétences en P3. Sans gravité aujourd'hui, à aligner.
- **Identités croisées** : `hit` et `finisher` (lame d'acier + crépitement électrique du Fantassin) servent à la
  percée de Sévère et Demain-9 et au plongeon de Brèche et Demain-9 ; `ultimate` (arc électrique) sert aux 4.
- **Documents en retard** (à signaler à leurs propriétaires) : l'en-tête du GDD Sons dit encore « aucun son dans le
  projet » ; ADR-0013 est toujours `Proposed` ; `CREDITS.md` annonce 27 événements, `audio.json` en compte 36.

## 3. Fichiers de la banque à mieux employer

Les 55 fichiers présents sont tous cités par `audio.json` : il n'y a pas de fichier dormant détectable (voir la
limite en section 0). Ce qui est sous-employé, ce sont des fichiers cantonnés à un seul usage :

| Fichier(s) présents | Usage actuel | Action à laquelle je l'associerais |
|---|---|---|
| `shield_block_1..2` (fracas de métal + coup sourd) | garde de Brèche | choc des deux remparts du finisher, onde du bélier, plongeon de Brèche |
| `blade_catch_1..2` (« tac » métal + crépitement) | rattrapage de la lame | arrachement des marques de Rouille |
| `blade_throw_2` (sifflement métallique) | lancer | rappel manuel de la lame, plus bas |
| `hit_1..4` | corps à corps du Fantassin | touche de la lame boomerang et des lames d'ultime, plus bas |
| `finisher_1..3` | finisher du Fantassin | éclat de ferraille (3 marques arrachées) |
| `reflect_1` | renvoi d'orbe à l'épée | renvoi d'orbe par la lame boomerang (signal manquant) |
| `severe_outils_1` (lames qui fendent l'air + céramique) | attaque aérienne | lancer d'un croissant (coups 1 et 2) |
| `severe_envol_1` (souffle montant + deux notes ascendantes) | envol | montée en charge de la Couronne ardente |
| `explosion_1..3` | Pétard, affixe Instable | détonation du Sceau de braise, objet Finisher Explosif (P:830, P:927), plus bas et en P3 |
| `demain_dash_1..3` (souffle + glitch) | aller de la compétence | les 3 appuis de l'ultime, montée en charge |
| `demain_coup_3` (variante la plus grave) | tirage au hasard | réservée au finisher de Demain-9 |
| `breche_garde_1` (verrou + plaque) | garde | ancrage avant la Citadelle de Faille |
| `card_pick_1` (claquement vitreux) | écran d'amélioration | « ultime prête », provisoire (jamais entendu en combat) |
| `boss_slam_1` | boss, plongeon raté, ultime de Brèche | à garder pour les boss ; voir A1 et A2 |

À ne pas réemployer pour les héros : `telegraph_1` et `fuse_beep_1` (langage de danger, P1), `level_up_1` (déjà
trois usages), `wave_start_1`, `gem_1`.

**Matière brute déjà référencée mais jamais montée** (hors dépôt, dans les archives de banque du créateur ;
68 des 109 clés de `tools/audio/sfx_sources.json` ne servent à aucune recette) : `swing_scrape` (geste d'épée),
`shield_spin`, `in_metal`, `ice_fissure`, `ice_snap` (Brèche), `magic_onslaught` (Sévère), `clock1_2`, `glitch_high`,
`in_downshift` (Demain-9), `metal_scrape_low` (mort), `bass_fast12/16` (impact d'ultime), `kalimba_up`, `scifi_ping`
(ultime prête). La section 4.3 peut donc être produite par de nouvelles recettes `build_sfx.py`, sans achat.

## 4. Plan de câblage

Colonnes : bus `Effets` et priorité 3 sauf mention ; hauteur « défaut » = variation globale ±4 %. Tout nouvel
événement s'ajoute à `audio.json` en même temps que son appel (règle « pas d'entrée orpheline »).

### 4.1 Préalables dans le service (code, pour le programmeur ; pas un travail de son)

| # | Correction | Où |
|---|---|---|
| S1 | `push_warning` (une fois par clé) quand l'événement est inconnu ou sans fichier chargé | AS:97 |
| S2 | Clés facultatives par événement `pitch` (1,0) et `pitch_variation` (défaut global) | AS:138-142 |
| S3 | Fondu de 20 à 30 ms au lieu d'un `queue_free` sec quand une voix est volée | AS:188-193 |
| S4 | Test : valider `HIT_SOUNDS`, toutes les branches des ternaires et l'existence des fichiers | `audio_coverage_test.gd` |
| S5 | Sortir les sons de contact de la simulation : table `étiquette de coup → événement` lue dans l'écouteur `damage_taken` (AS:86-91, le paquet porte `tag` et `source`), ou nœud `HeroAudio` branché sur les signaux du héros comme `roster_animator.gd` | AS:86 ou nouveau script |

Les lignes « où l'appeler » ci-dessous donnent le point le plus direct dans le code actuel ; si S5 est retenu, les
sons de contact (A6, A10, A11, A17, A19) passent par la table au lieu d'un appel dans la simulation.

### 4.2 Faisable tout de suite avec la banque actuelle (20 entrées, par priorité)

| # | Événement | Fichier existant | Vol. dB | Hauteur | Où l'appeler |
|---|---|---|---|---|---|
| A1 | `plunge_miss` (corrige le plongeon raté ; P3, **sans** `duck`) | `boss_slam_1` | −12 | défaut | P:736, à la place de `boss_slam` |
| A2 | `breche_citadelle` (P2, sans `duck`) | `boss_slam_1` | −4,7 | défaut | RK:278 |
| A3 | `ultimate` déplacé au déclenchement pour le Fantassin | `ultimate_1` | −3,7 | défaut | retirer de P:1635 pour lui, jouer à P:1679 |
| A4 | `breche_ult_charge`, `severe_ult_charge`, `demain_ult_charge` (P2) à la place de `ultimate` pour ces trois héros | `breche_garde_1` ; `severe_envol_1` ; `demain_dash_1..3` | −3 ; −6 ; −5 | défaut | P:1635 |
| A5 | `reflect` pour la lame boomerang (événement existant) | `reflect_1` | −1,5 | défaut | émettre `projectile_reflected` en BM:150 ; supprimer l'appel direct P:938 |
| A6 | Contact de la percée selon le héros | `demain_coup_*`, `severe_coup_*`, `hit_*` | inchangé | défaut | P:652 : `HIT_SOUNDS.get(hero_id, "hit")` |
| A7 | `demain_finisher` ; `demain_coup` réduit aux variantes 1 et 2 | `demain_coup_3` | −3 | 0,92 si S2 | P:936, quand `finisher` |
| A8 | `breche_rupture` : choc des remparts du finisher, onde du bélier | `shield_block_1..2` | −4 | 0,90 si S2 | RK:468 ; RK:408 à la place de `breche_coup` |
| A9 | Plongeon réussi selon le héros | Brèche `breche_rupture` ; Demain-9 `demain_finisher` ; Fantassin `finisher` | −4 ; −3 ; −3,1 | défaut | P:736 |
| A10 | `breche_swing` au lancer des coups 1 et 2 ; `breche_coup` déplacé **au contact**, sur l'ennemi | `dash_1..3` ; `breche_coup_1..3` | −11 ; −8 | 0,80 si S2 ; défaut | RK:384 ; RK:519-521 après `landed > 0` (retirer RK:400) |
| A11 | `blade_hit` : la lame et les lames d'ultime touchent | `hit_1..4` | −7 | 1,10 si S2 | BM:158 |
| A12 | `blade_recall` : rappel manuel | `blade_throw_2` | −6 | 0,85 si S2 | P:1019 |
| A13 | `rust_rip` : arrachement des marques, sur l'ennemi | `blade_catch_1..2` | −5 | défaut | P:1584 |
| A14 | `rust_burst` : éclat de ferraille | `finisher_1..3` | −7 | 1,10 si S2 | P:1591 |
| A15 | `severe_lancer` : lancer d'un croissant | `severe_outils_1` | −13 | ±8 % si S2 | SC:130, fin de `cast` |
| A16 | `severe_scission` (finisher) et `severe_detonation` (sceau) ; `severe_couronne` réservé à l'ultime | `severe_couronne_1` ; `explosion_1..3` | −10 ; −9 | défaut | RK:82 ; RK:254 |
| A17 | Contact des zones du kit, un son par zone si au moins une cible : `severe_braise_tic`, `demain_echo_hit` | `severe_coup_1..3` ; `demain_coup_1..2` | −13 ; −10 | défaut | RK:570-573 (`_area`) |
| A18 | `demain_appui` : les 3 appuis de l'ultime | `demain_dash_1..3` | −6 | défaut | RK:188 |
| A19 | Retour de Demain-9 au contact ; cible marquée plus lourde | `demain_coup_1..2` ; `demain_finisher` | −6 ; −3 | défaut | RK:354 selon `bonus > 0` |
| A20 | `ult_ready` (bus `Interface`, `ui: true`, P2), provisoire | `card_pick_1` | −3 | défaut | P:197, sauf `hub_mode` (la jauge s'y remplit en boucle) |

Réserves à faire valider : A2 et A1 gardent un fichier de boss (identité partagée, à remplacer par B5) ; A16 emploie
le son d'explosion du Pétard pour un effet du joueur (cohérent avec le code couleur orange, risqué pour la lisibilité
du danger : d'où le volume bas et P3) ; A20 est un pis-aller.

### 4.3 Demande de nouveaux fichiers (manquant : à produire)

| # | Événement | Son voulu | Vol. dB | Hauteur | Où l'appeler |
|---|---|---|---|---|---|
| B1 | `hero_die_<héros>` ×4 (P2) | Fantassin : ferraille qui s'affaisse, énergie qui s'éteint ; Brèche : dalles qui tombent, cristal fêlé ; Sévère : souffle de braise qui s'étouffe ; Demain-9 : horloge qui déraille puis s'arrête. 0,8 à 1,2 s | −2 | aucune | signal `died` (P:1241) |
| B2 | `<héros>_ult_ready` ×4 (Interface) | Signature de 0,4 s, montante, dans la matière du héros ; remplace A20 | −3 | aucune | P:197 |
| B3 | `<héros>_ult_charge` ×4 (P2) | Montée calée sur la préparation : 0,3 / 0,48 / 1,0 / 0,25 s, sans impact ; remplace A4 | −5 | aucune | P:1635 |
| B4 | `sword_swing` ×3, `sword_swing_heavy` ×2, `kick_swing` ×3 | Geste dans le vide, sec et court (moins de 0,25 s), sans grave | −10 | ±6 % | P:805 (premier tick actif) |
| B5 | `breche_citadelle` ×1, `breche_plunge` ×2 | Dalle qui frappe le sol, sous-grave court, fissure de cristal ; plus de fichier de boss | −4 | ±3 % | RK:278 ; P:736 |
| B6 | `rust_mark_1..3` | Clic métallique qui monte d'un ton par marque (GDD Sons R7) | −9 | fixe par fichier | P:1570 |
| B7 | `blade_fly` (boucle) | Sifflement de rotation de la lame, hauteur inversée au retour | −12 | selon le sens | BM (durée du vol) |
| B8 | `severe_croissant_retour` ×2, `severe_pulse` ×3 | Tintement de céramique au retour en orbite ; pulsation de braise sourde | −13 ; −12 | ±6 % | SC:192 ; RK:178 |
| B9 | `demain_soin`, `demain_marque` ×2, `demain_ancre_fin` | Tic inversé très discret (soin, au plus un toutes les 0,5 s) ; déclic aigu (marque) ; relâchement (ancre perdue) | −14 ; −9 ; −10 | ±4 % | RK:306 ; RK:205 et 262 ; RK:172 |
| B10 | Variantes : `breche_lance` ×3, `severe_couronne` ×2, `demain_echo` ×3, `severe_glisse` ×3, `breche_garde` ×2, `severe_braise` ×2 | Mêmes recettes, autres extraits | inchangé | défaut | aucun code |
| B11 | `crit_N`, `impact_feu_N`, `impact_foudre_N`, `impact_faille_N` | Déjà listés dans `CREDITS.md` ; clés vides dans `audio.json` | −6 | ±5 % | aucun code (tables déjà lues) |
| B12 | `<héros>_percee` ×4, `jump` et `land` (3 héros), `last_breath`, `respawn`, `breche_garde_fin` | Départ de percée distinct du dash ; appuis au sol ; sauvetage doré ; retour en jeu ; garde qui retombe | −7 à −10 | ±5 % | P:615 ; P:444 et 417 ; P:1157 ; P:1696 ; RK:167 |
| B13 | Les 5 sons de lévitation de Sévère refaits en 48 kHz | Recettes `build_sfx.py` à la place de la synthèse 24 kHz | à recaler | défaut | aucun code |

## 5. Identité sonore par héros (proposition, à valider par la direction audio)

Dérivée de la direction notée dans `tools/audio/build_sfx.py` (l.174-175) et de l'art bible (codes couleur).

- **Fantassin** — Matière : acier usé qui racle et tinte, rouille qui craque, énergie turquoise qui crépite.
  Registre : médium plein et grave court ; attaques nettes, queues métalliques brèves.
- **Brèche** — Matière : dalles de pierre et de métal lourd, verrous, cristal de Faille qui se fend (aspiré, inversé).
  Registre : le plus grave du roster, sous-grave court à chaque impact ; peu d'aigus, sauf l'éclat de cristal.
- **Sévère** — Matière : braise, souffle chaud, céramique et obsidienne qui tintent ; jamais de métal lourd.
  Registre : médium-aigu aéré, attaques douces, queues longues réservées à la détonation et à l'ultime.
- **Demain-9** — Matière : claquements de coups de pied secs, tic d'horloge, sons inversés et micro-glitchs (le temps
  qui se replie). Registre : aigu et très court, presque sans queue ; l'écho arrive toujours après le coup, plus bas.
