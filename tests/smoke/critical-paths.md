# Smoke Test: Critical Paths

**Purpose**: Run these 10-15 checks in under 15 minutes before any QA hand-off.
**Run via**: `/smoke-check` (which reads this file)
**Update**: Add new entries when new core systems are implemented.

## Core Stability (always run)

1. Le jeu se lance sur l'arène (puis le hub / menu quand il existera) sans plantage
2. Une nouvelle partie peut être lancée (Entrée après la fin, ou depuis le menu)
3. Les menus répondent à toutes les entrées sans geler

## Core Mechanic (update per sprint)

4. Le héros se déplace (ZQSD), saute, dashe ; la caméra suit à la souris
5. Le combo d'épée touche et repousse ; le 3ᵉ coup interrompt un Rouillard en préparation
6. La Lame boomerang touche à l'aller et au retour ; re-clic droit la rappelle
7. Une montée de niveau ouvre l'offre de 3 objets ; 1/2/3 choisit, R relance

## Data Integrity

8. Sauvegarde du profil sans erreur (quand Profil & sauvegarde existera)
9. Chargement : le profil et les options sont restaurés (idem)

## Performance

10. Pas de chute visible sous 60 i/s sur la machine cible (RTX 4060)
11. Pas de hausse de mémoire sur 5 minutes de jeu
