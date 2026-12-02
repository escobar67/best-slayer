> **Mesure faite dans le cloud, sans rendu** (`--headless`, Xeon 2,1 GHz, 2 cœurs) : point de référence des temps CPU
> seulement. Images/s, GPU et appels de dessin n'y ont aucun sens. La vraie mesure se fait sur le PC :
> `tools/perf/mesure_partie_chargee.bat`.

# Mesure de performance — partie chargée

- Date : 2026-12-02 20:00:03
- Carte graphique :  ()
- Processeur : Intel(R) Xeon(R) Processor @ 2.10GHz, 2 cœurs logiques
- Pilote de rendu : vulkan, méthode forward_plus ; fenêtre (0, 0), échelle de rendu 1.0
- Partie : fantassin, carte cour, graine 1, jeu « moyen » ; reprise après la vague 13 (14:29 de partie)
- Fin de la mesure : plafond de 15.0 min réelles, vague 20 à 29:29 de partie, après 15:00 réelles, niveau 23
- V-Sync coupée et images/s libres ; 3 premières secondes ignorées (chargement) ; héros soigné sous 90 % des PV
- Budget (ADR-0012) : 16.6 ms par image, 2000 appels de dessin. Verdict OK si le 95e centile tient le budget
- Saccade : image de plus de 33 ms (deux images à 60 images/s). « Pic » : au moins 20 ennemis en vie (plafond solo 30)
- Parts cibles de l'image (ADR-0012) : simulation 3,0 ms, physique 3,0 ms, rendu 7,0 ms, interface 1,0 ms, audio 0,5 ms
- « Traitement » : temps de l'image hors physique (scripts, animations, IA, HUD et envoi du rendu ; moniteur `TIME_PROCESS`). « Simulation » : temps du dernier pas de simulation à 60 Hz, IA, serveur de partie, scripts `_physics_process` et physique Jolt compris (`TIME_PHYSICS_PROCESS`) ; à comparer aux parts simulation + physique, 6,0 ms
- **Rendu factice (`--headless`) : images/s, GPU et appels de dessin n'ont aucun sens ; seuls « Traitement » (ici sans rendu) et « Simulation » comptent.**

## Synthèse

| Moment | Images | Images/s moy. | 1 % bas | 95e centile (ms) | Pire (ms) | Saccades > 33 ms | GPU (ms) | CPU rendu (ms) | Traitement (ms) | Simulation (ms) | Appels de dessin max | Ennemis max | Verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Partie chargée entière | 129851 | 145 | 85 | 9.83 | 169.94 | 9 | 0.00 | 0.00 | 4.24 | 6.63 | 0 | 30 | OK |
| Pics (≥ 20 ennemis) | 26841 | 145 | 76 | 10.72 | 35.98 | 1 | 0.00 | 0.00 | 4.66 | 8.27 | 0 | 30 | OK |

## Moment par moment

| Moment | Images | Images/s moy. | 1 % bas | 95e centile (ms) | Pire (ms) | Saccades > 33 ms | GPU (ms) | CPU rendu (ms) | Traitement (ms) | Simulation (ms) | Appels de dessin max | Ennemis max | Verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Entre deux vagues (après la vague 13) | 387 | 145 | 122 | 7.72 | 8.82 | 0 | 0.00 | 0.00 | 3.07 | 1.18 | 0 | 0 | OK |
| Vague 14 | 9407 | 145 | 88 | 9.41 | 40.14 | 1 | 0.00 | 0.00 | 4.87 | 6.85 | 0 | 17 | OK |
| Entre deux vagues (après la vague 14) | 1740 | 145 | 97 | 8.99 | 17.86 | 0 | 0.00 | 0.00 | 4.09 | 5.43 | 0 | 9 | OK |
| Vague 15 | 9416 | 145 | 82 | 10.32 | 28.82 | 0 | 0.00 | 0.00 | 4.41 | 6.85 | 0 | 24 | OK |
| Entre deux vagues (après la vague 15) | 871 | 145 | 81 | 10.25 | 28.25 | 0 | 0.00 | 0.00 | 4.42 | 10.88 | 0 | 21 | OK |
| Vague 16 | 9405 | 145 | 75 | 10.85 | 35.98 | 2 | 0.00 | 0.00 | 4.74 | 8.80 | 0 | 27 | OK |
| Entre deux vagues (après la vague 16) | 1730 | 144 | 95 | 9.04 | 33.61 | 1 | 0.00 | 0.00 | 5.16 | 7.56 | 0 | 12 | OK |
| Boss mere_crachat (après la vague 16) | 18661 | 145 | 92 | 8.89 | 169.94 | 3 | 0.00 | 0.00 | 3.89 | 6.52 | 0 | 13 | OK |
| Vague 17 | 9412 | 145 | 85 | 9.36 | 37.80 | 1 | 0.00 | 0.00 | 4.32 | 6.19 | 0 | 21 | OK |
| Entre deux vagues (après la vague 17) | 870 | 145 | 106 | 8.19 | 24.79 | 0 | 0.00 | 0.00 | 3.63 | 6.07 | 0 | 1 | OK |
| Vague 18 | 9416 | 145 | 82 | 9.98 | 32.01 | 0 | 0.00 | 0.00 | 5.08 | 6.93 | 0 | 28 | OK |
| Entre deux vagues (après la vague 18) | 872 | 145 | 90 | 9.29 | 19.16 | 0 | 0.00 | 0.00 | 3.54 | 6.03 | 0 | 11 | OK |
| Vague 19 | 9413 | 145 | 77 | 10.48 | 28.52 | 0 | 0.00 | 0.00 | 4.21 | 8.19 | 0 | 30 | OK |
| Entre deux vagues (après la vague 19) | 872 | 145 | 95 | 9.06 | 21.94 | 0 | 0.00 | 0.00 | 3.65 | 5.85 | 0 | 12 | OK |
| Vague 20 | 33155 | 145 | 89 | 9.52 | 32.88 | 0 | 0.00 | 0.00 | 4.15 | 5.56 | 0 | 30 | OK |
| Entre deux vagues (après la vague 20) | 874 | 145 | 118 | 7.83 | 23.30 | 0 | 0.00 | 0.00 | 3.36 | 5.16 | 0 | 1 | OK |
| Boss grand_recycleur (après la vague 20) | 13350 | 145 | 91 | 8.71 | 144.81 | 1 | 0.00 | 0.00 | 3.54 | 6.71 | 0 | 1 | OK |

## Images les plus longues

| Durée (ms) | Moment | Ennemis | Horloge de partie |
|---|---|---|---|
| 169.9 | Boss mere_crachat (après la vague 16) | 13 | 18:14 |
| 144.8 | Boss grand_recycleur (après la vague 20) | 1 | 27:57 |
| 52.6 | Boss mere_crachat (après la vague 16) | 1 | 19:18 |
| 40.1 | Vague 14 | 10 | 14:40 |
| 37.8 | Vague 17 | 6 | 20:56 |
| 36.0 | Vague 16 | 26 | 17:15 |
| 35.5 | Vague 16 | 18 | 17:43 |
| 35.2 | Boss mere_crachat (après la vague 16) | 5 | 19:56 |
| 33.6 | Entre deux vagues (après la vague 16) | 12 | 18:13 |
| 33.0 | Entre deux vagues (après la vague 16) | 12 | 18:09 |
