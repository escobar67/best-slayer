# Tests à reporter (fusion Codex + Claude, 2026-11-11)

Ces tests ont été écrits pour la branche `main` de Claude (systèmes Vagues, IA ennemie, Boss, Objets, HUD, Feedback).
Ils échouent sur la branche de Juan David (`claude/reprise-2026-11-09`) tant que le système correspondant n'est pas
branché dans SES fichiers (`player.gd`, `wave_manager.gd`, `enemy_base.gd`, `hud.gd`, `item_database.gd`…) ou que son
catalogue/équilibrage diffère. Ils ne sont pas supprimés : à remettre dans `tests/` à mesure que chaque système est reporté.
