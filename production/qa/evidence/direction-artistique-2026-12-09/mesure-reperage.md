# Repérage des 4 héros, caméra de jeu, la Cour (Vulkan logiciel), 2026-12-10

Audit AAA du 2026-12-09, constat 5. Captures : `tools/qa/capture_direction_heros.gd` (avant = code et données de
`main` ; après = liseré d'accent + matières harmonisées, `feedback.json > hero_accent`, `heroes/<id>.json > look`).
Mesure : `tools/qa/mesure_reperage_heros.py` (observations, pas de verdict). L = luminance écran (0..1) ; contraste du
bord = (L bord − L fond) / (L fond + 0,05) ; fond = anneau de 2 à 14 px autour de la silhouette. Les poses de repos
ne sont pas à la même image de l'animation d'une capture à l'autre (écarts de quelques pour cent sur la surface).
Masques PNG non gardés (39 Mo) : relancer le script de capture pour les refaire.

| capture | px | L héros | L bord | L fond | contraste du bord | écart de couleur bord/fond | chroma du bord |
|---|---|---|---|---|---|---|---|
| breche-dos-apres | 30372 | 0.492 | 0.493 | 0.114 | +2.32 | 0.694 | 0.132 |
| breche-dos-avant | 30220 | 0.426 | 0.467 | 0.105 | +2.33 | 0.662 | 0.117 |
| breche-trois-quarts-apres | 29715 | 0.429 | 0.547 | 0.160 | +1.84 | 0.697 | 0.106 |
| breche-trois-quarts-avant | 29603 | 0.336 | 0.435 | 0.157 | +1.34 | 0.520 | 0.095 |
| demain_9-dos-apres | 12966 | 0.362 | 0.417 | 0.123 | +1.70 | 0.519 | 0.045 |
| demain_9-dos-avant | 12856 | 0.313 | 0.334 | 0.112 | +1.37 | 0.398 | 0.052 |
| demain_9-trois-quarts-apres | 13226 | 0.378 | 0.460 | 0.168 | +1.34 | 0.517 | 0.052 |
| demain_9-trois-quarts-avant | 13169 | 0.320 | 0.373 | 0.149 | +1.12 | 0.405 | 0.051 |
| fantassin-dos-apres | 12442 | 0.256 | 0.329 | 0.098 | +1.56 | 0.407 | 0.126 |
| fantassin-dos-avant | 12313 | 0.197 | 0.264 | 0.105 | +1.02 | 0.334 | 0.123 |
| fantassin-trois-quarts-apres | 12979 | 0.243 | 0.380 | 0.135 | +1.32 | 0.443 | 0.116 |
| fantassin-trois-quarts-avant | 12941 | 0.182 | 0.316 | 0.133 | +1.00 | 0.370 | 0.112 |
| severe-dos-apres | 18528 | 0.341 | 0.410 | 0.183 | +0.97 | 0.465 | 0.237 |
| severe-dos-avant | 18527 | 0.210 | 0.304 | 0.141 | +0.85 | 0.374 | 0.182 |
| severe-trois-quarts-apres | 27694 | 0.367 | 0.402 | 0.188 | +0.90 | 0.464 | 0.211 |
| severe-trois-quarts-avant | 27005 | 0.250 | 0.327 | 0.175 | +0.68 | 0.385 | 0.184 |

Lecture : le bord de chaque héros reste plus clair que son fond (contraste > 0 partout) ; il monte sur 7 captures
sur 8 (Brèche de dos, déjà la plus claire, reste au même niveau). Le Fantassin, le plus sombre avant (L héros 0,18 à
0,20), gagne le plus (+0,30 à +0,54 de contraste). Le fond autour de Sévère s'éclaircit un peu (0,14 → 0,18) : lumière
indirecte d'écran (SSIL) renvoyée par son corps plus clair, pas l'accent (il n'éclaire que le calque du héros).
