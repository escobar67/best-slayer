extends Node3D
## Directeur de partie (GDD Vagues & apparitions + Gestion de partie, version tranche verticale).
## Préparation → vagues (budget de points tiré au hasard à graine, vagues spéciales, Élites à affixe)
## → boss final → victoire. Réapparitions solo, défaite quand il n'y a plus de vie.
## Chaque apparition est annoncée par un cercle au sol ; chaque vague arrive par une ou deux portes annoncées pendant la
## pause qui la précède (R9b, `wave_gates.gd`). Réglages : assets/data/arena_waves.json.

const LoadPolicy := preload("res://src/core/load_policy.gd")
const Rng := preload("res://src/core/rng.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")
const GameRngScript := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const LIGHT_POOL_SHADER := preload("res://assets/shaders/fx_light_pool.gdshader")
const BossPreload := preload("res://src/gameplay/waves/boss_preload.gd")
const BossDoorArrival := preload("res://src/vfx/boss_door_arrival.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const RotatingGates := preload("res://src/gameplay/waves/rotating_gates.gd")
const WaveGateMarker := preload("res://src/vfx/wave_gate_marker.gd")
const WaveGatePortal := preload("res://src/levels/wave_gate_portal.gd")
const WaveGateSlab := preload("res://src/levels/wave_gate_slab.gd")
const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const EnemyShapes := preload("res://src/gameplay/enemies/enemy_shapes.gd")
const LootPickup := preload("res://src/gameplay/economy/loot_pickup.gd")
const EventDirector := preload("res://src/gameplay/events/event_director.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")
const BossObserver := preload("res://src/gameplay/bosses/boss_observer.gd")
const RiftRules := preload("res://src/gameplay/events/rift_rules.gd")
const PLAYER_SCENE := preload("res://src/gameplay/player/player.tscn")
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const DebordementRules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const PvpWavePacer := preload("res://src/gameplay/pvp/pvp_wave_pacer.gd")
const DEBORDEMENT_DIRECTOR := "res://src/gameplay/pvp/debordement_director.gd"
const DEBORDEMENT_HUD := "res://src/ui/debordement_hud.gd"
const DEBORDEMENT_MIRROR := "res://src/gameplay/pvp/debordement_mirror.gd"
const MANCHES_DIRECTOR := "res://src/gameplay/pvp/manches_director.gd"
const MANCHES_HUD := "res://src/ui/manches_hud.gd"
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")

signal wave_started(wave: int, total: int)
signal special_wave(label: String, sub: String)
signal wave_cleared(wave: int)
signal kills_changed(kills: int)
signal enemy_killed(enemy: Node3D)
signal boss_spawned(boss: Node3D)
signal spawn_announced(entry: Dictionary, pos: Vector3)
## Portes de la vague qui vient (R9b), annoncées pendant la pause qui la précède : centres au sol.
signal gates_announced(points: Array)
signal enemy_spawned(enemy: Node3D)
signal hero_respawning(seconds: float, lives_left: int)
signal lives_changed(lives_left: int)
signal victory(time: float, kills: int)
signal defeat(wave: int, kills: int)

## Conservés pour la scène (non utilisés : les scènes viennent de SCENES)
@export var melee_scene: PackedScene
@export var ranged_scene: PackedScene
## 0 = graine aléatoire
@export var seed_override := 0

const SCENES := {
	"faucheur": preload("res://src/gameplay/enemies/enemy.tscn"),
	"tireur": preload("res://src/gameplay/enemies/enemy_ranged.tscn"),
	"tank": preload("res://src/gameplay/enemies/tank.tscn"),
	"petard": preload("res://src/gameplay/enemies/petard.tscn"),
	"fissureur": preload("res://src/gameplay/enemies/fissureur.tscn"),
	"soigneur": preload("res://src/gameplay/enemies/soigneur.tscn"),
	"volant": preload("res://src/gameplay/enemies/volant.tscn"),
}
## Anciens identifiants (avant le 2026-11-11) encore présents dans les parties suspendues.
const LEGACY_TYPES := {"rouillard": "faucheur", "cracheur": "tireur", "bastion": "tank"}
const BOSSES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
}

enum Phase { PREP, WAVE, BREAK, BOSS, OVER }
## Phase d'un anneau d'arrivée d'embuscade (Convoi Écrasé) : l'ennemi arrive quelle que soit la phase en cours.
const AMBUSH_ANY_PHASE := -1

var cfg := {}
var enemy_cfg := {}
## État de partie : propriété exclusive de MatchServer (ADR-0011). Ici, lecture seule.
var server: Node
## Événements aléatoires entre les vagues (GDD Événements aléatoires) : créé au démarrage de la partie
var events: Node
## La Faille entre les vagues (GDD Événements aléatoires, « La Faille ») : créée au démarrage de la partie
var rift: Node
## Observateur des boss adaptatifs (GDD Boss adaptatifs) : esquives des héros, lu par les boss au tirage d'attaque.
var boss_observer: Node
var phase: int:
	get: return server.phase if server else Phase.PREP
var kills: int:
	get: return server.kills if server else 0
## Temps de la partie pour son rythme (`MatchServer.pace_clock` : sans le surplus de pause à plusieurs).
var elapsed: float:
	get: return server.pace_clock() if server else 0.0
var game_over: bool:
	get: return server.is_over() if server else false
var lives_left: int:
	get: return server.respawns_left() if server else 0
var defeat_reason: String:
	get: return server.defeat_reason if server else ""
var current_wave := 0
## Vrai une fois `server.start` appelé (graine posée). Avant, `_ready` attend encore des images (coop : héros à placer)
## et `_physics_process` ne doit rien tirer : audit du 2026-12-04, point 75 (portes tirées sans graine ou avec celle
## de la partie précédente).
var _match_started := false
## Boss final de la partie, tiré dès le début (apparition R1, oui de Juan David du 2026-12-11) : les morceaux du Grand
## Recycleur doivent être dans l'arène avant qu'il arrive.
var final_boss_id := ""
var current_special := ""
var boss: Node3D
## Scènes et modèles de boss déjà obtenus (gardés pour les boss suivants de la partie : le cache de Godot ne garde
## une ressource que tant qu'une référence la tient).
var _boss_scenes := {}

var _phase_time := 0.0
var _queue: Array = []
## Nombre de héros au début de la vague en cours (GDD Multijoueur PVE V7) : PV des ennemis × H(N) (V4).
var _wave_heroes := 1
var _group_timer := 0.0
var _spawn_markers: Array[MeshInstance3D] = []
var _announced: Array[Dictionary] = []
var _anchor_cursor := 0
## Portes (R9b, `WaveGates`) : indices dans `gate_points` des portes annoncées pour la vague qui vient, de la vague en
## cours et de la vague précédente (jamais reprises si possible) ; porte du prochain groupe (à tour de rôle).
var _next_gate_ids: Array[int] = []
## État des portes envoyé aux invités (`gate_status`) : GATE_BITS bits de portes annoncées puis GATE_BITS de portes
## ouvertes ; 16 depuis les portes à l'intérieur de l'arène (2026-12-20, 16 points par carte au plus).
const GATE_BITS := 16
const GATE_BITS_MASK := (1 << GATE_BITS) - 1
var _gate_ids: Array[int] = []
var _prev_gate_ids: Array[int] = []
var _gate_cursor := 0
var _gate_markers: Array[Node3D] = []
## Portails tournants (PROTOTYPE 2026-12-17, `rotating_gates.gd`) : seulement si la carte les active (carte cachée
## `proto_portails`). Logique pure + un marqueur de porte par point affiché (indice → nœud).
var _rot: RefCounted = null
var _rot_markers := {}
## Secondes passées à attendre un portail libre (filet de sécurité `rotating_gates.stall_fallback_time`).
var _rot_wait := 0.0
## Ennemis sortis de l'arène (id d'instance → secondes passées dehors), voir `_recover_escaped`.
var _escaped_time := {}
var _normal_streak := 0
var _last_special := false
var _player: Node3D
var mode := "complete"
var mode_cfg := {}
var _mid_index := 0
var _boss_is_final := false
var _final_started := false
var _used_mid_bosses: Array = []
var _next_wave_after_boss := false
## Vrai pendant une vague de Faille (renforts, repères violets, récompense à la fin)
var _rift_wave := false
## Points d'apparition prévus des héros ajoutés (coop), vérifiés par `_settle_party` puis oubliés.
var _planned_spawns := {}
## Emplacement du joueur de ce poste, retenu au démarrage (abandon en coop même si son héros a été libéré).
var _local_slot := 0
## Mode Entraînement (`practice_rules.gd`, éditeur seulement) : aucune vague, boss invoqués par le panneau F1.
var practice := false
## Invité d'une coop en réseau : arène et héros en réplique, aucune simulation ici (voir `_start_replica`).
var _replica := false
## Invité : pause en cours vue par l'hôte (état de la partie) : [secondes avant la vague suivante, emplacements attendus].
var mirror_break := [-1, 0]
## Débordement (PvP, GDD multijoueur-pvp.md D2) : directeur du mode (`debordement_director.gd`) quand la scène porte un
## nœud « DebordementLayout » et que le mode d'équipe est « pvp ». Chaque vague est alors posée en miroir dans les deux
## moitiés (`_spawn_with_marker`), suit l'horloge, et ni Faille ni Autel ne s'ouvrent.
var versus: Node
## Débordement : vagues au rythme de chaque équipe (`modes.debordement.team_paced`, `pvp_wave_pacer.gd`), sinon null.
var pacer: RefCounted
## Invité d'un Débordement en ligne (lot 10) : miroir du directeur (`debordement_mirror.gd`), rempli par l'hôte.
var versus_mirror: Node
## Manches de la Faille (PvP, GDD multijoueur-pvp.md D7) : directeur des manches (`manches_director.gd`) quand le mode
## n'a pas de vagues (`arena_waves.json > modes.<mode>.no_waves`). Aussi rangé dans `versus` (écran de fin, pause).
var rounds: Node


func _ready() -> void:
	PvpHeroCombat.reset_match_state()   # entrée de partie : aucun état statique de PvP hérité de la précédente
	Combat.events().killed.connect(_on_combat_killed)
	# Audit 2026-11-13 : modèles des ennemis chargés une fois au début, scènes des boss chargées en tâche de fond
	# (le chargement d'un boss au moment où il apparaît figeait le jeu une fraction de seconde)
	EnemyShapes.preload_models()
	# Après le décor de l'arène (construit dans les `_ready` qui suivent celui-ci), et jamais sans écran (LoadPolicy :
	# maillages créés dans deux fils à la fois = plantage du rendu factice)
	_preload_bosses.call_deferred()
	var resume_data: Dictionary = MatchSettings.resume
	if resume_data.has("difficulty"):
		MatchSettings.difficulty = str(resume_data["difficulty"])   # reprise : la difficulté de la partie suspendue
	cfg = DifficultyRules.apply(GameData.get_domain("arena_waves"), str(MatchSettings.difficulty))
	# Carte de la partie (arena_maps.json) : la scène la déclare (métadonnée `map_id` de sa racine, « cour » sinon) ;
	# ses réglages d'arène (arène ronde du Radôme 12…) passent par-dessus ceux des vagues
	cfg = MapCatalog.arena_cfg(cfg, GameData.get_domain("arena_maps"), map_id())
	# Réverbération de la carte sur le bus Effets (audit point 65, `arena_maps.json > maps.<id>.reverb`), coupée à la sortie
	Audio.set_arena_reverb(MapCatalog.reverb(GameData.get_domain("arena_maps"), map_id()))
	tree_exiting.connect(Audio.set_arena_reverb.bind({}), CONNECT_ONE_SHOT)
	# Boucle d'ambiance de la carte (constat 15 de l'audit AAA, `arena_maps.json > maps.<id>.ambience`), coupée à la sortie
	Audio.play_ambience(MapCatalog.ambience(GameData.get_domain("arena_maps"), map_id()))
	tree_exiting.connect(Audio.stop_ambience, CONNECT_ONE_SHOT)
	enemy_cfg = GameData.get_domain("enemies")
	_build_gate_portals()   # décor : avant les héros et le premier tirage de porte (collision des piliers)
	practice = bool(MatchSettings.practice) and PracticeRules.available(OS.has_feature("editor"))
	MatchSettings.practice = false   # une seule partie : la suivante, lancée du menu, est normale
	mode = str(MatchSettings.mode) if MatchSettings.mode != "" else str(cfg.get("default_mode", "complete"))
	mode_cfg = (cfg.get("modes", {}) as Dictionary).get(mode, {})
	var chosen_seed := seed_override if seed_override != 0 else int(MatchSettings.seed)
	# Audit 2026-12-04 point 76 : la graine de la partie est semée ICI, avant le `_ready` du relief (nœud Terrain, après
	# ce nœud) et avant toute attente, comme l'hôte en ligne le fait avant de charger l'arène (net_session.gd). Sinon,
	# en partie locale à plusieurs héros (start() une image plus tard), le relief lisait la graine laissée par le hub.
	# Graine 0 = tirée maintenant, pour que relief et partie partagent la même. L'invité en ligne ne sème rien ici.
	if Rng.is_authority():
		if chosen_seed == 0:
			chosen_seed = Rng.random_master_seed()
		Rng.begin_match(chosen_seed)
	server =get_parent().get_node_or_null("MatchServer")
	if server == null:
		server = MatchServerScript.new()
		server.name = "MatchServer"
		get_parent().add_child.call_deferred(server)
		await get_tree().process_frame
		if not is_inside_tree():
			return   # arène quittée pendant l'attente (retour au menu immédiat, tests)
	var team_mode := str(MatchSettings.team_mode)
	# Une reprise ne décrit qu'un solo (GDD Profil R13) : la liste de joueurs est alors ignorée.
	var players := party_for(MatchSettings.players, MatchSettings.resume)
	if players.is_empty() and not (MatchSettings.players as Array).is_empty():
		team_mode = "solo"   # liste refusée ou reprise : repli sur le solo classique
	if not players.is_empty() and not Rng.is_authority():
		_start_replica(players, team_mode)
		return
	if not players.is_empty():
		# Plusieurs héros (plan multijoueur E03a) : créés avant l'inscription de start(). L'arène finit de préparer ses
		# enfants (ajout différé), d'où l'attente d'une image ; le solo ne passe jamais ici.
		var party := _spawn_party(players)
		await get_tree().process_frame
		await get_tree().physics_frame   # décor et obstacles de l'arène enregistrés dans l'espace physique
		if not is_inside_tree():
			return
		_settle_party(party)
		_focus_local_camera()
		if team_mode == "pvp":
			_assign_pvp_teams(party)
			_setup_versus(party)
	if practice:
		cfg = cfg.duplicate(true)
		cfg["solo_respawns"] = PracticeRules.RESPAWNS   # Entraînement : on peut mourir sans fin de partie
		server.practice = true
	server.start(mode, cfg, chosen_seed, team_mode)
	_match_started = true
	final_boss_id = final_boss_for(mode_cfg, GameData.get_domain("bosses"), Rng.master_seed())
	_place_recycler_scraps()
	server.kills_changed.connect(func(k: int) -> void: kills_changed.emit(k))
	server.respawns_changed.connect(func(n: int) -> void: lives_changed.emit(n))
	server.hero_respawning.connect(func(s: float, n: int) -> void: hero_respawning.emit(s, n))
	server.match_ended.connect(_on_match_ended)
	_setup_events()
	_player = _local_hero()
	_local_slot = server.slot_of_hero(_player) if is_instance_valid(_player) else 0
	if not (MatchSettings.resume as Dictionary).is_empty():
		call_deferred("_restore", MatchSettings.resume)
		MatchSettings.resume = {}
	_enter(Phase.PREP)
	if practice:
		_open_practice_panel()
	# Hôte d'une coop en réseau (plan multijoueur E10a) : la session envoie « go » aux invités. Solo : aucune session.
	var session := get_tree().get_first_node_in_group(&"net_session")
	if session != null:
		session.call("attach_match", server)


## Invité d'une coop en réseau (plan multijoueur E10a ; ADR-0015 point 3) : ce poste n'a PAS l'autorité
## (`Rng.is_authority()` faux). Il construit la même arène (même graine) et les héros de la partie, tous en RÉPLIQUE
## (`player.gd > replica` : rien n'est simulé, l'hôte donne positions et PV), mais ne démarre ni la partie, ni les
## vagues, ni les événements : aucun flux de hasard n'est tiré ici. Les ennemis ne sont pas encore répliqués (E13).
## Le serveur local reste en lecture (mode d'équipe « coop » : pas de pause, menus de la coop) ; la session réseau
## répond « prêt » à l'hôte.
func _start_replica(players: Array, team_mode: String) -> void:
	_replica = true
	server.team_mode = team_mode
	# Événements de l'hôte (Autel, Marchand, Faille) : un miroir tient la place des deux directeurs, AVANT que le HUD et
	# l'étal ne s'y branchent (plan multijoueur E16 ; rempli par la session réseau)
	events = load("res://src/net/event_mirror.gd").new()
	events.name = "EventMirror"
	rift = events
	get_parent().add_child.call_deferred(events)
	var party := _spawn_party(players)
	await get_tree().process_frame
	await get_tree().physics_frame
	if not is_inside_tree():
		return
	var heroes: Array[Node3D] = []
	var local := get_parent().get_node_or_null("Player") as Node3D
	if local != null:
		heroes.append(local)
	heroes.append_array(party)
	for h in heroes:
		h.set("replica", true)
		server.register_hero(h)
	# HUD de l'invité : mêmes relais qu'en solo (éliminations, fin de partie) ; l'état vient de l'hôte (E16)
	server.kills_changed.connect(func(k: int) -> void: kills_changed.emit(k))
	server.match_ended.connect(_on_match_ended)
	# Fin de vague vue chez l'invité : même ponctuation du coup final que chez l'hôte (présentation locale)
	server.phase_changed.connect(func(p: int) -> void:
		if p == Phase.BREAK:
			Feedback.wave_finale())
	_focus_local_camera()
	if team_mode == "pvp":
		_setup_versus_mirror(heroes)
	final_boss_id = final_boss_for(mode_cfg, GameData.get_domain("bosses"), Rng.master_seed())
	_place_recycler_scraps()   # même graine et même décor que l'hôte : mêmes places
	_player = _local_hero()
	_local_slot = server.slot_of_hero(_player) if is_instance_valid(_player) else 0
	var session := get_tree().get_first_node_in_group(&"net_session")
	if session != null:
		session.call("attach_arena", self, heroes, _player)


## Héros de ce poste : le nœud `Player` de la scène en solo ; en coop, le héros local de l'arène (plan multijoueur E03a).
func _local_hero() -> Node3D:
	var scene_player := get_parent().get_node_or_null("Player") as Node3D
	if scene_player == null or not is_instance_valid(server):
		return scene_player
	for h: Variant in server.call("heroes"):
		if not is_instance_valid(h):
			continue
		var local: Variant = (h as Node).get("is_local")
		if local == null or bool(local):
			return h as Node3D
	return scene_player


## Joueurs à créer pour cette partie : aucun si une reprise est demandée (la suspension ne décrit qu'un solo, GDD
## Profil R13), sinon la liste validée par `normalize_players`. Fonction pure.
static func party_for(players: Array, resume: Dictionary) -> Array:
	return [] if not resume.is_empty() else normalize_players(players)


## Liste de joueurs validée (MatchSettings.players) : au plus MatchServer.MAX_SLOTS entrées, chacune un dictionnaire
## avec un emplacement unique de 1 à MAX_SLOTS, au plus une entrée locale (non bot). Sinon avertissement et liste vide
## (repli sur le solo classique). Fonction pure, sans effet sur MatchSettings.
static func normalize_players(players: Array) -> Array:
	if players.is_empty():
		return []
	var problem := ""
	var slots: Array[int] = []
	var locals := 0
	if players.size() > MatchServerScript.MAX_SLOTS:
		problem = "plus de %d joueurs" % MatchServerScript.MAX_SLOTS
	for entry: Variant in players:
		if problem != "":
			break
		if not entry is Dictionary:
			problem = "entrée qui n'est pas un dictionnaire"
			break
		var e: Dictionary = entry
		var s := int(e.get("slot", 0))
		if s < 1 or s > MatchServerScript.MAX_SLOTS or slots.has(s):
			problem = "emplacement %d invalide ou en double" % s
		slots.append(s)
		if bool(e.get("is_local", false)) and not bool(e.get("bot", false)):
			locals += 1
	if problem == "" and locals > 1:
		problem = "%d entrées locales (une au plus)" % locals
	if problem != "":
		push_warning("MatchSettings.players refusé (%s) : partie solo classique." % problem)
		return []
	return players.duplicate(true)


## Crée les héros 2 à 4 de `players` (`{slot, hero_id, is_local, bot}`, voir MatchSettings.players) : même scène que le
## héros de l'arène, héros choisi par l'entrée, jamais local (un seul héros lit ce clavier : le nœud `Player`), placés en
## anneau autour du héros local (`coop_hero_spawn_radius`, ≥ 2 m entre deux héros : GDD Arène procédurale). Le nœud
## `Player` prend l'emplacement de la première entrée locale (1 sinon). Un bot reçoit son pilote (`bot_driver.gd`).
## Renvoie les héros créés (ajoutés à l'arène en différé).
func _spawn_party(players: Array) -> Array[Node3D]:
	var made: Array[Node3D] = []
	var local := get_parent().get_node_or_null("Player") as Node3D
	var local_entry := {}
	for entry: Dictionary in players:
		if bool(entry.get("is_local", false)) and not bool(entry.get("bot", false)):
			local_entry = entry
			break
	var center := Vector3(0.0, 0.1, 0.0)
	if local != null:
		local.set("slot", int(local_entry.get("slot", 1)))
		center = local.global_position if local.is_inside_tree() else local.position
	var others: Array = players.filter(func(e: Dictionary) -> bool: return e != local_entry)
	var points := coop_spawn_points(center, others.size(), float(cfg.get("coop_hero_spawn_radius", 3.0)))
	var markers := get_parent().get_node_or_null("Markers/HeroSpawns")
	for i in others.size():
		var entry: Dictionary = others[i]
		# Repère d'apparition posé dans la scène pour cet emplacement (« HeroN », ex. la Fonderie), sinon l'anneau
		var marker := markers.get_node_or_null("Hero%d" % int(entry.get("slot", 0))) as Node3D if markers != null else null
		if marker != null:
			points[i] = marker.global_position if marker.is_inside_tree() else marker.position
		var hero := PLAYER_SCENE.instantiate() as Node3D
		hero.set("use_roster_selection", false)
		hero.set("hero_id", str(entry.get("hero_id", MatchSettings.hero)))
		hero.set("is_local", false)
		hero.set("slot", int(entry.get("slot", 0)))
		hero.name = "Player%d" % int(entry.get("slot", i + 2))
		hero.position = points[i]
		_planned_spawns[hero] = points[i]
		if bool(entry.get("bot", false)):
			BotDriver.attach(hero, server, int(entry.get("slot", 0)))
		get_parent().add_child.call_deferred(hero)
		made.append(hero)
	return made


## Débordement (prototype local) : chaque héros prend l'équipe de PvP de son emplacement (`PvpHeroCombat.team_for_slot`) et les
## requêtes de coups voient les héros. Remis à faux à la sortie de l'arène (`_exit_tree`).
func _assign_pvp_teams(party: Array[Node3D]) -> void:
	for hero in party:
		hero.set("pvp_team", PvpHeroCombat.team_for_slot(int(hero.get("slot"))))
	var local := get_parent().get_node_or_null("Player")
	if local != null:
		local.set("pvp_team", PvpHeroCombat.team_for_slot(int(local.get("slot"))))
	HitQuery.pvp_active = true


## Débordement : crée le directeur du mode si la scène porte la géométrie (« DebordementLayout »), place les équipes
## devant leurs Fanaux, branche la réapparition dans sa moitié et l'interface du mode. Les équipes sans joueur humain
## (bots seuls) envoient des monstres d'elles-mêmes (scène d'essai).
func _setup_versus(party: Array[Node3D]) -> void:
	if bool(mode_cfg.get("no_waves", false)):
		_setup_rounds(party)
		return
	var layout_node := get_parent().get_node_or_null("DebordementLayout")
	if layout_node == null or not Rng.is_authority():
		return
	versus = (load(DEBORDEMENT_DIRECTOR) as GDScript).new()
	if PvpWavePacer.enabled(mode_cfg):
		pacer = PvpWavePacer.new(self, mode_cfg, cfg)
	get_parent().add_child(versus)
	versus.call("setup", self, server, layout_node, float(layout_node.get_meta("half", 30.0)))
	var offset: Variant = get_parent().get("pvp_clock_offset_s")
	if offset != null:
		versus.set("clock_offset_s", float(offset))   # scène d'essai : commencer plus loin dans la partie
	var heroes: Array = party.duplicate()
	var local := get_parent().get_node_or_null("Player") as Node3D
	if local != null:
		heroes.append(local)
		versus.set("local_team", str(local.get("pvp_team")))
	versus.call("apply_team_colors")
	versus.call("place_heroes", heroes)
	var humans := {}
	for e: Dictionary in MatchSettings.players:
		if not bool(e.get("bot", false)):
			humans[PvpHeroCombat.team_for_slot(int(e.get("slot", 1)))] = true
	var auto: Array[String] = []
	for team: String in DebordementRules.TEAMS:
		if not humans.has(team):
			auto.append(team)
	versus.set("auto_send_teams", auto)
	server.set("respawn_point_provider", Callable(versus, "respawn_point"))
	var hud := CanvasLayer.new()
	hud.set_script(load(DEBORDEMENT_HUD))
	hud.set("director", versus)
	get_parent().add_child(hud)


## Manches de la Faille : crée le directeur des manches et son interface. Aucune vague : le directeur mène la partie
## (boutique, manche, Faille, Braise) et fait sortir les monstres de la Faille par `spawn_pvp`.
func _setup_rounds(_party: Array[Node3D]) -> void:
	if not Rng.is_authority():
		return
	rounds = (load(MANCHES_DIRECTOR) as GDScript).new()
	versus = rounds
	get_parent().add_child(rounds)
	rounds.call("setup", self, server)
	var local := get_parent().get_node_or_null("Player") as Node3D
	if local != null:
		rounds.set("local_team", str(local.get("pvp_team")))
	var hud := CanvasLayer.new()
	hud.set_script(load(MANCHES_HUD))
	hud.set("director", rounds)
	get_parent().add_child(hud)


## Invité d'un Débordement en ligne (lot 10) : mêmes équipes que chez l'hôte (par emplacement), un miroir à la place du
## directeur et la même interface, branchée sur lui. Rien n'est décidé ici : l'hôte envoie l'état du mode.
func _setup_versus_mirror(heroes: Array[Node3D]) -> void:
	var layout_node := get_parent().get_node_or_null("DebordementLayout")
	if layout_node == null:
		return
	for hero in heroes:
		hero.set("pvp_team", PvpHeroCombat.team_for_slot(int(hero.get("slot"))))
	HitQuery.pvp_active = true
	versus_mirror = (load(DEBORDEMENT_MIRROR) as GDScript).new()
	get_parent().add_child(versus_mirror)
	versus_mirror.call("setup", self, server, layout_node, float(layout_node.get_meta("half", 30.0)))
	versus_mirror.set("remote", get_tree().get_first_node_in_group(&"net_session"))
	var local := _local_hero()
	if local != null:
		versus_mirror.set("local_team", str(local.get("pvp_team")))
	versus_mirror.call("apply_team_colors")
	var hud := CanvasLayer.new()
	hud.set_script(load(DEBORDEMENT_HUD))
	hud.set("director", versus_mirror)
	get_parent().add_child(hud)


## Taille de la plus grande équipe de PvP (échelle des vagues de chaque moitié : M(N), N = taille d'équipe).
func _team_size() -> int:
	var counts := {}
	for h: Node in (server.heroes() if server != null else []):
		var team := str(h.get("pvp_team")) if h.get("pvp_team") != null else ""
		counts[team] = int(counts.get(team, 0)) + 1
	var best := 1
	for k: Variant in counts:
		best = maxi(best, int(counts[k]))
	return best


## Point d'une apparition miroir, côté rouge : ramené dans la moitié rouge et écarté des héros présents dans la moitié
## rouge ET du reflet des héros de la moitié bleue (le jumeau bleu sort aussi loin des siens).
func _versus_spot(pos: Vector3) -> Vector3:
	var lay: Dictionary = versus.get("layout")
	var h := float(versus.get("half"))
	var p := DebordementRules.fold(pos, "rouge", lay, h)
	var near: Array = []
	for hero: Node3D in _living_heroes():
		var z := DebordementRules.zone_of(hero.global_position, lay)
		if z == "rouge":
			near.append(hero.global_position)
		elif z == "bleu":
			near.append(DebordementRules.mirror(hero.global_position))
	p = SpawnPlacer.keep_away(p, near, float(cfg.get("spawn_min_distance", 8.0)), cfg)
	return DebordementRules.fold(p, "rouge", lay, h)


## Monstre du Débordement : sa moitié (il ne vise que les héros qui s'y trouvent), le calque des Brèches ouvertes (il ne
## passe pas), et pour un envoi : l'envoyeur, la part du prix (prime), le palier et le renfort de rattrapage.
func _tag_versus_enemy(enemy: Node3D, entry: Dictionary) -> void:
	if rounds != null:
		# Manches de la Faille : monstre commun aux deux équipes (ni moitié ni calque de Brèche), barre sans rouge
		var neutral := enemy.get_node_or_null(^"HealthBar3D")
		if neutral != null and neutral.has_method("set_colors"):
			neutral.call("set_colors", rounds.call("enemy_bar_colors", ""))
		return
	enemy.set_meta("pvp_zone", str(entry["_zone"]))
	if enemy is CollisionObject3D:
		(enemy as CollisionObject3D).collision_mask |= DebordementRules.ENEMY_ONLY_LAYER
	# Barre de vie sans le rouge réservé au corps à corps ; un envoi porte la couleur de l'équipe qui l'envoie
	var bar := enemy.get_node_or_null(^"HealthBar3D")
	if bar != null and bar.has_method("set_colors") and versus != null and versus.has_method("enemy_bar_colors"):
		bar.call("set_colors", versus.call("enemy_bar_colors", str(entry.get("_sent_by", ""))))
	if not entry.has("_sent_by"):
		return
	enemy.set_meta("pvp_sent_by", str(entry["_sent_by"]))
	enemy.set_meta("pvp_price_share", float(entry.get("_price_share", 0.0)))
	enemy.set_meta("pvp_tier", int(entry.get("_tier", 0)))
	enemy.set_meta("spawn_wave", -2)   # jamais compté dans une vague
	enemy.set("health_multiplier", float(enemy.get("health_multiplier")) * float(entry.get("_hp_mult", 1.0)))
	enemy.set("wave_damage_scale", float(enemy.get("wave_damage_scale")) * float(entry.get("_dmg_mult", 1.0)))
	if bool(entry.get("_miniboss", false)):
		# Mini-boss envoyé (lot 8) : pèse `overflow_weight.miniboss` crans, PV et taille au-delà de l'Élite
		enemy.set_meta("pvp_miniboss", true)
		enemy.set_meta("visual_scale_mult", float(entry.get("_miniboss_scale", 1.0)))
		enemy.set("health_multiplier", float(enemy.get("health_multiplier")) * float(entry.get("_miniboss_hp", 1.0)))


## Envoi du Débordement (`debordement_director.gd > request_send`) : l'entrée porte déjà sa moitié et son envoyeur ;
## annoncé par la lueur d'arrivée habituelle, quelle que soit la phase.
func spawn_pvp(entry: Dictionary, pos: Vector3) -> void:
	if pacer != null and entry.has("_zone") and not entry.has("_wave"):
		entry["_wave"] = zone_wave(str(entry["_zone"]))   # au rythme des équipes : PV et dégâts de la moitié visée
	_spawn_with_marker(entry, pos, AMBUSH_ANY_PHASE)


func _exit_tree() -> void:
	PvpHeroCombat.reset_match_state()


## Points d'apparition des `count` héros ajoutés : un anneau de rayon `radius` autour de `center`, un quart de tour entre
## deux héros (4 héros au plus : centre + 3 points, tous à ≥ radius·√2 les uns des autres). Fonction pure.
static func coop_spawn_points(center: Vector3, count: int, radius: float) -> Array[Vector3]:
	var out: Array[Vector3] = []
	for i in count:
		var angle := TAU * float(i) / 4.0
		out.append(center + Vector3(cos(angle) * radius, 0.0, sin(angle) * radius))
	return out


## Vérifie les points d'apparition des héros ajoutés une fois l'arène dans l'espace physique : un héros posé dans un
## obstacle, ou à moins de `coop_hero_spawn_min_spacing` d'un autre héros, est déplacé vers le premier point libre
## (anneaux de rayon 1, 2 et 3 × `coop_hero_spawn_radius` autour du héros local, 8 directions).
func _settle_party(party: Array[Node3D]) -> void:
	var local := _local_hero()
	if local == null or not local.is_inside_tree():
		return
	var radius := float(cfg.get("coop_hero_spawn_radius", 3.0))
	var spacing := float(cfg.get("coop_hero_spawn_min_spacing", 2.0))
	var space := local.get_world_3d().direct_space_state
	var center := local.global_position
	var taken: Array[Vector3] = [center]
	for hero in party:
		if not is_instance_valid(hero) or not hero.is_inside_tree():
			continue
		var probe := hero.get_node_or_null("CollisionShape3D") as CollisionShape3D
		# Le point prévu d'abord (la physique a pu déjà repousser un héros posé dans un obstacle)
		var candidates: Array[Vector3] = [_planned_spawns.get(hero, hero.global_position)]
		for ring in [1, 2, 3]:
			candidates.append_array(coop_spawn_ring(center, 8, radius * float(ring)))
		var chosen := hero.global_position
		for p in candidates:
			if spaced_from(p, taken, spacing) and (probe == null or spawn_point_free(space, p, probe.shape, probe.position)):
				chosen = p
				break
		hero.global_position = chosen
		hero.set("velocity", Vector3.ZERO)
		taken.append(chosen)
	_planned_spawns.clear()


## `count` points sur un cercle de rayon `radius` autour de `center`, à angles réguliers. Fonction pure.
static func coop_spawn_ring(center: Vector3, count: int, radius: float) -> Array[Vector3]:
	var out: Array[Vector3] = []
	for i in count:
		var angle := TAU * float(i) / float(maxi(count, 1))
		out.append(center + Vector3(cos(angle) * radius, 0.0, sin(angle) * radius))
	return out


## Vrai si `p` est à au moins `spacing` mètres (au sol) de chacun des points `taken`. Fonction pure.
static func spaced_from(p: Vector3, taken: Array[Vector3], spacing: float) -> bool:
	for q in taken:
		if Vector2(p.x - q.x, p.z - q.z).length() < spacing:
			return false
	return true


## Vrai si la forme de collision d'un héros (`shape`, décalée de `offset`), posée en `pos`, ne touche aucun décor
## (calque 1 : sol, murs, obstacles ; les héros et ennemis n'en font pas partie). Légèrement levée pour ne pas compter
## le contact avec le sol.
static func spawn_point_free(space: PhysicsDirectSpaceState3D, pos: Vector3, shape: Shape3D, offset: Vector3) -> bool:
	if space == null or shape == null:
		return true
	var query := PhysicsShapeQueryParameters3D.new()
	query.shape = shape
	query.transform = Transform3D(Basis(), pos + offset + Vector3(0.0, 0.05, 0.0))
	query.collision_mask = 1
	return space.intersect_shape(query, 1).is_empty()


## Seule la caméra du héros local est courante (les autres héros ne la prennent pas, voir player.gd > is_local).
func _focus_local_camera() -> void:
	var local := _local_hero()
	var cam := local.get("camera") as Camera3D if local != null else null
	if cam != null and cam.is_inside_tree():
		cam.make_current()


## Directeur d'événements : nœud frère du serveur de partie. Le pacte d'un joueur ouvre son offre épique
## (même chemin que la récompense d'un boss de mi-parcours).
func _setup_events() -> void:
	if versus != null:
		_setup_boss_observer()   # Débordement : ni Faille, ni Autel, ni événement (GDD D2 R8)
		return
	events = EventDirector.new()
	events.name = "EventDirector"
	events.call("setup", server, mode, _spawn_floor_free)
	get_parent().add_child.call_deferred(events)
	events.connect("pact_made", _on_pact_made)
	events.connect("convoy_escorted", _on_convoy_escorted)
	events.connect("ambush_requested", _on_ambush_requested)
	rift = RiftDirector.new()
	rift.name = "RiftDirector"
	rift.call("setup", server, mode, _spawn_floor_free)
	get_parent().add_child.call_deferred(rift)
	rift.connect("rift_rewarded", _on_rift_rewarded)
	_setup_boss_observer()


func _setup_boss_observer() -> void:
	boss_observer = BossObserver.new()
	boss_observer.name = "BossObserver"
	boss_observer.call("setup", server)
	get_parent().add_child.call_deferred(boss_observer)


## Récompense de la Faille (R-F4, R-F5 : chaque héros vivant) : une offre pour l'emplacement `slot`.
func _on_rift_rewarded(slot: int, _gains: Dictionary, _min_rarity: String) -> void:
	_grant_reward_offer(slot)


## Autel du Pacte : l'offre épique revient au joueur qui a conclu le pacte.
func _on_pact_made(slot: int, _pacts_done: int) -> void:
	_grant_reward_offer(slot)


## Convoi Écrasé escorté jusqu'au bout : une offre pour le joueur `slot` (l'or est déjà versé par le directeur).
func _on_convoy_escorted(slot: int, _gold: int) -> void:
	_grant_reward_offer(slot)


## Convoi pillé : l'embuscade surgit autour de l'épave, annoncée par les anneaux d'arrivée habituels. Ces ennemis
## gardent la vague en cours comme vague d'origine : pendant la pause ils ne retiennent pas la vague suivante.
func _on_ambush_requested(entries: Array, positions: Array) -> void:
	if game_over:
		return
	for i in mini(entries.size(), positions.size()):
		_spawn_with_marker(entries[i], _clamp_to_arena(positions[i]), AMBUSH_ANY_PHASE)


## Offre de récompense (boss, Faille, Autel, Convoi) pour le joueur `slot` (plan multijoueur E05a). Solo : l'écran
## d'amélioration local l'ouvre et la tire à l'ouverture, comme avant (test d'or). Coop / PVP : le serveur la tire
## tout de suite et la range dans la réserve de ce joueur (GDD Multijoueur PVE, Améliorations, règles 1 à 3).
func _grant_reward_offer(slot: int) -> void:
	if server != null and not server.is_solo():
		server.reserve_offer(slot, true)
		return
	var ui := get_parent().get_node_or_null("LevelUpUI")
	if slot == 1 and ui and ui.has_method("open_boss_offer"):   # l'écran d'amélioration local sert l'emplacement 1
		ui.call_deferred("open_boss_offer")


## Vrai si la pause qui commence débouche sur un boss (de mi-parcours ou final) : pas de fenêtre d'événement.
func _boss_after_break() -> bool:
	if current_wave >= total_waves():
		return true
	var after: Array = mode_cfg.get("mid_boss_after_waves", [])
	return _mid_index < after.size() and current_wave >= int(after[_mid_index])


func _on_match_ended(_outcome: int, result: String, _reason: String) -> void:
	if events:
		events.call("clear", "match_over")
	if rift:
		rift.call("clear")
	_cancel_spawns()
	if result == "won":
		victory.emit(elapsed, kills)
	else:
		defeat.emit(current_wave, kills)


func total_waves() -> int:
	return int(mode_cfg.get("final_wave", 8))


func final_boss_in() -> float:
	if phase != Phase.BREAK or current_wave < total_waves():
		return -1.0
	return maxf(0.0, break_left())


func _enter(p: int) -> void:
	server.set_phase(p)
	_phase_time = 0.0


func _physics_process(delta: float) -> void:
	if server == null or not _match_started or game_over or _replica or practice:
		return   # Entraînement : ni vagues, ni horloge de partie ; les boss viennent du panneau
	if rounds != null:
		_advance_markers()   # Manches de la Faille : pas de vagues, seulement les monstres de la Faille annoncés
		return
	_phase_time += delta
	if _check_schedule():
		return
	if phase == Phase.BOSS or phase == Phase.BREAK or (phase == Phase.PREP and versus != null):
		_advance_markers()   # Débordement : un envoi peut arriver avant la première vague   # pause : seules les embuscades du Convoi Écrasé y sont annoncées
	_recover_escaped(delta)
	match phase:
		Phase.PREP:
			if pacer == null:
				_prepare_gates()
			if _phase_time >= float(cfg.get("prep_time", 5.0)):
				_start_next_wave()
		Phase.WAVE:
			if pacer != null:
				_advance_markers()
				if _any_hero_alive():
					_drain_versus_backlog()
				pacer.call("tick", delta)
				return
			if current_wave < total_waves() and _phase_time >= float(cfg.get("wave_duration", 65.0)):
				_end_wave()
				return
			_advance_markers()
			var cleared := _queue.is_empty() and _announced.is_empty() and _wave_alive_count() == 0 \
				and not bool(mode_cfg.get("clock_waves", false))   # Débordement : la vague suit l'horloge
			if cleared or (current_wave < total_waves() and _phase_time >= float(cfg.get("wave_duration", 65.0))):
				_end_wave()
			else:
				_rot_tick(delta)
				_process_spawning(delta)
				if _queue.is_empty() and _rot != null and bool(_rot.get("running")):
					_rot_stop()   # tout est sorti : les portails tournants se referment
				if _queue.is_empty() and not _gate_markers.is_empty():
					_close_gates()   # tout est sorti : les portes se referment
		Phase.BREAK:
			if not _boss_after_break():
				_prepare_gates()
			if _coop_break() and _phase_time > _solo_break_time():
				server.note_break_bonus_tick()   # au-delà de la pause du solo : hors de l'horloge de rythme
			if _phase_time >= _break_time() and not break_held():
				var after: Array = mode_cfg.get("mid_boss_after_waves", [])
				if current_wave >= total_waves():
					_start_final_boss()
				elif _mid_index < after.size() and current_wave >= int(after[_mid_index]):
					# Boss de mi-parcours : après la vague prévue OU à l'heure prévue (le premier des deux)
					_start_mid_boss()
				else:
					_start_next_wave()
		Phase.BOSS:
			pass


# --- Vagues --------------------------------------------------------------------

func _start_next_wave() -> void:
	if pacer != null:
		_wave_heroes = _team_size()
		_enter(Phase.WAVE)
		Audio.play("stage_start")
		pacer.call("begin")
		return
	current_wave += 1
	server.run_stats.note_wave(current_wave)
	current_special = _pick_special(current_wave)
	_next_wave_after_boss = false
	_rift_wave = rift != null and bool(rift.call("on_wave_starting"))
	if _rift_wave:
		current_special = ""   # une vague de Faille n'est pas aussi une vague spéciale (une seule annonce)
	_wave_heroes = _team_size() if versus != null else _hero_count()
	_queue = compose_wave(current_wave, current_special, _wave_heroes)
	_group_timer = 0.0
	_open_gates()
	_enter(Phase.WAVE)
	Audio.play("wave_start")
	if current_wave == 1:
		Audio.play("stage_start")
	wave_started.emit(current_wave, total_waves())
	if current_special != "":
		var sp: Dictionary = cfg["specials"][current_special]
		special_wave.emit(str(sp.get("label", "")), str(sp.get("sub", "")))
	elif _rift_wave:
		var rc: Dictionary = rift.get("cfg")
		special_wave.emit(tr(str(rc.get("wave_label", "VAGUE DE FAILLE"))), tr(str(rc.get("wave_sub", ""))))


## Débordement au rythme des équipes : la moitié `zone` commence sa vague `w` (tirée une fois pour les deux équipes).
## La vague la plus avancée sert de vague de la partie (prix des envois, boss commun) ; bannière et son pour l'équipe
## du joueur local seulement.
func pvp_zone_wave_started(zone: String, w: int, special: String) -> void:
	_trim_zone_backlog(zone, w)
	var top := int(pacer.call("max_wave"))
	if top > current_wave:
		current_wave = top
		server.run_stats.note_wave(current_wave)
	var local := str(versus.get("local_team")) if versus != null else ""
	if local != "" and zone != local:
		return
	current_special = special
	Audio.play("wave_start")
	wave_started.emit(w, total_waves())
	if special != "":
		var sp: Dictionary = cfg["specials"][special]
		special_wave.emit(str(sp.get("label", "")), str(sp.get("sub", "")))


## Débordement au rythme des équipes : la moitié `zone` a vidé sa vague `w` ; ses gemmes viennent aux héros.
func pvp_zone_cleared(zone: String, _w: int) -> void:
	var lay: Dictionary = versus.get("layout")
	for gem: Node in get_tree().get_nodes_in_group("xp_gem"):
		if gem is Node3D and DebordementRules.zone_of((gem as Node3D).global_position, lay) == zone:
			gem.set("magnetized", true)


## Vague en cours de la moitié `zone` (au rythme des équipes), sinon celle de la partie.
func zone_wave(zone: String) -> int:
	return int((pacer.get("wave") as Dictionary).get(zone, current_wave)) if pacer != null else current_wave


## Plus rien à sortir pour la vague en cours de la moitié `zone` (suivi du bonus de vague propre du directeur).
func zone_done_spawning(zone: String) -> bool:
	if pacer != null:
		return bool(pacer.call("done_spawning", zone))
	return _queue.is_empty() and _announced.is_empty() and versus_backlog_size(zone) == 0


## Retenus de la moitié `zone` : une vague de retard au plus (même règle que `_trim_versus_backlog`).
func _trim_zone_backlog(zone: String, w: int) -> void:
	_versus_backlog[zone] = (_versus_backlog.get(zone, []) as Array).filter(func(h: Dictionary) -> bool:
		return int((h["entry"] as Dictionary).get("_wave", w)) >= w - 1)


func _end_wave() -> void:
	_cancel_spawns()
	server.reward_short_wave(current_wave)
	wave_cleared.emit(current_wave)
	Feedback.wave_finale()   # présentation : ponctue le coup qui a vidé la vague (rien si elle finit au chronomètre)
	for gem in get_tree().get_nodes_in_group("xp_gem"):
		gem.set("magnetized", true)  # fin de vague : toute l'XP vient à toi
	_enter(Phase.BREAK)
	if rift:
		rift.call("on_wave_cleared")
	_rift_wave = false
	if events:
		events.call("on_wave_cleared", current_wave, _boss_after_break())
	if rift:
		var busy: bool = events != null and events.call("poi") != null
		rift.call("on_break_started", current_wave, _boss_after_break(), busy)


## Durée de la pause en cours : `break_time` en solo, `coop_break.base` à plusieurs ; allongée tant qu'une Faille attend
## une décision (R-F2).
func _break_time() -> float:
	var base := float(cfg.get("break_time", 6.0))
	if _coop_break():
		base = float((cfg["coop_break"] as Dictionary).get("base", base))
	return float(rift.call("break_time", base)) if rift else base


## Pause que le solo aurait ici (`break_time`, allongée par une Faille ouverte) : au-delà, le temps de pause à plusieurs
## sort de l'horloge de rythme.
func _solo_break_time() -> float:
	var base := float(cfg.get("break_time", 6.0))
	return float(rift.call("break_time", base)) if rift else base


## Pause à plusieurs (retour du test du 2026-11-22, arena_waves.json > coop_break) : en coop rien ne se met en pause
## pour la forge ni pour les offres, la pause est donc plus longue qu'en solo et attend les joueurs occupés.
## Coop seulement (pas le PVP : un adversaire ne doit pas pouvoir retenir la pause).
func _coop_break() -> bool:
	return server != null and str(server.team_mode) == "coop" and cfg.get("coop_break") is Dictionary


## Vrai tant que la pause à plusieurs attend un joueur vivant occupé (forge, étal ou offre ouvert, `MatchServer.break_busy_slots`),
## au plus `coop_break.hold_max` s depuis le début de la pause. Toujours faux en solo et hors pause.
func break_held() -> bool:
	if phase != Phase.BREAK or not _coop_break() or _replica:
		return false
	if _phase_time >= float((cfg["coop_break"] as Dictionary).get("hold_max", 45.0)):
		return false
	return not (server.call("break_busy_slots") as Array).is_empty()


## Secondes avant la vague suivante (ou le boss) pendant la pause : 0 quand elle attend un joueur occupé, −1 hors pause.
## Invité : la valeur de l'hôte.
func break_left() -> float:
	if _replica:
		return float(mirror_break[0]) if phase == Phase.BREAK else -1.0
	if phase != Phase.BREAK:
		return -1.0
	return maxf(0.0, _break_time() - _phase_time)


## Emplacements que la pause attend (forge, étal ou offre ouvert), triés ; vide si elle n'attend personne. Invité : ceux de
## l'hôte.
func break_waiting_slots() -> Array[int]:
	var out: Array[int] = []
	if _replica:
		for slot in range(1, 5):
			if int(mirror_break[1]) & (1 << slot) != 0:
				out.append(slot)
		return out
	if break_left() <= 0.0 and break_held():
		out.assign(server.call("break_busy_slots"))
		out.sort()
	return out


## Pause en cours pour l'état de la partie envoyé aux invités : [secondes avant la suite, arrondies au-dessus (−1 hors
## pause), emplacements attendus en bits (1 << emplacement)].
func break_status() -> Array:
	var left := break_left()
	var mask := 0
	for slot: int in break_waiting_slots():
		mask |= 1 << slot
	return [ceili(left) if left >= 0.0 else -1, mask]


func budget(w: int) -> float:
	return WaveComposer.budget(w, cfg)


func coop_scale(n: int) -> float:
	return WaveComposer.coop_scale(n, cfg)


## F4 — type de vague : 25 % à partir de la vague 4, jamais deux d'affilée, garantie après 5 normales.
func _pick_special(w: int) -> String:
	var special_state := {"normal_streak": _normal_streak, "last_special": _last_special}
	var result := WaveSchedule.pick_special(w, special_state, _next_wave_after_boss, cfg, Rng.stream("waves"))
	_normal_streak = int(special_state["normal_streak"])
	_last_special = bool(special_state["last_special"])
	return result


func _is_unlocked(type_id: String, w: int) -> bool:
	return WaveComposer.is_unlocked(type_id, w, cfg)


## F1 + F2 + F3 : renvoie la file d'apparition [{type, elite, affix}], tirée dans le flux « waves ».
## Vague de Faille : budget et Élites renforcés (RiftRules.wave_cfg).
func compose_wave(w: int, special: String, heroes: int) -> Array:
	var wave_cfg := RiftRules.wave_cfg(cfg, rift.get("cfg")) if _rift_wave and rift else cfg
	return WaveComposer.compose(w, special, heroes, wave_cfg, enemy_cfg, Rng.stream("waves"), Rng.stream("spawns"))


## F5 — plafond d'ennemis vivants selon le temps de partie.
func max_alive() -> int:
	var special: Dictionary = (cfg.get("specials", {}) as Dictionary).get(current_special, {})
	if versus != null:
		return 2 * max_alive_per_half()   # total des deux moitiés ; les apparitions, elles, sont plafonnées PAR moitié
	return WaveSchedule.max_alive(elapsed / 60.0, _hero_count(), float(special.get("alive_mult", 1.0)), cfg)


## Débordement : plafond d'ennemis vivants d'UNE moitié (celui d'une équipe, `max_alive_per_half` au plus ; GDD D2 R2,
## ADR-0012).
func max_alive_per_half() -> int:
	var special: Dictionary = (cfg.get("specials", {}) as Dictionary).get(current_special, {})
	var per_half := WaveSchedule.max_alive(elapsed / 60.0, _team_size(), float(special.get("alive_mult", 1.0)), cfg)
	return mini(per_half, int(mode_cfg.get("max_alive_per_half", 30)))


## Débordement : places libres dans la moitié `zone` = plafond de la moitié − ses monstres vivants (envois compris, boss
## commun du centre exclu : sa zone est « centre ») − ses arrivées déjà annoncées.
func versus_room(zone: String) -> int:
	var alive := get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool:
		return get_parent().is_ancestor_of(e) and str(e.get_meta("pvp_zone", "")) == zone and not e.is_in_group("boss")).size()
	var announced := _announced.filter(func(a: Dictionary) -> bool:
		return str((a["entry"] as Dictionary).get("_zone", "")) == zone).size()
	return WaveSchedule.spawn_room(max_alive_per_half(), alive, announced)


## Débordement : monstres de vague de la moitié `zone` retenus par son plafond (ils sortent dès qu'une place se libère).
func versus_backlog_size(zone: String) -> int:
	return (_versus_backlog.get(zone, []) as Array).size()


## Débordement : sort les monstres retenus de chaque moitié tant qu'elle a de la place.
func _drain_versus_backlog() -> void:
	for zone: String in DebordementRules.TEAMS:
		var list: Array = _versus_backlog[zone]
		while not list.is_empty() and versus_room(zone) > 0:
			var held: Dictionary = list.pop_front()
			(held["entry"] as Dictionary)["_held"] = true   # annonce gardée par `_cancel_spawns` (fin de vague)
			_spawn_with_marker(held["entry"], _versus_release_spot(zone, held["pos"]), AMBUSH_ANY_PHASE)


## Débordement : point de sortie d'un monstre retenu. Les héros ont bougé depuis sa mise en attente : il est de nouveau
## écarté d'au moins `spawn_min_distance` m des héros présents dans SA moitié, puis replié dans celle-ci.
func _versus_release_spot(zone: String, pos: Vector3) -> Vector3:
	var lay: Dictionary = versus.get("layout")
	var h := float(versus.get("half"))
	var near: Array = []
	for hero: Node3D in _living_heroes():
		if DebordementRules.zone_of(hero.global_position, lay) == zone:
			near.append(hero.global_position)
	var p := SpawnPlacer.keep_away(DebordementRules.fold(pos, zone, lay, h), near, float(cfg.get("spawn_min_distance", 8.0)), cfg)
	return DebordementRules.fold(p, zone, lay, h)


## Débordement : la file retenue est bornée à UNE vague de retard. À la fin d'une vague, seuls ses propres monstres
## retenus restent dus ; ceux de la vague d'avant, toujours pas sortis, sont abandonnés. Une moitié pleine dont la file
## n'est pas vide est déjà au débordement maximal : les garder ne changerait pas sa pression, seulement la durée de la
## punition une fois la moitié reprise en main (et la file grossirait sans fin).
func _trim_versus_backlog() -> void:
	for zone: String in DebordementRules.TEAMS:
		_versus_backlog[zone] = (_versus_backlog[zone] as Array).filter(func(h: Dictionary) -> bool:
			return int((h["entry"] as Dictionary).get("_wave", current_wave)) >= current_wave)


## Débordement : une entrée de vague posée en miroir, chaque moitié sous SON plafond ; la moitié pleine garde son
## jumeau en attente sans retenir celui de l'autre (une équipe lente ne bloque plus les apparitions de l'autre).
func _spawn_mirrored_capped(entry: Dictionary, pos: Vector3) -> void:
	var spot := _versus_spot(pos)
	for zone: String in DebordementRules.TEAMS:
		var twin := entry.duplicate()
		twin["_zone"] = zone
		var at := spot if zone == "rouge" else DebordementRules.mirror(spot)
		if versus_room(zone) > 0 and versus_backlog_size(zone) == 0:
			_spawn_with_marker(twin, at)
		else:
			twin["_wave"] = current_wave   # il sortira avec les PV et les dégâts de SA vague
			(_versus_backlog[zone] as Array).append({"entry": twin, "pos": at})


func _process_spawning(delta: float) -> void:
	if versus != null and _any_hero_alive():
		_drain_versus_backlog()
	if _queue.is_empty() or not _any_hero_alive():
		return
	_group_timer -= delta
	if _group_timer > 0.0:
		return
	var room := WaveSchedule.spawn_room(max_alive(), _alive_count(), _announced.size())
	if versus != null:
		# Débordement : plafond PAR moitié ; la file commune avance tant qu'une des deux moitiés a de la place
		room = maxi(versus_room("rouge") - versus_backlog_size("rouge"), versus_room("bleu") - versus_backlog_size("bleu"))
	if room <= 0:
		return
	_group_timer = float(cfg.get("group_interval", 0.7))
	var rot_gate := -1
	if _rot != null:
		# porte qui attend : aucun portail ouvert loin des héros → le groupe patiente (nouvel essai au prochain pas)
		rot_gate = _rot.call("ready_gate", _hero_positions())
		if rot_gate < 0:
			# filet de sécurité (coop, héros répartis sur l'anneau) : après `stall_fallback_time` s, anneau habituel F6
			_rot_wait += delta
			if _rot_wait < _rot_stall_time():
				_group_timer = 0.0
				return
	var spawns := Rng.stream("spawns")
	var first: Dictionary = _queue[0]
	var size := 1 if bool(first["elite"]) else spawns.int_range(1, int(cfg.get("group_size_max", 4)))
	size = mini(size, room)
	var center := Vector3.INF
	if rot_gate >= 0:
		var rot_pts: Array[Vector3] = _rot.call("points")
		center = WaveGates.spawn_at(rot_pts[rot_gate], _hero_positions(), _hazard_positions(), cfg, spawns,
			_spawn_floor_free)
		if center == Vector3.INF:
			# aucun point du portail à `spawn_min_distance` m des héros : le groupe attend (anneau après le filet)
			_rot_wait += _group_timer
			if _rot_wait < _rot_stall_time():
				return
			center = _pick_spawn_position()
		elif bool(_rot.call("note_group", rot_gate)):
			_rot_close_marker(rot_gate)
		_rot_wait = 0.0
	elif _rot != null:
		_rot_wait = 0.0
		center = _pick_spawn_position()
	else:
		center = _pick_gate_position() if not _gate_ids.is_empty() else _pick_spawn_position()
	var placed := 0
	while placed < size and not _queue.is_empty():
		var entry: Dictionary = _queue[0]
		if placed > 0 and (bool(entry["elite"]) or str(entry["type"]) != str(first["type"])):
			break
		_queue.pop_front()
		var offset := Vector3.ZERO
		if placed > 0:
			offset = SpawnPlacer.group_member(center, _hero_positions(), _hazard_positions(), cfg, spawns, _spawn_floor_free) - center
		if versus != null:
			_spawn_mirrored_capped(entry, _clamp_to_arena(center + offset))
		else:
			_spawn_with_marker(entry, _clamp_to_arena(center + offset))
		placed += 1
	if placed > 0:
		_announce_group_sound(_clamp_to_arena(center))


func _spawn_with_marker(entry: Dictionary, pos: Vector3, spawn_phase := Phase.WAVE) -> void:
	if versus != null and not entry.has("_zone"):
		# Débordement : la même apparition dans les deux moitiés, en miroir (mêmes vagues pour les deux équipes)
		var spot := _versus_spot(pos)
		for team: String in DebordementRules.TEAMS:
			var twin := entry.duplicate()
			twin["_zone"] = team
			_spawn_with_marker(twin, spot if team == "rouge" else DebordementRules.mirror(spot), spawn_phase)
		return
	var marker := MeshInstance3D.new()
	# 2026-12-10 (Juan David : plus aucun cercle au sol) : l'arrivée s'annonce par une lueur douce à la couleur du
	# type, sans bord, qui se resserre sur le point d'arrivée (un télégraphe, lui, grandit ou se remplit)
	var pool := QuadMesh.new()
	pool.orientation = PlaneMesh.FACE_Y
	pool.size = Vector2(2.4, 2.4)
	marker.mesh = pool
	var mat := ShaderMaterial.new()
	mat.shader = LIGHT_POOL_SHADER
	var ring_color := _marker_color(str(entry["type"]))
	if entry.has("_sent_by") and versus != null:
		ring_color = Color(str(versus.call("send_color", str(entry["_sent_by"]))))   # envoi : couleur de l'envoyeur
	ring_color.a = 0.65   # moins appuyée que les télégraphes d'attaque : « arrivée », pas « attaque ici »
	mat.set_shader_parameter("color", ring_color)
	mat.set_shader_parameter("energy", 1.6)
	marker.material_override = mat
	marker.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(marker)
	_spawn_markers.append(marker)
	marker.position = pos + Vector3(0.0, 0.03, 0.0)
	var size := 1.8 if bool(entry["elite"]) else 1.0
	# Lueur qui se resserre vers le point d'arrivée
	marker.scale = Vector3(size * 1.5, 1.0, size * 1.5)
	var marker_time := float(cfg.get("marker_time", 0.6))
	if float(entry.get("_marker_time", -1.0)) > 0.0:
		marker_time = float(entry["_marker_time"])   # envoi au délai propre (mini-boss du Débordement)
	# Annonce portée par un effet en volume (mini-boss : `pvp_miniboss_arrival.gd`) : aucune lueur au sol
	marker.visible = not bool(entry.get("_no_pool", false))
	var tween := marker.create_tween()
	tween.tween_property(marker, "scale", Vector3(size, 1.0, size), marker_time)
	_announced.append({"marker": marker, "entry": entry.duplicate(), "pos": pos, "phase": spawn_phase,
		"due_tick": int(server.tick) + roundi(marker_time * MatchServerScript.TICKS_PER_SECOND)})
	spawn_announced.emit(entry.duplicate(), pos)


func _advance_markers() -> void:
	for announcement in _announced.duplicate():
		if int(server.tick) < int(announcement["due_tick"]):
			continue
		var marker: MeshInstance3D = announcement["marker"]
		_announced.erase(announcement)
		_spawn_markers.erase(marker)
		marker.queue_free()
		var due_phase := int(announcement["phase"])
		if (phase == due_phase or due_phase == AMBUSH_ANY_PHASE) and not game_over:
			_spawn_enemy(announcement["entry"], announcement["pos"])



## Renfort de boss au point `pos` demandé par le boss, écarté à au moins `boss_add_min_distance` m de tout héros (avis
## extérieur du 2026-12-05 : avant, un renfort pouvait apparaître collé au héros).
func spawn_boss_add(type: String, pos: Vector3) -> void:
	var at := SpawnPlacer.keep_away(_clamp_to_arena(pos), _hero_positions(),
		float(cfg.get("boss_add_min_distance", 0.0)), cfg)
	_spawn_with_marker({"type": type, "elite": false, "affix": ""}, at, Phase.BOSS)
	_announce_group_sound(at)


## Débordement : monstres de vague retenus par le plafond de leur moitié, [{entry, pos}] par zone.
var _versus_backlog := {"rouge": [], "bleu": []}

## Sons d'apparition de groupe joués (identifiants d'événement), pour les tests : présentation seulement.
var group_sounds_played: Array[String] = []
var _group_sound_at := Vector3.INF
var _group_sound_tick := -1000000


## Avis extérieur du 2026-12-05 (priorité 1) : une apparition hors du champ de la caméra doit s'entendre. Joue
## `spawn_sound.event` (arena_waves.json) une fois par groupe, à sa position (son spatialisé : il dit d'où vient le danger),
## quand ses anneaux d'arrivée s'allument. Un groupe qui sort au même endroit moins de `spawn_sound.min_gap` s après le
## précédent (à moins de `spawn_sound.merge_radius` m) ne rejoue pas le son : une porte qui crache plusieurs groupes à
## la suite ne fait pas une rafale. Présentation seulement : aucun hasard de partie, aucun effet sur les apparitions.
func _announce_group_sound(pos: Vector3) -> void:
	var sc: Variant = cfg.get("spawn_sound", {})
	if not (sc is Dictionary) or not bool((sc as Dictionary).get("enabled", false)):
		return
	var event_id := str((sc as Dictionary).get("event", ""))
	if event_id == "":
		return
	var tick := int(server.tick) if server != null else 0
	var gap_ticks := roundi(float((sc as Dictionary).get("min_gap", 0.6)) * MatchServerScript.TICKS_PER_SECOND)
	if tick - _group_sound_tick < gap_ticks and _group_sound_at != Vector3.INF \
			and SpawnPlacer.flat_distance(_group_sound_at, pos) < float((sc as Dictionary).get("merge_radius", 6.0)):
		return
	_group_sound_tick = tick
	_group_sound_at = pos
	group_sounds_played.append(event_id)
	var audio := get_node_or_null(^"/root/Audio")
	if audio != null:
		audio.call("play", event_id, pos + Vector3(0.0, 1.0, 0.0))


func _cancel_spawns() -> void:
	_queue.clear()
	# Débordement : les monstres retenus par le plafond d'une moitié restent dus d'une vague à l'autre (les deux équipes
	# reçoivent les mêmes vagues, GDD D2 R2) ; seule la fin de partie les annule
	if versus == null or server == null or server.is_over():
		_versus_backlog = {"rouge": [], "bleu": []}
	else:
		_trim_versus_backlog()
	# Débordement : un envoi déjà annoncé (payé, compté dans les envoyés vivants) ou un monstre retenu qui sort arrive
	# quand même après une fin de vague ; seule la fin de partie l'annule
	var kept: Array = []
	if versus != null and server != null and not server.is_over():
		kept = _announced.filter(func(a: Dictionary) -> bool:
			return (a["entry"] as Dictionary).has("_sent_by") or (a["entry"] as Dictionary).has("_held"))
	var kept_markers := kept.map(func(a: Dictionary) -> Node: return a["marker"])
	_announced.assign(kept)
	for marker in _spawn_markers:
		if kept_markers.has(marker):
			continue
		marker.hide()
		marker.queue_free()
	_spawn_markers.assign(kept_markers)
	_close_gates()
	_gate_ids.clear()
	_next_gate_ids.clear()


func _marker_color(type_id: String) -> Color:
	if _rift_wave and rift:
		var c: Color = rift.call("color")
		return Color(c, 0.6)   # vague de Faille : repères violets
	match type_id:
		"tireur": return Color(0.4, 1.0, 0.3, 0.6)
		"petard", "fissureur": return Color(1.0, 0.55, 0.1, 0.6)
		"soigneur": return Color(0.91, 1.0, 0.96, 0.6)   # nacre du soin (aucune attaque : pas de couleur de danger)
	return Color(1.0, 0.2, 0.1, 0.6)


func _spawn_enemy(entry: Dictionary, pos: Vector3) -> void:
	if game_over:
		return
	var type := str(entry["type"])
	var scene: PackedScene = SCENES.get(LEGACY_TYPES.get(type, type), SCENES["faucheur"])
	var enemy := scene.instantiate() as Node3D
	var rift_mult: Dictionary = rift.call("spawn_mults") if rift and _rift_wave else {"health": 1.0, "damage": 1.0}
	# Débordement : un monstre retenu par le plafond de sa moitié sort avec les PV et les dégâts de sa vague d'origine
	var born_wave := int(entry.get("_wave", current_wave))
	enemy.set("health_multiplier", WaveComposer.health_multiplier(born_wave, cfg, _wave_heroes) * float(rift_mult["health"]))
	enemy.set("wave_damage_scale", WaveComposer.damage_multiplier(born_wave, cfg) * float(rift_mult["damage"]))
	# Débordement : gemmes ÷ M(N), N = taille de l'ÉQUIPE (comme les PV), pas le nombre total de héros (GDD D2 R8)
	enemy.set("xp_scale", WaveSchedule.xp_scale(XpMath.value_tier(elapsed / 60.0, GameData.get_domain("progression")),
		_team_size() if versus != null else _hero_count(), cfg))
	enemy.set("is_elite", bool(entry["elite"]))
	enemy.set("affix", str(entry.get("affix", "")))
	enemy.set("affix2", str(entry.get("affix2", "")))
	enemy.position = pos + Vector3(0.0, 0.3, 0.0)
	enemy.set_meta("spawn_wave", born_wave)
	enemy.set_meta("spawn_pos", pos)   # trace du filet de sécurité (`_recover_escaped`)
	if entry.has("_zone"):
		_tag_versus_enemy(enemy, entry)
	add_child(enemy)
	if entry.has("_zone") and versus != null:
		versus.call("note_sent_spawn" if entry.has("_sent_by") else "note_native_spawn", enemy, str(entry["_zone"]))
	enemy_spawned.emit(enemy)
	enemy.connect("died", _on_enemy_died)


## F6 — anneau autour d'un héros, jamais à moins de 8 m d'un héros, dans l'arène, sur sol libre.
func _pick_spawn_position(prefer_front := false) -> Vector3:
	var spawns := Rng.stream("spawns")
	var heroes := _living_heroes()
	var anchor := Vector3.ZERO
	var forward := Vector3.FORWARD
	if not heroes.is_empty():
		var hero := spawns.pick(heroes) as Node3D
		anchor = hero.global_position
		var pivot := hero.get_node_or_null("CameraPivot") as Node3D
		if pivot:
			forward = Vector3.FORWARD.rotated(Vector3.UP, pivot.global_rotation.y)
	var space := get_world_3d().direct_space_state
	var hero_positions := _hero_positions()
	var hazards := _hazard_positions()
	if prefer_front:
		var attempts := int(cfg.get("boss_front_attempts", 10))
		var half_angle := float(cfg.get("boss_front_half_angle", 0.42))
		for attempt in attempts:
			var angle := atan2(forward.z, forward.x) + spawns.range_f(-half_angle, half_angle)
			var radius := spawns.range_f(float(cfg.get("spawn_ring_min", 9.0)), float(cfg.get("spawn_ring_max", 22.0)))
			var pos := anchor + Vector3(cos(angle), 0.0, sin(angle)) * radius
			pos.y = 0.0
			var lift := Vector3.UP * float(cfg.get("spawn_view_height", 1.5))
			var ray := PhysicsRayQueryParameters3D.create(anchor + lift, pos + lift, 1)
			if SpawnPlacer.is_valid(pos, hero_positions, hazards, cfg, _spawn_floor_free) and space.intersect_ray(ray).is_empty():
				return pos
	elif not heroes.is_empty():
		anchor = (heroes[SpawnPlacer.anchor_index(_anchor_cursor, heroes.size())] as Node3D).global_position
		_anchor_cursor += 1
	return SpawnPlacer.pick(anchor, hero_positions, hazards, cfg, spawns, _spawn_floor_free)


# --- Portes des vagues (R9b) -------------------------------------------------------------

## Pendant la préparation ou la pause qui précède une vague : tire ses portes (flux `spawns`, une seule fois, même si
## le héros attend sa réapparition : R9 est vérifié à la sortie de chaque groupe) puis les annonce. Après une reprise de
## partie suspendue, les portes déjà annoncées sont reprises de la sauvegarde (`gates_next`) et seulement réaffichées.
## Le test « sol libre » ne voit que le décor (couche 1 ; héros 2, ennemis 4) : même graine, mêmes portes.
## Sans porte pour cette carte (`gates.enabled` faux ou `gate_points` vide), rien : l'anneau F6 reste la règle.
## `with_sound` faux : appelé par `_open_gates` quand la pause a été sautée, la porte s'ouvre aussitôt (un seul son).
func _prepare_gates(with_sound := true) -> void:
	if not WaveGates.enabled(cfg) or RotatingGates.enabled(cfg):
		return
	var pts := WaveGates.points(cfg)
	if _next_gate_ids.is_empty():
		var n := WaveGates.count(current_wave + 1, _hero_count(), cfg)
		_next_gate_ids = WaveGates.pick(pts, n, _prev_gate_ids, cfg, Rng.stream("spawns"), _gate_usable)
	if not _gate_markers.is_empty():
		return
	var centers: Array = []
	for i in _next_gate_ids:
		centers.append(pts[i])
		var marker := WaveGateMarker.new()
		add_child(marker)
		marker.setup(pts[i], Vector3.ZERO, _gate_color(), _gate_look())
		marker.announce(with_sound)
		_gate_markers.append(marker)
	gates_announced.emit(centers)


## Début de la vague : les portes annoncées deviennent celles de la vague (tirées maintenant si la pause a été sautée,
## ex. reprise d'une partie suspendue) et restent ouvertes tant que la file n'est pas vide.
func _open_gates() -> void:
	if RotatingGates.enabled(cfg):
		_rot_begin_wave()
		return
	if _next_gate_ids.is_empty():
		_prepare_gates(false)
	_gate_ids = _next_gate_ids.duplicate()
	_next_gate_ids.clear()
	_add_rift_gates()
	if not _gate_ids.is_empty():
		_prev_gate_ids = _gate_ids.duplicate()
	_gate_cursor = 0
	for marker in _gate_markers:
		if is_instance_valid(marker):
			marker.call("set_color", _gate_color())
			marker.call("open")


## Vague de Faille : ouvre les portes en plus (`WaveGates.count(..., rift = true)` : 2, puis 3 dès la vague 12), tirées
## dans le flux `spawns` au début de la vague (la Faille n'est décidée qu'à ce moment), affichées en violet par
## `_open_gates`. Rien hors d'une vague de Faille ni sans porte.
func _add_rift_gates() -> void:
	if not _rift_wave or not WaveGates.enabled(cfg) or _gate_ids.is_empty():
		return
	var n := WaveGates.count(current_wave, _hero_count(), cfg, true)
	if n <= _gate_ids.size():
		return
	var pts := WaveGates.points(cfg)
	var before := _gate_ids.duplicate()
	var prev_wave := _prev_gate_ids.filter(func(i: int) -> bool: return not before.has(i))
	_gate_ids = WaveGates.pick_more(pts, before, n, prev_wave, cfg, Rng.stream("spawns"), _gate_usable)
	for i in _gate_ids:
		if before.has(i):
			continue
		var marker := WaveGateMarker.new()
		add_child(marker)
		marker.setup(pts[i], Vector3.ZERO, _gate_color(), _gate_look())
		marker.announce(false)
		_gate_markers.append(marker)


## Ferme les portes affichées (fondu) ; les portes de la vague restent la règle d'apparition jusqu'à sa fin.
func _close_gates() -> void:
	_rot_stop()
	for marker in _gate_markers:
		if is_instance_valid(marker):
			marker.call("close")
	_gate_markers.clear()


## État des portes pour les invités d'une coop en réseau (`host_replicator.gd`, état de la partie) : bits 0-7 =
## portes annoncées pour la vague qui vient, bits 8-15 = portes ouvertes pendant la vague (indices dans `gate_points`).
func gate_status() -> int:
	var bits := 0
	if phase == Phase.PREP or phase == Phase.BREAK:
		for i in _next_gate_ids:
			bits |= (1 << i) & GATE_BITS_MASK
	elif phase == Phase.WAVE and not _gate_markers.is_empty():
		for i in _gate_ids:
			bits |= ((1 << i) & GATE_BITS_MASK) << GATE_BITS
	return bits


## Portes affichées chez l'invité, par indice (miroir de `gate_status` de l'hôte).
var _mirror_gates := {}


## Invité : affiche les portes de l'hôte (`bits` de `gate_status`), sans tirage ni effet sur la partie.
func mirror_gates(bits: int) -> void:
	if not _replica:
		return
	var pts := WaveGates.points(cfg)
	for i in pts.size():
		var announced := bits & (1 << i) != 0
		var opened := bits & (1 << (i + GATE_BITS)) != 0
		var marker: Node3D = _mirror_gates.get(i)
		if not announced and not opened:
			if marker != null and is_instance_valid(marker):
				marker.call("close")
			_mirror_gates.erase(i)
			continue
		if marker == null or not is_instance_valid(marker):
			marker = WaveGateMarker.new()
			add_child(marker)
			marker.call("setup", pts[i], Vector3.ZERO, _gate_color(), _gate_look())
			_mirror_gates[i] = marker
		var state := "announce" if announced else "open"
		if str(marker.get_meta("mirror_state", "")) != state:
			marker.set_meta("mirror_state", state)
			marker.call(state)


## Réglages des portails bâtis (`gate_portals`, remplacés par carte) ; vide si absents.
func _portal_cfg() -> Dictionary:
	var p: Variant = cfg.get("gate_portals", {})
	return p if p is Dictionary else {}


## Vrai si les portes de cette carte sont bâties dans le décor (`gate_portals.enabled` et portes actives).
func gates_built() -> bool:
	return WaveGates.enabled(cfg) and bool(_portal_cfg().get("enabled", false))


## Aspect d'une porte allumée (`gates.look`), sans son encadrement de pierre fantôme si la porte est bâtie.
func _gate_look() -> Dictionary:
	var look: Dictionary = (WaveGates.settings(cfg).get("look", {}) as Dictionary).duplicate()
	if gates_built():
		look["stone_hidden"] = true
	return look


## Portails de pierre permanents à chaque point de porte (`wave_gate_portal.gd`, 2026-12-03), hôte comme invité :
## même carte, mêmes portails. Construits une fois ; une seule matière de pierre pour tous (un lot de rendu).
func _build_gate_portals() -> void:
	_build_gate_slabs()
	if not gates_built() or get_node_or_null(^"GatePortals") != null:
		return
	var pc := _portal_cfg()
	var holder := Node3D.new()
	holder.name = "GatePortals"
	add_child(holder)
	var stone: Material = ArenaMaterials.new().stone(Color(str(pc.get("tint", "#8f8c88"))), 0.0)
	var look: Dictionary = WaveGates.settings(cfg).get("look", {})
	for p: Vector3 in WaveGates.points(cfg):
		var portal := WaveGatePortal.new()
		holder.add_child(portal)
		portal.setup(p, Vector3.ZERO, look, pc, stone)


## Dalles gravées des points de porte (`gate_slabs`, avis extérieur du 2026-12-05 : les déchirures remplacent les
## portails permanents, chaque emplacement garde un repère au sol). Hôte comme invité ; une seule matière de pierre.
func _build_gate_slabs() -> void:
	var sc: Variant = cfg.get("gate_slabs", {})
	if not (sc is Dictionary) or not bool((sc as Dictionary).get("enabled", false)) or not WaveGates.enabled(cfg) \
			or get_node_or_null(^"GateSlabs") != null:
		return
	var holder := Node3D.new()
	holder.name = "GateSlabs"
	add_child(holder)
	var stone: Material = ArenaMaterials.new().stone(Color(str((sc as Dictionary).get("tint", "#4a4d52"))), 0.0)
	var min_r := float((sc as Dictionary).get("min_radius", 0.0))
	for p: Vector3 in WaveGates.points(cfg):
		if Vector2(p.x, p.z).length() < min_r:
			continue   # porte de l'intérieur : le centre reste dégagé (pas de dalle)
		var s := WaveGateSlab.new()
		holder.add_child(s)
		s.setup(p, Vector3.ZERO, sc, stone)


## Couleur des portes : `gates.color` (rouge des apparitions), violet de la Faille pendant une vague de Faille.
func _gate_color() -> Color:
	if _rift_wave and rift:
		return rift.call("color")
	return Color(str(WaveGates.settings(cfg).get("color", "#e0331f")))


## Portails tournants : début de vague (premiers portails en lueur, `warn_time` s avant la première sortie).
func _rot_begin_wave() -> void:
	if _rot == null:
		_rot = RotatingGates.new(cfg, bool(mode_cfg.get("endless", false)))   # aucun mode infini pour l'instant
	var ids: Array[int] = _rot.call("begin_wave", _hero_positions(), Rng.stream("spawns"), _spawn_floor_free,
		current_wave)
	_rot_show(ids)


func _rot_stall_time() -> float:
	return float(RotatingGates.settings(cfg).get("stall_fallback_time", 6.0))


func _rot_tick(delta: float) -> void:
	if _rot == null:
		return
	var ev: Dictionary = _rot.call("tick", delta, _hero_positions(), Rng.stream("spawns"), _spawn_floor_free)
	for i: int in ev["close"]:
		_rot_close_marker(i)
	for i: int in ev["open"]:
		var m: Node = _rot_markers.get(i)
		if is_instance_valid(m):
			m.call("open")
	_rot_show(ev["warn"])


func _rot_stop() -> void:
	if _rot == null:
		return
	for i: int in _rot.call("stop"):
		_rot_close_marker(i)


## Allume un marqueur de porte (déchirure de `gates.look`) par nouveau portail : lueur pulsée et son d'annonce.
func _rot_show(ids: Array) -> void:
	var pts: Array[Vector3] = _rot.call("points")
	for i: int in ids:
		_rot_close_marker(i)
		var marker := WaveGateMarker.new()
		add_child(marker)
		marker.setup(pts[i], Vector3.ZERO, _gate_color(), _gate_look())
		marker.announce(true)
		_rot_markers[i] = marker


func _rot_close_marker(i: int) -> void:
	var m: Node = _rot_markers.get(i)
	if is_instance_valid(m):
		m.call("close")
	_rot_markers.erase(i)


## F6b — centre d'un groupe : à la porte suivante (à tour de rôle), sinon à l'autre porte si un héros campe sur la
## première, sinon l'anneau habituel autour d'un héros (F6).
func _pick_gate_position() -> Vector3:
	var pts := WaveGates.points(cfg)
	var spawns := Rng.stream("spawns")
	var n := _gate_ids.size()
	var heroes := _hero_positions()
	var hazards := _hazard_positions()
	for k in n:
		var gate := pts[_gate_ids[(_gate_cursor + k) % n]]
		var pos := WaveGates.spawn_at(gate, heroes, hazards, cfg, spawns, _spawn_floor_free)
		if pos != Vector3.INF:
			_gate_cursor += 1
			return pos
	_gate_cursor += 1
	return _pick_spawn_position()


func _hero_positions() -> Array:
	return _living_heroes().map(func(hero: Node3D) -> Vector3: return hero.global_position)


func _hazard_positions() -> Array:
	return get_tree().get_nodes_in_group("hazard").filter(func(hazard: Node) -> bool:
		return get_parent().is_ancestor_of(hazard)).map(func(hazard: Node3D) -> Vector3: return hazard.global_position)


## Porte utilisable au tirage : sol libre et assez loin des héros (portes à l'intérieur de l'arène, 2026-12-20).
func _gate_usable(pos: Vector3) -> bool:
	return _spawn_floor_free(pos) and WaveGates.clear_of_heroes(pos, _hero_positions(), cfg)


func _spawn_floor_free(pos: Vector3) -> bool:
	var query := PhysicsShapeQueryParameters3D.new()
	var capsule := CapsuleShape3D.new()
	capsule.radius = float(cfg.get("spawn_clearance_radius", 0.5))
	capsule.height = float(cfg.get("spawn_clearance_height", 1.8))
	query.shape = capsule
	query.transform.origin = pos + Vector3.UP * (capsule.height * 0.5 + 0.05)
	query.collision_mask = 1
	var space := get_world_3d().direct_space_state
	if not space.intersect_shape(query, 1).is_empty():
		return false
	# Sol plat au niveau de la cour (chantier arène 2026-11-14) : ni bassin, ni pente d'estrade ; sans sol, on accepte
	var probe := float(cfg.get("spawn_free_probe_height", 0.5))
	var tolerance := float(cfg.get("spawn_ground_tolerance", 0.15))
	var hit := space.intersect_ray(PhysicsRayQueryParameters3D.create(pos + Vector3.UP * probe, pos + Vector3.DOWN * 3.0, 1))
	if hit.is_empty():
		return true
	return absf((hit["position"] as Vector3).y - pos.y) <= tolerance \
		and (hit["normal"] as Vector3).y >= float(cfg.get("spawn_ground_min_normal_y", 0.98))


func wave_time_left() -> float:
	return maxf(0.0, float(cfg.get("wave_duration", 65.0)) - _phase_time) if phase == Phase.WAVE else -1.0



## Filet de sécurité (2026-11-27) : un ennemi resté plus de `escape_delay` s derrière le muret (`SpawnPlacer.escaped`)
## est ramené sur la piste, à un point d'apparition valable autour de l'endroit où il est sorti. Sans lui, la vague ne
## finit jamais (aucun héros ne peut l'atteindre). L'avertissement garde la trace pour trouver la cause.
func _recover_escaped(delta: float) -> void:
	var seen := {}
	for e in get_tree().get_nodes_in_group("enemy"):
		var enemy := e as Node3D
		if enemy == null or not get_parent().is_ancestor_of(enemy) or not SpawnPlacer.escaped(enemy.global_position, cfg):
			continue
		var id := enemy.get_instance_id()
		seen[id] = true
		_escaped_time[id] = float(_escaped_time.get(id, 0.0)) + delta
		if float(_escaped_time[id]) < float(cfg.get("escape_delay", 2.0)):
			continue
		var from := enemy.global_position
		var pos := SpawnPlacer.pick(_clamp_to_arena(from), _hero_positions(), _hazard_positions(), cfg, Rng.stream("spawns"),
			_spawn_floor_free)
		if versus != null and enemy.has_meta("pvp_zone"):
			pos = DebordementRules.fold(pos, str(enemy.get_meta("pvp_zone")), versus.get("layout"), float(versus.get("half")))
		enemy.global_position = pos + Vector3(0.0, 0.3, 0.0)
		if enemy is CharacterBody3D:
			(enemy as CharacterBody3D).velocity = Vector3.ZERO
		seen.erase(id)
		push_warning("WaveManager : %s sorti de l'arène en %s (vague %d, apparu en %s), ramené en %s" % [
			str(enemy.get("enemy_id")), str(from), current_wave, str(enemy.get_meta("spawn_pos", "?")), str(pos)])
	for id: int in _escaped_time.keys():
		if not seen.has(id):
			_escaped_time.erase(id)


func _clamp_to_arena(p: Vector3) -> Vector3:
	return SpawnPlacer.clamp_to_arena(p, cfg)


func _alive_count() -> int:
	return get_tree().get_nodes_in_group("enemy").filter(func(enemy: Node) -> bool:
		return get_parent().is_ancestor_of(enemy)).size()


func _wave_alive_count() -> int:
	return get_tree().get_nodes_in_group("enemy").filter(func(enemy: Node) -> bool:
		return get_parent().is_ancestor_of(enemy) and int(enemy.get_meta("spawn_wave", -1)) == current_wave).size()


func _living_heroes() -> Array:
	return server.living_heroes() if server != null else []


func _any_hero_alive() -> bool:
	return not _living_heroes().is_empty()


func _hero_count() -> int:
	return maxi(server.heroes().size(), 1) if server != null else 1


# --- Boss final -------------------------------------------------------------------

## Calendrier (GDD Gestion de partie F1) : boss de mi-parcours à heure fixe, boss final au plus tard,
## plafond de durée. Renvoie true si la boucle doit s'arrêter pour cette image.
func _check_schedule() -> bool:
	var cap := float(mode_cfg.get("hard_cap", 0))
	if cap > 0.0 and elapsed >= cap:
		server.lose("time")
		return true
	if phase == Phase.BOSS or phase == Phase.OVER or phase == Phase.PREP:
		return false
	if final_boss_in() >= 0.0:
		return false # La pause finale réserve sa place au boss final.
	var times: Array = mode_cfg.get("mid_boss_times", [])
	if current_wave < total_waves() and _mid_index < times.size() and elapsed >= float(times[_mid_index]):
		_start_mid_boss()
		return true
	var deadline := float(mode_cfg.get("final_boss_deadline", 0))
	if deadline > 0.0 and elapsed >= deadline and not _final_started and (phase != Phase.WAVE or current_wave < total_waves()):
		_start_final_boss()
		return true
	return false


## Rage du boss après 30:00 : +10 % de dégâts par minute, plafond ×2 (Gestion de partie F7).
func rage_mult() -> float:
	return server.enrage_mult()


func _start_mid_boss() -> void:
	var pool: Array = (mode_cfg.get("mid_boss_pool", ["contremaitre"]) as Array).duplicate()
	var boss_id := BossRules.pick_mid_boss(pool, _used_mid_bosses, Rng.stream("boss"))
	_used_mid_bosses.append(boss_id)
	var healths: Array = mode_cfg.get("mid_boss_health", [])
	var dmgs: Array = mode_cfg.get("mid_boss_damage_mult", [])
	var base_hp := float((GameData.get_domain("bosses").get(boss_id, {}) as Dictionary).get("health", 1.0))
	var hp_mult := float(healths[_mid_index]) / base_hp if _mid_index < healths.size() else 1.0
	var dmg_mult := float(dmgs[_mid_index]) if _mid_index < dmgs.size() else 1.0
	_mid_index += 1
	_boss_is_final = false
	_spawn_boss(boss_id, hp_mult, dmg_mult, _mid_index)


func _start_final_boss() -> void:
	_final_started = true
	_boss_is_final = true
	var boss_id := final_boss_id if final_boss_id != "" \
			else final_boss_for(mode_cfg, GameData.get_domain("bosses"), Rng.master_seed())
	_spawn_boss(boss_id, 1.0, 1.0)


## Boss final d'un mode : son identifiant, ou pour "random" un boss de `final_boss_pool` tiré de la graine maître (flux
## dérivé « final_boss », sans consommer les flux de jeu) ; même graine ⇒ même boss, connu dès le début de la partie.
static func final_boss_for(mode_config: Dictionary, bosses: Dictionary, master: int) -> String:
	var boss_id := str(mode_config.get("final_boss", ""))
	if boss_id != "random":
		return boss_id
	var pool: Array = bosses.get("final_boss_pool", ["contremaitre"])
	return str(GameRngScript.new(Rng.derive_stream_seed(master, "final_boss")).pick(pool.duplicate()))


## Pose les morceaux du Grand Recycleur dans l'arène s'il est le boss final (ou en Entraînement), une fois le décor et
## ses collisions en place (src/levels/recycler_scraps.gd).
func _place_recycler_scraps() -> void:
	var c: Variant = (GameData.get_domain("bosses").get("grand_recycleur", {}) as Dictionary).get("scraps", {})
	if not (c is Dictionary) or (c as Dictionary).is_empty() or not bool((c as Dictionary).get("enabled", true)):
		return
	if not RecyclerScraps.wanted(final_boss_id, practice):
		return
	await get_tree().physics_frame
	await get_tree().physics_frame
	if not is_inside_tree() or get_parent().get_node_or_null(^"RecyclerScraps") != null:
		return
	var scraps := RecyclerScraps.new()
	get_parent().add_child(scraps)
	scraps.build(Rng.master_seed(), c, float(cfg.get("arena_half_size", 27.0)))


## Lance le chargement en tâche de fond des scènes des boss et de leurs modèles 3D (si ce poste le permet,
## `LoadPolicy`). Le modèle était jusque-là chargé d'un coup dans `BossModel.scene_for` à l'entrée (`BossPreload`).
func _preload_bosses() -> void:
	if not LoadPolicy.threaded_allowed():
		return
	for path: String in BossPreload.paths(BOSSES, GameData.get_domain("bosses")):
		if ResourceLoader.exists(path) and ResourceLoader.load_threaded_get_status(path) == ResourceLoader.THREAD_LOAD_INVALID_RESOURCE:
			ResourceLoader.load_threaded_request(path)


## Scène d'un boss : celle chargée en tâche de fond depuis le début de la partie si elle existe, sinon chargement direct.
func _boss_scene(path: String) -> PackedScene:
	return _boss_resource(path) as PackedScene


## Ressource de boss (scène ou modèle) : prise au chargement en tâche de fond s'il a eu lieu, sinon chargée
## directement ; gardée ensuite dans `_boss_scenes` pour que `load(path)` la retrouve en cache.
func _boss_resource(path: String) -> Resource:
	if not _boss_scenes.has(path):
		var res: Resource = null
		if ResourceLoader.load_threaded_get_status(path) != ResourceLoader.THREAD_LOAD_INVALID_RESOURCE:
			res = ResourceLoader.load_threaded_get(path)
		_boss_scenes[path] = res if res != null else load(path)
	return _boss_scenes[path]


## Récupère le modèle 3D préchargé du boss `boss_id` avant son `_ready` (qui le recharge par `load`, alors
## trouvé en cache). Rien si le boss n'a pas de modèle déclaré ou si le fichier manque.
func _boss_model_ready(boss_id: String) -> void:
	var path := BossPreload.model_path(boss_id, GameData.get_domain("bosses"))
	if path != "" and ResourceLoader.exists(path):
		_boss_resource(path)


func _spawn_boss(boss_id: String, hp_mult: float, dmg_mult: float, xp_scale := 1) -> void:
	var boss_path := str(BOSSES.get(boss_id, PracticeRules.boss_scene(boss_id) if practice else ""))
	if boss_path == "" or not ResourceLoader.exists(boss_path):
		push_error("Scène de boss introuvable : " + boss_id)
		if _boss_is_final:
			server.lose("boss_missing")
		return
	if events:
		events.call("clear", "boss")   # jamais d'événement pendant un boss (R4, CA-02)
	if rift:
		rift.call("clear")   # ni Faille (portail en attente, vague de Faille interrompue par un boss à l'heure)
	_rift_wave = false
	_cancel_spawns()
	_enter(Phase.BOSS)
	var scene := _boss_scene(boss_path)
	_boss_model_ready(boss_id)
	# Mutateur Double Boss : plusieurs boss, chacun à PV réduits (crochets boss_count, boss_health_mult)
	var twins := maxi(int(server.mutator_hook("boss_count", 1.0)), 1) - 1
	if twins > 0:
		hp_mult *= server.mutator_hook("boss_health_mult", 1.0)
	boss = scene.instantiate() as Node3D
	boss.set("xp_scale", xp_scale)
	boss.set("health_multiplier", hp_mult)
	boss.set("damage_scale", dmg_mult)
	boss.set("arena_edge", boss_arena_edge())
	var pos := _pick_spawn_position(_boss_is_final)   # tiré même s'il ne sert pas : le flux de hasard reste le même
	# Entrée par la porte de forge (Contremaître, C2) : le boss se tient devant la porte de l'arène
	var at_door: Variant = BossDoorArrival.exit_position(GameData.get_domain("bosses").get(boss_id, {}), get_tree())
	if at_door is Vector3:
		pos = to_local(at_door)
	boss.position = pos + Vector3(0.0, 0.3, 0.0)
	add_child(boss)
	boss.connect("died", _on_boss_died)
	lock_revives_on_phase_change(boss, server)
	server.run_stats.note_boss_spawn(server.clock())
	boss_spawned.emit(boss)
	# Apparition du boss (2026-11-27) : son énergétique à sa position
	Audio.play("boss_spawn", boss.global_position)
	_spawn_twin_bosses(scene, twins, hp_mult, dmg_mult, xp_scale)


func _on_boss_died(_b: Node3D) -> void:
	if practice:
		_enter(Phase.PREP)   # Entraînement : ni récompense ni victoire, on invoque le suivant
		return
	if _boss_fight_continues(_b):
		return   # Double Boss : il reste un boss en vie
	_cancel_spawns()
	server.run_stats.note_boss_kill(server.clock())
	server.register_kill(_boss_is_final)
	if _boss_is_final:
		server.win()
		return
	# Boss de mi-parcours : récompense épique, puis la partie reprend
	LootPickup.drop_for_boss(self, server, _b, current_wave)   # butin au sol, attiré tout de suite
	_next_wave_after_boss = true
	for gem in get_tree().get_nodes_in_group("xp_gem"):
		gem.set("magnetized", true)
	if not server.is_solo():
		# Coop / PVP : une récompense pour CHAQUE héros, mort ou vivant (sa réserve s'ouvre seule s'il est à terre)
		for h in server.heroes():
			if is_instance_valid(h):
				server.reserve_offer(server.slot_of_hero(h), true)
	else:
		var ui := get_parent().get_node_or_null("LevelUpUI")
		if ui and ui.has_method("open_boss_offer"):
			# Le temps de voir la dépouille s'écraser et la gerbe de victoire (retour de Juan David, 2026-12-10)
			var wait := float(GameData.get_domain("feedback").get("boss_death", {}).get("offer_delay_s", 0.0))
			if wait > 0.0:
				get_tree().create_timer(wait, false).timeout.connect(func() -> void:
					if is_instance_valid(ui):
						ui.call("open_boss_offer"))
			else:
				ui.call_deferred("open_boss_offer")
	_enter(Phase.BREAK)


# --- Mode Entraînement (outil de test, éditeur seulement) -------------------------------

## Invoque le boss `boss_id` (`PracticeRules.BOSSES`) à PV et dégâts normaux ; celui déjà là est retiré d'abord.
## Sans effet hors du mode Entraînement. Exemple : `practice_spawn_boss("grand_recycleur")`.
func practice_spawn_boss(boss_id: String) -> void:
	if not practice or game_over:
		return
	practice_clear_boss()
	_boss_is_final = false
	get_tree().call_group(&"boss_door", "repair")   # chaque invocation rejoue l'entrée complète
	_spawn_boss(boss_id, 1.0, 1.0)


## Retire le boss présent (mort sans butin ni XP, `died_by_hero` faux). Sans effet hors du mode Entraînement.
func practice_clear_boss() -> void:
	if not practice:
		return
	for b in get_tree().get_nodes_in_group("boss"):
		if is_instance_valid(b) and not bool(b.get("is_dead")) and b.has_method("_die"):
			b.call("_die", false)
	_enter(Phase.PREP)


func _open_practice_panel() -> void:
	var panel: CanvasLayer = load("res://src/ui/practice_panel.gd").new()
	panel.name = "PracticePanel"
	panel.set("wave_manager", self)
	get_parent().add_child.call_deferred(panel)   # l'arène peut encore installer ses enfants


# --- Morts, réapparitions, fin de partie ----------------------------------------------

## Écouteur XP (GDD Combat R11 : killed → butin d'XP). Serveur seul.
func _on_combat_killed(victim: Object, _killer: Object) -> void:
	if rounds != null:
		return   # Manches de la Faille : le Gardien ne laisse ni XP ni butin (offres entre deux manches seulement)
	if Rng.is_authority() and is_instance_valid(victim) and victim.has_method("drop_xp"):
		victim.call("drop_xp")
		if victim is Node3D and victim.get_parent() == self and not victim.is_in_group("boss"):
			LootPickup.drop_for_kill(self, server, victim as Node3D, current_wave)   # crédité au ramassage


func _on_enemy_died(enemy: Node3D) -> void:
	# Audit 2026-12-04 point 57 : une chute hors de l'arène n'est pas un kill (ni compteur ni série)
	if not is_instance_valid(enemy) or enemy.get("died_by_hero") != false:
		server.register_kill()
	enemy_killed.emit(enemy)


## Abandon volontaire (menu pause) : compte comme une défaite en solo (GDD Profil R9). Coop / PVP (plan multijoueur
## E06b) : seul le joueur de ce poste quitte la partie (`MatchServer.abandon(slot)`, emplacement retenu au démarrage),
## les autres continuent ; rien si ce joueur est déjà parti (jamais la fin de partie de tous).
func abandon() -> void:
	if _replica:
		return   # invité réseau : quitter l'arène ferme la session, qui prévient l'hôte (NetSession > _rpc_bye)
	if server.is_solo():
		server.abandon()
		return
	if _local_slot < 1 or server.has_left(_local_slot):
		return
	server.abandon(_local_slot)


# --- Suspension (solo, entre deux vagues) — GDD Profil R10 – R12, F4 ----------------------------------

func can_suspend() -> bool:
	return not practice and server != null and not game_over and (phase == Phase.BREAK or phase == Phase.PREP) \
		and not server.respawn_pending() and not server.offer_open and server.heroes().size() == 1 and server.is_solo()


## Carte de la partie : métadonnée `map_id` de la racine de la scène (« radome » pour `radome_arena.tscn`), « cour »
## par défaut (arena.tscn, scènes de test).
func map_id() -> String:
	var root := get_parent()
	return str(root.get_meta(&"map_id", "cour")) if root != null else "cour"


## Bord de l'arène pour les boss qui raisonnent en carré : `boss_arena_edge` de la carte (carré inscrit dans une arène
## ronde), sinon le demi-côté + 3 m (Cour).
func boss_arena_edge() -> float:
	return float(cfg.get("boss_arena_edge", float(cfg.get("arena_half_size", 27.0)) + 3.0))


func suspend() -> bool:
	if not can_suspend():
		return false
	var data := {
		"data_version": GameData.data_version, "content_hash": GameData.content_hash,
		"seed": Rng.master_seed(), "mode": mode, "hero": str(_player.get("hero_id")), "map": map_id(),
		"difficulty": str(cfg.get("difficulty", "normal")),
		"rng": Rng.snapshot(), "wave": current_wave, "elapsed": elapsed, "kills": kills,
		"lives": lives_left, "mid_index": _mid_index, "used_mid": _used_mid_bosses,
		"final_started": _final_started, "normal_streak": _normal_streak, "last_special": _last_special,
		"next_wave_after_boss": _next_wave_after_boss, "anchor_cursor": _anchor_cursor, "gates_prev": _prev_gate_ids.duplicate(),
		"gates_next": _next_gate_ids.duplicate(),
		"rerolls_used": server.rerolls_used, "damage_dealt": server.damage_dealt,
		"damage_sources": server.damage_sources(1),
		"forge": server.forge_state(), "mutators": server.mutators.snapshot(),
		"player": _player.call("save_state"),
		"events": events.call("snapshot") if events else {},
		"rift": rift.call("snapshot") if rift else {},
		"boss_observer": boss_observer.call("snapshot") if boss_observer else {},
		"saved_at": Time.get_datetime_string_from_system(true),
	}
	data["run_stats"] = server.run_stats.to_dict()   # mesures des objectifs de maîtrise (Méta-progression)
	if not ProfileService.save_suspend(data):
		return false
	server.freeze_for_suspend()
	return true


func _restore(data: Dictionary) -> void:
	Rng.restore(data["rng"])
	current_wave = int(data.get("wave", 0))
	server.run_stats.from_dict(data.get("run_stats", {}))
	server.run_stats.note_wave(current_wave)
	server.restore({"tick": int(float(data.get("elapsed", 0.0)) * MatchServerScript.TICKS_PER_SECOND),
			"kills": int(data.get("kills", 0)), "damage_dealt": int(data.get("damage_dealt", 0)),
			"damage_sources": data.get("damage_sources", {}), "respawns_used": server.respawns_total() - int(data.get("lives", 2)),
			"rerolls_used": int(data.get("rerolls_used", server.rerolls_total() - int(data.get("rerolls", server.rerolls_total())))),
			"forge": data.get("forge", {}), "mutators": data.get("mutators", server.mutators.snapshot())})
	_mid_index = int(data.get("mid_index", 0))
	_used_mid_bosses = (data.get("used_mid", []) as Array).duplicate()
	_final_started = bool(data.get("final_started", false))
	_normal_streak = int(data.get("normal_streak", 0))
	_last_special = bool(data.get("last_special", false))
	_next_wave_after_boss = bool(data.get("next_wave_after_boss", false))
	_anchor_cursor = int(data.get("anchor_cursor", 0))
	_prev_gate_ids.assign((data.get("gates_prev", []) as Array).map(func(i: Variant) -> int: return int(i)))
	# portes déjà annoncées au moment de la sauvegarde : reprises telles quelles (aucun nouveau tirage)
	_close_gates()
	_next_gate_ids.assign((data.get("gates_next", []) as Array).map(func(i: Variant) -> int: return int(i)))
	if events:
		events.call("restore", data.get("events", {}))   # pactes reposés avant les PV sauvegardés
	if rift:
		rift.call("restore", data.get("rift", {}))
	if boss_observer:
		boss_observer.call("restore", data.get("boss_observer", {}))
	_player.call("load_state", data.get("player", {}))
	if current_wave == 0:
		_enter(Phase.PREP)
		return
	wave_started.emit(current_wave, total_waves())
	# La partie reprend sur une pause, puis la vague suivante (ou le boss prévu)
	_enter(Phase.BREAK)


# --- Mutateur Double Boss (GDD Mutateurs de partie R3, Edge Case coop) ---------------------------------

## Boss encore en vie du combat en cours (un seul hors Double Boss)
var _fight_bosses: Array[Node3D] = []


## Fait apparaître `count` boss jumeaux du boss courant, avec les mêmes réglages (PV déjà réduits).
## L'échelle coop est appliquée une seule fois, par chaque boss, sur ses propres PV.
func _spawn_twin_bosses(scene: PackedScene, count: int, hp_mult: float, dmg_mult: float, xp_scale: int) -> void:
	_fight_bosses = [boss]
	for i in count:
		var twin := scene.instantiate() as Node3D
		twin.set("xp_scale", xp_scale)
		twin.set("health_multiplier", hp_mult)
		twin.set("damage_scale", dmg_mult)
		twin.set("arena_edge", boss_arena_edge())
		twin.position = _pick_spawn_position(false) + Vector3(0.0, 0.3, 0.0)
		add_child(twin)
		twin.connect("died", _on_boss_died)
		lock_revives_on_phase_change(twin, server)
		_fight_bosses.append(twin)


## Coop (GDD Multijoueur PVE M5) : pas de réanimation pendant un changement de phase du boss `b`. Callable lié au
## serveur (connexion retirée d'elle-même quand l'un des deux est libéré).
static func lock_revives_on_phase_change(b: Node, match_server: Node) -> void:
	if b.has_signal("phase_changed") and match_server != null:
		b.connect("phase_changed", Callable(match_server, "lock_revives").unbind(1))


## Vrai tant qu'un autre boss du combat est en vie : la mort de `dead` compte comme un kill mais ne
## conclut pas le combat. La barre de boss passe au survivant.
func _boss_fight_continues(dead: Node3D) -> bool:
	_fight_bosses = _fight_bosses.filter(func(b: Node3D) -> bool:
		return b != dead and is_instance_valid(b) and not bool(b.get("is_dead")))
	if _fight_bosses.is_empty():
		return false
	server.register_kill(false)
	if dead == boss:
		boss = _fight_bosses[0]
		boss_spawned.emit.call_deferred(boss)
	return true
