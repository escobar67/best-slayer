---
name: "bs-team-augment"
description: "Équipe Augments Best Slayer : conçoit et implémente des augments qui modifient une pièce du kit d'un héros ou un objet (enchantements, mutations de compétence). À utiliser pour « crée un augment », « amélioration de compétence », « enchantement »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Augments — Best Slayer

Orchestre des sous-agents pour créer un augment. Réponds en français. Décisions de design pour Juan David à chaque pause ; aucun commit sans demande explicite.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le.

## Première étape : fixer ce que « augment » veut dire ici
Le GDD ne définit pas de système nommé « augment ». Lis `design/gdd/objets-et-raretes.md`, `design/gdd/artisanat-d-objets.md` (enchantement F3 : 3 propositions pondérées, puissance × rareté de l'objet) et `design/gdd/heros-et-competences.md` (règle 8 : un objet peut modifier une pièce du kit par étiquette `attack`, `skill`, `ultimate`, `passive`). Si la demande ne précise pas lequel, pose **une seule question** (AskUserQuestion) :
- Enchantement d'artisanat (se pose sur un objet existant) ;
- Modification d'une pièce du kit (ex. Lame boomerang : 1 → 3 lames) livrée par un objet ;
- Nouveau système d'augments (alors c'est une décision de design à documenter d'abord dans un GDD, avant tout code).
Distingue toujours ce qui est validé, ce qui est implémenté et ce qui reste une idée.

## Règles du projet
- Valeurs dans `assets/data/` (ADR-0001), jamais dans `src/` ; incrémenter `data_version` après changement publié.
- Modificateurs via `StatBlock` (source `item:<uid>`), effets spéciaux abonnés aux événements de Combat, paquets de dégâts via `Combat.apply(DamagePacket)` avec profondeur ≤ 1.
- Hasard via flux nommés (`Rng.stream`, serveur uniquement) ; même graine + mêmes actions ⇒ même résultat.
- Serveur autoritaire ; le client affiche. Rien ne persiste après la partie.
- Garde-fou de puissance : un résultat ne dépasse jamais le légendaire équivalent × 1,25 (F4 artisanat) ; un Unique n'est jamais strictement meilleur qu'un légendaire.

## Phase 1 — Design (agents game-designer + systems-designer)
Étiquette de pièce visée, effet concret avant → après, coût en points de budget (table F3), synergies et combos cassés possibles, texte de carte court. Présente 2 options si l'effet peut se lire de deux façons. **Pause : approbation.**

## Phase 2 — Implémentation (en parallèle)
- **Gameplay-programmer** : données JSON + effet (composant réutilisant l'existant), sans toucher au héros lui-même.
- **UI** : ligne « avant → après » sur la carte (écran d'amélioration / atelier), lisible à la manette.
- **VFX / son** : si l'augment change visuellement un tir, appelle `bs-team-vfx` et `bs-team-son` au lieu de les refaire.

## Phase 3 — Vérification (qa-tester indépendant)
Tests GdUnit4 de logique (budget, garde-fou, déterminisme par graine), test d'intégration avec l'objet/la pièce visée, scénario en jeu depuis la caméra de jeu avec plusieurs ennemis. Puis propose un passage de `bs-team-equilibrage` si le DPS simulé monte. Portes de `bs-studio` : G1 `lead-programmer` (`/code-review`), G4 aucun joueur unique supposé, G5 `data_version`.

## Rapport final
Fichiers et clés modifiés, `data_version`, résultats réels des tests, points à valider au ressenti, commande ou scène pour reproduire.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
