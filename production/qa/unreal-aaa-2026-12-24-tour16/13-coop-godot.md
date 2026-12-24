# Comparaison K — La coop et le réseau (Unreal wt-546, 5a40b65cf / Godot wt-gd, aea5f44e1)

**Verdict : la coop est portée presque en entier et tient ses règles** (salon, prédiction, rembobinage, K.O., reconnexion, triche, offres et marchand par joueur).
**5 écarts, aucun P0 : 2 P1 (E91, E93), 2 P2 (E92, R72), 1 P3 (E94).** Deux touchent les récompenses : cartes épiques offertes à tort, profil de l'invité jamais crédité.
Tests du module `net` relancés ici : 62/62 verts. Aucun ne couvre ces cinq écarts. Rien n'a été vu en jeu : tout vient de la lecture du code.

## Couverture

| Godot | Unreal | État |
|---|---|---|
| `net/net_lobby.gd`, `ui/net_lobby_panel.gd`, `ui/lobby_*` | `BSNetHostSession`, `BSNetHostSlots`, `BSMenuOnline` | fidèle : ouvrir, rejoindre, prêt, départ, exclusion, options de l'hôte |
| Poignée de main, versions, refus | `BSNetHandshake`, `BSNetPlay::TextKey`, `BSMenuOnline::NoticeText` | fidèle : protocole, données, contenu, plein, partie en cours, retour refusé |
| Chargement, délais de départ | `BSNetHostSession` | fidèle |
| Prédiction, tampon, rembobinage, tolérances | `BSNetInput`, `BSNetReplica`, `BSNetFairPlay` | fidèle ; `BSNetPrediction` parcouru seulement |
| Instantanés, événements, image complète, empreinte | `BSNetReplicator`, `BSNetReplica` | fidèle |
| `net/net_resume.gd` (coupure, billet, retour à froid) | `BSNetHostSession`, `BSNetGuestSession` | fidèle, sauf la partie profil : **E93** |
| `match/match_server.gd` (K.O., relève, réapparition, défaite) | `BSMatchState`, `BSMatchRules`, `BSMatchRun` | fidèle, sauf **E92** |
| `waves/wave_manager.gd` (échelle, pause coop) | `BSWaveFlow` | non porté voulu, N-06 (joueurs présents) ; effet de bord **E94** |
| Offres, relances, marchand, autel, portail, forge | `BSRunProgression`, `BSNetHostWorld` | fidèle (N-08, N-09, N-40), sauf **E91** |
| Or, XP, butin par joueur | `BSRunProgression`, `BSDropTables` | fidèle, sauf **E94** |
| Mutateurs reçus avec le départ (`adopt_mutators`) | `BSNetGuestWorld::BeginMatch` | bandeau et statistiques fidèles ; ambiance **R72** |
| Boss à plusieurs (vie, étourdissement, phases) | `BSMatchRun`, état du boss | fidèle (choix de cible : B29, déjà ouvert) |
| `core/profile_service.gd` (`record_multi`, `begin_multi`) | `BSProfileStore` | porté mais jamais appelé : **E93** |
| Pause impossible, départ de l'hôte, d'un invité | `BSMatchState`, `BSNetHostSession` | fidèle (N-05) |
| Triche, messages abîmés, plafonds de débit | `BSNetHostSession`, codecs | fidèle |
| `ui/hud_signals.gd`, `match/team_signal_rules.gd` | `BSRunHudSignals`, `BSNetHostSession` | règles d'envoi et réglages fidèles ; effacement à la mort de la cible non vérifié |
| Placement des héros au départ | `BSNetHostWorld::SeatGuest` | plus serré (1,6 m au lieu de 3 m), Unreal décale en cas d'obstacle ; non compté |

## Écarts

- [P1][certain] **E91 — Les cartes épiques de l'hôte sont offertes à chaque invité** — Quand l'hôte pactise à l'autel, chaque invité reçoit aussi une carte épique, sans payer le pacte. De même, un invité mort reçoit la récompense du convoi ou de la Faille, réservée aux vivants. L'inverse n'est pas vrai : un pacte d'invité ne donne rien à l'hôte. Godot : `src/gameplay/waves/wave_manager.gd:664-701` (offre au seul joueur concerné). Unreal : `Private/Net/BSNetHostWorld.cpp:1250-1268` traite toute offre `bBoss` de l'hôte comme celle d'un boss vaincu, alors que `Private/Match/BSMatchEvents.cpp:663` (autel), `:766` (convoi) et `:1086` (Faille) emploient le même type. Correction attendue : ne servir les autres joueurs que pour l'offre d'un boss vaincu (origine portée par l'offre). Critère de réussite : pacte de l'hôte → 1 offre chez lui, 0 chez l'invité ; Faille gagnée avec un invité mort → 0 offre pour lui ; boss vaincu pendant une coupure → l'invité trouve toujours la sienne au retour (N-09).
- [P2][certain] **E92 — Une brûlure bloque la relève d'un allié** — Relever un allié dans une flaque ou sous un effet continu devient presque impossible : chaque dégât continu remet la relève en pause. Godot : `src/gameplay/match/match_server.gd:679` ignore les coups doux. Unreal : `Private/Match/BSMatchDirector.cpp:380` et `:398` passent toujours « coup franc » (`false`) ; la règle existe pourtant dans `Private/Match/BSMatchState.cpp:334-343`, et `Private/Net/BSNetHostWorld.cpp:1041-1050` connaît la nature du coup (`bStruck`) sans la transmettre. Correction attendue : transmettre la nature du coup, pour l'hôte comme pour les invités. Critère de réussite : sous brûlure seule, la relève dure son temps normal ; un coup direct la met toujours en pause.
- [P1][certain] **E93 — L'invité ne gagne rien dans son profil** — Une partie jouée chez un ami ne compte jamais : ni points de Maîtrise, ni statistiques, ni objectifs, même en cas de victoire. L'écran de fin peut montrer le bilan d'une partie précédente. Pourtant les menus promettent « Tes gains de cette partie sont gardés » (`Private/UI/Menus/BSMenuOnline.cpp`, avis de liaison perdue) et « restent acquis » (`BSMenuPause.cpp`, vers la ligne 470). Godot : `src/net/net_resume.gd:297-322`, `src/net/net_session.gd:548-552, 1136, 1195, 1509, 1525`, `src/core/profile_service.gd:617-700` (progression notée à chaque vague, réglée en fin de partie, gardée après un plantage). Unreal : `Private/Core/BSCoreWorldLink.cpp:74-177` attend un `ABSMatchDirector`, que la partie d'un invité ne pose jamais (`BSNetGuestGameMode.cpp`, StartPlay) ; `BeginMulti`, `NoteMulti`, `RecordMulti`, `SettleMulti` et `ResumeMulti` (`Private/Core/BSProfileStore.cpp:1291-1375`) ne sont appelés que par les tests ; `Private/UI/Menus/BSMenuSubsystem.cpp:772` affiche le dernier bilan enregistré. **La décision N-25 (« La partie d'un invité compte dans son profil ») repose donc sur un fait faux** ; HF-13 aussi (« la méta-progression n'existe pas encore » : elle existe, `BSMetaModel`). À voir au même endroit : l'hôte est compté comme en solo et n'utilise pas non plus `RecordMulti`. Correction attendue : ouvrir, noter à chaque vague et régler la partie de l'invité avec ses propres chiffres. Critère de réussite : victoire à deux → chaque profil gagne ses points une seule fois et l'écran de fin de l'invité montre cette partie ; hôte perdu → gains gardés ; départ volontaire → traité comme dans Godot.
- [P2][certain] **R72 — Nuit Néon : l'invité joue en plein jour** — L'hôte voit l'arène plonger dans le noir ; l'invité lit le même bandeau mais garde sa lumière normale. Godot : `src/net/net_lobby.gd:365-370` et `src/gameplay/match/match_server.gd:1912-1925` (mutateurs adoptés pour le bandeau et l'ambiance), `src/levels/arena/neon_night.gd`. Unreal : seul le directeur fait tomber la nuit (`Private/Match/BSMatchDirectorBuild.cpp:75, 114-118`) ; l'invité n'applique que les statistiques (`Private/Net/BSNetGuestWorld.cpp:561-565`). Contredit N-41 (« la même partie que l'hôte »). Correction attendue : faire tomber la même nuit chez l'invité, y compris après un retour en cours de partie. Critère de réussite : hôte lancé avec `-BSMutators=nuit_neon` → captures des deux postes, même ambiance, ennemis luisants des deux côtés.
- [P3][certain] **E94 — Moins d'or pendant l'absence d'un joueur** — Quand un joueur est coupé (jusqu'à 60 s), les vagues diminuent mais le butin des ennemis normaux et élites reste divisé comme si tout le monde était là. Les présents gagnent donc moins. Godot : même nombre pour les deux (`src/gameplay/waves/wave_manager.gd:1677`, `src/gameplay/match/match_server.gd:1795`). Unreal : vagues sur les présents (`Private/Match/BSMatchRun.cpp:155-182`, voulu par N-06), diviseur sur les inscrits (`Private/Progression/BSRunProgression.cpp:486`). Correction attendue : diviser par le nombre qui a servi à composer la vague. Critère de réussite : à deux dont un coupé, le diviseur vaut 1 dès que les vagues passent à un joueur.

## Clés JSON lues par Godot et ignorées par Unreal

- `arena_waves.json` : `coop_hero_spawn_radius`, `coop_hero_spawn_min_spacing` : invités placés à 1,6 m en dur, valeurs du fichier sans effet.
- `arena_waves.json > player_outline` : contour d'allié non porté, voulu (N-45).
- `net.json` : `timeout_limit`, `timeout_min_ms`, `enet_throttle_*` : propres à la liaison de Godot, sans objet. `host_upload_share` : lue par personne, des deux côtés.

## Pas pu vérifier

- Aucune partie réelle à deux postes : ressenti de la prédiction, traversée des box, Tailscale, ouverture automatique du port.
- Lus en partie seulement : `BSNetPrediction`, `BSNetUdpLink`, `BSNetEvents`, `BSNetGuestHud`, fin de `BSMenuOnline` et de `BSRunHudSignals`.
- Son d'arrivée du héros et retour visuel de la relève chez l'invité (relève muette : S43, déjà ouvert).
- Disparition immédiate d'un signal quand la cible meurt ou est ramassée.
