# Comparaison C : ennemis, élites et mutateurs

Godot aea5f44e1, Unreal 6183ff773. Lecture seule, rien n'a été lancé dans Unreal.

## 1. Verdict

Bloc fidèle pour les sept cerveaux, les durées, les vagues, les affixes et les mutateurs ; pas pour ce qui se passe **entre les corps** (contact, foule, couvert, choix de cible).
**13 écarts : 0 P0, 4 P1, 5 P2, 4 P3.**
Tests hors moteur relancés : ennemis 40/40, vagues_elites 24/24, progression 31/31. Aucun ne couvre les écarts ci-dessous ; celui de la séparation compare à la formule d'Unreal, pas à celle de Godot (E77).

## 2. Couverture

Chemins Godot sous `src/gameplay/`, Unreal sous `unreal/BestSlayer/Source/BestSlayer/Private/`.

| Godot | Unreal | État |
|---|---|---|
| enemies/enemy_base.gd, table des phases, préparation, interruption, chute hors arène, projection au mur, contournement | Enemies/BSEnemyBase.cpp, BSEnemyRules.cpp | fidèle, sauf E73, E78, E79, E80 |
| enemies/target_selector.gd | BSEnemyBase.cpp `AcquireTarget` | écart E74 (règle non portée) |
| enemies/separation.gd | BSEnemyBase.cpp `Separation` | écart E77 |
| enemies/enemy.gd (Faucheur) | BSEnemyBrains.cpp, BSEnemyTypes.cpp | fidèle, sauf E73 (bond arrêté par le héros) et E84 |
| enemies/enemy_ranged.gd, projectile.gd (Tireur, orbe) | BSEnemyTypes.cpp, BSEnemyProjectile.cpp, Game/BSPlayActors.cpp | fidèle ; lumière : E83 ; grossissement voulu (FX-37) ; un son par renvoi voulu (S28) |
| enemies/tank.gd | BSEnemyTypes.cpp | fidèle, sauf E81 |
| enemies/petard.gd | BSEnemyTypes.cpp, `Blast` | écarts E75, E76, E79 |
| enemies/fissureur.gd, soigneur.gd | BSEnemySpecialBrains.cpp, BSEnemySpecials.cpp | fidèle |
| enemies/volant.gd | BSEnemySpecials.cpp | fidèle (1 à 460 et fin lues) |
| enemies/hazard.gd, elite_rules.gd, affixes | Enemies/Elites/*.cpp | fidèle, sauf E80 et E82 ; limite de flaque voulue (FX-20) |
| mutators/mutator_draw.gd, mutator_set.gd ; crochets de match_server.gd | Progression/BSMutators.cpp, Match/BSMatchDirectorBuild.cpp | fidèle : tirage, Cadence Folle, Sang Chaud, Double Boss, Nuit Néon tous branchés |
| waves/wave_composer.gd, wave_schedule.gd | Waves/BSWaveCompose.cpp, BSWaveSchedule.cpp | fidèle : budget, PV et dégâts par vague et difficulté, second affixe, plafond vivant |
| waves/wave_manager.gd, déroulé, restes de vague, ennemis échappés | Waves/BSWaveFlow.cpp, Match/BSMatchDirector.cpp | fidèle, sauf E82 et E85 |
| combat/area_cover.gd (coups d'ennemis) | absent côté ennemi | écart E75 |
| retours : annonces, coups, chocs, morts, secousses | Vfx/, Presentation/, Audio/ | branchés ; gerbes de mort refaites, voulu (FX-08, FX-34) ; poses de mort non vérifiées |

## 3. Écarts

- [P1][certain] **E73 — Les ennemis bloquent le corps du héros** — le Fantassin ne peut plus sortir d'un groupe : son dash et sa marche butent ou glissent sur chaque ennemi, et un encerclement l'enferme. Dans Godot tous les héros traversent les ennemis, au dash comme en marchant, et un bond de Faucheur passe à travers eux. Godot : `src/gameplay/player/player.tscn:27` (calque 2, masque laissé à 1 = décor seul) et `src/gameplay/enemies/enemy.tscn:30-31` (calque 4, masque 5 = décor et ennemis, pas les héros). Unreal : aucune réponse de collision posée pour le Fantassin (`Combat/BSHeroCombatComponent.cpp:239-300` écrit la vitesse, sans jamais passer en traversée) ; capsules de `ACharacter` au profil « Pawn » d'origine, bloquant des deux côtés, sans réglage contraire dans `Config/`. Sévère ne traverse que pendant dash et ruée (`Hero/Severe/BSSevereKitComponent.h:169`), Demain-9 que pendant ses mouvements (`Hero/Demain9/BSDemain9KitComponent.cpp:352`) ; Brèche traverse toujours (`Hero/Breche/BSBrecheComponent.cpp:207-210`), donc les quatre héros n'ont pas la même règle. Aucune décision ne le demande. Correction attendue : capsule des quatre héros en `ECR_Ignore` sur `ECC_Pawn`, comme Brèche, en gardant les requêtes de coup par type d'objet. Critère de réussite : entouré de 8 Faucheurs collés, chaque héros sort en marchant et le Fantassin parcourt toute la distance de son dash à travers un Tank.
- [P1][certain] **E74 — Les ennemis visent toujours le héros le plus proche** — à plusieurs : frapper un ennemi ne l'attire pas, la garde de Brèche ne provoque personne, une Élite ne se tourne pas vers celui qui lui fait le plus mal, et la cible peut changer à chaque décision entre deux héros à égale distance. Aucun effet en solo. Godot : `src/gameplay/enemies/enemy_base.gd:398-446` et `target_selector.gd` (bonus de coup 6 m pendant 3 s, marge et délai de changement 2 m et 2 s, garde 12 m sous 8 m, menace des Élites 6 m). Unreal : `Enemies/BSEnemyBase.cpp:428-443`, avec le commentaire « le ciblage par menace F1 viendra avec la coop », alors que la coop est là. Correction attendue : porter `target_selector.gd`, noter le coup reçu dans `ApplyResolvedHit`, lire l'état de garde de Brèche. Critère de réussite : test golden sur `pick()`, et à deux, un Faucheur frappé par le héros éloigné de 4 m de plus se tourne vers lui.
- [P1][certain] **E75 — L'explosion du Pétard traverse les murs** — se cacher derrière une colonne ou un fût ne protège plus, ni le héros ni les autres ennemis. Godot : `src/gameplay/enemies/enemy_base.gd:513-531` (coup `area`) puis `src/gameplay/combat/combat.gd:85` et `area_cover.gd` ; l'étiquette « blast » n'est pas exemptée. Unreal : `Enemies/BSEnemyBase.cpp:576-607` (`Blast`) frappe tout ce que recoupe la sphère, sans rayon ; les quatre `ReceiveEnemyHit` des héros ne testent pas le décor non plus. La règle `ai.area_cover` n'est appliquée qu'aux coups du héros (`Combat/BSHeroCombatWorld.cpp:217-227`). Correction attendue : même test dans `Blast`, héros et ennemis, avec les hauteurs et exemptions de `ai.area_cover`. Critère de réussite : héros à 2 m d'un Pétard, colonne entre les deux : aucun dégât ; sans colonne : dégâts pleins.
- [P1][certain] **E76 — L'explosion du Pétard sur les ennemis grandit avec les vagues** — repousser un Pétard dans un groupe tue de plus en plus : dégâts sur les ennemis × 1,81 à la vague 10, × 2,71 à la vague 20, et encore × 1,2 ou × 1,35 selon la difficulté. Godot : `src/gameplay/enemies/enemy_base.gd:529-531` force `damage_stat: 1.0`, « la montée des dégâts ne vise que les héros ». Unreal : `Enemies/BSEnemyBase.cpp:74` multiplie `Data.Damage` par `DamageScale`, `BSEnemyTypes.cpp:231` passe cette valeur à `Blast`, qui l'emploie aussi pour les ennemis (`BSEnemyBase.cpp:597-599`). Correction attendue : dans `Blast`, dégâts sans `DamageScale` pour les ennemis (le facteur d'Élite reste). Critère de réussite : Pétard de vague 20, un ennemi sans résistance reçoit 30, un héros environ 81 avant ses défenses.
- [P2][certain] **E77 — Foule plus serrée : séparation dix fois trop faible** — les ennemis se tassent jusqu'à se toucher, au lieu de garder 1,2 m et de faire la queue ; les annonces se superposent. Godot : `src/gameplay/enemies/separation.gd` : poussée = chevauchement × 12 (à 0,6 m : 7,2 m/s) et vitesse vers un voisin annulée sous 1,5 m ; appliquée dans toutes les phases (`enemy_base.gd:339-340`). Unreal : `Enemies/BSEnemyBase.cpp:445-471` : même poussée ÷ 10 (0,72 m/s à 0,6 m), aucune annulation, et seulement en déplacement (`:239-242`). Un Faucheur à pleine vitesse l'emporte donc toujours, jusqu'au contact des capsules. `Tests/BSEnemySpecialsTest.cpp:349` recopie le ÷ 10. Correction attendue : porter `contacts` et `apply_packed`, sans ÷ 10, dans toutes les phases sauf le piqué du Volant. Critère de réussite : 20 Faucheurs autour d'un héros immobile, distance minimale entre centres proche de 1,2 m ; test golden sur `Separation`.
- [P2][certain] **E78 — Ennemi intouchable pendant 0,3 s à l'apparition** — un coup donné sur un ennemi qui sort de sa porte ne fait rien, sans signe. Godot l'accepte : `combat_profile` ne connaît que `is_invulnerable_now()`, faux (`src/gameplay/enemies/enemy_base.gd:563-573`), et la table permet Apparition → Étourdi ou Mort. Unreal : `Enemies/BSEnemyBase.h:64` et `BSEnemyBase.cpp:625` refusent la phase `Spawn`. Aucune décision ne le demande. Correction attendue : retirer la phase `Spawn` de ces deux tests. Critère de réussite : une zone posée sur le repère d'arrivée blesse l'ennemi dès sa première image.
- [P2][certain] **E79 — Un Pétard à la mèche allumée ne peut plus être étourdi** — les objets et coups qui étourdissent (dash traversant, épines, atterrissage, parade et riposte de Brèche, Citadelle inversée) n'éteignent plus la mèche. Godot : `src/gameplay/enemies/enemy_base.gd:1012-1017` étourdit toujours ; `petard.gd:87-93` ne protège que du choc au mur, et sortir de la préparation éteint la mèche. Unreal : `Enemies/BSEnemyTypes.h:108` (`CanBeStunned` = mèche éteinte) sert aussi à `Stun()` (`BSEnemyBase.cpp:683-688`). Correction attendue : garder ce test pour l'armement et le choc au mur seulement. Critère de réussite : épines sur un Pétard allumé, il s'étourdit et n'explose pas ; projeté au mur, il explose toujours.
- [P2][certain] **E80 — Les Élites sont aspirées comme des ennemis normaux** — Ressac d'acier et Citadelle inversée tirent une Élite avec la résistance de son type, pas la sienne : un Faucheur d'Élite vient environ 3 fois trop vite. Godot : `src/gameplay/enemies/enemy_base.gd:584-589` lit la stat vivante, relevée à 0,7 pour l'Élite (`:233-235`). Unreal : `Combat/BSHeroCombatWorld.cpp:330-338` et `Hero/Breche/BSBrecheComponent.cpp:1324-1327` relisent la fiche du type par `FindEnemy`, alors que `BSEliteComponent.cpp:71` a relevé la valeur de l'ennemi. Correction attendue : lire la résistance de l'ennemi lui-même. Critère de réussite : même aspiration, l'Élite reçoit 30 % de la vitesse.
- [P2][certain] **E81 — Cône du Tank plus étroit que dans Godot** — un héros dont le corps est dans le bord du cône, mais pas le centre, n'est pas touché. Godot : `src/gameplay/enemies/tank.gd:144-149` par `combat/hit_query.gd:118-154`, forme pleine contre la capsule du héros, de -0,4 à 2,2 m de haut. Unreal : `Enemies/BSEnemyBase.cpp:549-573` et `BSEnemyRules.cpp:79-84` testent le centre du héros et ignorent la hauteur dans l'angle. Portée et côtés perdent le rayon du héros. Correction attendue : `BSHitGeometry::WedgeHits`, déjà employé pour les coups du héros. Critère de réussite : héros centré à 10 cm au-delà de la portée : touché ; à un rayon plus 10 cm : non touché.
- [P3][certain] **E82 — XP des Élites arrondie dans un autre ordre** — après 10 min, un Pétard d'Élite donne 12 XP au lieu de 16, un Tank 60 au lieu de 64 ; écart dans les deux sens à plusieurs. Godot : `src/gameplay/enemies/enemy_base.gd:187` puis `:232`, arrondi(XP × palier) × 8. Unreal : `Match/BSMatchPlay.cpp:180-183`, arrondi(XP × 8 × palier). Correction attendue : arrondir avant le × 8. Critère de réussite : `KillXp(1, 8, 1.5)` = 16.
- [P3][certain] **E83 — Une lumière par orbe, sans plafond** — avec beaucoup de Tireurs, chaque orbe éclaire ; Godot s'arrête à 8. Coût d'image surtout. Godot : `src/gameplay/enemies/projectile.gd:76-82`. Unreal : `Game/BSPlayActors.cpp:69-73` ; `readability.projectile_lights_max` n'est lu nulle part. Correction attendue : lumière seulement si moins de 8 sont vivantes. Critère de réussite : 20 orbes en vol, 8 lumières.
- [P3][certain] **E84 — Le bond du Faucheur frappe plusieurs héros** — à plusieurs, deux héros côte à côte dans le même pas prennent tous deux le coup ; Godot s'arrête au premier touché. Godot : `src/gameplay/enemies/enemy_base.gd:503-509`. Unreal : `Enemies/BSEnemyBase.cpp:525-547`. Correction attendue : s'arrêter au premier coup porté, pour les attaques qui suivent `sweep_heroes`. Critère de réussite : deux héros collés, un seul perd des PV.
- [P3][certain] **E85 — Les morts sans héros ne comptent plus** — un ennemi tué par un Pétard que personne n'a poussé ne nourrit ni le compteur d'éliminations ni la série (et son bonus de dégâts). Godot : `src/gameplay/enemies/enemy_base.gd:616` donne `_die(true)` pour toute mort par dégâts, puis `waves/wave_manager.gd:1910-1913` et `match/match_server.gd:539-547`. Unreal : `Enemies/BSEnemyBase.cpp:656` ne crédite que si la source est un héros, `Match/BSMatchDirector.cpp:1211-1217` s'arrête là. L'XP et le butin tombent bien des deux côtés. Correction attendue : compter toute mort par dégâts, sans crédit personnel ni soin de Sang Chaud. Critère de réussite : un Pétard isolé explose près de deux Faucheurs mourants, le compteur monte de 2.

## 4. Clés JSON lues par Godot et ignorées par Unreal

Comparaison par script (`scratchpad/q/cmpC/keys.py`) : `enemies.json`, `mutators.json`, `arena_waves.json` et les parties ennemies de `feedback.json` sont identiques dans les deux arbres. Clés dont le nom n'apparaît nulle part dans le C++ hors tests, après retrait des tableaux lus sous un nom dérivé (`first_attack_delay_0`…) :

| Clé | Effet |
|---|---|
| `enemies.json` ai.targeting.* (6 clés), elite.targeting.damage_threat_bonus, damage_half_life | E74 |
| ai.separation_lookahead | E77 |
| ai.separation_cell | taille de grille, performance seule |
| ai.area_cover.max_ignored_hits | aucun : Unreal ne teste que le décor |
| `feedback.json` readability.projectile_lights_max | E83 |
| hit_common.recoil.elite_mult ; death_burst.elite_mult, white_mix, spark_size ; crowd_variety.death.*, death_styles.* | présentation : recul visuel et façons de mourir ; gerbes refaites (FX-08, FX-34), poses de mort à voir en jeu |
| rim.telegraph_*, telegraph.decal.*, enemy_orb.core_*, materials.*, types.fissureur.fissure_look.*, types.volant.look.* | habillage refait dans Unreal, aucune règle touchée |
| types.tireur.windup_swell (0) | aucun : Unreal vaut 0 par défaut |
| `mutators.json` neon_night.curse_* | Débordement, hors périmètre |
| `arena_waves.json` gates.look.*, gate_portals.*, rift.look.* | habillage des portes, hors bloc |

## 5. Non vérifié

- Rien n'a tourné dans Unreal : l'effet ressenti de E73 et E77 est déduit du code et du profil de collision d'origine du moteur.
- Poses de mort (`crowd_variety.death`, `death_styles`) : clés absentes du C++, mais je n'ai pas lu tout l'animateur Unreal ; pas compté comme écart.
- Mélange sonore des annonces : branchements vus, niveaux non écoutés.
- Remise à zéro entre deux parties : état des vagues et mutateurs remis à neuf dans le code (`FBSWaveFlow::Begin`, `SetMutators({})`) ; retour au menu puis relance non joué.
- Gravité des ennemis en chute (× 2 des deux côtés) : gravité de base du projet non comparée.
- `enemy_animator.gd` et `enemy_shapes.gd` non lus (aspect seulement).
- Réseau, Débordement et Manches de la Faille : hors périmètre, non regardés.
