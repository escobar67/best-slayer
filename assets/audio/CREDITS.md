# Crédits audio

| Fichiers | Source | Licence |
|---|---|---|
| `sfx/*_N.wav` (50 variantes, 27 événements) | Montés le 2026-11-11 par `tools/audio/build_sfx.py` à partir du **Sonniss #GameAudioGDC Bundle 2026** (344 Audio, David Dumais Audio, Epic Stock Media, Cinematic Sound Design, Alexander Kopeikin, InMotionAudio, Ivo Vicic, Jake Fielding, Federico Soler, The Noisery, SoundBits…) et de **Flame Sound — Free Cinematic SFX** (Firestarter, Inferno) | Sonniss : libre de droits, usage commercial, sans attribution ; interdit de revendre les sons seuls et de s'en servir pour entraîner une IA. Flame Sound : libre de droits intégré à une production ; interdit de redistribuer les fichiers seuls ou de les rendre publics hors du jeu |
| `sfx/fantassin_swing_N.wav`, `fantassin_impact_N.wav`, `fantassin_spin_N.wav`, `fantassin_blade_throw_N.wav`, `fantassin_blade_catch_N.wav`, `fantassin_dash_N.wav`, `fantassin_finisher_N.wav`, `fantassin_thrust_N.wav`, `fantassin_plunge_N.wav`, `fantassin_ult_windup_1.wav`, `fantassin_ult_release_N.wav`, `crit_N.wav` (23 fichiers) | Montés le 2026-11-23 par `tools/audio/build_attack_sfx.py` à partir de **« Oculus Audio Pack 01 » d'Oculus VR, LLC** (https://developers.meta.com/vr/downloads/package/oculus-audio-pack-1/), récupéré via github.com/facebookincubator/meta-open-sound (release `oculus-audio-pack-v1.0.0`), et de synthèse maison (graves, crépitement d'énergie, tintement, pierre fendue). Extraits découpés, transposés, filtrés et superposés. | **CC BY 4.0** — crédit obligatoire : « "Oculus Audio Pack 01" by Oculus VR, LLC, licensed under CC BY 4.0 », à faire figurer dans les crédits du jeu. Usage commercial permis. |
| `sfx/severe_*.wav` — tous les sons de Sévère : `severe_swing_N`, `severe_impact_N`, `severe_coup_N`, `severe_finisher_N`, `severe_thrust_N`, `severe_plunge_N`, `severe_onde_1`, `severe_ult_windup_1`, `severe_ult_release_N`, `severe_braise_1`, `severe_couronne_1`, `severe_envol_1`, `severe_pose_1`, `severe_glisse_1`, `severe_outils_1`, `severe_charge_1` (29 fichiers) | Remontés le 2026-11-25 (4e version, **le feu d'abord**, prises de son réelles uniquement) par `tools/audio/build_severe_sfx.py`. Sources listées une à une dans `tools/audio/severe_sources.json` (téléchargées par `tools/audio/fetch_severe_sources.py`) : enregistrements Freesound de DanielVega, Electroviolence, EpicSoundEffects, GrimGrum, julianmateo_, Julien Matthey, kingsrow, Kreastricon62, LilMati, LookIMadeAThing, magnuswaker, NearTheAtmoshphere, qubodup, ReadeOnly, Sauron974, sergeeo, Za-Games ; « Fireball » de **qubodup** (Freesound 442827) ; BigSoundBank de Joseph Sardin (embrasement, grand feu, coup sourd) ; velours et drapeau de l'**Oculus Audio Pack 01** (Oculus VR, LLC). | CC0 pour toutes les prises Freesound et BigSoundBank sauf « Fireball » de qubodup : **CC BY 4.0** — mention « Fireball by qubodup (freesound.org/s/442827) » obligatoire dans les crédits du jeu, comme « Oculus Audio Pack 01, Oculus VR, LLC » (CC BY 4.0). |

Liste exacte des fichiers de banque utilisés : `tools/audio/sfx_sources.json`. Les banques brutes ne sont **jamais**
versionnées : le dépôt doit rester **privé** tant qu'il contient ces sons montés (licence Flame Sound).

## Musique (assets/audio/music)
Boucles PROVISOIRES générées par `tools/gen_music_placeholders.py` (synthèse maison, aucun droit tiers). À remplacer lors de la direction artistique ; les noms `<thème>_<couche>.wav` restent le contrat.

## Fichiers attendus (à produire) — epic Sons & musique, 2026-11-12

Le code est prêt : il suffit de déposer le fichier et de remplir le nom d'événement dans `assets/data/audio.json`.

| Fichier(s) | Événement / table | Usage (GDD Sons & musique) |
|---|---|---|
| `sfx/telegraph_faucheur_N.wav`, `telegraph_tireur_N.wav`, `telegraph_tank_N.wav`, `telegraph_boss_N.wav` | à déclarer, puis à appeler à la place de `telegraph` | R6, CA-06 : une préparation distincte par type (aujourd'hui les 4 partagent `telegraph_1.wav`, figé par `audio_coverage_test.gd`) |
| `sfx/impact_feu_N.wav`, `impact_foudre_N.wav`, `impact_faille_N.wav` | `damage_types.feu / foudre / faille` | R6 : « couleur » sonore par type de dégâts à l'impact |
| `sfx/offer_open_1.wav`, `card_hover_1.wav`, `rarity_flash_1.wav`, `rarity_flash_high_1.wav` | événements du même nom (réutilisent `card_pick_1.wav` / `level_up_1.wav`) | R8 : écran d'amélioration, éclat de rareté croissant |
| `music/<thème>_0|1|2.ogg` (base, percussions, cuivres/chœurs ; même durée) | thèmes `arena`, `hub`, `boss_<id>` | R9, F1 : remplace les boucles provisoires `.wav` |
| `music/<thème>.ogg` (piste unique) | repli si les 3 couches manquent | voir `music_model.gd` (`resolve_files`) |

Ne jamais publier `music/_local/` (musique sous droits, ignorée par Git).
