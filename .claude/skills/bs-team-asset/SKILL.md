---
name: "bs-team-asset"
description: "Pipeline concept → visuel → modèle 3D (GLB) → vérification technique pour un asset Best Slayer. À utiliser pour « génère un concept », « crée l'asset », « importe ce GLB »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion, Skill
---

# Équipe Asset — Best Slayer

Sépare strictement la création de l'asset et son intégration. Réponds en français. Une demande de concept ou d'asset = livrer d'abord le visuel ou le fichier. L'intégration dans une scène est une tâche distincte, à ne lancer que sur demande.

Charge d'abord le skill `bs-studio` (protocole commun, roster ; modules de savoir `create-game-assets` et `godot-3d-essentials` du hub `bs-savoir`) ; ici seules s'appliquent G2 (poids et polygones vs ADR-0012) et G6 (`art-director` ; `creative-director` pour un héros ou un boss).

## Étapes
1. **Cadrage** : lis `design/art/art-bible.md`, le `moodboard/` (direction artistique générale, indispensable pour un nouveau personnage, ennemi, décor ou scénario), les planches de `design/art/concepts/` et les visuels validés de `design/art/PNG/`, qui font foi pour ce qu'ils montrent. Identifie l'objet (ennemi, arme, décor, héros) et sa silhouette cible.
2. **Concept** (agent art-director / art) : produit le visuel demandé en respectant la palette sémantique du jeu. **Pause : approbation du concept.**
3. **Modèle 3D** : génère le GLB à partir de l'image approuvée si l'outil est disponible (connecteur de génération 3D). Rappelle que c'est une base de travail, pas un asset définitif.
4. **Contrôle technique** (agent technical-artist, indépendant) : échelle réelle par rapport au héros, position du pivot, textures, séparation des pièces à animer, nombre de polygones vs budget (ADR-0012). Sortie : checklist OK / à corriger.
4 bis. **Retouche Blender (seulement si le contrôle technique l'exige)** : retopologie, UV, rig, LOD, collisions, export. Charge `blender-hub` (modules `asset-optimization` et `godot-export`, plus 1 selon le défaut ; budgets dans ADR-0012), réutilise d'abord les scripts de `tools/blender/`, exécute via BlenderMCP, puis refais le contrôle technique. Sans BlenderMCP connecté : livre le plan et le script `bpy` à lancer par Juan David.
5. **Livraison** : fichier(s) au bon endroit (`assets/`, nommage snake_case), liste des corrections restantes. Ne modifie aucune scène de jeu.

## Rapport final
Chemins des fichiers, résultat de la checklist, défauts connus, et la prochaine étape possible (intégration en scène) proposée sans la lancer.
