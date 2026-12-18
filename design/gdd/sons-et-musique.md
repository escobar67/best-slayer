---
status: designed
source: (aucun code — aucun son dans le projet)
date: 2026-11-08
verified-by: Juan David
---

# Sons & musique

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean — décisions par défaut, à valider en Questions ouvertes)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: sensation « juicy » (sons très marqués) ; Pilier 1 — lisibilité (les télégraphes s'entendent)

## Summary

Le son rend le combat **lisible à l'oreille** et très satisfaisant : chaque télégraphe a un son distinct, chaque coup un
impact sec, chaque rareté un éclat qui monte. La musique est **orchestrale** (référence : l'énergie de *Heartsteel* et des
thèmes de *League of Legends*) et **adaptative** : elle s'intensifie avec la vague, change pour chaque boss et se calme dans
le hub. Le mixage donne toujours la priorité aux sons de danger. Outils 100 % gratuits (Godot, sons libres de droits ou
générés, logiciels gratuits).

## Overview

Le système fournit : des **bus** de mixage (Général, Musique, Effets, Voix, Interface), une bibliothèque d'événements sonores
reliés aux mêmes déclencheurs que le Feedback, un gestionnaire de **voix** (limite de sons simultanés et priorités), et un
lecteur de musique par **couches** (stems) qui se mélangent selon l'intensité. Valeurs dans `assets/data/audio.json`,
fichiers dans `assets/audio/`.

## Player Fantasy

« Je ressens chaque coup et j'entends le danger arriver. » Le « clang » du finisher, le sifflement aigu du Faucheur qui se
prépare, le « gloup » du Tireur, la mèche du Pétard qui grésille plus vite ; et l'orchestre qui monte quand l'arène se
remplit.

## Detailed Design

### Core Rules

1. **Bus** : Général → (Musique, Effets, Voix, Interface). Curseurs dans les options (Menus R8), sauvegardés dans
   `settings.cfg`. Un **limiteur** sur Général évite la saturation.
2. **Priorités** (même échelle que le Feedback) : P1 télégraphes ennemis/boss, alertes de vie et annonce des portes de vague (`gate_announce`, 2026-12-02 : elle dit d'où vient la vague, hors champ compris) ; P2 coups reçus ; P3 coups
   portés, compétences, objets ; P4 ambiance, gemmes. Quand la musique et beaucoup d'effets jouent, les P1 sont toujours
   audibles : la musique et les P4 baissent de 4 dB pendant un télégraphe de boss (*ducking*).
3. **Limite de voix** : au plus 48 sons simultanés ; au plus 4 instances du même son (les plus anciennes ou les plus lointaines
   sont coupées) ; les P1 ne sont jamais coupés.
4. **Variation** : chaque son répété (coups, pas, gemmes) a 3 – 5 variantes et une petite variation de hauteur (±5 %) et de
   volume (±2 dB) pour ne jamais sonner mécanique. Cette variation utilise le hasard **cosmétique** (pas un flux de gameplay).
5. **Son spatialisé** : effets en 3D autour de l'auditeur (la caméra) avec atténuation ; les P1 hors champ restent audibles
   et indiquent la direction.
6. **Identité sonore par type** : chaque ennemi a 3 sons (préparation, attaque, mort), chaque boss un jeu complet, chaque
   type de dégâts une « couleur » (physique métallique, feu crépitant, foudre électrique, faille aspirée/inversée).
7. **Sons du héros 1** : 3 coups de combo (le 3ᵉ plus lourd), lancer et retour de la lame (sifflement qui change de sens),
   rattrapage (« tac »), marques de Rouille (« clic » croissant 1 → 3), arrachement, éclat, ultime ; dash, saut, coup reçu.
8. **Interface** : survol et choix de carte, éclat de rareté croissant (le légendaire et l'unique « sonnent »), montée de
   niveau, recharge prête (discret), ultime prêt (marqué), bannières de vague.
9. **Musique adaptative** (F1) : 3 couches par thème d'arène (base, percussions, cuivres/chœurs) dont le mélange suit
   l'intensité ; un thème par boss avec une montée à chaque phase ; thème du hub calme ; jingles de victoire et de défaite.
   **Thème de combat par arène** (2026-12-18, « une partie ne joue qu'un thème ») : chaque carte a sa liste de pistes
   (`audio.json > music > arena_themes`) : Cour `arena` + `arena_cour_b`, Radôme `arena_radome_a/b`, Fonderie
   `arena_fonderie_a/b` (plus métallique, industrielle). Elles alternent toutes les `arena_rotate_waves` vagues, sans
   hasard (même piste chez l'hôte et l'invité) ; le changement tombe au début de la pause qui précède la vague, en
   fondu de thème calé sur la mesure, jamais pendant une vague ni un boss. Carte absente : `arena`. Le Débordement garde
   `arena`. Tous les boss ont leur thème (l'Astrarique depuis le 2026-12-18).
10. **Voix** (VS) : répliques sarcastiques courtes du héros et des boss, jamais pendant un télégraphe ; au plus une toutes
    les 8 s.
    Branchement prêt depuis le 2026-12-09 (constat 15) : `audio.json > voice_events` (hero_ult, hero_death,
    hero_level_up, boss_intro, boss_phase ; « <clé>_<id> » pour un héros ou un boss précis), `AudioService.play_voice`
    (garde de `voice_min_gap_s` = 8 s et de `voice_telegraph_guard_s` après un P1). Table vide tant qu’aucune réplique
    n’est enregistrée. Ambiance d’arène : boucle stéréo par carte (`arena_maps.json > maps.<id>.ambience`), bus Ambiance
    envoyé vers Effets.
11. **Production gratuite** : sons libres (CC0) et/ou générés, montés avec des logiciels gratuits (Audacity, LMMS ou
    équivalents) ; musique composée ou générée par IA avec droits d'usage commercial vérifiés. Format OGG Vorbis.

### Interactions with Other Systems

| Système | Ce qui déclenche un son | Sens |
|---|---|---|
| Combat (5), Héros (9), IA (10), Boss (12) | Mêmes événements que le Feedback (coups, préparations, morts, phases) | → Sons |
| Vagues (11), Gestion de partie (6) | Intensité, début/fin de vague, victoire, défaite | → Musique |
| Écran d'amélioration (26), HUD (25) | Sons d'interface | → Sons |
| Feedback (24) | Déclencheurs jumelés, priorités communes | ↔ |
| Profil (21), Menus (27) | Volumes par bus | → Sons |

## Formulas

**F1 — Intensité musicale** : `I = clamp(0,5 × ennemis_vivants / max_alive + 0,3 × (1 − PV / PV_max) + 0,2 × min(w / 20, 1), 0, 1)`,
lissée sur 2 s. Couche base toujours ; percussions à `I ≥ 0,35` ; cuivres/chœurs à `I ≥ 0,7` (fondus de 1,5 s).
*Exemple* : 20 ennemis sur 30, PV à 50 %, vague 10 → 0,33 + 0,15 + 0,10 = 0,58 → base + percussions.

**F2 — Atténuation 3D** : volume plein jusqu'à 5 m, décroissance jusqu'à 40 m, silence au-delà (P1 : plancher à −18 dB).

## Edge Cases

- **Explosions en chaîne** (Pétards) : limite de 4 instances (R3) + légère compression pour garder le punch sans saturer.
- **Pause solo** : effets en pause, musique filtrée (passe-bas) plutôt que coupée.
- **Joueur sourd ou son coupé** : toute information sonore a un équivalent visuel (Feedback).
- **Boss pendant une vague spéciale** : le thème du boss remplace la musique d'arène (fondu de 2 s).
- **Boss sans thème** : il garde la piste de l'arène jouée pendant la pause qui le précède (la rotation compte la vague
  qui vient hors vague, donc pas de changement en entrant dans le combat).
- **Thème d'arène sans fichier** : repli sur `arena`, puis sur le hub (`music_service.gd > _playable_theme`).
- **Thème de partie local** (`match_theme`, dossier privé) : s'il existe, il passe avant les thèmes d'arène.
- **Écarts avec le code actuel** : aucun son ni bus ; tout est à créer.

## Dependencies

**Amont (GDD écrits)** : Feedback (24), Combat (5), Héros (9), IA (10), Boss (12), Vagues (11), Gestion de partie (6), Profil (21).
**Aval** : PNJ du hub (29, voix), Emotes (31).

**Interface proposée** : autoload `Audio` (`play(event_id, position, priority)`, `set_intensity(i)`, `play_music(theme)`),
`audio.json` (événements → fichiers, variantes, volumes, priorités).

## Tuning Knobs

| Réglage | Valeur | Plage |
|---|---|---|
| Voix simultanées / par son | 48 / 4 | 32 – 64 / 2 – 6 |
| Ducking pendant un télégraphe de boss | −4 dB | −2 – −8 |
| Variation de hauteur / volume | ±5 % / ±2 dB | — |
| Seuils de couches musicales | 0,35 / 0,7 | — |
| Distance d'atténuation | 5 → 40 m | — |
| Intervalle mini entre répliques | 8 s | 5 – 15 |
| Thèmes de combat par carte / vagues par piste | `audio.json > music > arena_themes` / `arena_rotate_waves` = 2 | ≥ 1 |
| Tempo des thèmes (calage des fondus sur la prochaine mesure, audit 66) | `audio.json > music > tempo`, défaut 120 BPM 4/4 ; 0 = sans calage | — |
| Réverbération par arène (bus Effets, audit 65) | `arena_maps.json > maps.<id>.reverb`, wet 0,08 – 0,16 | wet ≤ 0,2 |
| Compresseur de Général (avant le limiteur, audit 65) | seuil −12 dB, ratio 3:1 (`default_bus_layout.tres`) | — |

## Visual/Audio Requirements

Ce document est l'exigence audio. Liste de production MVP : ~60 effets (héros 1 : 15 ; 4 ennemis × 3 = 12 ; 3 boss × 6 = 18 ;
interface : 10 ; ambiance : 5), 1 thème d'arène en 3 couches, 3 thèmes de boss, 1 thème de hub, 2 jingles.

## Game Feel

Les sons d'impact doivent être **courts, secs et graves** (le poids), ceux des télégraphes **aigus et distincts** (l'alerte).
Le finisher doit être le son le plus satisfaisant du jeu.

## UI Requirements

Curseurs de volume par bus dans les options (Menus R8), avec un son de test à chaque réglage.

## Cross-References

`design/gdd/feedback-et-juice.md` (priorités, déclencheurs), `design/gdd/menus-et-hub.md` (options),
`design/gdd/boss-scriptes.md`, `design/gdd/ia-ennemie.md`, `design/gdd/heros-et-competences.md`.

## Acceptance Criteria

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1 | **Étant donné** le volume Musique à 0, **quand** on joue, **alors** aucune musique, les effets restent ; le réglage est gardé au redémarrage. | Intégration — `test_audio_bus.gd` |
| CA-02 | R3 | **Étant donné** 20 Pétards qui explosent au même tick, **quand** on compte les voix, **alors** au plus 4 sons d'explosion et 48 voix au total ; un télégraphe de boss simultané est joué. | Logique — `test_voice_limit.gd` |
| CA-03 | R2 | **Étant donné** un télégraphe de boss, **quand** il démarre, **alors** la musique baisse de 4 dB pendant sa durée, puis revient. | Logique — `test_ducking.gd` |
| CA-04 | R4 | **Étant donné** 10 coups de combo d'affilée, **quand** on relève les sons joués, **alors** au moins 3 variantes différentes et des hauteurs différentes ; aucun flux de gameplay n'a avancé. | Logique — `test_sound_variation.gd` |
| CA-05 | F1 | **Étant donné** 20/30 ennemis, PV 50 %, vague 10, **quand** on calcule l'intensité, **alors** 0,58 et seules base + percussions jouent. | Logique — `test_music_intensity.gd` |
| CA-06 | R6 | **Étant donné** chaque type d'ennemi et de boss, **quand** on valide `audio.json`, **alors** chaque attaque a un son de préparation distinct (aucun fichier partagé entre deux types). | Logique — `test_audio_coverage.gd` |
| CA-07 | R11 | **Étant donné** la liste des fichiers audio, **quand** on vérifie les licences, **alors** chaque fichier a une source et une licence compatible usage commercial notées dans `assets/audio/CREDITS.md`. | Revue — checklist |

## Open Questions

1. Musique : composition par IA (droits à vérifier selon l'outil) ou musique libre existante pour le MVP ?
2. Voix du héros au MVP ou en Vertical Slice ?
3. Un « thème » propre à chaque héros dans la musique d'arène (comme les thèmes de personnages) ?

## Historique des réglages de `audio.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/audio.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`_pitch_var`** : Variation de hauteur par défaut (± fraction). Un événement peut la remplacer par « pitch_var » (audit point 28, 2026-12-04) : ±9 % sur les impacts et les pas, ±10 % sur les couches élémentaires. Hasard cosmétique seulement.
- **`events/spawn_group/_doc`** : Apparition d'un groupe d'ennemis (arena_waves.json > spawn_sound, avis extérieur du 2026-12-05) : zap de distorsion et souffle bref, spatialisé, plus discret que la porte. Monté par tools/audio/build_spawn_sfx.py depuis la banque locale (BOOM Library Cinematic Series).
- **`events/team_signal/_doc`** : Signal de coop (hud_signals.gd) : tintement court de verrouillage, réutilisé (aucun nouveau fichier).
- **`events/esquive_lue/_doc`** : Esquive au dernier moment (hero_controller.json > read_dodge) : tintement de la lame rattrapée, réutilisé (aucun nouveau fichier).
- **`events/impact_feu/_doc`** : Couche élémentaire du feu (damage_types.feu, audit point 28) : attaque crépitante de la braise et de la boule de feu de Sévère, coupée court. Fichiers existants seulement.
- **`events/impact_faille/_doc`** : Couche élémentaire de la faille (damage_types.faille, audit point 28) : aspiration du portail de Faille (fermeture, ouverture), transposée vers l'aigu et coupée court. Fichiers existants seulement.
- **`_damage_types`** : Couche élémentaire jouée sur un ennemi touché selon le type de dégâts (GDD Sons & musique R6). Vide = aucun son existant adapté : la foudre attend un crépitement électrique à produire (audit point 28).
- **`_enemy_impacts`** : Son d'impact sur un ennemi touché par un héros, 2 couches par type (2026-11-26, audio_service.gd > _on_damage_taken) : « claque » = la matière du corps (os et lame du Faucheur, coquille du Tireur, plaque du Tank, fer-blanc du Pétard), « masse » = le poids. Depuis le constat 15 de l'audit AAA (2026-12-09) : 3 variantes par couche et par type, faites de prises CC0 propres aux ennemis (enemy_<type>_hit_N, enemy_<type>_body_N ; tools/audio/build_enemy_ambience_sfx.py), plus aucun son du héros transposé. Priorité 4 : jamais devant les sons des héros. Pas sur les boss (ils ont leur propre son), ni pour les dégâts sur la durée.
- **`_enemy_telegraphs`** : Son de préparation propre à chaque type d'ennemi (GDD Sons & musique R6, CA-06 ; 2026-12-02) : joué au début de la préparation de l'attaque, à la place du « telegraph » générique. Un type absent de cette table garde « telegraph » (les boss ont leurs préparations bos_<id>_windup_*). Le Pétard pointe sur son bip de mèche « fuse_beep », sans baisse de la musique (audit point 64, 2026-12-04 : le générique baissait la musique à chaque Pétard en combat de boss).
- **`_enemy_deaths`** : Mort propre à chaque type d'ennemi (audit AAA 2026-12-09, constat 15 ; audio_service.gd > death_event) : jouée au signal « killed » à la place de combat_events.killed (« enemy_die », gardé pour un type absent de cette table). Prises CC0 montées par tools/audio/build_enemy_ambience_sfx.py.
- **`_enemy_vocals`** : Vocalisation propre à chaque type d'ennemi (constat 15) : jouée avec sa préparation d'attaque (AudioService.play_telegraph), en priorité 3 (elle peut être coupée, jamais la préparation P1). Vide ou absent = rien.
- **`_ambience`** : Boucles d'ambiance stéréo par arène (constat 15) : la carte nomme la sienne (arena_maps.json > maps.<id>.ambience), jouée en boucle sur le bus Ambiance (envoyé vers Effets : le curseur Effets la règle aussi) par AudioService.play_ambience au chargement de l'arène, coupée en fondu à la sortie. ambience_fade_s : durée des fondus d'entrée et de sortie (s).
- **`_voice_events`** : Répliques parlées (GDD Sons & musique R10, constat 15) : clé de moment -> événement du bus Voix. Vide = aucune réplique produite (aucune prise CC0 au ton du jeu trouvée le 2026-12-09). AudioService.play_voice essaie d'abord « <clé>_<id> » (héros ou boss, ex. hero_ult_fantassin, boss_intro_contremaitre) puis la clé seule ; au plus une réplique toutes les voice_min_gap_s secondes, et aucune dans les voice_telegraph_guard_s secondes qui suivent le départ d'un télégraphe P1.
- **`music/_doc_boss_layers`** : Couches d’un thème de boss par moment du combat (2026-12-03) : entrée (la base monte seule pendant que la barre se remplit), première phase, dernière phase ; les phases intermédiaires prennent la moyenne. Sans effet sur une piste unique.
- **`music/_doc_test_track`** : Nom facultatif d’une piste de test externe pour une build privée. Laisser vide pour utiliser les musiques du jeu.
- **`music/_doc_tempo`** : Calage des fondus sur la mesure (audit point 66, 2026-12-04 ; music_service.gd > _update_bar_sync) : un changement de couche ou de thème attend la prochaine barre de mesure du thème entendu, puis ses fondus (layer_fade_s, theme_fade_s) commencent. bar_sync : interrupteur. bpm / beats_per_bar : tempo par défaut d'un thème absent de tempo. tempo : par thème (nom sans « local_ ») ; bpm 0 = pas de calage (nappe sans pulsation, fondu immédiat). Les boucles provisoires générées des boss ont été retirées le 2026-12-10 (voir assets/audio/CREDITS.md).
- **`_doc_voix`** : Bus Voix (audit point 65, 2026-12-04) : réservé aux répliques parlées du héros et des boss (GDD Sons & musique R10, VS). Aucun son de voix n'existe encore : les murmures de l'Emprise sont mêlés aux sons d'attaque (bus Effets), et gate_announce est un tambour, pas une voix (P1 sur Effets). Une réplique se déclare comme tout événement avec "bus": "Voix" ; AudioService.resolve_bus la joue alors sur ce bus (repli Master s'il manque).
- **`music/_doc_theme_gain_db`** (texte d'avant le 2026-12-18) : Correction de volume par thème (dB), sous le réglage Musique des Options. 2026-12-12 : accueil local (home) trop fort au lancement, -6 ; musiques de combat couvertes par les coups, +3. Depuis le 2026-12-18, les thèmes d'arène (`arena_*`, normalisés à −13 LUFS comme `arena.ogg`) prennent aussi +3 ; les thèmes de boss (−14 LUFS) 0.
