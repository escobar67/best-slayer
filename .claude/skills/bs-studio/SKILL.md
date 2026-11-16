---
name: "bs-studio"
description: "Chef d'orchestre de Best Slayer : à charger avant toute équipe bs-team-*, ou quand une demande de dev du jeu ne dit pas quelle équipe (« je veux ajouter… », « par où commencer », « qui peut s'en occuper »). Route, applique le protocole et les portes de contrôle."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion, Skill
---

# Best Slayer — Chef d'orchestre

Source unique du protocole, du roster d'agents et des contrôles de fin. Les skills `bs-team-*` s'y réfèrent au lieu de le répéter. Réponds en français.

## 1. Routage : quelle équipe ?

| La demande porte sur… | Skill |
|---|---|
| Ennemi, élite, affixe | `bs-team-ennemi` |
| Boss (phases, patterns, thème) | `bs-team-boss` |
| Arène, niveau, décor | `bs-team-arene` |
| Concept visuel, GLB, asset | `bs-team-asset` |
| Chiffres, difficulté, courbes, TTK | `bs-team-equilibrage` |
| Effet visuel, télégraphe, juice | `bs-team-vfx` |
| Sons, musique, mixage | `bs-team-son` |
| Objet, Unique | `bs-team-objet` |
| Augment, enchantement | `bs-team-augment` |
| Compétence, ultime, passif, héros | `bs-team-competence` |
| Réseau, coop, PVP | `bs-team-multijoueur` |
| HUD, menus, hub, écran d'amélioration | `bs-team-interface` |
| Noms, textes, PNJ, lore, ton | `bs-team-narratif` |
| fps, mémoire, budget, profilage | `bs-team-performance` |
| Monnaies, artisanat, méta, mutateurs, événements | `bs-team-economie-meta` |

Si une équipe n'est pas installée, appelle directement l'agent concerné (section 2) avec le même protocole. Demande qui touche plusieurs domaines : découpe dans l'ordre design → visuel → implémentation → vfx/son → équilibrage → performance, une équipe à la fois (en parallèle seulement si elles sont indépendantes). Travail déjà planifié en story (`production/epics/*/story-*.md`) : privilégie `/dev-story` puis `/story-done`.

## 2. Roster des agents (dossier `.claude/agents/`)

- **Directeurs** : `creative-director` (piliers, direction artistique, nouveau héros ou boss, conflit de design), `technical-director` (ADR, architecture, réseau, conflit technique), `producer` (périmètre, sprint, conflit de scope).
- **Leads** : `game-designer`, `lead-programmer` (relecture), `art-director`, `audio-director`, `narrative-director`, `qa-lead`, `release-manager`, `localization-lead`.
- **Spécialistes utiles ici** : `gameplay-programmer`, `ai-programmer`, `network-programmer`, `ui-programmer`, `engine-programmer`, `tools-programmer`, `systems-designer`, `economy-designer`, `level-designer`, `world-builder`, `writer`, `technical-artist`, `sound-designer`, `ux-designer`, `qa-tester`, `performance-analyst`, `accessibility-specialist`, `security-engineer`, `prototyper`, `devops-engineer`, `analytics-engineer`, `godot-specialist`, `godot-gdscript-specialist`, `godot-shader-specialist` (+ `godot-gdextension-specialist` si du natif devient nécessaire).
- **À ignorer** : tous les `unity-*`, `ue-*` et `godot-csharp-specialist` (projet GDScript). Plus tard : `live-ops-designer`, `community-manager`.
- Délégation verticale (directeurs → leads → spécialistes), pas de décision hors de son domaine ; les conflits remontent (design → creative-director, technique → technical-director, scope → producer). Un agent qui n'existe pas dans `.claude/agents/` est remplacé par le plus proche, jamais inventé.

## 3. Protocole commun

1. Lis `project.yaml`, les `CLAUDE.md` du dossier concerné et le document de design pertinent. Vérifie les API Godot dans `docs/engine-reference/godot/` (4.7 est postérieur à tes connaissances) et les usages existants.
2. Examine l'état du dépôt avant d'éditer (fichiers modifiés), préserve les changements en cours, propose le plus petit ensemble de modifications qui rend la fonctionnalité utilisable.
3. Collaboration : Question → Options → Décision → Brouillon → Approbation (AskUserQuestion pour les choix). Demande « puis-je écrire dans [fichier] ? » avant d'écrire. Aucun commit sans demande explicite, SAUF sous `bs-avance` / `bs-livraison` : l'appel de ces skills vaut demande de commiter et pousser sur une branche `claude/<date>-<sujet>` (jamais sur `main`, jamais en force). Sous `bs-avance`, la demande « puis-je écrire ? » est remplacée par un compte rendu des décisions prises. De même, sous `bs-avance`, les « Pause : approbation » des équipes ne bloquent pas : prends l'option recommandée, note la décision (compte rendu et HANDOFF), puis continue. Juan David veut pouvoir enchaîner jusqu'à une heure sans interruption. On ne s'arrête pour demander que dans trois cas : décision irréversible, identité d'un nouveau héros ou d'un nouveau boss, ou contradiction entre GDD et code qui change le résultat. Avant de commencer et à la fin, lire et tenir à jour `AGENTS.md` et `production/HANDOFF.md` (travail à deux avec Codex : ajouter sans écraser, ne pas toucher aux dossiers listés dans « Ne pas toucher »). Porte G9 Livraison : voir le tableau de la section 4.
4. Distingue comportement actuel, décision validée et idée à explorer. Si code et GDD divergent sur un point qui change le résultat, signale l'écart avant de trancher.
5. Valeurs d'équilibrage dans `assets/data/*.json` ; déterminisme des parties et autorité serveur préservés ; réutilise les scènes, contrôleurs et composants existants.
6. Écris les documents section par section ; tiens `production/session-state/active.md` à jour après chaque jalon.
7. Savoir moteur : avant d'implémenter, charge `bs-savoir` (un seul skill) puis lis 2 ou 3 de ses modules, ceux de la section 5 bis qui correspondent à la tâche (si le hub est installé). Ces modules expliquent comment faire dans Godot 4.7 ; ils ne remplacent ni `docs/engine-reference/godot/`, ni les ADR, ni les GDD, qui l'emportent en cas de désaccord.

## 4. Portes de contrôle de fin (à exécuter selon le type de travail)

| Porte | Quand | Qui / comment |
|---|---|---|
| G1 Relecture de code | tout code de gameplay ou d'architecture | `lead-programmer` (`/code-review`) |
| G2 Performance | ennemis, boss, arène, vfx, sons, particules | `performance-analyst` vs ADR-0012 : 60 fps, 16,6 ms par image, 60 ennemis, 48 voix, 2 000 appels de dessin ; méthode de mesure : module `performance-optimization` de `bs-savoir` (mesurer avant d'optimiser) |
| G3 Accessibilité | UI, flashs, secousses, couleurs, textes | `accessibility-specialist` (photosensibilité, curseurs d'options, lisibilité manette) |
| G4 Multijoueur | tout ce qui touche l'état de partie ou l'affichage | aucune hypothèse de joueur unique, effets locaux, serveur valide ; `network-programmer` si le réseau est touché ; module `godot-multiplayer` de `bs-savoir` pour les RPC, le spawner et la synchronisation |
| G5 Données | toute valeur modifiée | `data_version` incrémentée dans `data_manifest.json`, tests de données verts |
| G6 Directeurs | selon le mode de revue effectif (`/settings` ; `full` = tous les points, `lean` = changements de phase, `solo` = aucun ; `--review` pour forcer) | `creative-director` : héros, boss, direction artistique, piliers ; `technical-director` : ADR, architecture, réseau ; `producer` : périmètre. Un ADR ne passe `Accepted` que par l'utilisateur ou `technical-director` sur sa confirmation explicite |
| G7 Stories et GDD | si le travail correspond à une story ou change un GDD | `/story-done` ; `/propagate-design-change` si un GDD change ; nouvelle exigence → registre TR |
| G8 Validation | toujours | tests GdUnit4 (`commands.test` de `project.yaml`) ; scénario en jeu depuis la caméra de jeu, en mouvement, avec plusieurs ennemis ; captures comparées à la référence pour le visuel ; validation par un agent qui n'a pas produit le travail ; modules `godot-gdscript-headless-testing` (exécution headless, code de sortie non nul en cas d'échec) et `godot-gdscript` (vérification de compilation des scripts) de `bs-savoir` |
| G9 Livraison | sous `bs-avance` ou `bs-livraison` | `bs-livraison` : branche `claude/<date>-<sujet>`, commits Conventional en français avec `Story:`/`GDD:`, HANDOFF à jour, PR, fusion seulement si la suite a réellement tourné et qu'elle est verte, vérifications non faites signalées |

## 5. Chaînage entre équipes (propose, ne lance pas seul)

- objet, augment, compétence → `bs-team-equilibrage` (le DPS simulé dérive) ; si l'effet se voit ou s'entend → `bs-team-vfx`, `bs-team-son`.
- ennemi, boss, arène → `bs-team-performance` si le budget approche ; boss → `bs-team-son` (thème `boss_<id>`).
- interface ou nouveau texte → `bs-team-narratif` pour les noms et le ton ; asset → intégration seulement sur demande.
- multijoueur → `bs-team-interface` (lobby) et `security-engineer` avant toute ouverture réseau.

## 5 bis. Savoir moteur : hub `bs-savoir` (comment bien faire dans Godot 4.7)

Hub `bs-savoir` : 24 modules (fichiers `modules/<nom>/MODULE.md`, pas des skills listés) issus d'`awesome-gamedev-agent-skills` (Apache-2.0), vérifiés sur Godot 4.7. Chaque équipe lit 2 ou 3 modules, pas plus, selon la tâche, avant d'implémenter :

| Équipe | Modules de savoir |
|---|---|
| `bs-team-ennemi` | `godot-gdscript`, `ai-behavior-trees-utility-ai`, `godot-animation`, `godot-physics`, `roguelike` |
| `bs-team-boss` | `ai-behavior-trees-utility-ai`, `godot-animation`, `camera-systems`, `game-feel` |
| `bs-team-arene` | `godot-3d-essentials`, `level-design`, `godot-nodes-scenes`, `godot-physics`, `camera-systems` |
| `bs-team-asset` | `create-game-assets` (brief, manifeste, contrôle `asset_report.py`), `godot-3d-essentials` |
| `bs-team-equilibrage` | `roguelike`, `godot-resources`, `godot-gdscript-headless-testing` |
| `bs-team-vfx` | `game-feel`, `shader-programming`, `godot-shaders`, `performance-optimization` |
| `bs-team-son` | `audio-design`, `godot-audio` |
| `bs-team-objet`, `bs-team-augment`, `bs-team-competence` | `godot-gdscript`, `godot-resources`, `godot-signals-groups`, `roguelike`, `input-systems`, `game-feel` |
| `bs-team-multijoueur` | `godot-multiplayer`, `godot-signals-groups`, `godot-gdscript-headless-testing` |
| `bs-team-interface` | `godot-ui-control`, `input-systems` |
| `bs-team-performance` | `performance-optimization`, `godot-3d-essentials` |
| `bs-team-economie-meta` | `save-systems`, `roguelike`, `godot-resources` |
| `bs-team-narratif` | aucun skill de savoir (voir `bs-team-narratif`) |

Règles : le projet l'emporte (`docs/engine-reference/godot/`, ADR, GDD) ; ne charge un skill que s'il apporte quelque chose à la tâche ; un hub non installé est ignoré sans bloquer l'équipe. Les chaînes du bloc 5 s'appliquent : chaque équipe suivante lit ses propres modules de savoir.

## 5 ter. Blender : hub `blender-hub`

Quand une équipe (surtout `bs-team-asset`, parfois `bs-team-arene`, `bs-team-ennemi`, `bs-team-boss`) doit retoucher un modèle dans Blender (retopologie, UV, rig, animation, LOD, collisions, optimisation, export GLB vers Godot), elle charge `blender-hub` (outil Skill, ou lecture de `.claude/skills/blender-hub/SKILL.md`), lit 1 à 3 modules et passe par BlenderMCP. Règles : jamais en dehors d'un appel d'équipe ; réutiliser d'abord les scripts de `tools/blender/` ; sans BlenderMCP connecté, livrer le plan et le script `bpy` à lancer par Juan David, sans prétendre avoir lancé Blender ; l'intégration en scène reste une tâche distincte.

## 6. Rapport final (toujours)

Fichiers modifiés ; vérifications réellement effectuées avec leurs résultats ; portes G1-G8 exécutées ou non applicables (avec la raison) ; modules chargés (`bs-savoir`, `blender-hub`) ; points qui restent à valider par Juan David ; chemin de la scène ou commande exacte pour reproduire le test ; prochaine équipe suggérée.

## 7. Pièges connus (toutes équipes)

Quand Juan David corrige une erreur, ajoute ici une ligne pour qu'elle ne revienne pas (skill `qualite-instructions`).

- **Noms d'ennemis** : les ennemis ont été renommés (Rouillard → Faucheur, Cracheur → Tireur, Bastion → Tank). Des fichiers, docs ou données peuvent encore porter les anciens noms (`bastion.gd`, `enemy_ranged.gd`…). Utilise les noms validés dans tout ce que tu écris, vérifie avec `git grep`, et ne renomme pas des fichiers existants hors d'une tâche dédiée.
- **Codex en parallèle** : un fichier partagé (HANDOFF, JSON de données, registre des entités) lu en début de session a pu changer depuis. Relis-le juste avant de l'éditer, et ajoute sans écraser.
- **Modèles générés depuis une image** : le générateur 3D invente le dos du modèle. Fournis les vues de face et de dos, ou signale le dos comme à refaire.
- **Références visuelles** : les visuels validés de `design/art/PNG/` font foi pour ce qu'ils montrent (arène de combat, hub, écrans, interface). Le `moodboard/` reste la direction artistique générale : à consulter pour toute nouvelle création (scénario, personnage, ennemi, décor), avec les planches de `design/art/concepts/`. Aucun des deux ne suffit seul ; en cas d'écart sur un sujet couvert par un PNG validé, le PNG l'emporte. Arène de combat : `design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png`.
- **Test hors cible** : on n'élargit jamais une plage de test pour le faire passer. On corrige les valeurs, ou on signale que la cible est fausse.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
