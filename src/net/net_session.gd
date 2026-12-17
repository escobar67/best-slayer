extends Node
## Session réseau (ADR-0016 point 1 ; plan multijoueur E09b, E10a, E11a, E11b) : SEUL code du jeu qui crée ou remplace
## `multiplayer.multiplayer_peer`. Le gameplay, MatchServer et l'interface ne voient jamais ENet : ils parlent
## d'emplacements (`slot`), et les commandes d'un invité entrent par `MatchServer.submit_input(slot, frame)`.
## Nœud persistant posé à la racine (`/root/NetSession`, même chemin chez l'hôte et chez l'invité : les RPC s'y
## résolvent), qui survit aux changements de scène (menu → arène). Le solo n'en crée pas : il démarre par
## `use_offline` (pair hors ligne, aucune socket).
##
## Sécurité de l'hôte (technique.md §3.2 bis, règles « must ») :
##   - `auth_callback` + `auth_timeout` : l'invité se présente par un « bonjour » versionné (`handshake.gd`) ; l'hôte
##     n'appelle `complete_auth` qu'après acceptation. Tant qu'elle n'est pas faite, SceneMultiplayer jette tout autre
##     paquet de ce pair (aucun RPC exécuté) ; un pair muet est coupé après `auth_timeout_s`.
##   - chaque RPC reçu par l'hôte retrouve l'emplacement par `SlotRegistry.slot_for_sender(get_remote_sender_id())`,
##     JAMAIS par un emplacement écrit par le client ; un expéditeur inconnu est ignoré et compté ;
##   - limite de débit par emplacement (entrées et demandes fiables, net.json) ; `allow_object_decoding = false` ;
##     serveur ENet pour `max_players − 1` invités (+ connexions de réserve pour l'authentification ; les joueurs restent
##     bornés par SlotRegistry) ; `refuse_new_connections` dès que la partie se prépare ; au plus `auth_messages_max`
##     messages par pair non authentifié, un pair refusé est ignoré, une poignée inachevée rend sa place ;
##   - les RPC « authority » (hôte → invité) sont refusés par Godot s'ils viennent d'un autre pair que l'hôte.
##
## Démarrage synchronisé (E10a) : l'hôte envoie à chaque invité `{seed, mode, difficulty, map, players: [{slot, hero_id,
## me}]}` ; l'invité appelle `Rng.begin_match(seed)` (il ne tire JAMAIS dans les flux de gameplay, ADR-0007), charge
## l'arène EN ARRIÈRE-PLAN (le réseau reste servi ; signe de vie toutes les `ready_timeout_s` / 4) en mode réplique et
## répond « prêt » ; l'hôte charge son arène quand tous sont prêts, ou renvoie au menu un invité MUET (ni « prêt » ni signe
## de vie pendant `ready_timeout_s`), démarre la partie, puis envoie « go ». Pendant ce démarrage, le délai de coupure
## ENet est élargi (`loading_timeout_ms`) : un PC qui compile ses shaders peut se figer plusieurs secondes.
## Ce que voit l'invité à cette étape : l'arène (même relief, même graine) et les héros, placés là où l'hôte le dit
## Réplication (E12-E17) : à 20 /s l'hôte envoie un instantané compact (`snapshot_codec.gd` : héros, ennemis, boss) et un
## lot d'événements fiables (`host_replicator.gd` : apparitions, morts, coups, tirs, gemmes, butin, actions des héros,
## état de la partie) ; l'invité les applique à ses répliques (`replica_world.gd`), interpolées 100 ms en arrière, et
## déclenche localement sons et effets. Ses offres arrivent de l'hôte et ses choix lui sont renvoyés (MatchServer.remote).
##
## États (table `TRANSITIONS`) :
##   OFFLINE  aucune session (solo, menu) ;
##   HOSTING  hôte : salon ouvert, invités acceptés ;            JOINING  invité : connexion et poignée de main ;
##   LOBBY    invité : accepté, attend le lancement ;            LOADING  préparation (réglages envoyés / arène qui charge) ;
##   RUNNING  partie en cours.
## Fin normale d'une partie (victoire, défaite ; retour du premier test entre amis, 2026-11-22) : RUNNING → HOSTING
## (hôte) ou LOBBY (invité), la session reste ouverte ; « Rejouer ensemble » ramène chacun au salon, à l'accueil.
##
## Exemple (hôte) :  var s := NetSession.ensure(get_tree()); s.host(); …; s.start_match("tranche", "normal")
## Exemple (invité) : NetSession.ensure(get_tree()).join("192.168.1.20")

const SCRIPT_PATH := "res://src/net/net_session.gd"
const OfflineTransport := preload("res://src/net/offline_transport.gd")
const EnetTransport := preload("res://src/net/enet_transport.gd")
const SlotRegistry := preload("res://src/net/slot_registry.gd")
const Handshake := preload("res://src/net/handshake.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const Prediction := preload("res://src/net/prediction.gd")
const LoadPolicy := preload("res://src/core/load_policy.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const HostReplicator := preload("res://src/net/host_replicator.gd")
const ReplicaWorld := preload("res://src/net/replica_world.gd")
const DirectLobby := preload("res://src/net/direct_lobby.gd")
const UpnpHelper := preload("res://src/net/upnp_helper.gd")
const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")
const MarkMirror := preload("res://src/net/mark_mirror.gd")
const TeamSignalRules := preload("res://src/gameplay/match/team_signal_rules.gd")
# Modules sortis de ce fichier (audit AAA 2026-12-09, constat 24) : sans nœud, l'état reste ici, lu et écrit par `_s`.
const NetAuth := preload("res://src/net/net_auth.gd")
const NetResume := preload("res://src/net/net_resume.gd")
const NetLobby := preload("res://src/net/net_lobby.gd")
const NetTick := preload("res://src/net/net_tick.gd")
const NetRequests := preload("res://src/net/net_requests.gd")
const NetStats := preload("res://src/net/net_stats.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const PvpRewind := preload("res://src/net/pvp_rewind.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

const NODE_NAME := "NetSession"
const GROUP := &"net_session"
## Arène par défaut (Cour de nuit). La scène réellement chargée est celle de la carte de la partie (`arena_path`).
const ARENA := "res://src/levels/arena/arena.tscn"
const MENU := "res://src/ui/main_menu.tscn"
## Après MatchServer (−100), avant les héros (0) : les trames reçues sont appliquées au tick même (comme BotDriver).
const PHYSICS_PRIORITY := -50
const TICKS_PER_SECOND := 60
## Hôte : état de chaque invité (relances, portefeuille, forge) comparé et envoyé tous les SLOT_STATE_EVERY ticks.
const SLOT_STATE_EVERY := 15
## Taille moyenne estimée d'un événement sérialisé (mesure du débit d'événements, E17).
const EVENT_BYTES_EST := 32

enum State { OFFLINE, HOSTING, JOINING, LOBBY, LOADING, RUNNING }
## Transitions permises (toute autre est refusée et signalée) ; OFFLINE est toujours permis (départ, coupure).
const TRANSITIONS := {
	State.OFFLINE: [State.HOSTING, State.JOINING],
	State.HOSTING: [State.LOADING, State.OFFLINE],
	State.JOINING: [State.LOBBY, State.OFFLINE],
	State.LOBBY: [State.LOADING, State.OFFLINE],
	State.LOADING: [State.RUNNING, State.OFFLINE],
	State.RUNNING: [State.OFFLINE, State.HOSTING, State.LOBBY],
}
## Résultats d'une fin de partie après laquelle la session reste ouverte (retour au salon) ; un abandon la ferme.
const LOBBY_RESULTS: Array[String] = ["won", "lost"]

signal state_changed(state: int)
## Hôte et invité : la liste des joueurs du salon a changé (`lobby_players()`).
signal lobby_changed
## Hôte : un invité est accepté (emplacement `slot`) ; parti (`reason` : "disconnected", "left", "ready_timeout"…).
signal peer_joined(slot: int)
signal peer_left(slot: int, reason: String)
## Hôte : un pair a été refusé à la poignée de main (motif `code`).
signal peer_refused(peer_id: int, code: String)
## Invité : accepté par l'hôte dans l'emplacement `slot` ; refusé (motif, valeur de l'invité, valeur de l'hôte).
signal accepted(slot: int)
signal refused(code: String, guest: String, host: String)
## Échec local (adresse invalide, port pris, connexion impossible, délai dépassé).
signal failed(code: String)
## La partie réseau a démarré (hôte : après MatchServer.start ; invité : à la réception de « go »).
signal match_running
## Journal et harnais : état des héros envoyé (hôte) ou appliqué (invité) pour le tick `tick`.
signal hero_state_sent(tick: int, heroes: Array)
signal hero_state_applied(tick: int, heroes: Array)
## Mesures de la seconde écoulée (journal réseau, F3, harnais) : voir `net_stats`.
signal stats_updated(stats: Dictionary)
## Invité (E26) : la liaison avec l'hôte est perdue (`active` vrai, reconnexion en cours) ou retrouvée (faux).
signal reconnect_changed(active: bool)

var state := State.OFFLINE
## "host", "guest" ou "" (hors session).
var role := ""
## Transport (ENet par défaut ; `fake_transport.gd` dans les tests). Ne pas changer pendant une session.
var transport: RefCounted = EnetTransport.new()
## Réglages réseau (net.json) ; chargés à `host` / `join` s'ils sont vides (les tests les injectent).
var config := {}
## Champs du bonjour remplacés (harnais : `--net-fake-data-version`, tests : autre version). Debug seulement.
var hello_override := {}
## Champs de référence de l'hôte remplacés (tests).
var host_info_override := {}
## Chargement d'une scène (chemin) : `change_scene_to_file` par défaut ; les tests le remplacent.
var scene_loader: Callable = Callable()
## Héros de ce poste piloté par le bot scripté (`--bot`, harnais et tests à plusieurs sans manette).
var bot := false
## Registre des emplacements (hôte).
var registry: RefCounted
## Invité : emplacement attribué et secret de reconnexion (gardé pour la reconnexion, J3).
var my_slot := 0
var my_secret := PackedByteArray()
## Salon : emplacement → {"hero_id": String} (hôte : invités admis par Godot seulement).
var lobby := {}
## Salon (E23) : emplacement → vrai quand ce joueur est prêt ; réglages de la partie choisis par l'hôte.
var lobby_ready := {}
var lobby_options := {"mode": "tranche", "difficulty": "normal", "map": "cour"}
## Hôte : adresse publique trouvée par l'ouverture automatique du port (UPnP, E28), "" si inconnue.
var public_address := ""
## Hôte : résultat de l'ouverture automatique du port (`UpnpHelper.status`, E28) : "" pas tentée, "searching", "open",
## "cgnat", "double_nat", "no_upnp", "failed".
var nat_status := ""
var _upnp: RefCounted
## Hôte : héros annoncé par un invité accepté, en attente de son admission (emplacement → id).
var _pending_heroes := {}
## Invité : son dernier choix de salon envoyé à l'hôte ({"hero_id", "ready"}), en avance sur la liste diffusée.
var _my_choice := {}
## Réglages de la partie (hôte : envoyés ; invité : reçus et validés).
var setup := {}
## Serveur de partie (hôte, posé par le directeur de vagues après MatchServer.start).
var match_server: Node
## Compteurs (journal, harnais) : refus, expéditeurs inconnus, limites de débit, états d'héros illisibles ou anciens.
var counters := {"refused": 0, "unknown_sender": 0, "rate_limited": 0, "bad_state": 0, "old_state": 0}
## Message à montrer au menu après un retour forcé ({"code": String, "args": Array}), lu par `take_notice`.
static var notice := {}

var _peer: MultiplayerPeer
## Pairs fermés en douceur : polled jusqu'à `close` pour que le dernier message (départ, refus) parte.
var _retiring: Array = []
var _receivers := {}
var _sender: RefCounted
var _bot_input: RefCounted
var _ready_slots := {}
## Hôte : emplacement → instant (ms) où l'invité, sans signe de vie ni « prêt », est renvoyé (ready_timeout_s).
var _ready_deadlines := {}
## Hôte : plafond absolu du démarrage (début du chargement + 2 × ready_timeout_s) : les signes de vie ne le repoussent pas.
var _ready_hard_deadline_ms := 0
## Hôte : versions de référence, calculées une fois à l'ouverture du salon (un bonjour ne relit aucun fichier).
var _host_info_cache := {}
## Hôte : pairs refusés en attente de coupure (un second bonjour pendant ce délai est ignoré).
var _refused_peers := {}
## Hôte : messages d'authentification reçus par pair non authentifié (au-delà de auth_messages_max : coupé).
var _auth_counts := {}
## Arène en cours de chargement en arrière-plan (le réseau reste servi pendant ce temps) ; "" sinon.
var _loading_path := ""
## Invité : dernier signe de vie envoyé pendant le chargement (ms).
var _last_beat_ms := 0
var _deadline_ms := 0
var _host_launched := false
var _expect_arena := false
var _heroes: Array = []
## Hôte : réplication de l'arène ; invité : monde des répliques.
var _replicator: RefCounted
var _world: RefCounted
## Invité : dernier instantané reçu avant « go » (appliqué au départ).
var _pending_snapshot := PackedByteArray()
## Mesures de la dernière seconde : {"down_Bps", "up_Bps", "rtt_ms", "loss", "snap_bytes", "entities", …}.
var net_stats := {}
var _stat_acc := {"snap_bytes": 0, "snaps": 0, "event_bytes": 0}
var _stat_ms := 0
## Plus longue image depuis la dernière mesure (ms) et heure de l'image précédente.
var _frame_max_ms := 0
var _frame_last_ms := 0
## Hôte : dernier état envoyé à chaque invité (emplacement → MatchServer.remote_slot_state), pour n'envoyer que les
## changements.
var _slot_states := {}
## Hôte : instantanés par seconde en cours (net.json > snapshot_hz, ou snapshot_hz_fallback en repli, ADR-0016 point 11)
## et secondes consécutives de lien saturé / sain.
var snapshot_hz := 20
var _link_bad_s := 0
var _link_good_s := 0
var _overlay: Node
var _log: FileAccess
var _local_hero: Node3D
## Invité : serveur de partie local (réplique) ; ses mesures de méta viennent de l'hôte (E27).
var _guest_server: Node
## Profil qui garde les gains de méta de ce poste en réseau (plan multijoueur E27) : l'autoload ProfileService, ou un
## profil factice posé par les tests (ils n'écrivent jamais dans le vrai profil).
var profile_sink: Object
## Dernière progression de méta notée (une écriture par vague, pas à chaque envoi d'état).
var _noted_run := {}
## Reconnexion (plan multijoueur E26). Invité : adresse saisie (pour revenir), reconnexion en cours, échéance (fin du
## délai de grâce) et prochain essai (ms), image complète attendue de l'hôte. Hôte : pairs revenus avec leur secret,
## pas encore entrés (pair → emplacement).
var _join_text := ""
var _reconnecting := false
var _awaiting_resume := false
## Invité (audit point 51) : image complète demandée à l'hôte après des écarts d'empreinte, pas encore reçue.
var _awaiting_image := false
## Hôte (audit point 51) : dernier envoi d'une image complète demandée, par emplacement ({emplacement: ms}).
var _image_sent_ms := {}
var _reconnect_deadline_ms := 0
var _reconnect_next_ms := 0
var _rejoin_peers := {}
## Hôte : pairs revenus après un REDÉMARRAGE de leur jeu (`rejoin_cold`) → vrai ; ils rechargent l'arène avant de
## reprendre leur place. Emplacement → {"pid", "deadline"} pendant ce rechargement (héros immobile et invulnérable).
var _cold_peers := {}
var _cold_slots := {}
## Invité : billet de retour (`rejoin_ticket.gd`) : fichier (un test le déplace), essai de retour en cours après un
## redémarrage du jeu, prochaine écriture du billet (ms).
var rejoin_ticket_path := RejoinTicket.PATH
var _cold_rejoin := false
var _ticket_next_ms := 0
## Invité : partie (identifiant du profil, `ProfileService.multi_id`) notée dans le billet de retour lu à `join`.
var _ticket_match := ""
## Partie en ligne finie, salon gardé (`_back_to_lobby`) : le prochain changement de scène doit mener à l'accueil (le
## salon s'y rouvre, « Rejouer ensemble ») ; toute autre scène (hub) ferme la session.
var _post_match := false
## Invité : liaison revenue APRÈS la fin de la partie (l'hôte, retourné au salon, l'accueille comme un nouveau venu) :
## à l'entrée, ce poste rejoint le salon au lieu d'attendre une reprise de partie.
var _lobby_after_cut := false
## Hôte : marques de Rouille déjà envoyées à chaque invité Fantassin (emplacement → `MarkMirror.collect`).
var _marks_sent := {}
var _mark_paths := {}
## Objets au plus repris dans l'état du héros d'un invité revenu après un redémarrage (protection de l'invité).
const MAX_RESUME_ITEMS := 512
## Hôte : messages reçus par emplacement et par genre dans la fenêtre d'une seconde en cours (limite de débit).
var _rate := {}
var _rate_window_ms := 0
## Hôte : dernier signal de coop accepté de chaque invité ({emplacement: ms}, `TeamSignalRules.allow`).
var _signal_ms := {}
## Affichage des signaux de coop (`hud_signals.gd`, méthode `receive`) ; vide : le nœud du groupe `team_signals`.
## Injecté par les tests, où l'hôte et l'invité partagent un arbre.
var signals_hud: Node
## Hôte : tampon des entrées de chaque invité depuis son dernier accusé de prédiction (E19) : emplacement →
## [somme des trames en attente après chaque tick, ticks comptés, ticks sans trame].
var _depth := {}
## Hôte : ticks de suite sans trame de chaque invité prédit (son héros attend, voir `_host_tick`).
var _holds := {}
## Latence simulée (harnais `run_two.sh predict`, `--net-lag=MS --net-loss=P [--net-burst]` ; debug seulement) : chaque
## poste retarde de la MOITIÉ de `sim_lag_ms` les messages qu'il reçoit (entrées, instantanés, événements, accusés),
## donc le ping gagne `sim_lag_ms` ; `sim_loss` : part moyenne des messages NON FIABLES jetés (graine fixe), un par un
## ou en rafales de `sim_burst_min` à `sim_burst_max` messages si `sim_burst` (`loss_model.gd`). 0 : aucun effet.
var sim_lag_ms := 0
var sim_loss := 0.0
var sim_burst := false
var sim_burst_min := 3
var sim_burst_max := 8
## Messages retenus par la latence simulée : [heure de livraison (ms), Callable déjà lié], dans l'ordre d'arrivée.
var _lag_queue: Array = []
## Simulateur de perte (`loss_model.gd`, générateur congruentiel à graine fixe, hors des flux de hasard du jeu : règle
## `rng_lint_test`), créé au premier message.
var _loss: RefCounted
## Fermeture du jeu demandée (audit point 10) : l'adieu est parti, le jeu se ferme au bout de `quit_delay_s`.
var _quitting := false
## Outil de mesure PvP (tools/net/mesure_pvp.gd) : reçoit les relevés des invités (`on_guest_report`) ; null en jeu.
var pvp_probe: Object
## Débordement, hôte (lot 10) : rembobinage des coups héros → héros (`pvp_rewind.gd`) ; null hors PvP en ligne.
var pvp_rewind: RefCounted
## Aller-retour mesuré par l'application (ms), latence simulée comprise : par emplacement chez l'hôte (`_rpc_pong`),
## le sien chez l'invité (recopié de l'hôte dans `_rpc_ping`). Sert au rembobinage PvP et à l'outil de mesure.
var app_rtt_ms := {}
var my_rtt_ms := 0.0
## Émis à chaque aller-retour mesuré (hôte : emplacement de l'invité ; invité : 0).
signal rtt_measured(slot: int, rtt_ms: float)
var _ping_next_ms := 0
## Invité, Débordement : avance de son compte de ticks sur celui de l'hôte (NO_LEAD : pas encore reçue).
const NO_LEAD := -2147483648
var pvp_tick_lead := NO_LEAD

# Modules de la session (audit AAA 2026-12-09, constat 24) : poignée de main et connexions (`net_auth.gd`),
# reconnexion, reprise et gains de méta (`net_resume.gd`), salon et démarrage (`net_lobby.gd`), boucle à tick fixe et
# réception (`net_tick.gd`), demandes des invités et signaux (`net_requests.gd`), journal et F3 (`net_stats.gd`).
var _auth: RefCounted = NetAuth.new(self)
var _resume: RefCounted = NetResume.new(self)
var _lobbying: RefCounted = NetLobby.new(self)
var _ticking: RefCounted = NetTick.new(self)
var _requests: RefCounted = NetRequests.new(self)
var _stats: RefCounted = NetStats.new(self)


# --- Accès ----------------------------------------------------------------------------------------

## Session posée à la racine de `tree`, ou null.
static func find(tree: SceneTree) -> Node:
	return tree.root.get_node_or_null(NODE_NAME) if tree != null else null


## Session de `tree`, créée à la racine si besoin (hors `_ready` d'un nœud : la racine ne doit pas être occupée).
static func ensure(tree: SceneTree) -> Node:
	var s := find(tree)
	if s == null:
		s = (load(SCRIPT_PATH) as GDScript).new()
		s.name = NODE_NAME
		tree.root.add_child(s)
	return s


## Solo (plan multijoueur E09b ; ADR-0016 « le solo démarre sans réseau ») : ferme une session éventuelle et pose le pair
## hors ligne de `OfflineTransport` (aucune socket) ; la prochaine partie est un solo classique.
static func use_offline(tree: SceneTree) -> void:
	var s := find(tree)
	if s != null:
		s.call("leave")
	var mp := tree.get_multiplayer()
	if mp != null and not (mp.multiplayer_peer is OfflineMultiplayerPeer):
		mp.multiplayer_peer = OfflineTransport.new().make_server_peer({})
	var settings := tree.root.get_node_or_null("MatchSettings")
	if settings != null:
		settings.call("reset_players")


## Message laissé par une session fermée de force (renvoi au menu), puis effacé. {} s'il n'y en a pas.
static func take_notice() -> Dictionary:
	var n := notice
	notice = {}
	return n


## Vrai pendant une session (hôte ou invité).
func is_online() -> bool:
	return state != State.OFFLINE


func is_host() -> bool:
	return role == "host" and state != State.OFFLINE


func is_guest() -> bool:
	return role == "guest" and state != State.OFFLINE


## Joueurs du salon, par emplacement croissant : [{"slot": int, "hero_id": String}].
func lobby_players() -> Array:
	var out: Array = []
	var slots: Array = lobby.keys()
	slots.sort()
	for slot: int in slots:
		out.append({"slot": slot, "hero_id": str((lobby[slot] as Dictionary).get("hero_id", ""))})
	return out


## Héros de la partie de ce poste, « emplacement:héros » par emplacement croissant (journal, harnais).
func hero_roster() -> Array[String]:
	var list: Array = match_server.call("heroes") if is_host() and is_instance_valid(match_server) else _heroes
	var out: Array[String] = []
	for h: Variant in list:
		if is_instance_valid(h):
			out.append("%d:%s" % [int((h as Node).get("slot")), str((h as Node).get("hero_id"))])
	out.sort()
	return out


func _enter_tree() -> void:
	add_to_group(GROUP)
	process_physics_priority = PHYSICS_PRIORITY
	process_mode = Node.PROCESS_MODE_ALWAYS
	if not get_tree().scene_changed.is_connected(_on_scene_changed):
		get_tree().scene_changed.connect(_on_scene_changed)


func _exit_tree() -> void:
	if get_tree().scene_changed.is_connected(_on_scene_changed):
		get_tree().scene_changed.disconnect(_on_scene_changed)
	if _owns_quit():
		get_tree().set_auto_accept_quit(true)
	leave(true)
	# Fermeture du jeu : attente bornée de la suppression de la redirection UPnP partie dans un fil (audit point 72).
	UpnpHelper.reap(int(config.get("upnp_stop_wait_ms", 500)))
	for p: MultiplayerPeer in _retiring:
		p.close()
	_retiring.clear()


## Fermeture de la fenêtre en session (audit point 10) : l'adieu part, puis le jeu se ferme après le délai borné.
## Hors session, la fermeture automatique du moteur reste active (`_sync_accept_quit`) : rien n'est retardé.
func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and _owns_quit() and (is_online() or _quitting):
		leave_then(get_tree().quit)


# --- Quitter le jeu (audit point 10) --------------------------------------------------------------

## Bouton Quitter et fermeture de la fenêtre : en session, quitte en envoyant l'adieu puis ferme le jeu après le délai
## borné (`quit_delay_s`) ; en solo ou hors session, ferme tout de suite.
static func quit_game(tree: SceneTree) -> void:
	var s := find(tree)
	if s != null and s.has_method("leave_then"):
		s.call("leave_then", tree.quit)
	else:
		tree.quit()


## Attente avant de fermer le jeu pour que l'adieu (« au revoir », « host_left ») parte, en secondes : le délai de la
## session (net.json > refusal_linger_ms) avec une liaison ouverte, 0 sinon (solo, hors session, liaison déjà coupée,
## fermeture déjà demandée : on ne bloque jamais plus que ce délai).
func quit_delay_s() -> float:
	if _quitting or state == State.OFFLINE or _peer == null:
		return 0.0
	if _peer.get_connection_status() != MultiplayerPeer.CONNECTION_CONNECTED:
		return 0.0
	return _linger_s()


## Quitte la session en douceur (l'adieu part) puis appelle `quit_fn` après `quit_delay_s` (tout de suite si 0, ou si
## une fermeture est déjà en cours). Renvoie l'attente choisie, en secondes.
func leave_then(quit_fn: Callable) -> float:
	var delay := quit_delay_s()
	if delay <= 0.0 or not is_inside_tree():
		leave(true)
		quit_fn.call()
		return 0.0
	_quitting = true
	leave()
	# Toujours servi (pause comprise), en temps réel : jamais plus long que le délai, même au ralenti.
	get_tree().create_timer(delay, true, false, true).timeout.connect(quit_fn)
	return delay


## Vrai pour la session posée à la racine (celle du jeu) : seule elle règle la fermeture automatique de l'arbre.
func _owns_quit() -> bool:
	return is_inside_tree() and get_parent() == get_tree().root


## En session, la fermeture de fenêtre passe par `_notification` (adieu d'abord) ; hors session, le moteur ferme seul.
func _sync_accept_quit() -> void:
	if _owns_quit():
		get_tree().set_auto_accept_quit(state == State.OFFLINE and not _quitting)


# --- Ouvrir et fermer -----------------------------------------------------------------------------

## Hôte : ouvre le salon sur `port_override` (0 = net.json > port). Le héros de l'hôte est `hero_id`.
## Renvoie OK, ou une erreur (`failed` émis avec le motif du transport, ex. "bind_failed").
func host(port_override := 0, hero_id := "") -> Error:
	if state != State.OFFLINE:
		return ERR_ALREADY_IN_USE
	_load_config()
	var host_cfg := DirectLobby.host_config(config, port_override)
	var peer: MultiplayerPeer = transport.call("make_server_peer", host_cfg)
	if peer == null and not _retiring.is_empty():
		# Salon quitté il y a moins de refusal_linger_ms : l'ancien serveur tient encore le port. On le ferme et on réessaie.
		_close_all_retired()
		peer = transport.call("make_server_peer", host_cfg)
	if peer == null:
		failed.emit(str(transport.get("last_error")))
		return ERR_CANT_CREATE
	role = "host"
	_host_info_cache = Handshake.local_info("", str(transport.call("transport_name")))
	_host_info_cache.merge(host_info_override, true)
	registry = SlotRegistry.from_config(config, TICKS_PER_SECOND)
	registry.call("register_host")
	lobby = {SlotRegistry.HOST_SLOT: {"hero_id": Roster.valid_id(hero_id if hero_id != "" else _settings_hero())}}
	_install(peer)
	_set_state(State.HOSTING)
	_start_upnp(int(host_cfg["port"]))
	lobby_changed.emit()
	return OK


## Hôte (E28) : ouvre le port sur la box par UPnP, dans un fil (net.json > upnp_enabled ; jamais pour un bot, un test ou
## un transport autre qu'ENet). Le résultat arrive dans `nat_status` et `public_address` (salon, `lobby_changed`).
func _start_upnp(port: int) -> void:
	if not bool(config.get("upnp_enabled", true)) or bot or str(transport.call("transport_name")) != "enet":
		return
	_upnp = UpnpHelper.new()
	_upnp.call("start", port, config)
	nat_status = "searching"


func _stop_upnp() -> void:
	if _upnp != null:
		_upnp.call("stop")   # redirection supprimée dans un fil : aucune attente (audit point 72)
		_upnp = null


## Invité : se connecte à l'adresse saisie `text` (« IP », « IP:port », « [IPv6]:port », nom Tailscale…).
## Renvoie OK, ou une erreur (`failed` émis : "empty", "bad_address", "bad_port", "connect_failed").
func join(text: String) -> Error:
	if state != State.OFFLINE:
		return ERR_ALREADY_IN_USE
	_load_config()
	var target := DirectLobby.parse_target(text, int(config.get("port", 24680)))
	if not bool(target["ok"]):
		failed.emit(str(target["reason"]))
		return ERR_INVALID_PARAMETER
	var peer: MultiplayerPeer = transport.call("make_client_peer", target)
	if peer == null:
		failed.emit(str(transport.get("last_error")))
		return ERR_CANT_CONNECT
	role = "guest"
	_join_text = text
	# Jeu relancé pendant une partie de cet hôte (plantage, jeu tué) : billet de retour encore valable → même place
	var raw := RejoinTicket.read(rejoin_ticket_path) if _resume._ticket_allowed() else {}
	var ticket := RejoinTicket.usable(raw, RejoinTicket.key(target), int(Time.get_unix_time_from_system()),
		RejoinTicket.window_s(config), GameData.data_version)
	if not ticket.is_empty():
		_cold_rejoin = true
		my_slot = int(ticket["slot"])
		my_secret = ticket["secret"]
		_ticket_match = str(raw.get("match", ""))
	_install(peer)
	_deadline_ms = Time.get_ticks_msec() + int(float(config.get("connect_timeout_s", 10.0)) * 1000.0)
	_set_state(State.JOINING)
	return OK


## Quitte la session (départ volontaire, retour au menu, fin de partie). L'invité prévient l'hôte, l'hôte prévient ses
## invités (« host_left ») ; le pair est fermé en douceur (`immediate` : tout de suite) et remplacé par le pair hors
## ligne (solo).
func leave(immediate := false) -> void:
	if state == State.OFFLINE and _peer == null:
		return
	var prof: Object = _resume._profile()
	if prof != null and bool(prof.call("multi_active")):
		if role == "guest" and is_reconnecting():
			_resume._record_guest("lost", {})   # liaison perdue puis abandon de l'attente : pas sa faute, gains gardés
		else:
			prof.call("record_multi", "abandoned", {})   # départ volontaire en cours de partie : aucun gain (comme en solo)
	if _peer != null and _peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		if role == "guest" and multiplayer.get_peers().has(1):
			_rpc_bye.rpc_id(1)
		elif role == "host" and registry != null:
			for slot: int in registry.call("guest_slots"):
				var pid := int(registry.call("peer_of", slot))
				if multiplayer.get_peers().has(pid):
					_rpc_closed.rpc_id(pid, "host_left")
	# Fin normale (départ, fin de partie, hôte parti) : plus de retour. Un essai de retour qui n'a pas atteint l'hôte
	# (connexion impossible, délai) garde son billet : le joueur peut réessayer dans le délai de grâce.
	if role == "guest" and not (_cold_rejoin and state == State.JOINING):
		RejoinTicket.clear(rejoin_ticket_path)
		if _cold_rejoin:
			_resume._settle_leftover()   # retour inachevé : la partie d'avant le redémarrage compte comme perdue
	var old := _peer
	var had_role := role != ""
	_stop_upnp()
	_teardown()
	if old != null:
		if immediate:
			old.close()
		else:
			_retire(old)
	_reset()
	if had_role and is_inside_tree():
		# La partie réseau est finie pour ce poste : la prochaine partie est un solo (« Rejouer » ne relance jamais une coop
		# dont les autres héros n'auraient plus de joueur). Plan multijoueur, relecture sécurité M6.
		var settings := get_tree().root.get_node_or_null("MatchSettings")
		if settings != null:
			settings.call("reset_players")
	_set_state(State.OFFLINE)


func _load_config() -> void:
	if config.is_empty():
		config = GameData.get_domain("net")


func _settings_hero() -> String:
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	return str(settings.get("hero")) if settings != null else "fantassin"


## Pose le pair `peer` sur le SceneMultiplayer de ce nœud, réglé pour la sécurité de l'hôte.
func _install(peer: MultiplayerPeer) -> void:
	var mp := multiplayer as SceneMultiplayer
	mp.multiplayer_peer = null   # réglages modifiables seulement sans pair connecté (server_relay)
	mp.allow_object_decoding = false
	mp.server_relay = false   # les invités ne se parlent jamais entre eux : tout passe par l'hôte
	mp.auth_timeout = float(config.get("auth_timeout_s", 5.0))
	mp.auth_callback = _auth._on_auth   # (refuse_new_connections : faux sur un pair neuf ; réglable seulement avec un pair)
	mp.peer_authenticating.connect(_auth._on_peer_authenticating)
	mp.peer_authentication_failed.connect(_auth._on_peer_authentication_failed)
	mp.peer_connected.connect(_auth._on_peer_connected)
	mp.peer_disconnected.connect(_auth._on_peer_disconnected)
	mp.connection_failed.connect(_auth._on_connection_failed)
	mp.server_disconnected.connect(_auth._on_server_disconnected)
	_peer = peer
	mp.multiplayer_peer = peer


func _teardown() -> void:
	var mp := multiplayer as SceneMultiplayer if is_inside_tree() else null
	if mp == null:
		_peer = null
		return
	for pair in [[mp.peer_authenticating, _auth._on_peer_authenticating],
			[mp.peer_authentication_failed, _auth._on_peer_authentication_failed], [mp.peer_connected, _auth._on_peer_connected],
			[mp.peer_disconnected, _auth._on_peer_disconnected], [mp.connection_failed, _auth._on_connection_failed],
			[mp.server_disconnected, _auth._on_server_disconnected]]:
		if (pair[0] as Signal).is_connected(pair[1]):
			(pair[0] as Signal).disconnect(pair[1])
	if _peer != null and mp.multiplayer_peer == _peer:
		mp.multiplayer_peer = null
		mp.auth_callback = Callable()
		mp.multiplayer_peer = OfflineTransport.new().make_server_peer({})
	_peer = null


## Ferme `peer` après `refusal_linger_ms` en continuant de le servir (le dernier message fiable a le temps de partir).
func _retire(peer: MultiplayerPeer) -> void:
	_retiring.append(peer)
	get_tree().create_timer(_linger_s(), true).timeout.connect(_close_retired.bind(peer))


func _close_all_retired() -> void:
	for p: MultiplayerPeer in _retiring.duplicate():
		_close_retired(p)


func _close_retired(peer: MultiplayerPeer) -> void:
	if _retiring.has(peer):
		_retiring.erase(peer)
		peer.close()


## Délai entre un dernier message (refus, renvoi, départ) et la coupure (net.json > refusal_linger_ms), en secondes.
func _linger_s() -> float:
	return float(config.get("refusal_linger_ms", 300)) / 1000.0


## Coupe le pair `peer_id` du pair `peer` après le délai `_linger_s` (le message fiable envoyé juste avant part d'abord).
func _disconnect_later(peer: MultiplayerPeer, peer_id: int) -> void:
	if peer == null or not is_inside_tree():
		return
	get_tree().create_timer(_linger_s(), true).timeout.connect(_disconnect_now.bind(peer, peer_id))


func _disconnect_now(peer: MultiplayerPeer, peer_id: int) -> void:
	if peer == _peer and peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		peer.disconnect_peer(peer_id)


func _reset() -> void:
	role = ""
	if registry != null:
		registry.call("clear")
	registry = null
	my_slot = 0
	my_secret = PackedByteArray()
	lobby = {}
	lobby_ready = {}
	lobby_options = {"mode": "tranche", "difficulty": "normal", "map": "cour"}
	public_address = ""
	nat_status = ""
	_pending_heroes = {}
	_join_text = ""
	_host_info_cache = {}
	_refused_peers = {}
	_auth_counts = {}
	_post_match = false
	_clear_match()
	_lag_queue = []
	_loss = null
	_rate = {}


## Oublie tout ce qui tient à la partie (démarrage, réplication, reconnexion, prédiction, journal) ; la session, ses
## joueurs et le salon restent (`_back_to_lobby`, et `_reset` qui ferme le reste).
func _clear_match() -> void:
	if pvp_rewind != null and HitQuery.rewind == pvp_rewind:
		HitQuery.rewind = null
	pvp_rewind = null
	app_rtt_ms = {}
	my_rtt_ms = 0.0
	pvp_tick_lead = NO_LEAD
	_my_choice = {}
	_lobby_after_cut = false
	_noted_run = {}
	_guest_server = null
	_reconnecting = false
	_awaiting_resume = false
	_rejoin_peers = {}
	_cold_peers = {}
	_cold_slots = {}
	_cold_rejoin = false
	_ticket_next_ms = 0
	_ticket_match = ""
	_marks_sent = {}
	_mark_paths = {}
	setup = {}
	match_server = null
	_receivers = {}
	_sender = null
	_bot_input = null
	_ready_slots = {}
	_ready_deadlines = {}
	_ready_hard_deadline_ms = 0
	_loading_path = ""
	_host_launched = false
	_expect_arena = false
	_heroes = []
	if _replicator != null:
		_replicator.call("detach", get_tree() if is_inside_tree() else null)
	_replicator = null
	_world = null
	_slot_states = {}
	_pending_snapshot = PackedByteArray()
	net_stats = {}
	if is_instance_valid(_overlay):
		_overlay.queue_free()
	_overlay = null
	if _log != null:
		_log.close()
	_log = null
	_local_hero = null
	_depth = {}
	_holds = {}


## Fin normale d'une partie en ligne (`LOBBY_RESULTS` ; retour du premier test entre amis, 2026-11-22) : la session reste
## ouverte et revient au salon (hôte : HOSTING, ouvert aux nouveaux venus ; invité : LOBBY), l'écran de fin reste
## affiché. Hôte : le salon garde les joueurs encore connectés avec le héros qu'ils jouaient, personne n'est prêt ; un
## invité coupé (délai de grâce) perd sa place. Invité : plus de billet de retour (rien à rejoindre). « Rejouer
## ensemble » mène à l'accueil, où le salon se rouvre ; toute autre scène ferme la session (`_on_scene_changed`).
func _back_to_lobby() -> void:
	if role == "host" and registry != null:
		var played := {}
		for p: Dictionary in setup.get("players", []):
			played[int(p["slot"])] = str(p["hero_id"])
		var peers := multiplayer.get_peers()
		for slot: int in registry.call("slots"):
			if slot == SlotRegistry.HOST_SLOT:
				continue
			if bool(registry.call("is_absent", slot)) or not peers.has(int(registry.call("peer_of", slot))):
				registry.call("release", slot)   # coupé pendant la partie (délai de grâce) : sa place se libère
				peer_left.emit(slot, "disconnected")
		var next := {}
		for slot: int in registry.call("slots"):
			next[slot] = {"hero_id": str(played.get(slot, (lobby.get(slot, {}) as Dictionary).get("hero_id", "fantassin")))}
		lobby = next
		lobby_ready = {}
		_pending_heroes = {}
		(multiplayer as SceneMultiplayer).refuse_new_connections = false
	elif role == "guest":
		RejoinTicket.clear(rejoin_ticket_path)
	_clear_match()
	if role == "host" and registry != null:
		for slot: int in registry.call("guest_slots"):
			_receivers[slot] = _new_receiver()   # tampon d'entrées neuf : la prochaine partie recommence ses ticks
	_post_match = true
	_set_state(State.HOSTING if role == "host" else State.LOBBY)
	if role == "host":
		_lobbying._broadcast_lobby()
	else:
		lobby_changed.emit()


## Hôte : tampon d'entrées neuf pour un invité (accepté, revenu, ou nouvelle partie depuis le salon gardé).
func _new_receiver() -> RefCounted:
	var rx := InputChannel.Receiver.new()
	rx.buffer_ticks = int(config.get("jitter_buffer_ticks", 3))
	rx.max_lead_ticks = int(config.get("input_max_lead_ticks", 45))
	return rx


## Vrai au salon d'une session ouverte (hôte : HOSTING ; invité accepté : LOBBY), par exemple de retour après une partie.
func is_in_lobby() -> bool:
	return (role == "host" and state == State.HOSTING) or (role == "guest" and state == State.LOBBY)


func _set_state(next: State) -> void:
	if next == state:
		return
	if next != State.OFFLINE and not (TRANSITIONS[state] as Array).has(next):
		push_warning("NetSession : transition refusée %s → %s" % [State.keys()[state], State.keys()[next]])
		return
	state = next
	_sync_accept_quit()
	state_changed.emit(state)


## Fin forcée de la session (invité refusé, coupé, partie finie) avec un message pour l'écran d'accueil (`notice`) ;
## retour au menu si l'arène était chargée.
func _drop_to_menu(code: String, args: Array = []) -> void:
	notice = {"code": code, "args": args}
	var was_in_arena := _expect_arena
	leave()
	if was_in_arena:
		_load(MENU)   # depuis le menu (refus, échec de connexion), le panneau du salon affiche le message lui-même


## Change de scène vers `path`. L'arène est chargée EN ARRIÈRE-PLAN (`ResourceLoader.load_threaded_request`) : pendant
## ce temps le jeu continue de servir le réseau (accusés ENet, signes de vie de l'invité) au lieu de se figer.
func _load(path: String) -> void:
	if scene_loader.is_valid():
		scene_loader.call(path)
	elif is_inside_tree():
		var arena := is_arena_path(path)
		if arena:
			_open_loading_screen()   # sans écran (harnais, serveur dédié) : rien n'est créé
		# Sans écran (harnais, serveur dédié), chargement direct : le rendu factice ne supporte pas deux fils (LoadPolicy)
		if arena and LoadPolicy.threaded_allowed() and ResourceLoader.load_threaded_request(path) == OK:
			_loading_path = path
			_last_beat_ms = 0
		else:
			get_tree().change_scene_to_file.call_deferred(path)
			LoadingScreen.swapped.call_deferred()


## Écran de chargement de la partie en ligne (affichage seulement) : les joueurs et les réglages de `setup`. Il reste
## tant que la partie n'a pas démarré chez tous (état « chargement »).
func _open_loading_screen() -> void:
	var me := SlotRegistry.HOST_SLOT if role == "host" else my_slot
	var info := {"mode": str(setup.get("mode", "")), "difficulty": str(setup.get("difficulty", "")),
			"map": str(setup.get("map", "")), "players": setup.get("players", []), "my_slot": me}
	if LoadingScreen.begin(get_tree(), info) != null:
		LoadingScreen.keep_while(func() -> bool: return state == State.LOADING)


## Suit le chargement en arrière-plan ; la scène est posée dès qu'elle est prête. L'invité envoie un signe de vie toutes
## les `ready_timeout_s` / 4 secondes : un invité qui charge n'est pas « muet ».
func _poll_loading(now: int) -> void:
	if _loading_path == "":
		return
	var arr: Array = []
	var status := ResourceLoader.load_threaded_get_status(_loading_path, arr)
	if not arr.is_empty():
		LoadingScreen.progress(float(arr[0]))
	if status == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
		var beat := int(float(config.get("ready_timeout_s", 20.0)) * 250.0)
		if role == "guest" and state == State.LOADING and now - _last_beat_ms >= beat:
			_last_beat_ms = now
			_rpc_loading.rpc_id(1)
		return
	var path := _loading_path
	_loading_path = ""
	var scene := ResourceLoader.load_threaded_get(path) as PackedScene if status == ResourceLoader.THREAD_LOAD_LOADED else null
	if scene != null:
		get_tree().change_scene_to_packed(scene)
	else:
		get_tree().change_scene_to_file(path)
	LoadingScreen.swapped()


## Hors de l'arène alors qu'une partie réseau était chargée (abandon, retour au hub ou à l'accueil) : la session se ferme.
## Après une partie finie (`_post_match`) : l'accueil rouvre le salon et la garde ; toute autre scène la ferme.
func _on_scene_changed() -> void:
	if state == State.OFFLINE:
		return
	var scene := get_tree().current_scene
	match scene_change_action(_post_match, _expect_arena, scene.scene_file_path if scene != null else "",
			arena_path(str(setup.get("map", "")))):
		"lobby":
			_post_match = false   # « Rejouer ensemble » : le salon s'ouvre à l'accueil
		"leave":
			leave()


## Que faire quand la scène devient `scene_path` (pur) : "lobby" (partie finie, `post_match`, arrivée à l'accueil : la
## session reste, son salon s'ouvre), "leave" (fermer la session : hors de l'arène d'une partie en cours, ou partie finie
## et autre scène que l'accueil, comme le hub), "" (rien : arène de la partie, ou session sans partie).
## `arena` : scène de la carte de la partie (`arena_path`), la Cour par défaut.
static func scene_change_action(post_match: bool, expect_arena: bool, scene_path: String, arena := ARENA) -> String:
	if post_match:
		if scene_path == MENU:
			return "lobby"
		# après la partie, `setup` est vidé : toute scène de carte compte (l'écran de fin reste sur l'arène jouée)
		return "" if scene_path == arena or is_arena_path(scene_path) else "leave"
	if expect_arena and scene_path != arena:
		return "leave"
	return ""


# --- Poignée de main ------------------------------------------------------------------------------

# --- Reconnexion (plan multijoueur E26) ------------------------------------------------------------

## Secondes restantes avant d'abandonner la reconnexion (0 hors reconnexion) : pour l'écran « Connexion perdue ».
func reconnect_seconds_left() -> float:
	return _resume.reconnect_seconds_left()


## Vrai pendant une reconnexion (liaison perdue, ou retrouvée sans l'image de l'hôte).
func is_reconnecting() -> bool:
	return _resume.is_reconnecting()


## Debug et harnais (`--net-cut=T:D`, `run_two.sh reconnect`) : l'invité coupe sa liaison pendant `seconds` s, puis
## revient avec son secret.
func simulate_cut(seconds: float) -> void:
	_resume.simulate_cut(seconds)


## Invité : abandonne la reconnexion (« Quitter » de l'écran « Connexion perdue ») : gains gardés, retour au menu.
func give_up_reconnect() -> void:
	_resume.give_up_reconnect()


## Hôte → invité revenu (E26) : image complète des entités ; ses répliques sont reconstruites et son héros prédit se
## recale sur le prochain accusé.
## Corps dans `net_resume.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_resume(info: Dictionary) -> void:
	_resume._rpc_resume(info)


# --- Gains de méta en réseau (plan multijoueur E27) ---------------------------------------------------

# --- Salon et démarrage ---------------------------------------------------------------------------

## Salon (plan multijoueur E23) : héros choisi par CE joueur (« fantassin », « breche »…). Un même héros peut être pris
## par plusieurs joueurs en PVE (GDD Multijoueur PVE, règle 1). Hôte : appliqué et diffusé ; invité : demandé à l'hôte,
## qui le diffuse. Renvoie faux hors salon ou pour un héros inconnu.
func choose_hero(hero_id: String) -> bool:
	return _lobbying.choose_hero(hero_id)


## Salon, invité : « prêt » ou non (l'hôte lance quand tous ses invités le sont, `all_guests_ready`).
func set_ready(ready: bool) -> bool:
	return _lobbying.set_ready(ready)


## Salon : héros et « prêt » de CE poste ({"hero_id", "ready"}). L'invité voit son dernier choix envoyé, même avant que
## l'hôte l'ait diffusé (deux appuis rapides ne s'annulent pas).
func my_choice() -> Dictionary:
	return _lobbying.my_choice()


## Vrai si le joueur de `slot` est prêt (l'hôte l'est toujours : c'est lui qui lance).
func is_ready(slot: int) -> bool:
	return _lobbying.is_ready(slot)


## Salon, hôte : vrai si tous les invités du salon sont prêts (vrai sans invité : l'hôte peut lancer seul).
func all_guests_ready() -> bool:
	return _lobbying.all_guests_ready()


## Salon, hôte : mode (« tranche », « complete »), difficulté (`arena_waves.json > difficulties`) et carte
## (`arena_maps.json`, proposée en ligne : `online_maps`) de la partie, montrés aux invités. `map` vide : carte inchangée.
## Renvoie faux hors salon de l'hôte ou pour une valeur inconnue.
## Exemple : `session.set_lobby_options("complete", "difficile", "radome")`.
func set_lobby_options(mode: String, difficulty: String, map := "") -> bool:
	return _lobbying.set_lobby_options(mode, difficulty, map)


## Hôte : lance la partie (`mode`, `difficulty`, graine `seed_value`, 0 = tirée par l'hôte) pour le salon actuel.
## Plus personne ne peut se connecter ; chaque invité reçoit ses réglages, charge l'arène et répond « prêt ».
func start_match(mode: String, difficulty: String, seed_value := 0) -> Error:
	return _lobbying.start_match(mode, difficulty, seed_value)


## Réglages envoyés à l'invité de l'emplacement `slot` : ceux de la partie, chaque joueur marqué `me` ou non. Pure.
static func setup_for(base: Dictionary, slot: int) -> Dictionary:
	var players: Array = []
	for p: Dictionary in base.get("players", []):
		var entry := {"slot": int(p["slot"]), "hero_id": str(p["hero_id"]), "me": int(p["slot"]) == slot}
		if bool(p.get("bot", false)):
			entry["bot"] = true   # Débordement : emplacement tenu par un bot de l'hôte (lot 10)
		players.append(entry)
	return {"seed": int(base.get("seed", 0)), "mode": str(base.get("mode", "")),
		"difficulty": str(base.get("difficulty", "")), "map": str(base.get("map", "")), "players": players}


## Réglages reçus par l'invité de l'emplacement `my_slot_value`, validés (types, emplacements uniques de 1 à 4, héros
## connus, un seul « moi » et c'est bien lui, carte proposée en ligne : `online_maps` de `maps`, `arena_maps.json` si vide).
## Renvoie la version propre, ou {} s'ils sont invalides. Pure.
static func parse_setup(data: Dictionary, my_slot_value: int, max_players := 4, maps: Dictionary = {}) -> Dictionary:
	if not (data.get("seed") is int and data.get("mode") is String and data.get("difficulty") is String
			and data.get("players") is Array and data.get("map") is String):
		return {}
	var pvp := str(data["mode"]) == NetLobby.PVP_MODE
	if pvp != (str(data["map"]) == NetLobby.PVP_MAP):
		return {}   # la carte du Débordement ne se joue que dans son mode, et ce mode que sur elle
	if not pvp and not online_maps(maps if not maps.is_empty() else GameData.get_domain("arena_maps")).has(str(data["map"])):
		return {}
	var players: Array = []
	var seen: Array[int] = []
	var mine := 0
	for p: Variant in data["players"]:
		if not (p is Dictionary and (p as Dictionary).get("slot") is int and (p as Dictionary).get("hero_id") is String):
			return {}
		var slot := int(p["slot"])
		var hero := str(p["hero_id"])
		if slot < 1 or slot > max_players or seen.has(slot) or not Roster.IDS.has(hero):
			return {}
		seen.append(slot)
		var me := bool((p as Dictionary).get("me", false))
		var is_bot: bool = pvp and (p as Dictionary).get("bot") is bool and bool(p["bot"])
		if me:
			mine += 1
			if slot != my_slot_value or is_bot:
				return {}
		var entry := {"slot": slot, "hero_id": hero, "me": me}
		if is_bot:
			entry["bot"] = true
		players.append(entry)
	if mine != 1 or players.size() > max_players or str(data["mode"]).is_empty():
		return {}
	return {"seed": int(data["seed"]), "mode": str(data["mode"]), "difficulty": str(data["difficulty"]),
		"map": str(data["map"]), "players": players}


## Cartes jouables en coop en ligne (`online` de `arena_maps.json`), dans l'ordre d'affichage. Pure.
## Exemple : `NetSession.online_maps(GameData.get_domain("arena_maps"))` → ["cour", "cour_jour", "radome", "fonderie"].
static func online_maps(maps: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for id: String in MapCatalog.ids(maps):
		if bool(MapCatalog.entry(maps, id).get("online", false)):
			out.append(id)
	return out


## Scène de la carte `map` en coop en ligne (la carte par défaut si elle n'y est pas proposée).
## Exemple : `arena_path("radome")` → "res://src/levels/radome/radome_arena.tscn".
static func arena_path(map: String) -> String:
	var maps := GameData.get_domain("arena_maps")
	if map == NetLobby.PVP_MAP:
		return MapCatalog.scene(maps, map)   # Débordement : carte du mode PvP, hors de la liste des cartes de coop
	return MapCatalog.scene(maps, MapCatalog.online_id(maps, map))


## Vrai si `path` est la scène de partie d'une carte (`arena_maps.json`) : chargée en arrière-plan, avec écran de chargement.
static func is_arena_path(path: String) -> bool:
	if path == ARENA:
		return true
	var maps := GameData.get_domain("arena_maps")
	if path == MapCatalog.scene(maps, NetLobby.PVP_MAP):
		return true
	for id: String in MapCatalog.ids(maps):
		if MapCatalog.scene(maps, id) == path:
			return true
	return false


## Joueurs de MatchSettings pour une partie réseau vue de l'emplacement `local_slot` : héros local = `local_slot`, les
## autres sont pilotés par le réseau (jamais des bots locaux). Pure.
## `keep_bots` (hôte d'un Débordement) : les emplacements marqués `bot` gardent leur pilote local.
static func match_players(players: Array, local_slot: int, keep_bots := false) -> Array:
	var out: Array = []
	for p: Dictionary in players:
		out.append({"slot": int(p["slot"]), "hero_id": str(p["hero_id"]), "is_local": int(p["slot"]) == local_slot,
			"bot": keep_bots and bool(p.get("bot", false))})
	return out


func _process(_delta: float) -> void:
	var frame_now := Time.get_ticks_msec()
	if _frame_last_ms > 0:
		_frame_max_ms = maxi(_frame_max_ms, frame_now - _frame_last_ms)
	_frame_last_ms = frame_now
	for p: MultiplayerPeer in _retiring:
		if p.get_connection_status() != MultiplayerPeer.CONNECTION_DISCONNECTED:
			p.poll()
	var now := Time.get_ticks_msec()
	if not _lag_queue.is_empty():
		_ticking._flush_lag(now)   # retard simulé livré aussi entre deux ticks (sinon +1 tick d'attente par trajet)
	_poll_loading(now)
	_resume._poll_reconnect(now)
	if _upnp != null and bool(_upnp.call("poll")):
		nat_status = str(_upnp.get("status"))
		public_address = str(_upnp.get("public_address"))
		lobby_changed.emit()
	_stats._tick_stats(now)
	_ticking._send_pings(now)
	if role == "host" and state == State.LOADING and not _host_launched:
		var kicked := false
		for slot: int in registry.call("guest_slots"):
			if not _ready_slots.has(slot) and now >= int(_ready_deadlines.get(slot, 0)):
				_lobbying._kick(slot, "ready_timeout")   # invité muet (ni « prêt » ni signe de vie) : renvoyé au menu
				kicked = true
		if kicked:
			_lobbying._check_all_ready()
	elif role == "host" and state == State.RUNNING and not _cold_slots.is_empty():
		for slot: int in _cold_slots.keys():
			if now >= int((_cold_slots[slot] as Dictionary)["deadline"]):
				_resume._drop_cold(slot)
	elif role == "guest" and state == State.RUNNING and not is_reconnecting():
		_resume._save_ticket(now)
	elif role == "guest" and state == State.JOINING and now >= _deadline_ms:
		failed.emit("connect_timeout")
		_drop_to_menu("connect_timeout")
	elif role == "guest" and state == State.LOADING and now >= _deadline_ms:
		_drop_to_menu("start_timeout")


## Hôte : appelé par le directeur de vagues juste après `MatchServer.start` (arène de l'hôte chargée). Les invités
## reçoivent « go » avec la liste finale des emplacements.
func attach_match(server: Node) -> void:
	if role != "host" or state != State.LOADING or not _host_launched:
		return
	match_server = server
	if not server.is_connected("match_ended", _lobbying._on_match_ended):
		server.connect("match_ended", _lobbying._on_match_ended)
	_set_state(State.RUNNING)
	# Un invité parti pendant le chargement de l'arène de l'hôte a déjà son héros : il quitte la partie tout de suite
	# (sinon héros inerte compté dans N, relecture M5)
	var present: Array[int] = registry.call("guest_slots")
	var slots: Array = []
	var kept: Array = []
	for p: Dictionary in setup["players"]:
		var s := int(p["slot"])
		if s == SlotRegistry.HOST_SLOT or present.has(s) or bool(p.get("bot", false)):
			slots.append(s)
			kept.append(p)
		else:
			server.call("leave", s)
	setup["players"] = kept
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	if settings != null:
		settings.set("players", match_players(kept, SlotRegistry.HOST_SLOT, true))
	server.set_meta(&"online_match", true)   # écran de fin : « Rejouer » ramène à l'accueil (hud.gd > replay_target)
	_resume._begin_multi()
	server.set("multi_profile", _resume._profile())   # gains de méta de l'hôte appliqués à la fin, avant l'écran de fin (E27)
	var go: Dictionary = _resume._go_info()
	go["slots"] = slots
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		transport.call("configure_connection", _peer, pid, config, false)   # partie lancée : délais normaux
		_rpc_go.rpc_id(pid, go)
	if bot:
		var mine: Node = server.call("hero_in_slot", SlotRegistry.HOST_SLOT)
		if mine != null:
			BotDriver.attach(mine, server, SlotRegistry.HOST_SLOT)
	snapshot_hz = int(config.get("snapshot_hz", 20))
	_replicator = HostReplicator.new()
	_replicator.call("attach", get_tree(), server, server.get_parent(), config)
	if server.has_signal("offer_reserved") and not server.is_connected("offer_reserved", _requests._on_offer_reserved):
		server.connect("offer_reserved", _requests._on_offer_reserved)
	var director: Node = _requests._events_director()
	if director != null:
		director.connect("merchant_requested", func(slot: int) -> void: _requests._send_shop(slot, true))
		director.connect("merchant_changed", func() -> void:
			if registry == null or role != "host":   # audit 2026-12-04 point 69 : session fermée, directeur encore vivant
				return
			for s: int in registry.call("guest_slots"):
				if not (director.call("stock_of", s) as Array).is_empty():
					_requests._send_shop(s, false))
	if str(server.get("team_mode")) == "pvp":   # Débordement (lot 10) : coups héros → héros des invités rembobinés
		pvp_rewind = PvpRewind.new(config, TICKS_PER_SECOND)
		pvp_rewind.set("server", server)
		HitQuery.rewind = pvp_rewind
	_stats._start_running_tools()
	match_running.emit()


## Invité : appelé par le directeur de vagues en mode réplique, l'arène et les héros prêts. Répond « prêt » à l'hôte.
func attach_arena(_arena: Node, heroes: Array, local_hero: Node3D) -> void:
	if role != "guest" or state != State.LOADING:
		return
	_heroes = heroes.duplicate()
	_local_hero = local_hero
	_sender = InputChannel.Sender.new()
	_sender.frames_per_packet = int(config.get("input_frames_per_packet", 9))
	if bot:
		_bot_input = ScriptedInput.new()
	if is_instance_valid(local_hero) and local_hero.has_signal("replica_frame"):
		local_hero.connect("replica_frame", _on_local_frame)
	var server: Node = _arena.get("server") if is_instance_valid(_arena) else null
	_world = ReplicaWorld.new()
	_world.call("attach", _arena.get_parent() if is_instance_valid(_arena) else null, _arena, server, heroes, config)
	_world.connect("resync_needed", _ticking._on_world_resync)
	_awaiting_image = false
	var mirror: Variant = _arena.get("events") if is_instance_valid(_arena) else null
	if mirror is Node and (mirror as Node).has_method("set_stock"):
		(mirror as Node).set("remote", self)   # achats au Marchand demandés à l'hôte
		(mirror as Node).set("my_slot", my_slot)
		_world.set("events_mirror", mirror)
	if is_instance_valid(server):
		server.set("remote", self)   # offres choisies ici, validées et appliquées par l'hôte (E16a)
	_guest_server = server
	_resume._begin_multi()
	# Scènes répliquées chargées et montrées une fois AVANT « prêt » : pas de gel au premier ennemi d'un genre
	var world := _world
	await _world.call("prewarm")
	if world != _world or role != "guest" or state != State.LOADING:
		return   # parti ou renvoyé pendant le préchauffage
	_rpc_ready.rpc_id(1)


# --- Boucle à tick fixe ---------------------------------------------------------------------------

func _physics_process(delta: float) -> void:
	if not _lag_queue.is_empty():
		_ticking._flush_lag(Time.get_ticks_msec())
	if state != State.RUNNING:
		return
	if role == "host":
		if pvp_rewind != null and is_instance_valid(match_server):
			# avant la simulation du tick T : positions et fenêtre de duel de la FIN du tick T − 1
			pvp_rewind.call("record", int(match_server.get("tick")) - 1, match_server.call("heroes"), PvpRewind.PvpHeroCombat.duels_open)
		_ticking._host_tick()
	elif role == "guest" and _world != null:
		_world.call("process", delta, Time.get_ticks_msec())


## Hôte, un tick, un invité : trames de son tampon `rx` à donner à son héros et ce que fait le héros. Pour un héros
## PRÉDIT chez son invité (`predicted`, E19) :
## - sans trame à ce tick, il ATTEND (pas de pas simulé) au lieu de répéter sa dernière trame : sa trajectoire reste celle
##   que l'invité a prédite, un tick plus tard ; au-delà de prediction_hold_max_ticks ticks de suite (invité très en
##   retard), il repart en répétant (ADR-0015 point 4) ;
## - après une rafale perdue, les trames rattrapées arrivent d'un coup : au-delà de prediction_catchup_above trames en
##   attente, il en joue DEUX à ce tick (même trajectoire, rattrapée) au lieu de garder ce retard ou d'en fusionner,
##   dans la limite de son budget (audit point 11) : un tick d'attente rend un pas de rattrapage, au plus
##   input_step_budget_margin d'avance (`rx.step_credit`). Au plus N + marge pas sur toute fenêtre de N ticks de l'hôte :
##   un invité modifié qui envoie deux trames par tick ne fait pas courir son héros deux fois plus vite ;
## - son tampon garde jusqu'à prediction_jitter_buffer_ticks trames avant d'en fusionner.
## `held_before` : ticks d'attente de suite jusqu'ici. Renvoie {"frames": Array (0 à 2 trames, dans l'ordre), "held":
## ticks d'attente de suite après ce tick, "hold": bool (le héros attend), "extra": bool (deux pas à ce tick)}.
static func host_inputs(rx: RefCounted, predicted: bool, held_before: int, cfg: Dictionary) -> Dictionary:
	if predicted:
		rx.set("buffer_ticks", int(cfg.get("prediction_jitter_buffer_ticks", 20)))
	var margin := maxi(int(cfg.get("input_step_budget_margin", 20)), 0)
	var credit: int = mini(int(rx.get("step_credit")), margin) if int(rx.get("step_credit")) >= 0 else margin
	var frames: Array = []
	var f: RefCounted = rx.call("pop")
	if f != null:
		frames.append(f)
		if predicted and int(rx.call("pending")) > int(cfg.get("prediction_catchup_above", 4)):
			if credit > 0:
				frames.append(rx.call("pop"))
				credit -= 1
			else:
				rx.set("budget_denied", int(rx.get("budget_denied")) + 1)
	var held := held_before + 1 if f == null and predicted else 0
	if held > 0 and held <= int(cfg.get("prediction_hold_max_ticks", 10)):
		credit = mini(credit + 1, margin)   # tick sans pas : un pas de rattrapage permis plus tard
	rx.set("step_credit", credit)
	return {"frames": frames, "held": held, "hold": held > 0 and held <= int(cfg.get("prediction_hold_max_ticks", 10)),
		"extra": frames.size() == 2}


## Repli des instantanés (ADR-0016 point 11) d'après la pire perte `loss` et le pire ping `rtt` de la seconde écoulée :
## {"hz", "bad_s", "good_s"}. Le débit montant de l'hôte ne se mesure pas ; sa saturation se voit à la perte ou au ping
## (net.json > snapshot_fallback_*). Pure.
static func send_rate(hz: int, loss: float, rtt: int, bad_s: int, good_s: int, cfg: Dictionary) -> Dictionary:
	var normal := int(cfg.get("snapshot_hz", 20))
	var fallback := int(cfg.get("snapshot_hz_fallback", 15))
	var bad := loss >= float(cfg.get("snapshot_fallback_loss", 0.05)) or rtt >= int(cfg.get("snapshot_fallback_rtt_ms", 250))
	bad_s = bad_s + 1 if bad else 0
	good_s = 0 if bad else good_s + 1
	if hz != fallback and bad_s >= int(cfg.get("snapshot_fallback_after_s", 3)):
		hz = fallback
	elif hz != normal and good_s >= int(cfg.get("snapshot_fallback_hold_s", 10)):
		hz = normal
	return {"hz": hz, "bad_s": bad_s, "good_s": good_s}


## Stats de mouvement reçues de l'hôte, gardées seulement si ce sont des nombres finis et des noms connus.
static func _motion_from(raw: Dictionary) -> Dictionary:
	var out := {}
	for key: Variant in raw:
		var v: Variant = raw[key]
		if key is String and (v is float or v is int) and is_finite(float(v)) and \
				Prediction.MOTION_STATS.has(key):
			out[key] = clampf(float(v), 0.0, 10.0)
	return out


## Relais : `_on_local_frame` (net_tick.gd).
func _on_local_frame(frame: RefCounted) -> void:
	_ticking._on_local_frame(frame)


# --- Vérification de l'expéditeur (hôte) ----------------------------------------------------------

## Emplacement VÉRIFIÉ de l'expéditeur du RPC en cours, ou −1 (inconnu ou au-delà de la limite de débit : ignoré et
## compté). `kind` : "input" (net.json > input_packets_per_s_max) ou "reliable" (> reliable_rpcs_per_s_max).
func _verified_slot(kind: String) -> int:
	if role != "host" or registry == null:
		return -1
	var slot := int(registry.call("slot_for_sender", multiplayer.get_remote_sender_id()))
	if slot < 1:
		counters["unknown_sender"] = int(counters["unknown_sender"]) + 1
		return -1
	var now := Time.get_ticks_msec()
	if now - _rate_window_ms >= 1000:
		_rate = {}
		_rate_window_ms = now
	var per_slot: Dictionary = _rate.get(slot, {})
	var n := int(per_slot.get(kind, 0)) + 1
	per_slot[kind] = n
	_rate[slot] = per_slot
	var limit := int(config.get("input_packets_per_s_max", 120)) if kind == "input" \
		else int(config.get("reliable_rpcs_per_s_max", 20))
	if n > limit:
		counters["rate_limited"] = int(counters["rate_limited"]) + 1
		return -1
	return slot


# --- RPC ------------------------------------------------------------------------------------------
# Hôte → invité : « authority » (Godot refuse ces appels venant d'un autre pair que l'hôte).
# Invité → hôte : « any_peer », chacun commence par `_verified_slot` (jamais un emplacement lu dans le message) PUIS
# vérifie l'état de la session (un RPC n'est accepté que dans l'état où il sert : entrées en RUNNING, « prêt » et signes
# de vie en LOADING…). Règle pour tout nouveau RPC. Note : Godot décode les arguments (sans objets) AVANT ce contrôle.

## Relais : `_rpc_lobby` (net_lobby.gd).
@rpc("authority", "call_remote", "reliable")
func _rpc_lobby(info: Dictionary) -> void:
	_lobbying._rpc_lobby(info)


## Invité → hôte (salon, E23) : héros choisi et « prêt ». Héros inconnu ou hors salon : ignoré.
## Corps dans `net_lobby.gd`.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_lobby_choice(hero_id: String, ready: bool) -> void:
	_lobbying._rpc_lobby_choice(hero_id, ready)


## Relais : `_rpc_setup` (net_lobby.gd).
@rpc("authority", "call_remote", "reliable")
func _rpc_setup(data: Dictionary) -> void:
	_lobbying._rpc_setup(data)


## Relais : `_rpc_ready` (net_lobby.gd).
@rpc("any_peer", "call_remote", "reliable")
func _rpc_ready() -> void:
	_lobbying._rpc_ready()


## Signe de vie d'un invité qui charge encore l'arène : son délai « prêt » repart de zéro, sans dépasser le plafond
## absolu du démarrage (2 × ready_timeout_s depuis le lancement : relecture sécurité SEC-004).
## Corps dans `net_lobby.gd`.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_loading() -> void:
	_lobbying._rpc_loading()


## Relais : `_rpc_go` (net_lobby.gd).
@rpc("authority", "call_remote", "reliable")
func _rpc_go(info: Dictionary) -> void:
	_lobbying._rpc_go(info)


## Relais : `_rpc_input` (net_tick.gd).
@rpc("any_peer", "call_remote", "unreliable_ordered", 2)   # canal 2 = InputChannel.CHANNEL
func _rpc_input(packet: PackedByteArray) -> void:
	_ticking._rpc_input(packet)


## Relais : `_rpc_snapshot` (net_tick.gd).
@rpc("authority", "call_remote", "unreliable_ordered", 1)   # canal 1 = instantanés
func _rpc_snapshot(packet: PackedByteArray) -> void:
	_ticking._rpc_snapshot(packet)


## Relais : `_rpc_events` (net_tick.gd).
@rpc("authority", "call_remote", "reliable")
func _rpc_events(tick: int, hits: PackedByteArray, events: Array) -> void:
	_ticking._rpc_events(tick, hits, events)


## Hôte (audit point 51) : un invité demande une image complète des entités. Accordée au plus une fois toutes les
## `image_request_cooldown_s` par emplacement (au-delà : ignorée et comptée) ; l'hôte reste seul juge de l'état.
## Corps dans `net_tick.gd`.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_request_image() -> void:
	_ticking._rpc_request_image()


## Hôte → invité (audit point 51) : image complète demandée ; même canal fiable que les lots d'événements, donc
## appliquée dans l'ordre (retard simulé compris).
## Corps dans `net_tick.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_image(info: Dictionary) -> void:
	_ticking._rpc_image(info)


## Hôte → invité : accusé de prédiction (E19, `Prediction.encode_ack`) de SON héros, envoyé avec chaque instantané.
## Corps dans `net_tick.gd`.
@rpc("authority", "call_remote", "unreliable_ordered", 1)   # canal 1 = instantanés
func _rpc_ack(packet: PackedByteArray) -> void:
	_ticking._rpc_ack(packet)


## Hôte → invité : une offre tirée pour CET invité (montée de niveau, boss, Faille, Autel) ; elle entre dans sa réserve.
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_offer(info: Dictionary) -> void:
	_requests._rpc_offer(info)


## Hôte → invité : niveau et XP de son héros (barre d'XP).
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_slot(info: Dictionary) -> void:
	_requests._rpc_slot(info)


## Hôte → invité Fantassin : changements de SES marques de Rouille (`MarkMirror`), recopiés sur ses répliques.
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_marks(packet: PackedInt32Array) -> void:
	_requests._rpc_marks(packet)


## État du héros reçu de l'hôte (forme de `player.gd > save_state`), filtré : types attendus, objets en dictionnaires
## à identifiant texte, au plus `MAX_RESUME_ITEMS`. Le niveau et l'XP n'en font pas partie : ils arrivent par l'état
## du joueur (`_rpc_slot`), comme pour un invité qui n'a jamais quitté. Pure.
static func _hero_state_from(raw: Dictionary) -> Dictionary:
	var out := {}
	for key in ["health", "ult", "skill_cd", "guard_armor"]:
		if raw.get(key) is float or raw.get(key) is int:
			out[key] = maxf(float(raw[key]), 0.0)
	if raw.get("breath_kills_left") is int or raw.get("breath_kills_left") is float:
		out["breath_kills_left"] = clampi(int(raw["breath_kills_left"]), 0, 10000)
	var items: Array = []
	if raw.get("items") is Array:
		for item: Variant in raw["items"]:
			if items.size() < MAX_RESUME_ITEMS and item is Dictionary and (item as Dictionary).get("id") is String:
				items.append(item)
	out["items"] = items
	return out


## Hôte → invité : SON étal du Marchand (à l'ouverture : `open` vrai ; après un achat : mis à jour).
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_shop(info: Dictionary) -> void:
	_requests._rpc_shop(info)


## Hôte → invité : réponse à son achat au Marchand.
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_shop_answer(info: Dictionary) -> void:
	_requests._rpc_shop_answer(info)


## Invité → hôte : demande d'un joueur (« offer_choice » : {id, index}). L'emplacement vient de l'expéditeur.
## Corps dans `net_requests.gd`.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_request(kind: String, args: Dictionary) -> void:
	_requests._rpc_request(kind, args)


## Hôte → invité : réponse à une demande d'offre de CE joueur (son écran d'offre termine ou rouvre le choix).
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_offer_answer(info: Dictionary) -> void:
	_requests._rpc_offer_answer(info)


@rpc("any_peer", "call_remote", "reliable")
func _rpc_bye() -> void:
	var slot := _verified_slot("reliable")
	if slot < 1:
		return
	_disconnect_later(_peer, multiplayer.get_remote_sender_id())   # place rendue : la connexion aussi (SEC-007)
	_cold_slots.erase(slot)
	_marks_sent.erase(slot)
	if state == State.RUNNING and is_instance_valid(match_server):
		registry.call("release", slot)
		_receivers.erase(slot)
		match_server.call("abandon", slot)   # même demande que l'abandon local en coop : seul ce joueur quitte
	else:
		_resume._forget_slot(slot)
		_lobbying._check_all_ready()
	peer_left.emit(slot, "left")


@rpc("authority", "call_remote", "reliable")
func _rpc_closed(code: String) -> void:
	if role != "guest":
		return
	if code == "host_left":
		_resume._host_left()
	else:
		_drop_to_menu(code)


## Hôte → invité : fin de partie. L'écran de fin s'affiche chez l'invité (E16b). Victoire ou défaite : la session revient
## au salon (« Rejouer ensemble », `_back_to_lobby`) ; abandon de l'hôte : elle se ferme.
@rpc("authority", "call_remote", "reliable")
func _rpc_ended(info: Dictionary) -> void:
	if role != "guest":
		return
	var cold := _cold_rejoin
	if cold:
		_resume._resume_profile()   # fin pendant le rechargement après un redémarrage : comptée avec le résultat de l'hôte
	if _world == null or not (info.get("outcome") is int and info.get("result") is String):
		if cold and info.get("result") is String:
			var r := str(info["result"])
			_resume._record_guest("lost" if r == "abandoned" else r, info.get("run") if info.get("run") is Dictionary else {})
		_drop_to_menu("match_over", [str(info.get("result", ""))])
		return
	# Gains de méta de ce joueur AVANT l'écran de fin (il les affiche). L'hôte qui abandonne n'est pas un abandon de
	# l'invité : ses gains sont gardés (défaite), plan multijoueur E27, Q7 A.
	var result := str(info["result"])
	var outcome := int(info["outcome"])
	var reason := str(info.get("reason", ""))
	var pvp: Variant = info.get("pvp")
	if pvp is Dictionary and (pvp as Dictionary).get("winner") is String and (pvp as Dictionary).get("reason") is String \
			and is_instance_valid(_local_hero) and str(_local_hero.get("pvp_team")) != "":
		# Débordement (lot 10) : l'hôte donne l'équipe gagnante, ce poste en tire SON résultat (celui de l'hôte est le sien)
		var mine := pvp_result(str(pvp["winner"]), str(_local_hero.get("pvp_team")), str(pvp["reason"]))
		outcome = int(mine["outcome"])
		result = str(mine["result"])
		reason = str(mine["reason"])
	_resume._record_guest("lost" if result == "abandoned" else result, info.get("run") if info.get("run") is Dictionary else {})
	_world.call("end", outcome, result, reason)
	notice = {}
	_expect_arena = false   # l'écran de fin reste, sans changer de scène
	if LOBBY_RESULTS.has(result) and state == State.RUNNING and not cold:
		_back_to_lobby()
	else:
		leave()   # abandon de l'hôte, ou fin pendant le rechargement après un redémarrage : la session se ferme


## Hôte → invité (lot 10) : mesure d'aller-retour par l'application, latence simulée comprise (celle d'ENet l'ignore).
## Corps dans `net_tick.gd`.
@rpc("authority", "call_remote", "unreliable_ordered", 1)
func _rpc_ping(seq: int, rtt_ms: int) -> void:
	_ticking._rpc_ping(seq, rtt_ms)


## Invité → hôte : écho d'un `_rpc_ping`. Corps dans `net_tick.gd`.
@rpc("any_peer", "call_remote", "unreliable_ordered", 2)
func _rpc_pong(seq: int) -> void:
	_ticking._rpc_pong(seq)


## Invité : tick de l'hôte du prochain pas de son héros local (Brèches datées). Corps dans `net_tick.gd`.
func predicted_host_tick() -> float:
	return _ticking._predicted_host_tick()


## Résultat d'une partie de Débordement pour l'équipe `team`, l'équipe `winner` ayant gagné (« » : nul) : mêmes valeurs
## que `MatchServer.end_pvp` chez l'hôte. Pure. Exemple : `pvp_result("bleu", "bleu", "foreuse")["result"]` → "won".
static func pvp_result(winner: String, team: String, reason: String) -> Dictionary:
	if winner != "" and winner == team:
		return {"outcome": MatchMath.Outcome.VICTORY, "result": "won", "reason": ""}
	return {"outcome": MatchMath.Outcome.DEFEAT, "result": "lost", "reason": "draw" if winner == "" else reason}


## Invité : demande d'un joueur de ce poste à l'hôte (MatchServer.remote > send_request).
## Signal de coop (`hud_signals.gd`) posé ici par le joueur de `slot` : un invité le demande à l'hôte, l'hôte le
## renvoie à tous les invités. `ref` : référence réseau de l'ennemi ou de l'objet marqué (`ref_of_node`), 0 sinon.
func send_signal(slot: int, kind: String, pos: Vector3, ref: int) -> void:
	_requests.send_signal(slot, kind, pos, ref)


## Hôte → invité : signal de coop d'un autre joueur, affiché par `hud_signals.gd`.
## Corps dans `net_requests.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_signal(info: Dictionary) -> void:
	_requests._rpc_signal(info)


## Référence réseau d'un ennemi ou d'un objet de l'arène (0 : aucun, hors ligne, ou non répliqué).
func ref_of_node(n: Variant) -> int:
	return _requests.ref_of_node(n)


## Nœud de l'arène désigné par une référence réseau d'entité (`ref_of_node`), ou null.
func node_of_ref(ref: int) -> Node:
	return _requests.node_of_ref(ref)


func send_request(kind: String, args: Dictionary) -> void:
	_requests.send_request(kind, args)


# --- Journal et F3 (E17) --------------------------------------------------------------------------
