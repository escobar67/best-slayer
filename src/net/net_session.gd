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
const LossModel := preload("res://src/net/loss_model.gd")
const SlotDelta := preload("res://src/net/slot_delta.gd")
const LoadPolicy := preload("res://src/core/load_policy.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const HostReplicator := preload("res://src/net/host_replicator.gd")
const ReplicaWorld := preload("res://src/net/replica_world.gd")
const NetDebugOverlay := preload("res://src/ui/net_debug_overlay.gd")
const ReconnectOverlay := preload("res://src/ui/reconnect_overlay.gd")
const DirectLobby := preload("res://src/net/direct_lobby.gd")
const UpnpHelper := preload("res://src/net/upnp_helper.gd")
const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")
const MarkMirror := preload("res://src/net/mark_mirror.gd")
const TeamSignalRules := preload("res://src/gameplay/match/team_signal_rules.gd")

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
	var raw := RejoinTicket.read(rejoin_ticket_path) if _ticket_allowed() else {}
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
	var prof := _profile()
	if prof != null and bool(prof.call("multi_active")):
		if role == "guest" and is_reconnecting():
			_record_guest("lost", {})   # liaison perdue puis abandon de l'attente : pas sa faute, gains gardés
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
			_settle_leftover()   # retour inachevé : la partie d'avant le redémarrage compte comme perdue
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
	mp.auth_callback = _on_auth   # (refuse_new_connections : faux sur un pair neuf ; réglable seulement avec un pair)
	mp.peer_authenticating.connect(_on_peer_authenticating)
	mp.peer_authentication_failed.connect(_on_peer_authentication_failed)
	mp.peer_connected.connect(_on_peer_connected)
	mp.peer_disconnected.connect(_on_peer_disconnected)
	mp.connection_failed.connect(_on_connection_failed)
	mp.server_disconnected.connect(_on_server_disconnected)
	_peer = peer
	mp.multiplayer_peer = peer


func _teardown() -> void:
	var mp := multiplayer as SceneMultiplayer if is_inside_tree() else null
	if mp == null:
		_peer = null
		return
	for pair in [[mp.peer_authenticating, _on_peer_authenticating],
			[mp.peer_authentication_failed, _on_peer_authentication_failed], [mp.peer_connected, _on_peer_connected],
			[mp.peer_disconnected, _on_peer_disconnected], [mp.connection_failed, _on_connection_failed],
			[mp.server_disconnected, _on_server_disconnected]]:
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
		_broadcast_lobby()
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

## Le transport a relié le pair `id` ; SceneMultiplayer attend son authentification. L'invité se présente.
func _on_peer_authenticating(id: int) -> void:
	transport.call("configure_connection", _peer, id, config)
	if role == "guest" and id == 1:
		(multiplayer as SceneMultiplayer).send_auth(1, Handshake.encode_hello(_hello_info()))


func _hello_info() -> Dictionary:
	var info := Handshake.local_info(_settings_hero(), str(transport.call("transport_name")))
	if _reconnecting or _cold_rejoin:
		info["rejoin_slot"] = my_slot   # reconnexion (E26) : même emplacement, prouvé par le secret reçu à l'entrée
		info["rejoin_secret"] = my_secret
		info["rejoin_cold"] = _cold_rejoin   # jeu relancé : l'arène est à recharger avant de reprendre la place
	info.merge(hello_override, true)   # tests : un bonjour forgé l'emporte
	return info


## Versions de référence de l'hôte (figées à `host()` : aucun fichier relu à chaque bonjour).
func _host_info() -> Dictionary:
	return _host_info_cache


## Message d'authentification reçu du pair `id` (le bonjour chez l'hôte, la réponse chez l'invité).
func _on_auth(id: int, data: PackedByteArray) -> void:
	if role == "host":
		_host_auth(id, data)
	elif role == "guest" and id == 1:
		_guest_auth(data)


func _host_auth(id: int, data: PackedByteArray) -> void:
	# Un pair non authentifié n'a droit qu'à quelques messages : au-delà, il est coupé tout de suite (relecture SEC-003)
	_auth_counts[id] = int(_auth_counts.get(id, 0)) + 1
	if int(_auth_counts[id]) > int(config.get("auth_messages_max", 4)):
		counters["refused"] = int(counters["refused"]) + 1
		_peer.disconnect_peer(id)
		return
	if int(registry.call("slot_of_peer", id)) > 0 or _refused_peers.has(id):
		return   # déjà accepté, ou refusé et sur le point d'être coupé : un nouveau bonjour est ignoré
	var hello := Handshake.decode_hello(data)
	var verdict := Handshake.check(hello, _host_info())
	if bool(verdict["ok"]) and state == State.RUNNING and hello.has("rejoin_slot"):
		# Reconnexion (E26) : l'emplacement attend son joueur, délai de grâce non dépassé, bon secret
		var rslot: Variant = hello.get("rejoin_slot")
		var secret: Variant = hello.get("rejoin_secret")
		var tick := int(match_server.get("tick")) if is_instance_valid(match_server) else 0
		var cold: bool = hello.get("rejoin_cold") is bool and bool(hello["rejoin_cold"])
		if rslot is int and secret is PackedByteArray \
				and bool(registry.call("try_rejoin", id, int(rslot), secret, tick)):
			_rejoin_peers[id] = int(rslot)
			if cold:
				_cold_peers[id] = true
			var amp := multiplayer as SceneMultiplayer
			amp.send_auth(id, Handshake.encode_accept(int(rslot), secret))
			amp.complete_auth(id)
			return
		# Bon secret mais place encore tenue par une liaison que l'hôte croit vivante (jeu tué puis relancé avant que
		# la coupure soit vue) : jamais d'expulsion sur la foi du secret ; l'invité garde son billet et réessaie.
		var busy := rslot is int and secret is PackedByteArray and not bool(registry.call("is_absent", int(rslot))) \
			and bool(registry.call("holds_secret", int(rslot), secret))
		verdict = Handshake.refusal(Handshake.CODE_REJOIN_BUSY if busy else Handshake.CODE_BAD_REJOIN, "", "")
	elif bool(verdict["ok"]) and state != State.HOSTING:
		verdict = Handshake.refusal(Handshake.CODE_IN_PROGRESS, "", "")
	var slot := -1
	if bool(verdict["ok"]):
		slot = int(registry.call("accept", id))
		if slot < 0:
			verdict = Handshake.refusal(Handshake.CODE_FULL, "", str(config.get("max_players", 4)))
	if not bool(verdict["ok"]):
		_refuse(id, verdict)
		return
	_pending_heroes[slot] = Roster.valid_id(str(hello.get("hero_id", "")))
	_receivers[slot] = _new_receiver()
	var mp := multiplayer as SceneMultiplayer
	mp.send_auth(id, Handshake.encode_accept(slot, registry.call("secret_for", slot)))
	mp.complete_auth(id)


## Refus : le motif part par le canal d'authentification, puis le pair est coupé (`refusal_linger_ms` plus tard).
func _refuse(id: int, verdict: Dictionary) -> void:
	_refused_peers[id] = true
	counters["refused"] = int(counters["refused"]) + 1
	peer_refused.emit(id, str(verdict["code"]))
	(multiplayer as SceneMultiplayer).send_auth(id, Handshake.encode_refuse(verdict))
	_disconnect_later(_peer, id)


func _guest_auth(data: PackedByteArray) -> void:
	var reply := Handshake.decode_reply(data)
	if not bool(reply["ok"]) and _reconnecting:
		_give_up_reconnect()   # délai de grâce dépassé chez l'hôte, ou emplacement repris : la partie est finie ici
		return
	if not bool(reply["ok"]):
		if _cold_rejoin and str(reply["code"]) != Handshake.CODE_REJOIN_BUSY:
			# Place plus gardée (délai de grâce dépassé, partie finie) : billet et partie d'avant soldés. « Place encore
			# tenue » garde le billet : `leave` ne l'efface pas tant que le retour est en cours (état JOINING).
			_cold_rejoin = false
			RejoinTicket.clear(rejoin_ticket_path)
			_settle_leftover()
		refused.emit(str(reply["code"]), str(reply["guest"]), str(reply["host"]))
		_drop_to_menu("refused", [str(reply["code"]), str(reply["guest"]), str(reply["host"])])
		return
	if _reconnecting and (int(reply["slot"]) != my_slot or Array(reply["secret"]) != Array(my_secret)):
		# Coupé juste avant la fin de la partie : l'hôte, revenu au salon (« Rejouer ensemble »), l'accueille comme un
		# nouveau venu (nouveau secret). Ce poste rejoint donc le salon ; la partie manquée compte comme une défaite
		# avec les gains de la dernière vague notée (comme un hôte parti, E27).
		_reconnecting = false
		_awaiting_resume = false
		reconnect_changed.emit(false)
		_record_guest("lost", {})
		_lobby_after_cut = true
	if _cold_rejoin and (int(reply["slot"]) != my_slot or Array(reply["secret"]) != Array(my_secret)):
		_cold_rejoin = false   # l'hôte est au salon d'une nouvelle partie : billet périmé, entrée normale
		RejoinTicket.clear(rejoin_ticket_path)
		_settle_leftover()
	my_slot = int(reply["slot"])
	my_secret = reply["secret"]
	(multiplayer as SceneMultiplayer).complete_auth(1)


## Poignée de main inachevée (délai `auth_timeout_s`, coupure pendant l'échange, pair qui n'appelle jamais
## `complete_auth`). Godot 4.7.2 n'émet alors QUE ce signal (jamais `peer_disconnected`, vérifié) : l'hôte libère ici la
## place donnée à un pair accepté qui n'est jamais entré au salon (relecture sécurité SEC-001).
func _on_peer_authentication_failed(id: int) -> void:
	if role == "host" and registry != null:
		_refused_peers.erase(id)
		_auth_counts.erase(id)
		if _rejoin_peers.has(id):   # revenu avec son secret mais poignée de main inachevée : il peut réessayer
			_rejoin_peers.erase(id)
			_cold_peers.erase(id)
			registry.call("peer_lost", id, int(match_server.get("tick")) if is_instance_valid(match_server) else 0)
			return
		var slot := int(registry.call("slot_of_peer", id))
		if slot > 0 and not lobby.has(slot):
			_forget_slot(slot)
			peer_left.emit(slot, "auth_failed")
			_check_all_ready()
		return
	if role == "guest" and id == 1 and state == State.JOINING:
		failed.emit("auth_failed")
		_drop_to_menu("auth_failed")


## Authentification terminée des deux côtés : le pair `id` peut échanger des RPC. Chez l'hôte, il entre alors au salon
## (pas avant : un invité accepté mais pas encore admis par Godot ne peut pas recevoir de RPC).
func _on_peer_connected(id: int) -> void:
	if role == "host":
		var slot := int(registry.call("slot_of_peer", id))
		if slot > 0 and state == State.HOSTING:
			lobby[slot] = {"hero_id": str(_pending_heroes.get(slot, "fantassin"))}
			_pending_heroes.erase(slot)
			peer_joined.emit(slot)
			_broadcast_lobby()
		elif slot > 0 and state == State.RUNNING and _rejoin_peers.has(id) and _cold_peers.has(id):
			_begin_cold_resume(id, slot)
		elif slot > 0 and state == State.RUNNING and _rejoin_peers.has(id):
			_resume_guest(id, slot)
	elif role == "guest" and id == 1 and _reconnecting:
		_reconnecting = false
		_awaiting_resume = true   # l'image complète de l'hôte arrive (_rpc_resume)
	elif role == "guest" and id == 1 and _lobby_after_cut:
		_back_to_lobby()   # partie finie pendant la coupure : au salon, à l'accueil
		_load(MENU)
	elif role == "guest" and id == 1 and state == State.JOINING:
		_set_state(State.LOBBY)
		accepted.emit(my_slot)


func _on_peer_disconnected(id: int) -> void:
	if role != "host" or registry == null:
		return
	_refused_peers.erase(id)
	_auth_counts.erase(id)
	var slot := int(registry.call("slot_of_peer", id))
	if slot < 1:
		return
	if state == State.RUNNING:
		var tick := int(match_server.get("tick")) if is_instance_valid(match_server) else 0
		registry.call("peer_lost", id, tick)   # emplacement gardé `reconnect_grace_s` (reconnexion, E26)
		_rejoin_peers.erase(id)
		_cold_peers.erase(id)
		_cold_slots.erase(slot)
		_marks_sent.erase(slot)
		_set_absent(slot, true)   # ADR-0015 §10 : immobile ET invulnérable pendant le délai de grâce
		if is_instance_valid(match_server) and match_server.has_method("set_forge_open"):
			match_server.call("set_offer_open", slot, false)   # écrans de l'invité coupé : fermés (pause non retenue)
			match_server.call("set_forge_open", slot, false)
		(multiplayer as SceneMultiplayer).refuse_new_connections = false   # seul un retour avec secret sera admis
		peer_left.emit(slot, "disconnected")
		return
	_forget_slot(slot)
	peer_left.emit(slot, "disconnected")
	_check_all_ready()


func _on_connection_failed() -> void:
	if role == "guest" and _reconnecting:
		return   # essai suivant dans `reconnect_retry_s` (_process)
	if role == "guest":
		# Retour après un redémarrage : l'hôte refuse les connexions tant qu'il n'a pas vu la coupure (15 s au plus)
		var code := "rejoin_wait" if _cold_rejoin else "connect_failed"
		failed.emit(code)
		_drop_to_menu(code)


func _on_server_disconnected() -> void:
	if role != "guest":
		return
	if state == State.RUNNING and my_secret.size() > 0 and _join_text != "" and not _reconnecting:
		_begin_reconnect()   # coupure : on revient dans le délai de grâce (E26) ; l'hôte parti exprès a dit « host_left »
		return
	if not _reconnecting:
		_host_left()


# --- Reconnexion (plan multijoueur E26) ------------------------------------------------------------

## Invité : liaison perdue en partie. L'arène reste ; un essai toutes les `reconnect_retry_s` jusqu'à la fin du délai de
## grâce (`reconnect_grace_s`), puis fin comme si l'hôte était parti (gains de la dernière vague gardés).
func _begin_reconnect(first_try_ms := -1) -> void:
	var now := Time.get_ticks_msec()
	_reconnecting = true
	_awaiting_resume = false
	_reconnect_deadline_ms = now + int(float(config.get("reconnect_grace_s", 60.0)) * 1000.0)
	_reconnect_next_ms = now + (first_try_ms if first_try_ms >= 0 else _retry_ms())
	reconnect_changed.emit(true)
	if is_inside_tree() and get_tree().root.get_node_or_null(^"ReconnectOverlay") == null:
		var overlay: Node = ReconnectOverlay.new()
		overlay.set("session", self)
		get_tree().root.add_child.call_deferred(overlay)


func _retry_ms() -> int:
	return int(float(config.get("reconnect_retry_s", 2.0)) * 1000.0)


## Secondes restantes avant d'abandonner la reconnexion (0 hors reconnexion) : pour l'écran « Connexion perdue ».
func reconnect_seconds_left() -> float:
	if not (_reconnecting or _awaiting_resume):
		return 0.0
	return maxf(float(_reconnect_deadline_ms - Time.get_ticks_msec()) / 1000.0, 0.0)


## Vrai pendant une reconnexion (liaison perdue, ou retrouvée sans l'image de l'hôte).
func is_reconnecting() -> bool:
	return _reconnecting or _awaiting_resume


## Debug et harnais (`--net-cut=T:D`, `run_two.sh reconnect`) : l'invité coupe sa liaison pendant `seconds` s, puis
## revient avec son secret.
func simulate_cut(seconds: float) -> void:
	if role != "guest" or state != State.RUNNING or _reconnecting:
		return
	_begin_reconnect(int(seconds * 1000.0))
	if _peer != null:
		_peer.close()


func _poll_reconnect(now: int) -> void:
	if not _reconnecting and not _awaiting_resume:
		return
	if now >= _reconnect_deadline_ms:
		_give_up_reconnect()
		return
	if not _reconnecting or now < _reconnect_next_ms:
		return
	_reconnect_next_ms = now + _retry_ms()
	if _peer != null and _peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTING:
		return   # essai en cours
	var target := DirectLobby.parse_target(_join_text, int(config.get("port", 24680)))
	var peer: MultiplayerPeer = transport.call("make_client_peer", target) if bool(target["ok"]) else null
	if peer == null:
		return
	if _peer != null:
		_peer.close()
	_peer = peer
	(multiplayer as SceneMultiplayer).multiplayer_peer = peer   # mêmes signaux, même rappel d'authentification


## Invité : abandonne la reconnexion (« Quitter » de l'écran « Connexion perdue ») : gains gardés, retour au menu.
func give_up_reconnect() -> void:
	if is_reconnecting():
		_give_up_reconnect()


func _give_up_reconnect() -> void:
	_reconnecting = false
	_awaiting_resume = false
	reconnect_changed.emit(false)
	_host_left()


## Hôte : le joueur de `slot` revient (pair `pid`) : héros rendu, tampon d'entrées neuf, image complète des entités,
## son état (portefeuille, relances, forge, niveau) et ses offres en attente renvoyés.
func _resume_guest(pid: int, slot: int) -> void:
	_rejoin_peers.erase(pid)
	_receivers[slot] = _new_receiver()
	_holds.erase(slot)
	_depth.erase(slot)
	_set_absent(slot, false)
	transport.call("configure_connection", _peer, pid, config, false)
	var tick := int(match_server.get("tick")) if is_instance_valid(match_server) else 0
	var image: Array = _replicator.call("full_image", tick) if _replicator != null else []
	_rpc_resume.rpc_id(pid, {"tick": tick, "image": image})
	_slot_states.erase(slot)   # renvoyé au prochain envoi d'état
	_marks_sent.erase(slot)   # ses répliques sont neuves : toutes ses marques repartent
	if is_instance_valid(match_server) and match_server.has_method("offer_queue"):
		for offer_id: int in match_server.call("offer_queue", slot):
			_on_offer_reserved(slot, offer_id)
	(multiplayer as SceneMultiplayer).refuse_new_connections = not bool(registry.call("awaiting_rejoin"))
	peer_joined.emit(slot)


## Hôte : le joueur de `slot` revient après un redémarrage de son jeu (pair `pid`) : il reçoit les réglages de la
## partie et recharge l'arène ; son héros reste immobile et invulnérable jusqu'à son « prêt »
## (`_finish_cold_resume`), au plus 2 × `ready_timeout_s`.
func _begin_cold_resume(pid: int, slot: int) -> void:
	_rejoin_peers.erase(pid)
	_cold_peers.erase(pid)
	_cold_slots[slot] = {"pid": pid, "deadline": Time.get_ticks_msec() + 2 * _ready_timeout_ms()}
	transport.call("configure_connection", _peer, pid, config, true)   # il va se figer en chargeant
	var data := setup_for(setup, slot)
	data["rejoin"] = true
	_rpc_setup.rpc_id(pid, data)
	(multiplayer as SceneMultiplayer).refuse_new_connections = not bool(registry.call("awaiting_rejoin"))


## Hôte : le joueur revenu après un redémarrage a rechargé l'arène : « go » avec l'état de son héros (objets, niveau,
## PV, jauge), puis la reprise habituelle (image complète, offres, héros rendu).
func _finish_cold_resume(slot: int) -> void:
	var pid := int((_cold_slots[slot] as Dictionary)["pid"])
	_cold_slots.erase(slot)
	var hero: Node = match_server.call("hero_in_slot", slot)
	var info := _go_info()
	info["resume"] = true
	info["hero"] = hero.call("save_state") if hero != null and hero.has_method("save_state") else {}
	_rpc_go.rpc_id(pid, info)
	_resume_guest(pid, slot)


## Hôte : le joueur revenu après un redémarrage n'a pas fini de charger à temps : il quitte la partie (comme après le
## délai de grâce) et sa liaison est coupée.
func _drop_cold(slot: int) -> void:
	var pid := int((_cold_slots[slot] as Dictionary)["pid"])
	_cold_slots.erase(slot)
	_marks_sent.erase(slot)
	if multiplayer.get_peers().has(pid):
		_rpc_closed.rpc_id(pid, "start_timeout")
	registry.call("release", slot)
	_receivers.erase(slot)
	match_server.call("leave", slot)
	peer_left.emit(slot, "timeout")
	_disconnect_later(_peer, pid)


## Hôte : contenu de « go » : emplacements de la partie, tick, et mutateurs tirés (l'invité n'en tire jamais : bandeau,
## ambiance et fiche du héros).
func _go_info() -> Dictionary:
	var slots: Array = []
	for h: Node in match_server.call("heroes"):
		if is_instance_valid(h):
			slots.append(int(h.get("slot")))
	slots.sort()
	var muts: Variant = match_server.get("mutators")
	var ids: Array = Array((muts as RefCounted).get("ids")) if muts is RefCounted else []
	return {"slots": slots, "tick": int(match_server.get("tick")), "mutators": ids}


## Hôte, au rythme des instantanés : à chaque invité Fantassin, les changements de SES marques de Rouille.
func _send_marks() -> void:
	var enemies: Array = []
	for slot: int in registry.call("guest_slots"):
		var hero: Node = match_server.call("hero_in_slot", slot)
		var pid := int(registry.call("peer_of", slot))
		if hero == null or str(hero.get("hero_id")) != "fantassin" or _cold_slots.has(slot) or pid <= 0 \
				or not multiplayer.get_peers().has(pid):
			continue
		if enemies.is_empty():
			enemies = get_tree().get_nodes_in_group(&"enemy")   # une fois par envoi, partagée entre les invités
		if not _mark_paths.has(slot):
			_mark_paths[slot] = MarkMirror.path_for(slot)
		var now := MarkMirror.collect(enemies, _mark_paths[slot], Callable(_replicator, "ref_of"))
		var packet := MarkMirror.diff(_marks_sent.get(slot, {}), now)
		_marks_sent[slot] = now
		if not packet.is_empty():
			_rpc_marks.rpc_id(pid, packet)


## Invité : le retour après un redémarrage a abouti (ou la partie s'est finie pendant le rechargement) : la partie
## notée avant l'arrêt reprend dans le profil, pour être comptée une seule fois.
func _resume_profile() -> void:
	_cold_rejoin = false
	var prof := _profile()
	if prof != null and prof.has_method("resume_multi"):
		prof.call("resume_multi", _ticket_match)


## Vrai si ce poste peut lire et écrire le billet de retour : pas une seconde instance du jeu sur le même profil
## (`ProfileService.read_only`), qui lirait ou écraserait le billet de l'autre.
func _ticket_allowed() -> bool:
	var prof := _profile() if is_inside_tree() or profile_sink != null else null
	return prof == null or prof.get("read_only") != true


## Invité : retour refusé ou impossible : la progression notée avant le redémarrage est comptée perdue maintenant.
func _settle_leftover() -> void:
	var prof := _profile()
	if prof != null and prof.has_method("settle_multi_leftover"):
		prof.call("settle_multi_leftover")


## Invité : billet de retour écrit (dernier signe de vie maintenant), toutes les `rejoin_ticket_period_s` en partie.
func _save_ticket(now_ms: int) -> void:
	if now_ms < _ticket_next_ms or my_secret.size() != RejoinTicket.SECRET_BYTES or _join_text == "" \
			or not _ticket_allowed():
		return
	_ticket_next_ms = now_ms + int(float(config.get("rejoin_ticket_period_s", 5.0)) * 1000.0)
	var target := DirectLobby.parse_target(_join_text, int(config.get("port", 24680)))
	if bool(target["ok"]):
		var ticket := RejoinTicket.make(RejoinTicket.key(target), my_slot, my_secret,
			int(Time.get_unix_time_from_system()), GameData.data_version)
		var prof := _profile()
		ticket["match"] = str(prof.call("multi_id")) if prof != null and prof.has_method("multi_id") else ""
		RejoinTicket.save(ticket, rejoin_ticket_path)


## Hôte → invité revenu (E26) : image complète des entités ; ses répliques sont reconstruites et son héros prédit se
## recale sur le prochain accusé.
@rpc("authority", "call_remote", "reliable")
func _rpc_resume(info: Dictionary) -> void:
	if role != "guest" or state != State.RUNNING or not _awaiting_resume or _world == null \
			or not (info.get("tick") is int and info.get("image") is Array):
		return
	_awaiting_resume = false
	_awaiting_image = false
	_world.call("apply_image", int(info["tick"]), info["image"])
	transport.call("configure_connection", _peer, 1, config, false)
	if is_instance_valid(_local_hero):
		var pred: Variant = _local_hero.get("prediction")
		if pred is RefCounted:
			(pred as RefCounted).set("_aligned", false)   # premier accusé : recalage voulu (comme au départ)
	reconnect_changed.emit(false)


## Invité : l'hôte est parti (départ, plantage, coupure). En partie, ses gains de méta jusqu'à la dernière vague sont
## gardés (défaite, E27, Q7 A) ; retour au menu avec le bilan (vague, éliminations, PM gagnés).
func _host_left() -> void:
	if state != State.RUNNING:
		_drop_to_menu("host_left")
		return
	var run: Dictionary = _guest_server.call("meta_run", my_slot) if is_instance_valid(_guest_server) \
		and _guest_server.has_method("meta_run") else {}
	var report := _record_guest("lost", run)
	_drop_to_menu("host_left", [int(run.get("wave", 0)), int(run.get("kills", 0)), int(report.get("pm_gained", 0))])


## Héros de l'emplacement `slot` (chez l'hôte) marqué coupé ou non : invulnérable pendant le délai de grâce.
func _set_absent(slot: int, absent: bool) -> void:
	if not is_instance_valid(match_server):
		return
	var hero: Node = match_server.call("hero_in_slot", slot)
	if hero != null and "net_absent" in hero:
		hero.set("net_absent", absent)


## Libère l'emplacement `slot` avant le départ de la partie (salon, chargement).
func _forget_slot(slot: int) -> void:
	registry.call("release", slot)
	lobby.erase(slot)
	lobby_ready.erase(slot)
	_pending_heroes.erase(slot)
	_receivers.erase(slot)
	_ready_slots.erase(slot)
	_broadcast_lobby()


# --- Gains de méta en réseau (plan multijoueur E27) ---------------------------------------------------

func _profile() -> Object:
	if profile_sink != null:
		return profile_sink
	return get_tree().root.get_node_or_null("ProfileService") if is_inside_tree() else null


func _begin_multi() -> void:
	_noted_run = {}
	if _cold_rejoin:
		return   # retour après un redémarrage : la partie notée avant l'arrêt reprend à « go » (`_rpc_go`)
	var prof := _profile()
	if prof != null:
		prof.call("begin_multi", "%d@%s" % [int(setup.get("seed", 0)), Time.get_datetime_string_from_system(true)])


func _note_progress(run: Dictionary) -> void:
	var prof := _profile()
	if prof == null or run.is_empty() or run == _noted_run:
		return
	_noted_run = run.duplicate()
	prof.call("note_multi_progress", run)


## Invité : fin de partie pour CE joueur ; mesures de l'hôte (`run`) complétées par celles du serveur local.
func _record_guest(result: String, run: Dictionary) -> Dictionary:
	var prof := _profile()
	if prof == null:
		return {}
	var full: Dictionary = _guest_server.call("meta_run", my_slot) if is_instance_valid(_guest_server) \
		and _guest_server.has_method("meta_run") else {}
	full.merge(run, true)
	return prof.call("record_multi", result, full)


# --- Salon et démarrage ---------------------------------------------------------------------------

func _lobby_info() -> Dictionary:
	var ready: Array = []
	for slot: int in lobby_ready:
		if bool(lobby_ready[slot]) and lobby.has(slot):
			ready.append(slot)
	ready.sort()
	return {"players": lobby_players(), "max": int(config.get("max_players", 4)), "ready": ready,
		"mode": str(lobby_options.get("mode", "tranche")), "difficulty": str(lobby_options.get("difficulty", "normal")),
		"map": str(lobby_options.get("map", "cour"))}


## Salon (plan multijoueur E23) : héros choisi par CE joueur (« fantassin », « breche »…). Un même héros peut être pris
## par plusieurs joueurs en PVE (GDD Multijoueur PVE, règle 1). Hôte : appliqué et diffusé ; invité : demandé à l'hôte,
## qui le diffuse. Renvoie faux hors salon ou pour un héros inconnu.
func choose_hero(hero_id: String) -> bool:
	if not Roster.IDS.has(hero_id):
		return false
	if role == "host" and state == State.HOSTING:
		lobby[SlotRegistry.HOST_SLOT] = {"hero_id": hero_id}
		_broadcast_lobby()
		return true
	if role == "guest" and state == State.LOBBY and lobby.has(my_slot):
		_send_choice(hero_id, bool(my_choice()["ready"]))
		return true
	return false


## Salon, invité : « prêt » ou non (l'hôte lance quand tous ses invités le sont, `all_guests_ready`).
func set_ready(ready: bool) -> bool:
	if role != "guest" or state != State.LOBBY or not lobby.has(my_slot):
		return false
	_send_choice(str(my_choice()["hero_id"]), ready)
	return true


## Salon : héros et « prêt » de CE poste ({"hero_id", "ready"}). L'invité voit son dernier choix envoyé, même avant que
## l'hôte l'ait diffusé (deux appuis rapides ne s'annulent pas).
func my_choice() -> Dictionary:
	var slot := SlotRegistry.HOST_SLOT if role == "host" else my_slot
	var listed := {"hero_id": str((lobby.get(slot, {}) as Dictionary).get("hero_id", _settings_hero())),
		"ready": is_ready(slot)}
	if role == "guest" and not _my_choice.is_empty():
		return _my_choice.duplicate()
	return listed


func _send_choice(hero_id: String, ready: bool) -> void:
	_my_choice = {"hero_id": hero_id, "ready": ready}
	_rpc_lobby_choice.rpc_id(1, hero_id, ready)


## Vrai si le joueur de `slot` est prêt (l'hôte l'est toujours : c'est lui qui lance).
func is_ready(slot: int) -> bool:
	return slot == SlotRegistry.HOST_SLOT or bool(lobby_ready.get(slot, false))


## Salon, hôte : vrai si tous les invités du salon sont prêts (vrai sans invité : l'hôte peut lancer seul).
func all_guests_ready() -> bool:
	for slot: int in lobby:
		if not is_ready(slot):
			return false
	return true


## Salon, hôte : mode (« tranche », « complete »), difficulté (`arena_waves.json > difficulties`) et carte
## (`arena_maps.json`, proposée en ligne : `online_maps`) de la partie, montrés aux invités. `map` vide : carte inchangée.
## Renvoie faux hors salon de l'hôte ou pour une valeur inconnue.
## Exemple : `session.set_lobby_options("complete", "difficile", "radome")`.
func set_lobby_options(mode: String, difficulty: String, map := "") -> bool:
	var next_map := map if map != "" else str(lobby_options.get("map", "cour"))
	if role != "host" or state != State.HOSTING or not LaunchModel.MODES.has(mode) \
			or not DifficultyRules.ids(GameData.get_domain("arena_waves")).has(difficulty) \
			or not online_maps(GameData.get_domain("arena_maps")).has(next_map):
		return false
	lobby_options = {"mode": mode, "difficulty": difficulty, "map": next_map}
	_broadcast_lobby()
	return true


func _broadcast_lobby() -> void:
	lobby_changed.emit()
	if role == "host" and _peer != null and not multiplayer.get_peers().is_empty():
		_rpc_lobby.rpc(_lobby_info())


## Hôte : lance la partie (`mode`, `difficulty`, graine `seed_value`, 0 = tirée par l'hôte) pour le salon actuel.
## Plus personne ne peut se connecter ; chaque invité reçoit ses réglages, charge l'arène et répond « prêt ».
func start_match(mode: String, difficulty: String, seed_value := 0) -> Error:
	if role != "host" or state != State.HOSTING:
		return ERR_UNAVAILABLE
	_post_match = false
	(multiplayer as SceneMultiplayer).refuse_new_connections = true
	# Un invité accepté mais pas encore entré au salon (admission en cours) ne fera pas partie de cette partie
	for slot: int in registry.call("guest_slots"):
		if not lobby.has(slot):
			_kick(slot, Handshake.CODE_IN_PROGRESS)
	setup = {"seed": seed_value if seed_value != 0 else Rng.random_master_seed(), "mode": mode,
		"difficulty": difficulty, "players": lobby_players(),
		# carte normalisée : celle que l'hôte chargera (`arena_path`) est exactement celle annoncée aux invités
		"map": MapCatalog.online_id(GameData.get_domain("arena_maps"), str(lobby_options.get("map", "")))}
	_ready_slots = {}
	_set_state(State.LOADING)
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		transport.call("configure_connection", _peer, pid, config, true)   # l'invité va se figer en chargeant
		_rpc_setup.rpc_id(pid, setup_for(setup, slot))
	var deadline := Time.get_ticks_msec() + _ready_timeout_ms()
	_ready_hard_deadline_ms = Time.get_ticks_msec() + 2 * _ready_timeout_ms()
	_ready_deadlines = {}
	for slot: int in registry.call("guest_slots"):
		_ready_deadlines[slot] = deadline
	_check_all_ready()
	return OK


## Réglages envoyés à l'invité de l'emplacement `slot` : ceux de la partie, chaque joueur marqué `me` ou non. Pure.
static func setup_for(base: Dictionary, slot: int) -> Dictionary:
	var players: Array = []
	for p: Dictionary in base.get("players", []):
		players.append({"slot": int(p["slot"]), "hero_id": str(p["hero_id"]), "me": int(p["slot"]) == slot})
	return {"seed": int(base.get("seed", 0)), "mode": str(base.get("mode", "")),
		"difficulty": str(base.get("difficulty", "")), "map": str(base.get("map", "")), "players": players}


## Réglages reçus par l'invité de l'emplacement `my_slot_value`, validés (types, emplacements uniques de 1 à 4, héros
## connus, un seul « moi » et c'est bien lui, carte proposée en ligne : `online_maps` de `maps`, `arena_maps.json` si vide).
## Renvoie la version propre, ou {} s'ils sont invalides. Pure.
static func parse_setup(data: Dictionary, my_slot_value: int, max_players := 4, maps: Dictionary = {}) -> Dictionary:
	if not (data.get("seed") is int and data.get("mode") is String and data.get("difficulty") is String
			and data.get("players") is Array and data.get("map") is String):
		return {}
	if not online_maps(maps if not maps.is_empty() else GameData.get_domain("arena_maps")).has(str(data["map"])):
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
		if me:
			mine += 1
			if slot != my_slot_value:
				return {}
		players.append({"slot": slot, "hero_id": hero, "me": me})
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
	return MapCatalog.scene(maps, MapCatalog.online_id(maps, map))


## Vrai si `path` est la scène de partie d'une carte (`arena_maps.json`) : chargée en arrière-plan, avec écran de chargement.
static func is_arena_path(path: String) -> bool:
	if path == ARENA:
		return true
	var maps := GameData.get_domain("arena_maps")
	for id: String in MapCatalog.ids(maps):
		if MapCatalog.scene(maps, id) == path:
			return true
	return false


## Joueurs de MatchSettings pour une partie réseau vue de l'emplacement `local_slot` : héros local = `local_slot`, les
## autres sont pilotés par le réseau (jamais des bots locaux). Pure.
static func match_players(players: Array, local_slot: int) -> Array:
	var out: Array = []
	for p: Dictionary in players:
		out.append({"slot": int(p["slot"]), "hero_id": str(p["hero_id"]), "is_local": int(p["slot"]) == local_slot,
			"bot": false})
	return out


func _apply_settings(players: Array, local_slot: int, mutators: String) -> void:
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	if settings == null:
		return
	settings.set("mode", str(setup["mode"]))
	settings.set("difficulty", str(setup["difficulty"]))
	settings.set("map", str(setup.get("map", "cour")))
	settings.set("seed", int(setup["seed"]))
	settings.set("mutators", mutators)
	settings.set("resume", {})
	for p: Dictionary in players:
		if int(p["slot"]) == local_slot:
			settings.set("hero", str(p["hero_id"]))
	settings.set("players", match_players(players, local_slot))
	settings.set("team_mode", "coop")


func _check_all_ready() -> void:
	if role != "host" or state != State.LOADING or _host_launched:
		return
	for slot: int in registry.call("guest_slots"):
		if not _ready_slots.has(slot):
			return
	_launch_host_arena()


func _launch_host_arena() -> void:
	_host_launched = true
	var players: Array = []
	for p: Dictionary in setup["players"]:
		if int(p["slot"]) == SlotRegistry.HOST_SLOT or _ready_slots.has(int(p["slot"])):
			players.append(p)
	setup["players"] = players
	_apply_settings(players, SlotRegistry.HOST_SLOT, "auto")
	Rng.begin_match(int(setup["seed"]))   # le relief de l'arène lit la graine à son chargement : le même que chez l'invité
	_expect_arena = true
	_load(arena_path(str(setup.get("map", ""))))


func _process(_delta: float) -> void:
	var frame_now := Time.get_ticks_msec()
	if _frame_last_ms > 0:
		_frame_max_ms = maxi(_frame_max_ms, frame_now - _frame_last_ms)
	_frame_last_ms = frame_now
	for p: MultiplayerPeer in _retiring:
		if p.get_connection_status() != MultiplayerPeer.CONNECTION_DISCONNECTED:
			p.poll()
	var now := Time.get_ticks_msec()
	_poll_loading(now)
	_poll_reconnect(now)
	if _upnp != null and bool(_upnp.call("poll")):
		nat_status = str(_upnp.get("status"))
		public_address = str(_upnp.get("public_address"))
		lobby_changed.emit()
	_tick_stats(now)
	if role == "host" and state == State.LOADING and not _host_launched:
		var kicked := false
		for slot: int in registry.call("guest_slots"):
			if not _ready_slots.has(slot) and now >= int(_ready_deadlines.get(slot, 0)):
				_kick(slot, "ready_timeout")   # invité muet (ni « prêt » ni signe de vie) : renvoyé au menu
				kicked = true
		if kicked:
			_check_all_ready()
	elif role == "host" and state == State.RUNNING and not _cold_slots.is_empty():
		for slot: int in _cold_slots.keys():
			if now >= int((_cold_slots[slot] as Dictionary)["deadline"]):
				_drop_cold(slot)
	elif role == "guest" and state == State.RUNNING and not is_reconnecting():
		_save_ticket(now)
	elif role == "guest" and state == State.JOINING and now >= _deadline_ms:
		failed.emit("connect_timeout")
		_drop_to_menu("connect_timeout")
	elif role == "guest" and state == State.LOADING and now >= _deadline_ms:
		_drop_to_menu("start_timeout")


func _ready_timeout_ms() -> int:
	return int(float(config.get("ready_timeout_s", 20.0)) * 1000.0)


## Renvoie l'invité de `slot` au menu (motif `code`) et libère son emplacement.
func _kick(slot: int, code: String) -> void:
	var pid := int(registry.call("peer_of", slot))
	if pid > 0 and multiplayer.get_peers().has(pid):
		_rpc_closed.rpc_id(pid, code)
	_cold_slots.erase(slot)
	_marks_sent.erase(slot)
	_forget_slot(slot)
	peer_left.emit(slot, code)
	if pid > 0:
		_disconnect_later(_peer, pid)


## Hôte : appelé par le directeur de vagues juste après `MatchServer.start` (arène de l'hôte chargée). Les invités
## reçoivent « go » avec la liste finale des emplacements.
func attach_match(server: Node) -> void:
	if role != "host" or state != State.LOADING or not _host_launched:
		return
	match_server = server
	if not server.is_connected("match_ended", _on_match_ended):
		server.connect("match_ended", _on_match_ended)
	_set_state(State.RUNNING)
	# Un invité parti pendant le chargement de l'arène de l'hôte a déjà son héros : il quitte la partie tout de suite
	# (sinon héros inerte compté dans N, relecture M5)
	var present: Array[int] = registry.call("guest_slots")
	var slots: Array = []
	var kept: Array = []
	for p: Dictionary in setup["players"]:
		var s := int(p["slot"])
		if s == SlotRegistry.HOST_SLOT or present.has(s):
			slots.append(s)
			kept.append(p)
		else:
			server.call("leave", s)
	setup["players"] = kept
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	if settings != null:
		settings.set("players", match_players(kept, SlotRegistry.HOST_SLOT))
	server.set_meta(&"online_match", true)   # écran de fin : « Rejouer » ramène à l'accueil (hud.gd > replay_target)
	_begin_multi()
	server.set("multi_profile", _profile())   # gains de méta de l'hôte appliqués à la fin, avant l'écran de fin (E27)
	var go := _go_info()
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
	if server.has_signal("offer_reserved") and not server.is_connected("offer_reserved", _on_offer_reserved):
		server.connect("offer_reserved", _on_offer_reserved)
	var director := _events_director()
	if director != null:
		director.connect("merchant_requested", func(slot: int) -> void: _send_shop(slot, true))
		director.connect("merchant_changed", func() -> void:
			if registry == null or role != "host":   # audit 2026-12-04 point 69 : session fermée, directeur encore vivant
				return
			for s: int in registry.call("guest_slots"):
				if not (director.call("stock_of", s) as Array).is_empty():
					_send_shop(s, false))
	_start_running_tools()
	match_running.emit()


## L'invité ne joue pas la cinématique de l'hôte. Son signal local attend que
## l'écran de chargement libère l'arène, sans retenir la simulation réseau.
func _queue_guest_arrival(hero: Node3D) -> void:
	if not is_instance_valid(hero):
		return
	var screen: Node = LoadingScreen.current
	if is_instance_valid(screen):
		screen.tree_exited.connect(_play_guest_arrival.bind(hero), CONNECT_ONE_SHOT)
	else:
		_play_guest_arrival(hero)


func _play_guest_arrival(hero: Node3D) -> void:
	if role == "guest" and state == State.RUNNING and not (_reconnecting or _awaiting_resume) \
			and is_instance_valid(hero) and hero == _local_hero and hero.is_inside_tree():
		Audio.play("hero_arrival", hero.global_position)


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
	_world.connect("resync_needed", _on_world_resync)
	_awaiting_image = false
	var mirror: Variant = _arena.get("events") if is_instance_valid(_arena) else null
	if mirror is Node and (mirror as Node).has_method("set_stock"):
		(mirror as Node).set("remote", self)   # achats au Marchand demandés à l'hôte
		(mirror as Node).set("my_slot", my_slot)
		_world.set("events_mirror", mirror)
	if is_instance_valid(server):
		server.set("remote", self)   # offres choisies ici, validées et appliquées par l'hôte (E16a)
	_guest_server = server
	_begin_multi()
	# Scènes répliquées chargées et montrées une fois AVANT « prêt » : pas de gel au premier ennemi d'un genre
	var world := _world
	await _world.call("prewarm")
	if world != _world or role != "guest" or state != State.LOADING:
		return   # parti ou renvoyé pendant le préchauffage
	_rpc_ready.rpc_id(1)


func _on_match_ended(outcome: int, result: String, reason: String) -> void:
	if role != "host":
		return
	if is_instance_valid(match_server):
		_send_world(int(match_server.get("tick")))   # derniers événements (morts du boss…) avant la fin
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		if multiplayer.get_peers().has(pid):
			var run: Dictionary = match_server.call("meta_run", slot) if is_instance_valid(match_server) \
				and match_server.has_method("meta_run") else {}
			_rpc_ended.rpc_id(pid, {"outcome": outcome, "result": result, "reason": reason, "run": run})
	if LOBBY_RESULTS.has(result):
		_back_to_lobby()   # « Rejouer ensemble » : même salon, mêmes joueurs (retour du test du 2026-11-22)
	else:
		leave()   # abandon de l'hôte : la session se ferme


# --- Boucle à tick fixe ---------------------------------------------------------------------------

func _physics_process(delta: float) -> void:
	if not _lag_queue.is_empty():
		_flush_lag(Time.get_ticks_msec())
	if state != State.RUNNING:
		return
	if role == "host":
		_host_tick()
	elif role == "guest" and _world != null:
		_world.call("process", delta, Time.get_ticks_msec())


func _host_tick() -> void:
	if not is_instance_valid(match_server):
		return
	var tick := int(match_server.get("tick"))
	for slot: int in _receivers:
		if bool(registry.call("is_absent", slot)) or _cold_slots.has(slot):
			match_server.call("submit_input", slot, InputFrame.make(0, Vector2.ZERO, 0.0, 0))   # coupé : immobile
			continue
		var rx: RefCounted = _receivers[slot]
		var hero: Node = match_server.call("hero_in_slot", slot)
		var predicted := hero != null and (config.get("prediction_heroes", []) as Array).has(str(hero.get("hero_id")))
		var step := host_inputs(rx, predicted, int(_holds.get(slot, 0)), config)
		for f: RefCounted in step["frames"]:
			match_server.call("submit_input", slot, f)
		_holds[slot] = int(step["held"])
		if hero != null:
			hero.set("net_hold", bool(step["hold"]))
			hero.set("net_extra_step", bool(step["extra"]))
		var d: Array = _depth.get(slot, [0, 0, 0])
		_depth[slot] = [int(d[0]) + int(rx.call("pending")), int(d[1]) + 1,
			int(d[2]) + (1 if (step["frames"] as Array).is_empty() else 0)]
	if bool(registry.call("awaiting_rejoin")):   # sinon rien à expirer (aucune liste créée à ce tick)
		for slot: int in registry.call("expire", tick):
			_receivers.erase(slot)
			match_server.call("leave", slot)   # délai de grâce dépassé : parti
			peer_left.emit(slot, "timeout")
		if not bool(registry.call("awaiting_rejoin")):
			(multiplayer as SceneMultiplayer).refuse_new_connections = true
	var period := TICKS_PER_SECOND / maxi(snapshot_hz, 1)
	if period > 0 and tick % period == 0:
		_send_world(tick)
		if _replicator != null:
			_send_marks()
	if tick % SLOT_STATE_EVERY == 0:
		_send_slot_states()
		if match_server.has_method("wave_run") and int(match_server.get("run_stats").get("wave")) > 1:
			_note_progress(match_server.call("wave_run", SlotRegistry.HOST_SLOT))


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


## Hôte : état de chaque invité (relances, portefeuille, forge) s'il a changé depuis le dernier envoi.
func _send_slot_states() -> void:
	if not match_server.has_method("remote_slot_state"):
		return
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		if pid <= 0 or not multiplayer.get_peers().has(pid):
			continue
		var st: Dictionary = match_server.call("remote_slot_state", slot)
		var director := _events_director()
		var hero: Node = match_server.call("hero_in_slot", slot)
		if director != null and hero != null:
			st["pacts"] = int(director.call("pacts_of", hero))   # coût du prochain pacte (invite de l'autel)
		if hero != null and hero.has_method("motion_stats"):
			st["motion"] = hero.call("motion_stats")   # vitesses de l'hôte pour le héros prédit de l'invité (E19)
		var delta := SlotDelta.diff(_slot_states.get(slot, {}), st)   # seules les clés changées (mesure 2026-12-06)
		if not delta.is_empty():
			_slot_states[slot] = st
			_rpc_slot.rpc_id(pid, delta)


## Hôte : accusé de prédiction (E19) à chaque invité : dernier tick de SES entrées appliqué, position, vitesse,
## étourdissement, sol, coup du combo, recharges du dash et de la compétence, blocage et préparation de l'ultime de son
## héros après ce tick, profondeur moyenne de son tampon d'entrées et ticks sans trame
## depuis l'accusé précédent (l'invité règle son avance avec, `Prediction.on_depth`).
func _send_acks() -> void:
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		var hero: Node = match_server.call("hero_in_slot", slot)
		if pid <= 0 or not multiplayer.get_peers().has(pid) or not (hero is CharacterBody3D) or not hero.has_method("net_lock_ticks"):
			continue
		var body := hero as CharacterBody3D
		var d: Array = _depth.get(slot, [0, 0, 0])
		_depth[slot] = [0, 0, 0]
		var flags := (Prediction.ACK_FLOOR if body.is_on_floor() else 0) | (Prediction.ACK_DEAD if bool(hero.get("_dead")) else 0) \
			| (Prediction.ACK_CONNECTED if bool(hero.get("_dash_strike_connected")) else 0)
		_rpc_ack.rpc_id(pid, Prediction.encode_ack(int(hero.get("net_input_tick")), body.global_position, body.velocity,
			int(hero.get("_stagger_ticks")), flags, float(d[0]) / maxf(float(d[1]), 1.0), int(d[2]), int(hero.get("_combo_step")),
			int(hero.get("_dash_cd_ticks")), int(hero.get("_skill_cd_ticks")), int(hero.call("net_lock_ticks")),
			int(hero.get("_ult_windup_ticks"))))


## Invité, au départ de la partie : le héros local passe en prédiction s'il est listé dans net.json >
## prediction_heroes (E19 ; les autres restent placés par l'hôte, comme en J1).
func _enable_prediction() -> void:
	if not is_instance_valid(_local_hero) or not _local_hero.has_method("enable_prediction"):
		return
	var listed: Variant = config.get("prediction_heroes", [])
	if not (listed is Array and (listed as Array).has(str(_local_hero.get("hero_id")))):
		return
	_local_hero.call("enable_prediction", config)
	if _bot_input != null:
		_local_hero.set("frame_source", Callable(_bot_input, "next_frame"))
	if _world != null:
		_world.set("predicted_slot", int(_local_hero.get("slot")))


## Stats de mouvement reçues de l'hôte, gardées seulement si ce sont des nombres finis et des noms connus.
static func _motion_from(raw: Dictionary) -> Dictionary:
	var out := {}
	for key: Variant in raw:
		var v: Variant = raw[key]
		if key is String and (v is float or v is int) and is_finite(float(v)) and \
				Prediction.MOTION_STATS.has(key):
			out[key] = clampf(float(v), 0.0, 10.0)
	return out


## Latence simulée : vrai si le message (`deliver`, déjà lié à ses arguments) est retenu ou jeté au lieu d'être livré
## tout de suite. `unreliable` : il peut être perdu (part `sim_loss`).
func _lagged(deliver: Callable, unreliable: bool) -> bool:
	if sim_lag_ms <= 0 and sim_loss <= 0.0:
		return false
	if unreliable and sim_loss > 0.0:
		if _loss == null:
			_loss = LossModel.new(sim_loss, sim_burst, sim_burst_min, sim_burst_max, 2211)
		if bool(_loss.call("next_lost")):
			return true   # perdu
	if sim_lag_ms <= 0:
		return false
	_lag_queue.append([Time.get_ticks_msec() + sim_lag_ms / 2, deliver])
	return true


## Livre, dans l'ordre d'arrivée, les messages retenus dont l'heure est venue.
func _flush_lag(now_ms: int) -> void:
	while not _lag_queue.is_empty() and int(_lag_queue[0][0]) <= now_ms:
		var entry: Array = _lag_queue.pop_front()
		(entry[1] as Callable).call()


## Hôte : lot d'événements puis instantané du tick `tick`, à tous les invités.
func _send_world(tick: int) -> void:
	if _replicator == null:
		return
	var b: Dictionary = _replicator.call("build", tick)
	var peers := not multiplayer.get_peers().is_empty()
	# Un lot part aussi, même vide, au tick d'une empreinte : l'invité la compare à l'état de CE tick
	if peers and (not (b["events"] as Array).is_empty() or not (b["hits"] as PackedByteArray).is_empty() or int(b["hash"]) >= 0):
		_rpc_events.rpc(tick, b["hits"], b["events"])
		# Mesure estimée (pas de seconde sérialisation par envoi) : ~EVENT_BYTES_EST octets par événement, plus les coups
		_stat_acc["event_bytes"] = int(_stat_acc["event_bytes"]) + (b["events"] as Array).size() * EVENT_BYTES_EST \
			+ (b["hits"] as PackedByteArray).size()
	if peers:
		_rpc_snapshot.rpc(b["snapshot"])
		_send_acks()
	_stat_acc["snap_bytes"] = int(_stat_acc["snap_bytes"]) + (b["snapshot"] as PackedByteArray).size()
	_stat_acc["snaps"] = int(_stat_acc["snaps"]) + 1
	_stat_acc["entities"] = int(b["count"])
	hero_state_sent.emit(tick, b["heroes"])   # états calculés une fois par HostReplicator.build
	if int(b["hash"]) >= 0:
		_stat_acc["hash"] = int(b["hash"])


## Trame du héros local (signal `replica_frame`, une par tick) : envoyée à l'hôte (celle du bot si `bot`).
func _on_local_frame(frame: RefCounted) -> void:
	if role != "guest" or state != State.RUNNING or _sender == null or _reconnecting or _awaiting_resume:
		return
	# Héros prédit (E19) : la trame reçue est celle qu'il vient de simuler (celle du bot si `bot`), envoyée telle quelle
	var predicted := is_instance_valid(_local_hero) and bool(_local_hero.get("predicted"))
	var f: RefCounted = _bot_input.call("next_frame") if _bot_input != null and not predicted else frame
	_rpc_input.rpc_id(1, _sender.call("push", f))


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

@rpc("authority", "call_remote", "reliable")
func _rpc_lobby(info: Dictionary) -> void:
	if role != "guest" or not (info.get("players") is Array):
		return
	var max_players := int(config.get("max_players", 4))
	var next := {}
	for p: Variant in info["players"]:
		if not (p is Dictionary and (p as Dictionary).get("slot") is int and (p as Dictionary).get("hero_id") is String):
			continue
		var slot := int(p["slot"])
		if slot >= 1 and slot <= max_players and Roster.IDS.has(str(p["hero_id"])) and next.size() < max_players:
			next[slot] = {"hero_id": str(p["hero_id"])}
	lobby = next
	var ready := {}
	if info.get("ready") is Array:
		for slot: Variant in info["ready"]:
			if slot is int and next.has(slot):
				ready[slot] = true
	lobby_ready = ready
	var mode: Variant = info.get("mode")
	var difficulty: Variant = info.get("difficulty")
	var map: Variant = info.get("map")
	if mode is String and LaunchModel.MODES.has(mode) and difficulty is String \
			and DifficultyRules.ids(GameData.get_domain("arena_waves")).has(difficulty) \
			and map is String and online_maps(GameData.get_domain("arena_maps")).has(map):
		lobby_options = {"mode": mode, "difficulty": difficulty, "map": map}
	lobby_changed.emit()


## Invité → hôte (salon, E23) : héros choisi et « prêt ». Héros inconnu ou hors salon : ignoré.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_lobby_choice(hero_id: String, ready: bool) -> void:
	var slot := _verified_slot("reliable")
	if slot < 1 or state != State.HOSTING or not lobby.has(slot) or not Roster.IDS.has(hero_id):
		return
	lobby[slot] = {"hero_id": hero_id}
	lobby_ready[slot] = ready
	_broadcast_lobby()


@rpc("authority", "call_remote", "reliable")
func _rpc_setup(data: Dictionary) -> void:
	if role != "guest" or state != State.LOBBY:
		return
	var parsed := parse_setup(data, my_slot, int(config.get("max_players", 4)), GameData.get_domain("arena_maps"))
	if parsed.is_empty():
		_drop_to_menu("bad_setup")
		return
	setup = parsed
	_post_match = false
	transport.call("configure_connection", _peer, 1, config, true)   # l'hôte et ce poste vont se figer en chargeant
	_apply_settings(parsed["players"], my_slot, "off")   # l'invité ne tire pas de mutateurs (flux de l'hôte)
	Rng.begin_match(int(parsed["seed"]))   # graine seulement : aucun flux de gameplay n'est tiré ici (ADR-0007)
	_set_state(State.LOADING)
	# Plafond de l'hôte (2 × ready_timeout_s) + le chargement de sa propre arène (1 × ready_timeout_s) : au-delà, « go »
	# ne viendra plus
	_deadline_ms = Time.get_ticks_msec() + 3 * _ready_timeout_ms()
	_expect_arena = true
	_load(arena_path(str(parsed["map"])))


@rpc("any_peer", "call_remote", "reliable")
func _rpc_ready() -> void:
	var slot := _verified_slot("reliable")
	if slot > 0 and state == State.RUNNING and _cold_slots.has(slot) \
			and int((_cold_slots[slot] as Dictionary)["pid"]) == multiplayer.get_remote_sender_id():
		_finish_cold_resume(slot)   # revenu après un redémarrage de son jeu : arène rechargée
		return
	if slot < 1 or state != State.LOADING:
		return
	_ready_slots[slot] = true
	_check_all_ready()


## Signe de vie d'un invité qui charge encore l'arène : son délai « prêt » repart de zéro, sans dépasser le plafond
## absolu du démarrage (2 × ready_timeout_s depuis le lancement : relecture sécurité SEC-004).
@rpc("any_peer", "call_remote", "reliable")
func _rpc_loading() -> void:
	var slot := _verified_slot("reliable")
	if slot < 1 or state != State.LOADING or _ready_slots.has(slot) or not _ready_deadlines.has(slot):
		return
	_ready_deadlines[slot] = mini(Time.get_ticks_msec() + _ready_timeout_ms(), _ready_hard_deadline_ms)


@rpc("authority", "call_remote", "reliable")
func _rpc_go(info: Dictionary) -> void:
	if role != "guest" or state != State.LOADING:
		return
	var slots: Array = info.get("slots", []) if info.get("slots") is Array else []
	for h: Variant in _heroes.duplicate():
		if is_instance_valid(h) and not slots.has(int((h as Node).get("slot"))):
			_heroes.erase(h)   # invité renvoyé avant le départ : son héros n'est pas dans la partie
	if _world != null:
		_world.call("keep_heroes", slots)
	transport.call("configure_connection", _peer, 1, config, false)   # partie lancée : délais normaux
	if info.get("mutators") is Array and is_instance_valid(_guest_server) and _guest_server.has_method("adopt_mutators"):
		var ids: Array = []
		for id: Variant in info["mutators"]:
			if id is String:
				ids.append(id)
		_guest_server.call("adopt_mutators", ids)   # tirés par l'hôte : bandeau, Nuit Néon, fiche du héros
	if info.get("resume") is bool and bool(info["resume"]) and _cold_rejoin:
		# Retour après un redémarrage : objets, PV et jauge du héros repris de l'hôte, puis image complète. L'attente de
		# l'image a son échéance (sinon `_poll_reconnect` abandonnerait à la première image : échéance nulle).
		_resume_profile()
		_awaiting_resume = true
		_reconnect_deadline_ms = Time.get_ticks_msec() + 2 * _ready_timeout_ms()
		if info.get("hero") is Dictionary and is_instance_valid(_local_hero) and _local_hero.has_method("load_state"):
			_local_hero.call("load_state", _hero_state_from(info["hero"]))
	_set_state(State.RUNNING)
	_enable_prediction()
	if not _pending_snapshot.is_empty():
		_rpc_snapshot_now(_pending_snapshot)
		_pending_snapshot = PackedByteArray()
	_start_running_tools()
	if info.get("resume", false) != true and not _cold_rejoin and slots.has(my_slot):
		_queue_guest_arrival(_local_hero)
	match_running.emit()


@rpc("any_peer", "call_remote", "unreliable_ordered", 2)   # canal 2 = InputChannel.CHANNEL
func _rpc_input(packet: PackedByteArray) -> void:
	var slot := _verified_slot("input")
	if slot < 1 or state != State.RUNNING or not _receivers.has(slot):
		return   # hors partie, aucune trame n'est consommée : rien n'est gardé (relecture SEC-002)
	if _lagged(_receive_input.bind(slot, packet), true):
		return
	_receive_input(slot, packet)


func _receive_input(slot: int, packet: PackedByteArray) -> void:
	if state == State.RUNNING and _receivers.has(slot):
		var tick := int(match_server.get("tick")) if is_instance_valid(match_server) else -1
		(_receivers[slot] as RefCounted).call("receive", packet, tick)   # trames trop en avance rejetées (audit point 11)


@rpc("authority", "call_remote", "unreliable_ordered", 1)   # canal 1 = instantanés
func _rpc_snapshot(packet: PackedByteArray) -> void:
	if role != "guest" or packet.size() > 1200:
		return
	if _lagged(_rpc_snapshot_now.bind(packet), true):
		return
	_rpc_snapshot_now(packet)


func _rpc_snapshot_now(packet: PackedByteArray) -> void:
	if role != "guest":
		return
	_stat_acc["snap_bytes"] = int(_stat_acc["snap_bytes"]) + packet.size()
	_stat_acc["snaps"] = int(_stat_acc["snaps"]) + 1
	if state != State.RUNNING or _world == null:
		_pending_snapshot = packet
		return
	if bool(_world.call("on_snapshot", packet, Time.get_ticks_msec())):
		var snap: Dictionary = _world.get("last_snapshot")   # décodé une fois, par le monde
		hero_state_applied.emit(int(snap["tick"]), snap["heroes"])


@rpc("authority", "call_remote", "reliable")
func _rpc_events(tick: int, hits: PackedByteArray, events: Array) -> void:
	if _lagged(_rpc_events_now.bind(tick, hits, events), false):
		return
	_rpc_events_now(tick, hits, events)


func _rpc_events_now(tick: int, hits: PackedByteArray, events: Array) -> void:
	if role != "guest" or _world == null or state != State.RUNNING:
		return
	_stat_acc["event_bytes"] = int(_stat_acc["event_bytes"]) + hits.size()
	_world.call("on_events", tick, hits, events)


## Invité (audit point 51) : ses PV d'entités diffèrent de ceux de l'hôte `hash_resync_after` fois de suite ; il
## demande une image complète (une par série de `hash_resync_after` écarts : une demande perdue ou refusée est refaite
## à la série suivante ; aucune pendant une reconnexion, dont la reprise en apporte une).
func _on_world_resync() -> void:
	if role != "guest" or state != State.RUNNING or _awaiting_resume or _reconnecting:
		return
	_awaiting_image = true
	_rpc_request_image.rpc_id(1)


## Hôte (audit point 51) : un invité demande une image complète des entités. Accordée au plus une fois toutes les
## `image_request_cooldown_s` par emplacement (au-delà : ignorée et comptée) ; l'hôte reste seul juge de l'état.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_request_image() -> void:
	var slot := _verified_slot("reliable")
	if slot < 1 or state != State.RUNNING or _replicator == null or _cold_slots.has(slot):
		return
	var now := Time.get_ticks_msec()
	var cooldown_ms := int(float(config.get("image_request_cooldown_s", 5.0)) * 1000.0)
	if _image_sent_ms.has(slot) and now - int(_image_sent_ms[slot]) < cooldown_ms:
		counters["images_refused"] = int(counters.get("images_refused", 0)) + 1
		return
	_image_sent_ms[slot] = now
	var tick := int(match_server.get("tick")) if is_instance_valid(match_server) else 0
	counters["images_sent"] = int(counters.get("images_sent", 0)) + 1
	_rpc_image.rpc_id(multiplayer.get_remote_sender_id(), {"tick": tick, "image": _replicator.call("full_image", tick)})


## Hôte → invité (audit point 51) : image complète demandée ; même canal fiable que les lots d'événements, donc
## appliquée dans l'ordre (retard simulé compris).
@rpc("authority", "call_remote", "reliable")
func _rpc_image(info: Dictionary) -> void:
	if _lagged(_rpc_image_now.bind(info), false):
		return
	_rpc_image_now(info)


func _rpc_image_now(info: Dictionary) -> void:
	if role != "guest" or state != State.RUNNING or _world == null or not _awaiting_image or _awaiting_resume \
			or not (info.get("tick") is int and info.get("image") is Array):
		return
	_awaiting_image = false
	_world.call("apply_image", int(info["tick"]), info["image"])


## Hôte → invité : accusé de prédiction (E19, `Prediction.encode_ack`) de SON héros, envoyé avec chaque instantané.
@rpc("authority", "call_remote", "unreliable_ordered", 1)   # canal 1 = instantanés
func _rpc_ack(packet: PackedByteArray) -> void:
	if role != "guest" or packet.size() != Prediction.ACK_BYTES:
		return
	if _lagged(_rpc_ack_now.bind(packet), true):
		return
	_rpc_ack_now(packet)


func _rpc_ack_now(packet: PackedByteArray) -> void:
	if role != "guest" or state != State.RUNNING:
		return
	var ack := Prediction.decode_ack(packet)
	if ack.is_empty():
		counters["bad_state"] = int(counters["bad_state"]) + 1
		return
	if is_instance_valid(_local_hero) and bool(_local_hero.get("predicted")):
		_local_hero.call("queue_net_ack", ack)


## Hôte → invité : une offre tirée pour CET invité (montée de niveau, boss, Faille, Autel) ; elle entre dans sa réserve.
@rpc("authority", "call_remote", "reliable")
func _rpc_offer(info: Dictionary) -> void:
	if role != "guest" or _world == null or not (info.get("id") is int and info.get("items") is Array
			and info.get("boss") is bool and info.get("level") is int):
		return
	for item: Variant in info["items"]:
		if not (item is Dictionary and (item as Dictionary).get("id") is String):
			return
	var server: Node = (_world as RefCounted).get("server")
	if not is_instance_valid(server):
		return
	var offers: RefCounted = server.get("offers")
	var known := bool(offers.call("has_offer", int(info["id"])))   # renvoyée après une reconnexion (E26) : déjà en file
	offers.call("adopt", int(info["id"]), my_slot, info["items"], bool(info.get("boss", false)), int(info.get("level", 0)))
	if not known:
		server.emit_signal("offer_reserved", my_slot, int(info["id"]))


## Hôte → invité : niveau et XP de son héros (barre d'XP).
@rpc("authority", "call_remote", "reliable")
func _rpc_slot(info: Dictionary) -> void:
	if role == "guest" and _world != null:
		_world.call("apply_slot_state", my_slot, info)
		if info.get("run") is Dictionary:
			_note_progress(info["run"])   # gains de méta de ce joueur, notés à chaque fin de vague (E27)
		if info.get("motion") is Dictionary and is_instance_valid(_local_hero) and bool(_local_hero.get("predicted")):
			_local_hero.set("net_motion_stats", _motion_from(info["motion"]))
		var mirror: Variant = _world.get("events_mirror")
		if info.get("pacts") is int and mirror is Node:
			((mirror as Node).get("pacts") as Dictionary)[my_slot] = int(info["pacts"])   # coût du prochain pacte


## Hôte → invité Fantassin : changements de SES marques de Rouille (`MarkMirror`), recopiés sur ses répliques.
@rpc("authority", "call_remote", "reliable")
func _rpc_marks(packet: PackedInt32Array) -> void:
	if role != "guest" or state != State.RUNNING or _world == null:
		return
	var entries := MarkMirror.decode(packet)
	if entries.is_empty():
		counters["bad_state"] = int(counters["bad_state"]) + (0 if packet.is_empty() else 1)
		return
	var duration := 4.0
	var data: Variant = _local_hero.get("hero") if is_instance_valid(_local_hero) else null
	if data is Dictionary and (data as Dictionary).get("passive") is Dictionary:
		duration = float(((data as Dictionary)["passive"] as Dictionary).get("mark_duration", 4.0))
	_world.call("show_marks", entries, my_slot, duration)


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
@rpc("authority", "call_remote", "reliable")
func _rpc_shop(info: Dictionary) -> void:
	if role != "guest" or _world == null or not (info.get("stock") is Array and info.get("open") is bool):
		return
	for entry: Variant in info["stock"]:
		if not (entry is Dictionary and (entry as Dictionary).get("item") is Dictionary and (entry as Dictionary).get("price") is int):
			return
	var mirror: Variant = _world.get("events_mirror")
	if mirror is Node:
		(mirror as Node).call("set_stock", info["stock"], bool(info["open"]))


## Hôte → invité : réponse à son achat au Marchand.
@rpc("authority", "call_remote", "reliable")
func _rpc_shop_answer(info: Dictionary) -> void:
	var mirror: Variant = _world.get("events_mirror") if role == "guest" and _world != null else null
	if mirror is Node and info.get("ok") is bool and info.get("reason") is String:
		(mirror as Node).call("answer_buy", bool(info["ok"]), str(info["reason"]))


## Invité → hôte : demande d'un joueur (« offer_choice » : {id, index}). L'emplacement vient de l'expéditeur.
@rpc("any_peer", "call_remote", "reliable")
func _rpc_request(kind: String, args: Dictionary) -> void:
	var slot := _verified_slot("reliable")
	if slot < 1 or state != State.RUNNING or not is_instance_valid(match_server):
		return
	if kind == "reroll" and args.get("id") is int:
		var id := int(args["id"])
		var rolled: Dictionary = match_server.call("request_reroll", slot, id)
		if bool(rolled.get("ok", false)):
			_on_offer_reserved(slot, id)   # nouvelles cartes : l'offre repart chez l'invité AVANT la réponse
		_slot_states.erase(slot)   # relances restantes renvoyées au prochain envoi
		_answer(slot, id, "reroll", bool(rolled.get("ok", false)), str(rolled.get("reason", "")), -1)
	elif kind == "signal":
		_guest_signal(slot, args)
	elif kind == "merchant_buy" and args.get("index") is int and args.get("item") is String:
		_guest_buy(slot, int(args["index"]), str(args["item"]))
	elif (kind == "offer_shown" or kind == "forge_shown") and args.get("on") is bool:
		# Offre ou forge ouverte chez l'invité : la pause entre les vagues l'attend (MatchServer.break_busy_slots)
		match_server.call("set_offer_open" if kind == "offer_shown" else "set_forge_open", slot, bool(args["on"]))
	elif kind == "forge_buy" and args.get("action") is String and (args["action"] as String).length() <= 64:
		match_server.call("buy_at_forge", str(args["action"]), slot)   # validé et payé pour CET emplacement
		_slot_states.erase(slot)
	elif kind == "offer_choice" and args.get("id") is int and args.get("index") is int and args.get("item") is String:
		var id := int(args["id"])
		var index := int(args["index"])
		var info: Dictionary = match_server.call("offer_info", id)
		var items: Array = info.get("items", [])
		var answer := {"ok": false, "reason": "unknown_offer"}
		# Audit 2026-12-04 point 68 : l'offre doit être celle de CET emplacement, encore ouverte, avant tout « stale »
		# (sinon l'offre d'un autre joueur partirait chez cet invité)
		var ledger: Variant = match_server.get("offers")
		var owner_refusal := str(ledger.call("refusal", slot, id)) if ledger is RefCounted else ""
		if owner_refusal != "":
			answer["reason"] = owner_refusal
		elif not items.is_empty() and (index < 0 or index >= items.size()
				or str((items[index] as Dictionary).get("id", "")) != str(args["item"])):
			answer["reason"] = "stale"   # la carte vue par l'invité n'est plus celle de l'hôte (relance, carte refaite)
		elif not items.is_empty():
			answer = match_server.call("request_offer_choice", slot, id, index)
		var reason := str(answer.get("reason", ""))
		if not bool(answer.get("ok", false)):
			counters["refused_requests"] = int(counters.get("refused_requests", 0)) + 1
			if reason == "maxed":
				match_server.call("refresh_offer", slot, id)
			if reason in ["maxed", "stale"]:
				_on_offer_reserved(slot, id)   # cartes de l'hôte renvoyées avant la réponse
		_answer(slot, id, "choice", bool(answer.get("ok", false)), reason, index)


## Hôte : achat au Marchand demandé par l'invité de `slot` (son héros, son étal, son portefeuille ; carte vérifiée).
func _guest_buy(slot: int, index: int, item_id: String) -> void:
	var director := _events_director()
	var pid := int(registry.call("peer_of", slot))
	if director == null or pid <= 0 or not multiplayer.get_peers().has(pid):
		return
	var stock: Array = director.call("stock_of", slot)
	var answer := {"ok": false, "reason": tr("Objet introuvable")}
	if index >= 0 and index < stock.size() and str(((stock[index] as Dictionary).get("item", {}) as Dictionary).get("id", "")) == item_id:
		answer = director.call("request_buy", match_server.call("hero_in_slot", slot), index)
	_rpc_shop_answer.rpc_id(pid, {"ok": bool(answer.get("ok", false)), "reason": str(answer.get("reason", ""))})
	_slot_states.erase(slot)   # portefeuille renvoyé au prochain envoi


func _events_director() -> Node:
	var wm := match_server.get_parent().get_node_or_null("WaveManager") if is_instance_valid(match_server) else null
	var d: Variant = wm.get("events") if wm != null else null
	return d as Node if d is Node and (d as Node).has_method("stock_of") else null


## Hôte : l'étal d'un invité s'ouvre (`open`) ou change ; il lui est envoyé.
func _send_shop(slot: int, open: bool) -> void:
	var director := _events_director()
	var pid := int(registry.call("peer_of", slot)) if registry != null else 0
	if director == null or slot == SlotRegistry.HOST_SLOT or pid <= 0 or not multiplayer.get_peers().has(pid):
		return
	_rpc_shop.rpc_id(pid, {"stock": director.call("stock_of", slot), "open": open})


## Hôte → invité de `slot` : réponse à sa demande sur l'offre `id` (« choice » ou « reroll »).
func _answer(slot: int, id: int, kind: String, ok: bool, reason: String, index: int) -> void:
	var pid := int(registry.call("peer_of", slot))
	if pid > 0 and multiplayer.get_peers().has(pid):
		_rpc_offer_answer.rpc_id(pid, {"id": id, "kind": kind, "ok": ok, "reason": reason, "index": index})


## Hôte → invité : réponse à une demande d'offre de CE joueur (son écran d'offre termine ou rouvre le choix).
@rpc("authority", "call_remote", "reliable")
func _rpc_offer_answer(info: Dictionary) -> void:
	if role != "guest" or _world == null or not (info.get("id") is int and info.get("kind") is String
			and info.get("ok") is bool and info.get("reason") is String and info.get("index") is int):
		return
	var server: Node = (_world as RefCounted).get("server")
	if is_instance_valid(server) and server.has_method("apply_remote_answer"):
		server.call("apply_remote_answer", my_slot, int(info["id"]), str(info["kind"]), bool(info["ok"]),
			str(info["reason"]), int(info["index"]))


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
		_forget_slot(slot)
		_check_all_ready()
	peer_left.emit(slot, "left")


@rpc("authority", "call_remote", "reliable")
func _rpc_closed(code: String) -> void:
	if role != "guest":
		return
	if code == "host_left":
		_host_left()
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
		_resume_profile()   # fin pendant le rechargement après un redémarrage : comptée avec le résultat de l'hôte
	if _world == null or not (info.get("outcome") is int and info.get("result") is String):
		if cold and info.get("result") is String:
			var r := str(info["result"])
			_record_guest("lost" if r == "abandoned" else r, info.get("run") if info.get("run") is Dictionary else {})
		_drop_to_menu("match_over", [str(info.get("result", ""))])
		return
	# Gains de méta de ce joueur AVANT l'écran de fin (il les affiche). L'hôte qui abandonne n'est pas un abandon de
	# l'invité : ses gains sont gardés (défaite), plan multijoueur E27, Q7 A.
	var result := str(info["result"])
	_record_guest("lost" if result == "abandoned" else result, info.get("run") if info.get("run") is Dictionary else {})
	_world.call("end", int(info["outcome"]), result, str(info.get("reason", "")))
	notice = {}
	_expect_arena = false   # l'écran de fin reste, sans changer de scène
	if LOBBY_RESULTS.has(result) and state == State.RUNNING and not cold:
		_back_to_lobby()
	else:
		leave()   # abandon de l'hôte, ou fin pendant le rechargement après un redémarrage : la session se ferme


## Invité : demande d'un joueur de ce poste à l'hôte (MatchServer.remote > send_request).
## Signal de coop (`hud_signals.gd`) posé ici par le joueur de `slot` : un invité le demande à l'hôte, l'hôte le
## renvoie à tous les invités. `ref` : référence réseau de l'ennemi ou de l'objet marqué (`ref_of_node`), 0 sinon.
func send_signal(slot: int, kind: String, pos: Vector3, ref: int) -> void:
	if role == "guest":
		send_request("signal", {"kind": kind, "pos": pos, "ref": ref})
	elif role == "host" and state == State.RUNNING:
		_broadcast_signal(slot, kind, pos, ref)


## Hôte : signal demandé par l'invité de `slot`, filtré (`TeamSignalRules.sanitize`, un toutes les `cooldown_s`),
## montré ici puis renvoyé aux autres invités.
func _guest_signal(slot: int, args: Dictionary) -> void:
	var cfg: Dictionary = GameData.get_domain("hud").get("team_signal", {})
	var sig := TeamSignalRules.sanitize(args, float(cfg.get("bound_m", 300.0)))
	if sig.is_empty() or not TeamSignalRules.allow(_signal_ms, slot, Time.get_ticks_msec(), cfg):
		counters["refused_requests"] = int(counters.get("refused_requests", 0)) + 1
		return
	var hud := _signals_hud()
	if hud != null:
		hud.call("receive", slot, str(sig["kind"]), sig["pos"], int(sig["ref"]))
	_broadcast_signal(slot, str(sig["kind"]), sig["pos"], int(sig["ref"]))


## Hôte → chaque invité sauf celui de `slot` (il l'a déjà affiché) : un signal de coop.
func _broadcast_signal(slot: int, kind: String, pos: Vector3, ref: int) -> void:
	for s: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", s))
		if s != slot and pid > 0 and multiplayer.get_peers().has(pid):
			_rpc_signal.rpc_id(pid, {"slot": slot, "kind": kind, "pos": pos, "ref": ref})


## Hôte → invité : signal de coop d'un autre joueur, affiché par `hud_signals.gd`.
@rpc("authority", "call_remote", "reliable")
func _rpc_signal(info: Dictionary) -> void:
	if role != "guest" or state != State.RUNNING or not (info.get("slot") is int):
		return
	var cfg: Dictionary = GameData.get_domain("hud").get("team_signal", {})
	var sig := TeamSignalRules.sanitize(info, float(cfg.get("bound_m", 300.0)))
	var hud := _signals_hud()
	if sig.is_empty() or hud == null:
		return
	hud.call("receive", int(info["slot"]), str(sig["kind"]), sig["pos"], int(sig["ref"]))


func _signals_hud() -> Node:
	if is_instance_valid(signals_hud):
		return signals_hud
	return get_tree().get_first_node_in_group(&"team_signals")


## Référence réseau d'un ennemi ou d'un objet de l'arène (0 : aucun, hors ligne, ou non répliqué).
func ref_of_node(n: Variant) -> int:
	if n == null or not is_instance_valid(n) or not (n is Node):
		return 0
	if role == "host" and _replicator != null:
		return int(_replicator.call("ref_of", n))
	if role == "guest":
		return int((n as Node).get_meta(&"net_ref", 0))
	return 0


## Nœud de l'arène désigné par une référence réseau d'entité (`ref_of_node`), ou null.
func node_of_ref(ref: int) -> Node:
	if ref <= 0:
		return null
	if role == "host" and _replicator != null:
		return _replicator.call("node_of", ref) as Node
	if role == "guest" and _world != null:
		return _world.call("entity", ref) as Node
	return null


func send_request(kind: String, args: Dictionary) -> void:
	if role == "guest" and state == State.RUNNING and multiplayer.get_peers().has(1):
		_rpc_request.rpc_id(1, kind, args)


## Hôte : une offre vient d'entrer dans la réserve de `slot` ; si c'est un invité, elle lui est envoyée.
func _on_offer_reserved(slot: int, offer_id: int) -> void:
	if role != "host" or slot == SlotRegistry.HOST_SLOT or not is_instance_valid(match_server):
		return
	var pid := int(registry.call("peer_of", slot))
	if pid <= 0 or not multiplayer.get_peers().has(pid):
		return
	var info: Dictionary = match_server.call("offer_info", offer_id)
	if info.is_empty():
		return
	_rpc_offer.rpc_id(pid, {"id": offer_id, "items": info["items"], "boss": str(info.get("kind", "")) == "boss",
		"level": int(info.get("level", 0))})


# --- Journal et F3 (E17) --------------------------------------------------------------------------

## Partie lancée : écran F3 et journal `user://logs/net_<rôle>_<date>.log` (une ligne par seconde).
func _start_running_tools() -> void:
	_stat_ms = Time.get_ticks_msec()
	_frame_max_ms = 0   # la plus longue image se mesure en partie (pas pendant le chargement ni le préchauffage)
	_frame_last_ms = 0
	_overlay = NetDebugOverlay.new()
	_overlay.set("session", self)
	get_tree().root.add_child.call_deferred(_overlay)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://logs"))
	var stamp := Time.get_datetime_string_from_system().replace(":", "-")
	_log = FileAccess.open("user://logs/net_%s_%s.log" % [role, stamp], FileAccess.WRITE)


## Mesures de la seconde écoulée (appelé par _process en partie).
func _tick_stats(now: int) -> void:
	if state != State.RUNNING or now - _stat_ms < 1000:
		return
	var secs := float(now - _stat_ms) / 1000.0
	_stat_ms = now
	var traffic: Dictionary = transport.call("traffic", _peer) if transport.has_method("traffic") else {}
	var peers := multiplayer.get_peers()
	var link: Dictionary = transport.call("stats", _peer, peers)
	var rtt := 0
	var loss := 0.0
	for id: int in link:
		rtt = maxi(rtt, int((link[id] as Dictionary).get("rtt_ms", 0)))
		loss = maxf(loss, float((link[id] as Dictionary).get("packet_loss", 0.0)))
	var snaps := maxi(int(_stat_acc["snaps"]), 1)
	net_stats = {"role": role, "down_Bps": roundi(float(traffic.get("in", 0)) / secs),
		"up_Bps": roundi(float(traffic.get("out", 0)) / secs), "rtt_ms": rtt, "loss": loss,
		"snap_bytes": int(_stat_acc["snap_bytes"]) / snaps, "snaps_per_s": roundi(float(_stat_acc["snaps"]) / secs),
		"event_Bps": roundi(float(_stat_acc["event_bytes"]) / secs), "peers": peers.size()}
	net_stats["frame_max_ms"] = _frame_max_ms   # plus longue image de la seconde (gel d'un PC lent)
	if _loss != null:   # perte simulée (harnais) : messages reçus jetés, rafales ouvertes
		net_stats["sim_lost"] = int(_loss.get("lost"))
		net_stats["sim_bursts"] = int(_loss.get("bursts"))
	_frame_max_ms = 0
	if role == "host":
		var rate := send_rate(snapshot_hz, loss, rtt, _link_bad_s, _link_good_s, config)
		_link_bad_s = int(rate["bad_s"])
		_link_good_s = int(rate["good_s"])
		snapshot_hz = int(rate["hz"])
		net_stats["snapshot_hz"] = snapshot_hz
	if role == "host" and _replicator != null:
		net_stats["decor_outside"] = int(_replicator.get("decor_outside"))
		net_stats["kills"] = int(match_server.get("kills")) if is_instance_valid(match_server) else 0
		net_stats["skipped_decor"] = int(_replicator.get("skipped_decor"))
		net_stats["entities"] = int(_stat_acc.get("entities", 0))
		net_stats["tracked"] = int(_replicator.call("tracked"))
		net_stats["dropped_hits"] = int(_replicator.get("dropped_hits"))
		var merged := 0
		var dupes := 0
		var ahead := 0
		var denied := 0
		for slot: int in _receivers:
			merged += int((_receivers[slot] as RefCounted).get("merged"))
			dupes += int((_receivers[slot] as RefCounted).get("duplicates"))
			ahead += int((_receivers[slot] as RefCounted).get("ahead"))
			denied += int((_receivers[slot] as RefCounted).get("budget_denied"))
		net_stats["in_merged"] = merged   # trames d'invités fusionnées (tampon plein) : appuis décalés d'un tick
		net_stats["in_dupes"] = dupes
		net_stats["in_ahead"] = ahead   # trames trop en avance du tick de l'hôte, rejetées (audit point 11)
		net_stats["in_budget_denied"] = denied   # pas de rattrapage refusés : budget de pas épuisé (audit point 11)
	elif _world != null:
		var wc: Dictionary = _world.get("counters")
		net_stats["entities"] = int(_world.call("replica_count"))
		for k in ["hash_ok", "hash_diff", "hash_skipped", "old", "bad", "bad_events", "replicas_max", "decor"]:
			net_stats[k] = int(wc.get(k, 0))
		net_stats["prewarm_ms"] = int(_world.get("prewarm_ms"))
		if is_instance_valid(_local_hero) and bool(_local_hero.get("predicted")):
			var pred: RefCounted = _local_hero.get("prediction")
			var pc: Dictionary = pred.get("counters")
			net_stats["pred"] = {"acks": int(pc["acks"]), "replays": int(pc["replays"]), "smooth": int(pc["smooth"]),
				"snaps": int(pc["snaps"]), "knockbacks": int(pc["knockbacks"]), "aligned": int(pc["aligned"]), "err_mean_cm": snappedf(float(pred.call("mean_error")) * 100.0, 0.01),
				"err_max_cm": snappedf(float(pc["err_max"]) * 100.0, 0.01), "unmatched": int(pc["unmatched"]),
				"starved": int(pc["starved"]), "dilation": snappedf(float(pred.get("dilation")), 0.001),
				"pending": int(pred.call("pending"))}
		var srv: Variant = _world.get("server")
		if is_instance_valid(srv):
			net_stats["kills"] = int((srv as Node).get("kills"))
	_stat_acc = {"snap_bytes": 0, "snaps": 0, "event_bytes": 0}
	if _log != null:
		_log.store_line("%d %s" % [now, JSON.stringify(net_stats)])
	stats_updated.emit(net_stats)
