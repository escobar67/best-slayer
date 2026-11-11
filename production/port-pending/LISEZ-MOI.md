# Tests à reporter (fusion Codex + Claude, 2026-11-11)

Ces tests ont été écrits pour la branche `main` de Claude (systèmes Vagues, IA ennemie, Boss, Objets, HUD, Feedback).
Ils échouent sur la branche de Juan David (`claude/reprise-2026-11-09`) tant que le système correspondant n'est pas
branché dans SES fichiers (`player.gd`, `wave_manager.gd`, `enemy_base.gd`, `hud.gd`, `item_database.gd`…) ou que son
catalogue/équilibrage diffère. Ils ne sont pas supprimés : à remettre dans `tests/` à mesure que chaque système est reporté.


## Intégration terminée — 2026-11-11 (Codex)

Tous les tests de ce dossier ont été remis dans `tests/` avec leurs identifiants `.uid`.
Les vagues, l'IA ennemie, les boss, les objets, le HUD et le feedback sont raccordés aux scènes de la version commune.
Les assertions utilisant les anciens champs, le coût historique des objets ou les anciens groupes de projectiles ont été adaptées aux systèmes actuels.
Le catalogue actuel reste vérifié intégralement par `tests/unit/progression/item_budget_test.gd` ; le diagnostic du budget historique est testé sur des objets de référence.
La suite des vérifications et les preuves visuelles sont décrites dans `production/qa/integration-gameplay-2026-11-11.md`.
