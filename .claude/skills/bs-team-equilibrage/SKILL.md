---
name: "bs-team-equilibrage"
description: "Équipe d'équilibrage Best Slayer : analyse les données JSON, simule les builds, corrige les valeurs et verrouille par tests. À utiliser pour « équilibre », « trop facile/dur », « rééquilibre X », « TTK », « courbe de puissance »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Équilibrage — Best Slayer

Orchestre des sous-agents pour diagnostiquer et ajuster l'équilibrage. Réponds en français. Les chiffres se décident avec Juan David ; tu proposes, il tranche. Aucun commit sans demande explicite.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Monnaies, artisanat, méta-progression, mutateurs et événements relèvent de `bs-team-economie-meta`.

## Règles non négociables
- Toute valeur vit dans `assets/data/*.json` (ADR-0001), jamais dans `src/`.
- Toute modification publiée incrémente `data_version` dans `data_manifest.json` (le `content_hash` change : les clients de version différente sont refusés).
- Le déterminisme et l'autorité serveur ne bougent pas.
- Distingue : comportement actuel mesuré / décision validée / idée à explorer.

## Préparation
Lis `project.yaml`, `design/gdd/donnees-equilibrage.md`, le GDD du système concerné (combat-et-degats, objets-et-raretes, ia-ennemie, boss-scriptes, heros-et-competences, meta-progression), et les tests existants `tests/balance/` (ex. `boss_ttk_test.gd` : durées de boss cibles 60-90 s aux paliers 10:00 et 20:00, 120-180 s pour le boss final). Repère les agents utiles dans `.claude/agents/` (systems-designer, economy-designer, game-designer, qa-tester).

## Phase 1 — Diagnostic (agents en parallèle, lecture seule)
- **Systems-designer** : lis les formules et les JSON, repère les outliers, les progressions cassées, les stratégies dégénérées (builds qui écrasent tout, objets morts).
- **QA/balance** : lance les tests `tests/balance/` et rapporte les écarts à la cible, avec les chiffres.
- **Economy-designer** (si monnaies/matériaux/craft concernés) : sources et puits, inflation, relances.
Sortie : tableau « valeur actuelle / cible / écart / cause probable », classé par impact.

## Phase 2 — Propositions
Présente 2 à 3 jeux de changements avec leur effet chiffré attendu et leurs risques de bord (ex. un buff d'objet qui casse un combo). Un changement = un fichier JSON + une clé + ancienne/nouvelle valeur. **Pause : Juan David choisit.**

## Phase 3 — Application
Applique uniquement le jeu de changements approuvé, demande « puis-je écrire dans [fichier] ? » pour chaque fichier, incrémente `data_version`. Ne touche pas aux formules sans approbation séparée.

## Phase 4 — Vérification (agent qa-tester indépendant)
Relance les tests d'équilibrage et les tests unitaires du système. Confirme que les valeurs sont dans les cibles. Si une cible était fausse (ex. plage de test trop étroite), signale-le plutôt que d'élargir silencieusement la plage. Portes de `bs-studio` : G1 `lead-programmer` si une formule change, G5 `data_version`, G6 `creative-director` si un changement touche l'identité d'un héros ou d'un objet.

## Rapport final
Tableau avant/après, fichiers et clés modifiés, `data_version`, résultats réels des tests, points laissés à valider en jeu (ressenti), et suggestion d'un test d'équilibrage à ajouter si une régression est possible.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
