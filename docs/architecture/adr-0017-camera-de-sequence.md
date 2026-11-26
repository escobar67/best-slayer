# ADR-0017: Caméra de séquence : une seconde caméra locale, pilotée par les données, qui rend l'image au tick du verrou

## Status

Proposed

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**
> Rédigé le 2026-11-25 par Claude (branche `claude/2026-11-25-cameras-sequences`), à la demande de Juan David :
> « est-ce qu'il est possible de faire un jeu de caméra également avec les animations [d'apparition et de mort] ? ».

## Date

2026-11-25

## Last Verified

2026-11-25

## Decision Makers

Juan David (demande, validation en jeu) + Claude (proposition et implémentation)

## Summary

Les arrivées, morts, réapparitions et relèves des héros (R-F7, `HeroEntrance`) se jouaient sous la caméra de jeu fixe.
Décision : une **seconde `Camera3D`** propre au héros local (`SequenceCamera`) prend l'image pendant une séquence,
suit un plan décrit en données (points clés relatifs au héros), puis rend l'image par un **raccord exact** sur la caméra
de jeu, qui continue de vivre derrière. Pour l'arrivée, la remise est terminée **au tick même** où le verrou des
commandes s'achève. Présentation seule (ADR-0005) : ni la simulation, ni l'autorité, ni le temps du jeu ne changent,
à une exception près, encadrée ci-dessous (verrou retenu derrière l'écran de chargement, arrivée passable).

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript), éditeur installé 4.7.2 |
| **Domain** | Rendering / Camera |
| **Layer** | Presentation |
| **Knowledge Risk** | LOW (`Camera3D.make_current`, `top_level`, `Basis.looking_at`, `Quaternion.slerp`, rayons `PhysicsRayQueryParameters3D` : stables depuis 4.0, aucun changement relevé dans `docs/engine-reference/godot/breaking-changes.md`) |
| **References Consulted** | `docs/engine-reference/godot/VERSION.md`, `breaking-changes.md`, `modules/rendering.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Rendu Forward+ sur carte graphique (captures faites en Compatibilité, logiciel) |

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0005 (feedback local), ADR-0006 (tick fixe), ADR-0001 (données JSON) |
| **Enables** | Plans de caméra de boss, d'événements, de fin de partie (même modèle de plan) |
| **Blocks** | Rien |

## Context

### Problem Statement
Juan David veut que la caméra suive l'arrivée du héros (de face, quand il tombe ou arrive de loin), puis se mette en
place pour le combat ; à la mort, qu'elle s'élève au-dessus du corps avec une légère poussée. Contraintes : coop
(un allié ne déclenche rien chez les autres), pas de ralenti (ADR-0005), confort et accessibilité, pas de traversée
du décor, raccord sans saut, contrôle rendu au bon moment.

### Current State
Caméra de jeu = `CameraPivot / SpringArm3D / Camera3D` du héros, mise à jour à chaque tick (`Player._update_camera`).
Un plan d'ultime (`CastCamera`, R-C1) ne fait que décaler champ de vision et distance de cette caméra. Le verrou de
l'arrivée (`lock_s`, `_stagger_ticks`) se décomptait pendant que l'arrivée attendait derrière l'écran de chargement
(mesuré 1,1 s) : il pouvait s'achever avant que la chute soit visible.

### Constraints
- Simulation intacte : position, PV, ticks, hasard, autorité serveur.
- La remise de l'arrivée coïncide avec la fin du verrou (sinon le joueur pilote un héros qu'il ne voit pas).
- Aucune valeur de plan dans le code (`gameplay-code.md`).

## Decision

1. **Seconde caméra, pas de détournement du bras à ressort.** `SequenceCamera` (nœud enfant du héros LOCAL seulement,
   créé dans `Player._ready` si `is_local`) possède une `Camera3D` `top_level`. Pendant un plan elle est courante ;
   la caméra de jeu continue sa mise à jour (souris, épaule, collisions du bras). Le raccord mélange la pose du plan et
   la pose COURANTE de la caméra de jeu (position linéaire, rotation sphérique, champ de vision, décalages de
   secousse) ; à 1, les deux sont identiques et la caméra de jeu redevient courante. Elle ne vole jamais l'image à une
   autre caméra (écran de fin, cinématique). La `Camera3D` du plan entre dans l'arbre en différé : une séquence lancée
   dans l'image d'apparition du héros (arrivée de `MatchServer.start`) attend cette entrée puis démarre au temps
   courant de la séquence (ajout du 2026-11-26, régression vue en partie lancée depuis le menu).
2. **Plans en données.** `heroes/<id>.json > entrance > camera > <phase>` (et des plans communs
   `feedback.json > sequence_camera > defaults`) : points clés en coordonnées d'orbite autour d'une cible liée au héros
   (`yaw`, `elev`, `dist`, `fov`, `aim_*`, `follow`, `roll`, courbe). Grue, travelling, orbite, poussée, whip-pan,
   suivi amorti d'une chute, face → dos = combinaisons de pistes. Modèle pur `ShotRules` (testé), nœud mince.
3. **Remise au tick du verrou.** `Player._entrance_lock_ticks` suit le verrou de l'arrivée ; la caméra calcule le
   temps restant à partir de ces ticks, son raccord avance pour valoir exactement 1 quand ils tombent à 0, et elle ne
   rend jamais l'image tant qu'ils sont positifs.
4. **Verrou retenu derrière l'écran de chargement.** Tant que `HeroEntrance` attend l'écran de chargement, le verrou
   n'est pas décompté (immobilité prolongée d'autant, au plus `wait_loading_max_s`). Effet sur la simulation : le
   héros local reste immobile un peu plus longtemps pendant la préparation (aucun ennemi présent) ; l'attente est
   locale et n'existe qu'en solo / chez l'hôte (les invités n'ont pas d'arrivée).
5. **Arrivée passable.** Attaque ou dash après `skip.min_s` s visibles : le verrou tombe à `skip.blend_s`, la séquence
   du héros file vers sa pose finale (`HeroEntrance.hurry`), la caméra raccorde dans ce temps. Entrée du joueur
   local, lue dans la trame du tick (rejouable).
6. **Accessibilité.** `Settings.gameplay.cinematic_camera` = `full` (défaut) / `reduced` (ni orbite, ni roulis, ni
   secousse, amplitude réduite vers la pose de jeu) / `off` (aucun plan, la séquence du héros se joue). Secousse ×
   « Secousse de l'écran ». Étalonnage de mort en fondu seulement (pas de flash).
7. **Coop.** Seul le héros local a une `SequenceCamera`. Mort en coop : plan court, vue large qui garde le corps et
   l'allié vivant le plus proche dans le cadre, sans jamais le laisser entre l'objectif et le corps
   (`ShotRules.ally_clear_yaw`, ajout du 2026-11-26).

## Alternatives Considered

### Alternative 1: Piloter la caméra de jeu elle-même (désactiver le bras à ressort)
Rejetée : le raccord n'aurait plus de cible vivante (la pose de jeu n'est pas calculée pendant le plan) ; risque de
laisser la caméra détachée si une séquence est coupée.

### Alternative 2: AnimationPlayer de caméra par héros (pistes Transform3D)
Rejetée : poses absolues difficiles à rendre relatives au héros et au point d'apparition, pas de raccord vers une
cible mobile, réglage hors des données JSON.

### Alternative 3: Ralenti à la mort
Rejetée : ADR-0005 (aucun `Engine.time_scale`, même en solo).

## Consequences

### Positive
- Plans réglables par Juan David dans les JSON, sans code ; réutilisables pour d'autres cinématiques.
- Raccord vérifiable (test d'intégration et ligne RACCORD de l'outil de capture).

### Negative
- Deux caméras : tout code qui lit `get_viewport().get_camera_3d()` pendant une séquence obtient la caméra du plan
  (voulu pour les barres de vie et chiffres), `Player.camera.current` est faux pendant un plan (le plan d'ultime ne
  part pas pendant une séquence, ce qui est voulu).
- Le verrou de l'arrivée dépend de l'écran de chargement local (point 4).

### Neutral
- Aucun coût hors séquence (nœud inactif, un rayon par image pendant un plan).

## Risks
- Raccord pendant une orbite rapide : la corde du mélange passe plus près du héros ; borné par les données
  (vitesse de lacet ≤ 260 °/s vérifiée par `shot_rules_test.gd`).
- Décor très serré : la caméra se rapproche de la cible (rayon) ; à juger sur chaque nouvelle arène.

## GDD Requirements Addressed
- Feedback & juice R-F8 (nouvelle), R-F7 (séquences), R8 (photosensibilité), R1 (feedback local).
- Contrôleur du héros, règle 5 (caméra orbitale) : la caméra de jeu reste l'unique caméra de contrôle.

## Performance Implications
Un rayon physique et quelques interpolations par image pendant un plan ; un calque d'écran (lecture de l'écran) pendant
la mort.

## Migration Plan
Aucune donnée à migrer : un héros sans bloc `camera` utilise les plans communs pour la mort et les relèves, et n'a pas
de plan d'arrivée.

## Validation Criteria
- `tests/unit/feedback/shot_rules_test.gd`, `tests/integration/controller/sequence_camera_test.gd` verts.
- Planches `production/qa/evidence/camera-<héros>-<séquence>-planche-2026-11-25.png` jugées image par image.
- Validation en jeu par Juan David sur carte graphique.

## Related
`src/gameplay/camera/shot_rules.gd`, `src/gameplay/camera/sequence_camera.gd`, `src/gameplay/player/hero_entrance.gd`,
`src/gameplay/player/player.gd`, `assets/shaders/fx_death_grade.gdshader`, `tools/qa/capture_entrance.gd`.
