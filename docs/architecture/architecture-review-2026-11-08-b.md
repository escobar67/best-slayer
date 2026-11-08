# Architecture Review Report
Date: 2026-11-08 (deuxième passe)
Mode: full
Workflow: full
Engine: Godot 4.7 (4.7.2 installé)
GDDs Reviewed: 18 systèmes (+ systems-index et game-concept comme références)
ADRs Reviewed: 12 (tous Accepted)

Reviewed-Content-Hash: docs/architecture/adr-0001-donnees-json.md 3cbbc823de75bec3d9894338e37cd39d8137c102
Reviewed-Content-Hash: docs/architecture/adr-0002-signaux-et-services.md 8365b57c9dd141e1f60688990e45d42f0415d44e
Reviewed-Content-Hash: docs/architecture/adr-0003-entites-et-composants.md c9b043dd0934c7707891037b0e5de3bff86afa7d
Reviewed-Content-Hash: docs/architecture/adr-0004-detection-des-coups.md 0b04f8b98d05e318606757a3d4786183f254ff05
Reviewed-Content-Hash: docs/architecture/adr-0005-feedback-visuel-local.md 5b880eab6d1d9f76033e06796b544f96e801575a
Reviewed-Content-Hash: docs/architecture/adr-0006-autorite-serveur-tick-fixe.md 58b254ce2d38b7e41318cad4810a96ddf6f0103a
Reviewed-Content-Hash: docs/architecture/adr-0007-hasard-a-graine.md 74950dca88c88624d218be3dd3a34aa54c4dad02
Reviewed-Content-Hash: docs/architecture/adr-0008-stats-et-modificateurs.md 399c7ca8e675318896b2b690f6b05cba40d42230
Reviewed-Content-Hash: docs/architecture/adr-0009-sauvegarde-profil-suspension.md 97c4ae5ea8f09721a306ea1710ad96d894e0acad
Reviewed-Content-Hash: docs/architecture/adr-0010-entrees-et-remappage.md 9fd62b694f7876e70adb226d651840a013d45c99
Reviewed-Content-Hash: docs/architecture/adr-0011-cycle-de-vie-de-la-partie.md 0d8c5fbf19de4fcc500814e9e2a30a447370ad1a
Reviewed-Content-Hash: docs/architecture/adr-0012-budget-de-performance.md b9c5aa2353b9eb1804a0ac0b596971a1af3422bd
Reviewed-Content-Hash: design/gdd/boss-scriptes.md 5ad3a7ef698f2e3b0b6123dd027bfbda45882115
Reviewed-Content-Hash: design/gdd/combat-et-degats.md 993d36f3f709f76a2a153021b5b1dd13bd664c29
Reviewed-Content-Hash: design/gdd/controleur-du-heros.md 8eac69c054955c2a1cda218b531cb729938d8389
Reviewed-Content-Hash: design/gdd/donnees-equilibrage.md f4a351c419c9ff6c17c251ca6b8094f9a4a4acad
Reviewed-Content-Hash: design/gdd/ecran-d-amelioration.md 234456edc2856dc66371b232c737ee6f5e9f12ff
Reviewed-Content-Hash: design/gdd/feedback-et-juice.md c47b8614e7c9cd66d5190d3bd043e6f5a3844735
Reviewed-Content-Hash: design/gdd/game-concept.md 5edeecdfcc1f0da47ecfcbcf8ef555e2d578477b
Reviewed-Content-Hash: design/gdd/gestion-de-partie.md 3060f346ab1137bd8b1b041d5c10d322107b5922
Reviewed-Content-Hash: design/gdd/hasard-a-graine.md 4cf8e2c8c5827fea82786ec8f0656ec77a07026a
Reviewed-Content-Hash: design/gdd/heros-et-competences.md 9c49297d14ba9492a1e0258665788b2bf5776db7
Reviewed-Content-Hash: design/gdd/hud-de-combat.md 0c759536313b78208d0d0a3e65c9921953a43aa8
Reviewed-Content-Hash: design/gdd/ia-ennemie.md d44eaecaee8e01400d5ed7a601d8587cbedc9c02
Reviewed-Content-Hash: design/gdd/menus-et-hub.md fe554efb8f8493bd354940ca2f953b5a1fb6ba89
Reviewed-Content-Hash: design/gdd/objets-et-raretes.md 01ed7f7733cb37368f570800e8a077be60a2aea8
Reviewed-Content-Hash: design/gdd/profil-et-sauvegarde.md 845e98fca977f8fc39e5e188fa8162c42c21c59b
Reviewed-Content-Hash: design/gdd/sons-et-musique.md 6277f5ffd42ca7b0d1b12ba7f0050c2c15939403
Reviewed-Content-Hash: design/gdd/stats-et-modificateurs.md a684b275a5cc8978cbb75b114a1bcd7dca2105b1
Reviewed-Content-Hash: design/gdd/systems-index.md 551e11d0b6a30ec03eaf0d63c74c026f63e2e819
Reviewed-Content-Hash: design/gdd/vagues-et-apparitions.md 6100dfb9dae506e9cc0fd261b4c7247fb6c010dc
Reviewed-Content-Hash: design/gdd/xp-et-niveaux.md 643a4f44ae408a4ed1ea62e0976e6b2c2bcbd122
Reviewed-Content-Hash: docs/architecture/tr-registry.yaml 583982d742f1a8c0b4c1ed08705b3a6c8dd61b7e
Reviewed-Content-Hash: docs/architecture/architecture.md e47e81de64500ba33d419db137c66178ac7ddcd6
Reviewed-Content-Hash: docs/engine-reference/godot/VERSION.md 7d58c66507748b1c3cb887c2f955d3c6be43ea54

## Traceability Summary
Total : 72 exigences — 55 couvertes par un ADR Accepted (76 %), 14 partielles, 3 lacunes.
Détail : `docs/architecture/requirements-traceability.md`.

### Lacunes restantes (Presentation, non bloquantes pour Foundation/Core)
- TR-hud-002 (hud-de-combat.md) — Mise à l'échelle et options d'affichage (taille 75–125 %, opacité)
- TR-menus-002 (menus-et-hub.md) — Tous les textes dans des fichiers de traduction (aucune chaîne en dur)
- TR-sons-002 (sons-et-musique.md) — Musique adaptative à 3 couches suivant l'intensité de la vague

## Conflits entre ADR
Aucun. Les 5 conflits de la première passe sont résolus : contrat `Combat.apply` (ADR-0004), propriété de l'état de partie (ADR-0002/0011), plafond de l'arrêt sur image (ADR-0005, `feedback.json`), nom `GameData.get_domain` (ADR-0001), dépendance 0004→0006.

## ADR Dependency Order
adr-0001, adr-0002, adr-0007, adr-0003, adr-0005, adr-0006, adr-0008, adr-0009, adr-0004, adr-0010, adr-0011, adr-0012 (aucun cycle).

## Engine Compatibility Issues
Version moteur pinnée : 4.7. Aucun ADR sans en-tête de compatibilité. Vérifications à faire avant le codage du système concerné : réseau 4.7 (ADR-0006, prototype à 2 joueurs avant l'Alpha), requêtes de forme Jolt (ADR-0004), `DirAccess.rename` sous Windows (ADR-0009), remappage d'entrées en 4.7 (ADR-0010), interface en pause (ADR-0011).

## Required ADRs
- Audio (bus, musique adaptative) avant l'épopée Sons.
- Interface et localisation (échelle d'interface, traductions) avant les épopées HUD et Menus.
- Réseau multijoueur détaillé avant l'Alpha.

## Verdict: CONCERNS
Les piliers Foundation et Core sont couverts par des ADR Accepted et sans conflit. Les 3 lacunes Presentation (échelle d'interface, traductions, musique adaptative) et les vérifications moteur ci-dessus restent à lever avant leurs épopées. Le plan d'architecture (`architecture.md`) est écrit ; la relecture TD-ARCHITECTURE et LP-FEASIBILITY est ignorée (mode lean).

## Reviewer Notes
Rapport manuel (le skill n'est pas installé dans le chat) ; revue de l'agent `godot-specialist` NOT ASSESSED (agent indisponible).
