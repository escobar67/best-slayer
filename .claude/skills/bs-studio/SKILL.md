---
name: "bs-studio"
description: "Chef d'orchestre de Best Slayer : à charger avant toute équipe bs-team-*, ou quand une demande de dev du jeu ne dit pas quelle équipe (« je veux ajouter… », « par où commencer », « qui peut s'en occuper »). Route, applique le protocole et les portes de contrôle."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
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
3. Collaboration : Question → Options → Décision → Brouillon → Approbation (AskUserQuestion pour les choix). Demande « puis-je écrire dans [fichier] ? » avant d'écrire. Aucun commit sans demande explicite, SAUF sous `bs-avance` / `bs-livraison` : l'appel de ces skills vaut demande de commiter et pousser sur une branche `claude/<date>-<sujet>` (jamais sur `main`, jamais en force). Sous `bs-avance`, « puis-je écrire ? » est remplacé par un compte rendu des décisions prises. Avant de commencer et à la fin, lire et tenir à jour `AGENTS.md` et `production/HANDOFF.md` (travail à deux avec Codex : ajouter sans écraser, respecter « Ne pas toucher »). Porte G9 Livraison : branche, commits Conventional en français avec `Story:`/`GDD:`, HANDOFF à jour, PR ouverte, tests locaux signalés comme à lancer si non exécutés.
4. Distingue comportement actuel, décision validée et idée à explorer. Si code et GDD divergent sur un point qui change le résultat, signale l'écart avant de trancher.
5. Valeurs d'équilibrage dans `assets/data/*.json` ; déterminisme des parties et autorité serveur préservés ; réutilise les scènes, contrôleurs et composants existants.
6. Écris les documents section par section ; tiens `production/session-state/active.md` à jour après chaque jalon.

## 4. Portes de contrôle de fin (à exécuter selon le type de travail)

| Porte | Quand | Qui / comment |
|---|---|---|
| G1 Relecture de code | tout code de gameplay ou d'architecture | `lead-programmer` (`/code-review`) |
| G2 Performance | ennemis, boss, arène, vfx, sons, particules | `performance-analyst` vs ADR-0012 : 60 fps, 16,6 ms par image, 60 ennemis, 48 voix, 2 000 appels de dessin |
| G3 Accessibilité | UI, flashs, secousses, couleurs, textes | `accessibility-specialist` (photosensibilité, curseurs d'options, lisibilité manette) |
| G4 Multijoueur | tout ce qui touche l'état de partie ou l'affichage | aucune hypothèse de joueur unique, effets locaux, serveur valide ; `network-programmer` si le réseau est touché |
| G5 Données | toute valeur modifiée | `data_version` incrémentée dans `data_manifest.json`, tests de données verts |
| G6 Directeurs | selon le mode de revue effectif (`/settings` ; `full` = tous les points, `lean` = changements de phase, `solo` = aucun ; `--review` pour forcer) | `creative-director` : héros, boss, direction artistique, piliers ; `technical-director` : ADR, architecture, réseau ; `producer` : périmètre. Un ADR ne passe `Accepted` que par l'utilisateur ou `technical-director` sur sa confirmation explicite |
| G7 Stories et GDD | si le travail correspond à une story ou change un GDD | `/story-done` ; `/propagate-design-change` si un GDD change ; nouvelle exigence → registre TR |
| G8 Validation | toujours | tests GdUnit4 (`commands.test` de `project.yaml`) ; scénario en jeu depuis la caméra de jeu, en mouvement, avec plusieurs ennemis ; captures comparées à la référence pour le visuel ; validation par un agent qui n'a pas produit le travail |

## 5. Chaînage entre équipes (propose, ne lance pas seul)

- objet, augment, compétence → `bs-team-equilibrage` (le DPS simulé dérive) ; si l'effet se voit ou s'entend → `bs-team-vfx`, `bs-team-son`.
- ennemi, boss, arène → `bs-team-performance` si le budget approche ; boss → `bs-team-son` (thème `boss_<id>`).
- interface ou nouveau texte → `bs-team-narratif` pour les noms et le ton ; asset → intégration seulement sur demande.
- multijoueur → `bs-team-interface` (lobby) et `security-engineer` avant toute ouverture réseau.

## 6. Rapport final (toujours)

Fichiers modifiés ; vérifications réellement effectuées avec leurs résultats ; portes G1-G8 exécutées ou non applicables (avec la raison) ; points qui restent à valider par Juan David ; chemin de la scène ou commande exacte pour reproduire le test ; prochaine équipe suggérée.

## 7. Installation

Ces skills sont enregistrés sur le compte de Juan David. Pour qu'ils soient aussi visibles de Claude Code dans le dépôt, les copier dans `.claude/skills/` (puis `/skill-test`).

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
