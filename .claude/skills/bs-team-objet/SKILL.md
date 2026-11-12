---
name: "bs-team-objet"
description: "Équipe Objets Best Slayer : crée un objet (commun à légendaire, effet spécial, Unique) avec budget de puissance, données, effet, carte d'offre et tests. À utiliser pour « crée un objet », « nouvel item », « ajoute un légendaire »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Objets — Best Slayer

Orchestre des sous-agents pour livrer un objet complet. Réponds en français. Décisions pour Juan David à chaque pause ; aucun commit sans demande explicite.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le.

## Préparation
Lis `project.yaml`, `design/gdd/objets-et-raretes.md`, `design/gdd/stats-et-modificateurs.md`, `assets/data/loot_items.json` (catalogue existant : évite les doublons d'effet) et `tests/unit/progression/item_budget_test.gd`. Repère dans `.claude/agents/` : economy-designer, systems-designer, gameplay-programmer, ui-programmer, qa-tester.

## Règles du projet
- Six raretés : commun, rare, super rare, épique, légendaire, unique. Poids de base entiers (550/280/100/50/20/15), décalés par la stat Chance (plafond 1,0).
- **Budget de puissance F3** (tolérance ±25 %) : commun 1, rare 2, super rare 3, épique 5, légendaire 8, Unique 6 à 8 (jamais au-dessus d'un légendaire). Utilise la table de points par stat du GDD ; les malus comptent 50 %. Un test valide tout le catalogue : ne le contourne pas.
- Empilement borné par `max_stacks` ; un objet par offre une seule fois ; `fallback_item` si l'offre ne peut pas être remplie.
- Effets spéciaux : abonnés aux événements de Combat (`ItemEffect`), cycle de vie défini, dégâts via `Combat.apply(DamagePacket)` profondeur ≤ 1, jamais de logique dans `_process`.
- Modificateurs posés dans le `StatBlock` du héros avec la source `item:<uid>` ; toute valeur dans `assets/data/` ; incrémenter `data_version`.
- Serveur autoritaire : il tire l'offre (flux `loot:<slot>`), valide le choix, applique l'objet. Tout est perdu en fin de partie.
- Les Uniques sont générés (F4), pas écrits à la main : un nouvel Unique = un nouvel effet ≤ 3 points ou un nouveau préfixe/propriétaire de nom.

## Phase 1 — Design (economy-designer + systems-designer)
Rareté, effet, coût en points avec le calcul détaillé, interaction avec les synergies existantes, risques de combo cassé. Texte de carte avec « avant → après ». 2 options si l'identité de l'objet est ouverte. **Pause : approbation.**

## Phase 2 — Implémentation (en parallèle)
- **Gameplay-programmer** : entrée JSON + `ItemEffect` si besoin.
- **UI** : carte lisible (nom, rareté couleur + libellé + cadre, icône, effet concret sur le build, exemplaires possédés). Icône : appelle `bs-team-asset`.
- **VFX/son** : si l'effet est visible, appelle `bs-team-vfx` / `bs-team-son`.

## Phase 3 — Vérification (qa-tester indépendant)
Tests GdUnit4 : budget du catalogue, empilement, déterminisme des offres par graine, effet sur événement. Scénario en jeu : obtenir l'objet, vérifier l'effet en combat à plusieurs ennemis. Propose ensuite `bs-team-equilibrage` (le DPS simulé peut dériver, voir les recalages de PV de boss passés). Portes de `bs-studio` : G1 `lead-programmer` relit l'effet (`/code-review`), G4 aucun joueur unique supposé, G5 `data_version`, G7 story (`/story-done`).

## Rapport final
Objet créé (rareté, points), fichiers et clés touchés, `data_version`, résultats réels des tests, points à valider au ressenti, commande ou scène pour reproduire.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
