# Prises CC0 des sons propres à Unreal

Sources de `unreal/tools/derive_sounds.sh` (Soigneur et Volant, contrôle AAA E27, 2026-12-23). Toutes sous licence
CC0 (domaine public), téléchargées depuis OpenGameArt ; renommées `oga_<pack>_<nom d'origine>`.

| Fichiers | Pack | Page |
|---|---|---|
| `oga_creature1_*` | 80 CC0 creature SFX | https://opengameart.org/content/80-cc0-creature-sfx |
| `oga_creature2_*` | 80 CC0 creture SFX #2 | https://opengameart.org/content/80-cc0-creture-sfx-2 |
| `oga_slime_*` | 40 CC0 water / splash / slime SFX | https://opengameart.org/content/40-cc0-water-splash-slime-sfx |
| `oga_angry_robot_bird.ogg` | Angry Robot Bird | https://opengameart.org/content/angry-robot-bird |

Prises déjà employées par la banque Godot évitées ici (`tools/audio/build_enemy_ambience_sfx.py` : cute_04/05/09 pour le
Pétard, die_02/04 et bug_04 pour le Faucheur, slime_* pour le Tireur ; Mère-Crachat : frog, burble, creature_slime, mud),
pour que le Soigneur et le Volant ne ressemblent à aucun autre ennemi.

## Corps, danger et lieux (audit du 2026-12-24)

Sources de `unreal/tools/derive_world_sounds.py`. Licence relevée sur chaque page le 2026-12-24 ; les pages à deux licences
sont prises sous CC0. Prises converties en OGG mono 48 kHz, coupées ; les sons du jeu sont des montages, plusieurs avec
une couche de la banque du jeu (`assets/audio/CREDITS.md`).

| Fichiers | Auteur | Page |
|---|---|---|
| `oga_bois_*` (4), `oga_cle_*` (3), `oga_enclume_*` (2), `oga_metalclaque`, `oga_metaltombe_2`, `oga_misc_06`, `oga_tole_*` (5) | rubberduck | https://opengameart.org/content/100-cc0-metal-and-wood-sfx |
| `oga_bulle_*` (2), `oga_clac_1`, `oga_claque_*` (4), `oga_gong_1`, `oga_ressort_*` (2), `oga_verre_*` (5) | rubberduck | https://opengameart.org/content/100-cc0-sfx |
| `oga_clac_*` (2), `oga_verre_06` | rubberduck | https://opengameart.org/content/100-cc0-sfx-2 |
| `oga_froisse_1`, `oga_grince_1`, `oga_metalsourd_*` (4) | blacklodgegames | https://opengameart.org/content/27-metal-audio-samples-sfx |
| `oga_bourdon_grave`, `oga_machine_08`, `oga_pompe_1`, `oga_scie` | rubberduck | https://opengameart.org/content/30-cc0-sfx-loops |
| `oga_fonte_*` (6) | bart | https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans |
| `oga_bip_1`, `oga_bizarre_*` (4), `oga_explosion_*` (2), `oga_laser_01`, `oga_sirene_1`, `oga_teleporte_02` | rubberduck | https://opengameart.org/content/50-cc0-sci-fi-sfx |
| `oga_carte_*` (3), `oga_ceinture_*` (2), `oga_couteau_*` (3), `oga_cuir_*` (2), `oga_cuirtombe`, `oga_drap_*` (4), `oga_gamelle_1`, `oga_griffe_1`, `oga_grince_2`, `oga_pasrpg_*` (6), `oga_tissuclic_*` (2) | Kenney | https://opengameart.org/content/50-rpg-sound-effects |
| `oga_choc_*` (3), `oga_metaltombe_1`, `oga_rochecasse_*` (3), `oga_rochetombe_*` (5), `oga_verrecasse_*` (4), `oga_verretombe_*` (2) | rubberduck | https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx |
| `oga_chaine_*` (3), `oga_cri_*` (2), `oga_cristal_*` (2), `oga_feu_*` (5), `oga_glu_*` (4), `oga_lame_*` (2), `oga_objpierre_*` (4), `oga_pieces_4`, `oga_pierres_*` (4), `oga_rugit_*` (3), `oga_verrou_*` (2) | rubberduck | https://opengameart.org/content/80-cc0-rpg-sfx |
| `oga_aimant` | qubodup | https://opengameart.org/content/atmospheric-interaction-sound-pack |
| `oga_cloche_*` (3) | PWL | https://opengameart.org/content/bell-dingschimes |
| `oga_oiseau_*` (2) | Aj_ | https://opengameart.org/content/birdcricketfrog-and-mosquito-sounds |
| `oga_roche_brise` | themightyglider | https://opengameart.org/content/breaking-rock |
| `oga_souffle_fatigue` | mikeask | https://opengameart.org/content/breathing-tired |
| `oga_eboulement` | StarNinjas | https://opengameart.org/content/cave-in |
| `oga_treuil_*` (3) | bart | https://opengameart.org/content/chain-winch-sounds |
| `oga_bourdon_elec` | themightyglider | https://opengameart.org/content/electric-buzz |
| `oga_arcboucle`, `oga_arcfoudre`, `oga_arcsol` | faxcorp | https://opengameart.org/content/electricity-game-sound-pack |
| `oga_etincelle` | BMacZero | https://opengameart.org/content/electricity-sound-effects-0 |
| `oga_fiole_*` (4) | Vehicle | https://opengameart.org/content/fantasy-accessory-sfx-library |
| `oga_pasfz_*` (12) | qubodup | https://opengameart.org/content/fantozzis-footsteps-grasssand-stone |
| `oga_nocturne_cri` | Nocturnal_Vanguard | https://opengameart.org/content/female-exasperated-yell |
| `oga_nocturne_*` (7) | Nocturnal_Vanguard | https://opengameart.org/content/female-hurt-grunts-groans |
| `oga_femme3_*` (15 ; `t2` : dossier « Type 2 » du même pack) | cicifyre | https://opengameart.org/content/female-rpg-voice-starter-pack |
| `oga_feuhub` | PagDev | https://opengameart.org/content/fireplace-sound-loop |
| `oga_allumage` | qubodup | https://opengameart.org/content/flare-ignition |
| `oga_generateur` | YCbCr | https://opengameart.org/content/generator-loop |
| `oga_souffle_fantome` | qubodup | https://opengameart.org/content/ghost-breath |
| `oga_verrebrise` | TinyWorlds | https://opengameart.org/content/glass-break |
| `oga_coeur` | qubodup | https://opengameart.org/content/heartbeat-single-sound |
| `oga_insecte_*` (3) | fvcalderan | https://opengameart.org/content/insect-sounds |
| `oga_machine_coupe` | Cough-E | https://opengameart.org/content/machine-shutting-down |
| `oga_pasmetal_*` (6) | Thimras | https://opengameart.org/content/metal-footsteps-on-concrete |
| `oga_tinte_*` (2) | BMacZero | https://opengameart.org/content/metal-impact-sounds |
| `oga_boule_chute`, `oga_rocher_roule` | themightyglider | https://opengameart.org/content/moving-boulder |
| `oga_peine_*` (6) | EmoPreben | https://opengameart.org/content/pain-sounds-by-emopreben |
| `oga_vent_astral` | aquinn | https://opengameart.org/content/space-winds |
| `oga_vapeur_*` (5) | bart | https://opengameart.org/content/steam-release-sounds |
| `oga_bambou_*` (11) | qubodup | https://opengameart.org/content/swish-bamboo-stick-weapon-swhoshes |
| `oga_aventurier_*` (16) | wolfwoot | https://opengameart.org/content/voice-clip-pack-male-adventurer-rpg |
| `oga_vent_1` | IgnasD | https://opengameart.org/content/wind |
| `oga_vent_2` | SketchMan3 | https://opengameart.org/content/wind-whoosh-loop |

Voix des héros, une personne par héros (fiches : `audio_cues.json > audio_overlay > voices > casting`) : Fantassin
`oga_aventurier_*`, Sévère `oga_femme3_*`, Demain-9 `oga_nocturne_*`, Brèche `oga_peine_*`.

Les sons de l'Arpenteur, du Bourdon et du Glaneur (`unreal/tools/derive_bestiary_sounds.py`) sont des montages de ces
mêmes prises CC0 ; aucune prise nouvelle.

Les annonces, morts, matières et gestes ajoutés le 2026-12-25 (`unreal/tools/derive_mix_sounds.py`) sont des montages de ces
mêmes prises, de la banque Godot et de synthèse.
