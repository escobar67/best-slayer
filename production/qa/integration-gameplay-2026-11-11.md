# Intégration gameplay — 2026-11-11 (Codex)

Base commune : `main` / `origin/main` à `5d291cc`, branche `codex/2026-11-11-integration-gameplay`.

## Périmètre vérifié

- Vagues : composition par budget, vagues spéciales, plafonds incluant les annonces, anneau d'apparition et cases libres, apparitions déclenchées en ticks.
- IA ennemie : phases, télégraphes, interruption, ciblage par menace, séparation, Élites et affixes, explosions créditées au héros.
- Boss : sélection d'attaques et délais en ticks, transitions sans saut de seuil, déséquilibre, coopération et enchaînements compatibles avec les scènes existantes.
- HUD et feedback : compétence en vol, temps restant de vague, barres des Élites, dégâts critiques affichés, flashs atténués et taille des chiffres réglables.
- Objets uniques : générateur commun, restrictions par héros, noms sans remise, séquence conservée après suspension et unité relative du bonus de vie corrigée.
- Régressions corrigées : Bastion et Pétard chargeaient les statistiques du Rouillard ; l'habillage du Rouillard masquait aussi les silhouettes et armes des boss.

## Tests automatiques

Godot 4.7.2, profil de test isolé sous `.scratch/integration-gameplay-profile`.
La base comptait 491 tests ; tous les tests de `production/port-pending/tests/` sont maintenant actifs dans `tests/` avec leurs `.uid`.
Les anciens tests ont été adaptés aux statistiques, champs et groupes de projectiles actuels.
Le contrôle intégral du catalogue actuel reste dans `tests/unit/progression/item_budget_test.gd`.
La sauvegarde/restauration des Uniques et la conservation de l'apparence du boss ont des tests de régression dédiés.

Commande :

```powershell
$env:APPDATA = Join-Path $PWD '.scratch/integration-gameplay-profile'
& 'C:/Program Files/Godot/Godot_v4.7.2-stable_win64_console.exe' --headless -s res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests --ignoreHeadlessMode
```

Résultat final : **610 tests dans 98 suites, 0 erreur, 0 échec, 0 test ignoré, code de sortie 0**, en 2 min 20 s ; rapport local `reports/report_73/index.html`.

## Contrôle visuel

Rendu réel en OpenGL Compatibility, GeForce RTX 4060, 1100 × 620, profil isolé.
Scènes montées dans l'arène actuelle avec des positions contrôlées et la simulation immobilisée pour les captures ; il ne s'agit pas d'une partie complète jouée.

- [Ennemis, Élite incendiaire et HUD](evidence/integration-2026-11-11-ennemis.png) : modèles actuels conservés, affixe et barre de vie de l'Élite visibles.
- [Contremaître et télégraphe de charge](evidence/integration-2026-11-11-boss.png) : silhouette propre, marteau, bande de danger, vie et déséquilibre affichés.

Les captures ont été ouvertes et contrôlées après leur génération.
Le moteur signale deux textures GL non libérées à la fermeture du processus de capture ; le rendu et les sauvegardes PNG aboutissent.
Le backend headless signale aussi un matériau nul pendant le test d'icône de lame en vol, sans échec de test ; diagnostic moteur à suivre séparément.

## Suite logique

Jouer une partie complète avec chacun des quatre héros pour évaluer le rythme des vagues, les ressources de forge et la difficulté des boss.
Cette intégration ne remplace pas ce contrôle du ressenti et de l'équilibrage sur la durée.
