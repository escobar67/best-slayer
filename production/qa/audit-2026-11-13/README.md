# Audit du projet — 2026-11-13

Demande de Juan David : « Fais un audit sur le projet, corrige les problèmes, laggs, incohérences ».

Détail des constats :
- `performance.md` : revue des chemins chauds (agent performance-analyst, 15 constats) ;
- `bugs-et-incoherences.md` : bugs et incohérences (agent qa-lead, 12 constats).
Mesures : `tools/qa/bench_arena.gd` (coût par image, appels de dessin), `tools/qa/bench_hitch.gd` (saccades de
première utilisation), `tools/qa/capture_arene_decor.gd` (comparaison visuelle du décor).

## 1. Ralentissements : mesures avant / après

### Rendu : appels de dessin (budget ADR-0012 : 2 000)

Mesuré en rendu OpenGL (logiciel) sur l'arène, Sévère, 1280×720. Le nombre d'appels de dessin ne dépend pas de la
carte graphique : c'est la meilleure mesure du travail demandé au GPU disponible ici.

| Situation | Avant | Après |
|---|---|---|
| Arène vide | **1 958** | **300** |
| 30 ennemis | 2 061 | 404 |
| 60 ennemis | **2 166** (budget dépassé) | **514** |
| 60 ennemis + compétence | 2 227 | 581 |

Cause : le décor de l'arène (arcades, piliers, tuyaux, créneaux, château) était fait de **1 115 boîtes et cylindres
séparés**, chacun dessiné à part (et encore une fois par cascade d'ombre). Correction : `src/core/static_batch.gd`
fusionne le décor en un maillage par matériau et par côté (1 115 → 60 objets). Image identique
(`production/qa/evidence/audit-arene-{jeu,large}-{avant,apres}-2026-11-13.png` : 0,1 à 0,2 % de pixels différents,
dus à la vapeur qui bouge).

### Saccades (CPU, image où l'action a lieu la première fois)

| Action | Avant | Après |
|---|---|---|
| Premier lancer de lame (Fantassin) | **28,8 ms** | 1,6 ms |
| Apparition d'un ennemi | 2 à **11 ms chacun** (une vague en fait apparaître plusieurs à la fois) | 0,6 à 1,7 ms |
| Première attaque | 3,8 ms | 1,2 à 2,2 ms |
| Ouverture de l'écran de niveau | 10 à 15 ms | 7 à 9 ms (jeu en pause : non corrigé) |

Causes et corrections :
- les modèles 3D des ennemis étaient relus sur le disque à chaque apparition → gardés en mémoire et chargés au début
  de la partie (`enemy_shapes.gd`, `wave_manager.gd`) ;
- les boss étaient chargés au moment où ils apparaissent → chargés en tâche de fond dès le début de la partie ;
- le modèle des lames du Fantassin était lu au premier lancer → chargé avec le héros (`boomerang.gd > prewarm`) ;
- la trace d'épée (~700 sommets) était reconstruite à chaque coup → construite une fois par forme (`sword_arc.gd`) ;
- le premier coup reçu par chaque modèle changeait la variante de son shader (émission activée au flash) →
  émission activée d'avance, éteinte (`toon.gd`). Effet GPU, non mesurable ici.

### Coût par image et effets

- Simulation : 2 à 3 ms par image avec 30 à 60 ennemis (budget 16,6 ms) : pas de problème côté code de jeu.
- **Plafond d'effets** : sans limite, une grosse mêlée empilait des centaines d'effets transparents. Les effets
  d'ambiance (anneaux brefs, éclairs, traînées, flammes, éclats au sol) s'arrêtent au-delà de 240 vivants
  (`feedback.json` > `readability.fx_max_alive`). Les télégraphes et les colonnes ne sont jamais coupés.
- Les effets partagent leurs maillages (avant : un maillage neuf par anneau, flamme, colonne).
- Traînée de la lame boomerang : 8 copies réutilisées au lieu d'un nœud et d'un matériau toutes les 25 ms par lame.
- Orbes ennemies : 8 lumières dynamiques au plus en même temps (`projectile_lights_max`), maillages partagés.
- Pas de fuite visible : 0 nœud orphelin après un long combat. Une fois les ennemis retirés, il reste environ
  120 nœuds de plus qu'au départ, sans doute les gemmes et les effets encore au sol (non vérifié en détail).

## 2. Bugs et incohérences corrigés

| Constat | Correction |
|---|---|
| Dash de Sévère et de Demain-9 écrit dans le code, il écrasait les fiches JSON | Valeurs déplacées dans `heroes/severe.json` et `demain_9.json` (> `dash`, `dash_attack`), mêmes nombres |
| Tué en pleine plongée, le Fantassin, Sévère ou Demain-9 réapparaissait en frappant le sol | État de plongée remis à zéro à la mort pour tous les héros |
| Plafond fixe de 2 vies en plus du réglage de la difficulté | Seul le réglage de la difficulté compte (`solo_respawns`) |
| Durée des marques de rouille comptée à l'image affichée (dépendait des fps) | Comptée au tick de simulation (60 Hz) |
| Tirage du critique hors partie (hub) : erreur possible | Pas de critique hors partie, sans erreur |
| Arène quittée pendant son démarrage : appel sur un nœud sorti de la scène | Vérification ajoutée |
| Lint des textes en dur trop permissif (des régressions passaient) | Compteurs ramenés au réel (5 fichiers) |

## 3. Non corrigé (décision ou chantier à part)

- **Mourir ne fait perdre ni la série de kills ni les bonus temporaires**, alors que le GDD Gestion de partie (R8)
  le prévoit. À trancher : appliquer la règle, ou corriger le GDD.
- **Un boss de mi-parcours qui arrive à l'heure coupe la vague en cours** et l'événement prévu après cette vague
  (Autel, Marchand, Anomalie) est perdu. À trancher : reporter l'événement après le boss, ou l'accepter.
- `Rng.end_match()` n'est jamais appelé : le corriger tel quel ferait échouer les tirages qui ont lieu juste après la
  fin de partie (ennemis qui meurent en même temps). À reprendre avec une fin de partie en deux temps.
- ~60 textes visibles hors `tr()` dans `src/gameplay/` et `src/core/` (le lint ne regarde pas ces dossiers) :
  chantier de traduction à part.
- Écran de niveau (7 à 15 ms à l'ouverture) : le jeu est en pause à ce moment-là, gain faible.
- Mesures GPU réelles (shaders, lumières, transparence) : à faire sur ta machine, le banc
  `tools/qa/bench_arena.gd` donne le nombre d'appels de dessin en jeu fenêtré.

## Reproduire

```
<godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/bench_hitch.gd -- fantassin
<godot> --path . --fixed-fps 60 -s res://tools/qa/bench_arena.gd -- severe 60
```
(`bench_arena.gd` en fenêtre sur ta machine donne les vrais temps GPU et les appels de dessin.)
