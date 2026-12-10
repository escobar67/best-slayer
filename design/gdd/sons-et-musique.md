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
