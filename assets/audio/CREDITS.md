# Crédits audio

| Fichiers | Source | Licence |
|---|---|---|
| `sfx/*_N.wav` (50 variantes, 27 événements) | Montés le 2026-11-11 par `tools/audio/build_sfx.py` à partir du **Sonniss #GameAudioGDC Bundle 2026** (344 Audio, David Dumais Audio, Epic Stock Media, Cinematic Sound Design, Alexander Kopeikin, InMotionAudio, Ivo Vicic, Jake Fielding, Federico Soler, The Noisery, SoundBits…) et de **Flame Sound — Free Cinematic SFX** (Firestarter, Inferno) | Sonniss : libre de droits, usage commercial, sans attribution ; interdit de revendre les sons seuls et de s'en servir pour entraîner une IA. Flame Sound : libre de droits intégré à une production ; interdit de redistribuer les fichiers seuls ou de les rendre publics hors du jeu |
| `sfx/severe_envol_1.wav`, `severe_pose_1.wav`, `severe_glisse_1.wav`, `severe_outils_1.wav`, `severe_onde_1.wav` | Synthèse originale (`tools/audio/gen_severe_sfx.py`, 2026-11-11) : lévitation et attaque aérienne de Sévère, provisoires en attendant une recette `build_sfx.py` | Aucun échantillon tiers |

Liste exacte des fichiers de banque utilisés : `tools/audio/sfx_sources.json`. Les banques brutes ne sont **jamais**
versionnées : le dépôt doit rester **privé** tant qu'il contient ces sons montés (licence Flame Sound).

## Musique (assets/audio/music)
Boucles PROVISOIRES générées par `tools/gen_music_placeholders.py` (synthèse maison, aucun droit tiers). À remplacer lors de la direction artistique ; les noms `<thème>_<couche>.wav` restent le contrat.
