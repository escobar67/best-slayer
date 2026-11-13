---
name: "bs-team-narratif"
description: "Équipe Narratif Best Slayer : noms, textes de cartes, dialogues de PNJ, lore et ton (sérieux et sarcastique), prêts pour la localisation. À utiliser pour « nomme X », « texte de l'objet », « dialogue du forgeron », « lore », « ton du jeu »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Narratif — Best Slayer

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Réponds en français. Aucun commit sans demande explicite. Le choix final des noms et du ton appartient à Juan David.

## Contexte du projet
- Univers : dark fantasy, sci-fi et post-apo mélangés ; ton sérieux et sarcastique (GDD v0, section Direction artistique et son).
- PNJ du hub **proposés dans le GDD v0 (idées, non validées)** : Vulcain 2.0 (forgeron sarcastique qui explique les crafts), Madame Rancune (cosmétiques et titres, vend les moqueries), Coach Bot-7 (terrain d'entraînement), Le Chroniqueur (commente stats et rang avec cynisme). Ne les traite pas comme validés.
- Noms d'Uniques : préfixe × propriétaire (64 combinaisons), tirés sans remise pour toute la partie, suffixe « II » au-delà. Enrichir les listes agrandit le pool.
- Noms d'ennemis et de héros : vérifie `design/registry/entities.yaml` et le GDD concerné avant de nommer. Les noms du code et ceux des visuels de référence peuvent différer : signale l'écart plutôt que de trancher.

## Règles d'écriture
- Texte court : une carte se lit en 2 à 5 secondes. D'abord la clarté de l'effet, ensuite le sarcasme.
- Aucun texte en dur dans les scènes : clés de localisation selon l'ADR-0014 ; français d'abord, formulations traduisibles (pas de jeu de mots impossible à porter sans note).
- Aucun emprunt à des œuvres existantes (noms, personnages, répliques, paroles).
- Cohérence avec la direction artistique et le glossaire du projet ; un terme = un sens.

## Préparation
Lis `design/gdd/game-concept.md`, `design/art/art-bible.md`, le GDD du système concerné et le registre des entités. Agents (dossier `.claude/agents/`) : `narrative-director` (lead), `writer`, `world-builder` ; consulte `localization-lead` pour les clés et `creative-director` pour tout lore structurant.

## Phase 1 — Brief
Ce qui doit être nommé ou écrit, où le texte apparaîtra (carte, hub, HUD), contrainte de longueur. Pose au plus 2 questions.

## Phase 2 — Propositions (writer)
Trois variantes par nom ou texte, de tons différents (sobre, sarcastique, absurde), avec une phrase d'explication. **Pause : Juan David choisit.**

## Phase 3 — Intégration
Le texte retenu entre dans les données ou les fichiers de langue ; si un code doit changer, passe par `bs-team-interface` ou le programmeur concerné. Demande « puis-je écrire dans [fichier] ? » avant d'écrire.

## Phase 4 — Vérification (agent indépendant)
Longueur dans la carte réelle (capture via `bs-team-interface`), cohérence du glossaire, absence de doublons de noms, clés présentes. Porte G6 : `creative-director` pour un lore majeur.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec la liste des textes ajoutés et leurs clés.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
