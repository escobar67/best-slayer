---
name: "bs-team-son"
description: "Équipe Sound Design Best Slayer : câble les événements sonores et la musique adaptative à partir de la banque de sons disponible, sans inventer de fichiers. À utiliser pour « ajoute des sons », « sons de X », « mixage », « musique du boss »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Sound Design — Best Slayer

Orchestre des sous-agents pour associer des sons aux événements du jeu avec la banque disponible. Réponds en français. Aucun commit sans demande explicite. Les choix esthétiques sont à Juan David.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le.

## Principe clé : on part de la banque
N'invente jamais un fichier ni un nom de fichier. Avant tout, inventorie ce qui existe vraiment :
1. Lis `assets/data/audio.json` (événements → fichier, volume, bus, priorité) et liste `assets/audio/sfx/` et `assets/audio/music/`.
2. Si Juan David a une banque externe (pack acheté, dossier sur son ordinateur), demande le chemin **une seule fois** et inventorie-la (noms, durées, formats, licence si indiquée). Si le dossier n'est pas accessible, demande-lui de le connecter ou d'en lister le contenu.
3. Établis la matrice « événement de jeu sans son / son disponible candidat / manque ». Les manques sont signalés, pas comblés par un faux.

## Contraintes du projet
- Audio = présentation pure (ADR-0013) : aucune logique de jeu ne lit l'audio ; le serveur dédié n'a pas d'audio.
- Bus : `Master` ← `Musique`, `Effets`, `Interface`. Réglages joueur linéaires 0-1 par bus.
- Limite de 48 voix et 4 instances par son ; la priorité 1 (télégraphes) n'est jamais coupée.
- Variations de hauteur/volume via `Rng.cosmetic()`, jamais un flux de gameplay.
- Chaque effet visuel important a un **son jumeau** déclenché par le même événement que le Feedback (`feedback-et-juice.md`).
- Musique : 3 couches (0 ambiance, 1 tension, 2 combat) par thème (`arena`, `boss_<id>`), fichiers `assets/audio/music/<thème>_<couche>` de **durée identique** pour rester synchronisés ; OGG Vorbis en streaming pour le final ; garder les `.import` versionnés.
- Valeurs dans `audio.json`, pas dans le code. Mémoire audio dans le budget (cible < 40 Mo).

## Phase 1 — Brief et matrice
Présente la matrice événements/sons à Juan David avec une proposition de mapping (2 options pour les cas ambigus : ex. son sec vs gras pour un finisher). **Pause : approbation du mapping.** Pour un nouveau thème musical ou un changement d'identité sonore, consulte d'abord `audio-director` (style, cohérence entre thèmes) ; son avis est consultatif, Juan David décide.

## Phase 2 — Intégration (en parallèle)
- **Sound-designer** : prépare les fichiers retenus (normalisation du niveau, découpe, nommage snake_case, durée des boucles), sans modifier les originaux de la banque.
- **Gameplay-programmer** : met à jour `audio.json` (fichier, volume, bus, priorité), branche les nouveaux événements sur les signaux existants, ajoute les thèmes musicaux si besoin.

## Phase 3 — Mixage et validation (agent indépendant)
- Tests GdUnit4 audio (ex. `music_model_test.gd` : fichiers de tous les thèmes présents).
- Écoute en scénario : combat chargé à plusieurs ennemis, vérifie que les télégraphes P1 restent audibles, qu'aucun son ne sature à 48 voix, que les 3 couches restent synchronisées.
- Vérifie que les curseurs de volume par bus fonctionnent.
- Portes de `bs-studio` : G2 performance (48 voix, mémoire audio sous 40 Mo), G3 accessibilité (chaque information sonore importante a aussi un signal visuel), G5 si `audio.json` change.

## Rapport final
Sons câblés (événement → fichier), manques restants à créer ou acheter, fichiers modifiés, vérifications réellement effectuées, points à valider à l'oreille, commande ou scène pour reproduire le test.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
