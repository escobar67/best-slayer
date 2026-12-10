extends CharacterBody3D
## Best Slayer — contrôleur du joueur.
## Déplacement, saut, dash invulnérable, combo x3, Lame boomerang (clic droit),
## points de vie, expérience, objets et leurs effets spéciaux.
## Réglages de base : Inspecteur de Godot. Objets et progression : dossier data/.

const HeroLeanScript := preload("res://src/gameplay/player/hero_lean.gd")
const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")
const ObsidianShard := preload("res://src/vfx/obsidian_shard.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")
const HeroMovement := preload("res://src/gameplay/player/hero_movement.gd")
const RustMarksScript := preload("res://src/gameplay/player/rust_marks.gd")
const PlayerOutline := preload("res://src/core/player_outline.gd")
const HeroReadability := preload("res://src/vfx/hero_readability.gd")
const Rng := preload("res://src/core/rng.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const StatFormulas := preload("res://src/gameplay/stats/stat_formulas.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const AimAssistRules := preload("res://src/gameplay/player/aim_assist_rules.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterKit := preload("res://src/gameplay/player/roster_kit.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const HeroEntrance := preload("res://src/gameplay/player/hero_entrance.gd")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const TripoSwap := preload("res://src/gameplay/player/tripo_swap.gd")
const UltimateGauge := preload("res://src/gameplay/player/ultimate_gauge.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")
const ItemPickupFx := preload("res://src/vfx/item_pickup_fx.gd")
const TransformationAura := preload("res://src/vfx/transformation_aura.gd")
const HeroLight := preload("res://src/vfx/hero_light.gd")
const HeroAccent := preload("res://src/vfx/hero_accent.gd")

## Fiche du héros (GDD Héros & compétences) : assets/data/heroes/<id>.json
@export var hero_id := "fantassin"
@export var use_roster_selection := false
var _roster_kit: RefCounted

signal dashed(direction: Vector3)
signal jumped
signal landed
signal attacked(combo_step: int)
signal skill_used
signal health_changed(current: float, maximum: float)
signal xp_changed(xp: int, needed: int, level: int)
signal leveled_up(level: int)
signal item_added(item: Dictionary)
## Transformation de build gagnée (GDD Objets & raretés R14, R15) : {id, kind, name, sub, color, stats, special}.
signal transformation_gained(info: Dictionary)
signal died
signal respawned
signal ultimate_changed(value: float, maximum: float)
signal ultimate_windup(duration: float)
signal ultimate_used

## Couleur d'énergie du Fantassin (bible §5 : fissures turquoise)
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HERO_ENERGY := Color(0.25, 0.95, 0.85)
## Attaques spéciales : "dash" (attaque en dash), "plunge" (attaque sautée plongeante)
signal special_attack(kind: String)
## Coup reçu qui fait reculer le héros (pas les dégâts « doux », ni ceux parés) : `origin` = d'où vient le coup,
## `knockback` = recul (m/s). Lu par `HeroAnimator` pour la réaction par direction (audit AAA 2026-12-09, constat 9).
signal hurt(origin: Vector3, knockback: float)
signal plunge_landed(hits: int)
signal combo_cue(kind: String)
## Esquive au dernier moment : un vrai coup ennemi a été évité pendant le dash (`hero_controller.json > read_dodge`).
signal read_dodge

@export_group("Vie")
@export var max_health := 100.0
## GDD Combat F6 : touché ⇒ étourdi 15 ticks, invulnérable 36 ticks depuis l'impact (60 Hz)
@export var hurt_iframes_ticks := 36
@export var hurt_stagger_ticks := 15
## F5 : décélération du recul (m/s²)
const KNOCKBACK_DECEL := 30.0
## Vitesse du retour du champ de vision (1/s) ; vraie valeur : `hero_controller.json > dash > fov_lerp_k` (audit, point 52)
var fov_lerp_k := 12.0

@export_group("Déplacement")
@export var move_speed := 7.0
@export var acceleration := 60.0
@export var air_control := 0.4
@export var jump_velocity := 8.0
@export var gravity_multiplier := 2.2
@export var turn_speed := 14.0

@export_group("Dash")
@export var dash_speed := 24.0
@export var dash_duration := 0.16
@export var dash_cooldown := 0.7
@export var dash_fov_kick := 12.0

@export_group("Attaque")
@export var combo_damage: Array[float] = [10.0, 10.0, 22.0]
@export var combo_knockback: Array[float] = [4.0, 4.0, 12.0]
@export var attack_range := 2.8
@export var attack_half_angle_deg := 70.0
@export var attack_duration := 0.24
@export var combo_window := 0.4
@export var attack_move_factor := 0.35

@export_group("Compétence : Lame boomerang (clic droit)")
@export var skill_cooldown := 4.0
## Part du temps de recharge restant rendue quand on rattrape la lame
@export var skill_catch_refund := 0.5
@export var skill_damage := 12.0
@export var skill_range := 13.0

@export_group("Caméra")
@export var mouse_sensitivity := 0.0025
## Tangage de départ si une scène l'impose ; sinon hero_controller.json > camera.pitch_deg (NAN = données).
@export var start_pitch_deg := NAN
@export var pitch_min_deg := -60.0
@export var pitch_max_deg := 35.0
@export var shake_strength := 0.35

@onready var body: Node3D = $Body
@onready var pivot: Node3D = $CameraPivot
@onready var spring_arm: SpringArm3D = $CameraPivot/SpringArm3D
@onready var camera: Camera3D = $CameraPivot/SpringArm3D/Camera3D

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")
var health := 0.0
var level := 1
var xp := 0
## Objets possédés : id -> nombre d'exemplaires
var inventory := {}
## Effets spéciaux actifs : nom -> nombre d'exemplaires
var specials := {}
## Bloc de stats (ADR-0008) : seul point d'entrée pour modifier une stat (objets, niveaux, séries, mutateurs…)
var stat_block: RefCounted
## Registre « déjà touché » de l'attaque en cours (ADR-0004)
var _swing_hits: RefCounted = HitRegistry.new()
var _swing_cut_done := false
var is_dashing := false
var is_attacking := false

var _progression: Dictionary
var _dead := false
## Vrai si la dernière réapparition est une relève par un allié (lu par HeroEntrance).
var last_respawn_revived := false
var _entrance: Node
## Caméra cinématique des séquences (héros local seulement, 2026-11-25, `src/gameplay/camera/sequence_camera.gd`).
var _seq_cam: Node
## Verrou des commandes de l'arrivée (ticks restants, `begin_entrance`). Ne se décompte pas tant que l'arrivée attend
## derrière l'écran de chargement ; la caméra de séquence rend l'image PILE quand il tombe à 0.
var _entrance_lock_ticks := 0
var _hurt_ticks := 0
var _stagger_ticks := 0
var _dash_ticks_left := 0
var _ram_armed := false
var _ram_cfg: Dictionary = {}
## GDD Contrôleur : dash en ticks (9 par défaut), un seul dash aérien rechargé à l'atterrissage, coyote time
@export var dash_ticks := 9
var _air_dash_used := false
var _ticks_since_floor := 0
## Attaque en dash / attaque plongeante (données : fantassin.json « dash_attack », « plunge »)
var _special_kind := ""
var _ticks_since_dash := 999
var _plunging := false
## Ticks de suspension restants avant la chute de l'estoc plongeant (`plunge > windup_ticks`, 0 = chute immédiate)
var _plunge_windup := 0
var _plunge_recover := 0
var _dash_attack_cfg := {"damage": 20.0, "knockback": 10.0, "strike_ticks": 10, "strike_speed": 26.0, "hit_radius": 1.3, "recover_ticks": 8, "window_ticks": 6}
var _plunge_cfg := {"damage": 20.0, "knockback": 10.0, "radius": 2.6, "fall_speed": 24.0, "recover_ticks": 14}
var _jumped_since_floor := false
## Lévitation (héros qui flottent, ex. Sévère) : réglages `levitation` du héros ; vide pour les autres.
var _levitation := {}
var _air_cast_left := 0
var _air_cast_tick := 0
var _air_cast_used := false
## Durées du héros en TICKS (plan multijoueur E18b : l'invité et l'hôte comptent les mêmes ticks, sans dérive de
## flottants). Recharge du dash restante ; `_dash_cooldown_left` la lit et l'écrit en secondes (objets, augments, tests),
## arrondie au tick supérieur : une recharge de 0,7 s dure 42 ticks.
var _dash_cd_ticks := 0
## Ticks écoulés depuis le DÉBUT du dernier dash (borné) : sert au plancher de F4 pour les réductions de recharge
## (Sablier). Audit du 2026-12-04, point 58.
var _dash_age_ticks := 999
## Mémoire d'entrée (GDD Contrôleur F7, `hero_controller.json > input > buffer_seconds`) : ticks pendant lesquels un
## appui sur dash ou saut reste valable s'il ne pouvait pas partir tout de suite (recharge, étourdissement, coup).
## Audit du 2026-12-04, point 5.
var _dash_buffer := 0
var _jump_buffer := 0
var _dash_cooldown_left: float:
	get:
		return float(_dash_cd_ticks) / TICKS_PER_SECOND
	set(value):
		_dash_cd_ticks = _cooldown_ticks(value)
var _dash_direction := Vector3.FORWARD
var _attack_dir := Vector3.FORWARD
## Visée au viseur fixe (2026-12-02) : lacet et tangage de la dernière trame (`InputFrame.aim_yaw`, `aim_pitch`), et
## direction 3D du coup en cours (`_attack_dir` reste à plat : corps, ruées, effets au sol).
var aim_yaw := 0.0
var aim_pitch := 0.0
var _aim_dir := Vector3.FORWARD
var _attack_buffered := false
var _dash_strike_connected := false
var _manual_recall := false
var _return_cut_ticks := 0
var _return_cut := false
## Estoc chargé armé (combos de l'audit des héros 2026-12-05) : multiplicateur du bonus de rappel du coup en cours
var _return_cut_mult := 1.0
## Rattrapage en dash : ticks pendant lesquels le clic suivant est le finisher (0 = fermé)
var _dash_catch_ticks := 0
## Estoc chargé armé : la ruée est invulnérable tant qu'il lui reste plus de ticks que ce seuil (−1 = jamais)
var _lunge_invuln_above := -1
## Estoc chargé armé : ticks d'invulnérabilité à donner à la prochaine ruée (`start_lunge`)
var _lunge_invuln_pending := 0
## Bélier blindé (Brèche) : stock de garde emporté par le dash en cours, ajouté à l'onde d'arrivée
var _ram_stock := 0.0
## Rupture chargée (Brèche) : ticks pendant lesquels un clic lance aussitôt la Rupture (0 = fermé)
var _rupture_ticks := 0
## Ancre de rempart (Brèche) : point de convergence visé par la plongée en cours (INF = aucun)
var _plunge_anchor := Vector3.INF
## Sceau porté (Sévère) : la Comète en cours a déjà entraîné le Sceau
var _seal_carried := false
## Le coup de combo en cours a touché au moins un ennemi (Lame montante après un finisher qui touche)
var _swing_landed := false
var _pending_combo_link := ""
var _combo_link := ""
var _combo_step := -1
## Variante du coup en cours : « pause » = finisher après une pause (Moulinet, Talon à retardement)
var _variant := ""
## Combos avancés (clic maintenu, saut pendant le combo, finisher « pause », piqué, échos) : hero_moves.gd
var _moves: RefCounted
## Ruée en cours (attaque en dash ou coup chargé) : réglages et point de départ
var _strike_cfg: Dictionary = {}
var _strike_from := Vector3.ZERO
## Direction de la plongée (faille de la Chute du rempart)
var _plunge_dir := Vector3.FORWARD
## Combos avancés : le dernier coup joué est un coup du combo de base (saut pendant le combo permis), et le 2e coup
## du combo vient de se terminer au sol (finisher « pause » permis). Effacés par dash, ruée, plongée, piqué, mort.
var _combo_hit_live := false
var _pause_ready := false
## Direction voulue du tick en cours (Bond du bélier)
var _last_input_dir := Vector3.ZERO
## Déroulé de l'attaque en ticks (GDD Combat F3/F4)
var _attack_runner: RefCounted = AttackRunner.new()
var _attack_phases: Array = AttackRunner.DEFAULT_PHASES
var _finisher_phases: Array = AttackRunner.DEFAULT_FINISHER_PHASES
var _base_fov := 75.0
var _was_on_floor := true
var _shake := 0.0
## Secousse (bruit lisse, F2) et coup de caméra directionnel des coups du héros, lus dans feedback.json (2026-12-03).
var _shake_model: RefCounted = null
var _kick: RefCounted = null
## Plan d'ultime (2026-11-25) : zoom pendant la préparation, éjection et coup de lentille à la frappe ; réglages par
## héros dans `heroes/<héros>.json > vfx > aaa > ult_camera` (absent = pas de plan). Caméra locale seulement.
var _cast_cam := CastCamera.new()
var _screen_punch: CanvasLayer
var _body_mat: StandardMaterial3D
var _slash_side := 1.0
const SwordArc := preload("res://src/vfx/sword_arc.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const CastCamera := preload("res://src/gameplay/player/cast_camera.gd")
const ShakeModel := preload("res://src/core/feedback/shake_model.gd")
const CameraKickModel := preload("res://src/core/feedback/camera_kick_model.gd")
const SequenceCamera := preload("res://src/gameplay/camera/sequence_camera.gd")
const ScreenPunch := preload("res://src/vfx/screen_punch.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const WeaponAura := preload("res://src/vfx/weapon_aura.gd")
const SWORD_MODEL := preload("res://assets/models/weapons/wpn_epee_fantassin.glb")
const ENERGY_BLADE_SHADER := preload("res://assets/shaders/energy_blade.gdshader")
## Énergie bleue de l'épée du Fantassin (trace des coups, aura de la lame)
const SWORD_ENERGY := Color(0.22, 0.72, 1.0)
var _sword_energy: StandardMaterial3D
var _weapon_aura: ShaderMaterial
var _sword_pulse: Tween
var _sword_glow_rest := 0.7
var _sword_mesh: MeshInstance3D
## Rallonge d'énergie au bout de l'épée (augment et forge « Rallonge d'énergie »).
var _sword_extension: MeshInstance3D
var _extension_aura: ShaderMaterial
## Largeur de la rallonge à sa base (repère de l'épée) : largeur de la lame là où sa pointe commence.
var _extension_width := 0.0
## Milieu de la lame (x local) là où la rallonge commence : elle y est posée, puis penche vers la pointe.
var _extension_base_x := 0.0
## Attaque en dash (« percée ») : le héros garde l'élan du dash et traverse les ennemis
var _strike_ticks_left := 0
var _strike_recover := 0
## Recharge de la compétence restante, en ticks (E18b) ; `_skill_cooldown_left` en secondes.
var _skill_cd_ticks := 0
var _skill_cooldown_left: float:
	get:
		return float(_skill_cd_ticks) / TICKS_PER_SECOND
	set(value):
		_skill_cd_ticks = _cooldown_ticks(value)
var _boomerangs: Array[Node3D] = []
var _hits_for_chain := 0
## Légendaire « Cape du Dernier Souffle » (Second souffle) : kills restants avant que la cape se réarme (0 = prête),
## temps de riposte restant et soin déjà rendu pendant la riposte en cours.
var _breath_kills_left := 0
## Riposte restante, en ticks (E18b) ; `_riposte_left` en secondes.
var _riposte_ticks := 0
var _riposte_left: float:
	get:
		return float(_riposte_ticks) / TICKS_PER_SECOND
	set(value):
		_riposte_ticks = _cooldown_ticks(value)
var _riposte_healed := 0.0
## Esquive au dernier moment (`hero_controller.json > read_dodge`, 2026-12-02) : ce dash a déjà été lu ; ticks restants
## du coup renforcé ; vrai quand un coup renforcé a touché pendant ce tick (le bonus tombe au tick suivant : toutes
## les cibles du même coup en profitent).
var _read_this_dash := false
var _read_ticks := 0
var _read_spent := false
## Légendaire « Tempête d’Emprise » : ticks pendant lesquels les éclats d’Emprise ne remplissent pas la jauge.
var _burst_gain_lock_ticks := 0
## Plafond de réduction de recharge qu'il reste au lancer de lame en cours (< 0 = pas de plafond).
var _rust_cut_left := -1.0
var hero := {}
## Objets choisis, dans l'ordre (pour la suspension)
var picked_items: Array = []
## Transformations gagnées pendant la partie (identifiants, ordre d'obtention).
var transformations: Array = []
var _transfo_aura: Node3D
## Vrai pendant la reprise d'une partie suspendue : les objets sont rejoués sans effet ni son.
var _replaying_items := false
## Bastion (`bulwark_pulse`) : tick de simulation à partir duquel l'onde peut repartir.
var _bulwark_ready_tick := 0
## Instants (ms) des textes de prise d'objet encore visibles : présentation seulement, pour les empiler.
var _pickup_text_ms: Array[int] = []
## Jauge d'ultime (modèle pur, GDD F2) ; `ult_charge` reste la valeur lue par le HUD et la suspension.
var _ult: RefCounted = UltimateGauge.new()
var ult_charge: float:
	get:
		return _ult.charge
	set(value):
		_ult.set_charge(value)
## Préparation de l'ultime en ticks (E18b ; −1 : aucune) : l'ultime part au tick où le compte passe sous 0, comme
## l'ancien compte en secondes (0,3 s → 18 ticks, départ au 19e). `_ult_windup_left` en secondes (−1,0 : aucune).
var _ult_windup_ticks := -1
var _ult_windup_left: float:
	get:
		return -1.0 if _ult_windup_ticks < 0 else float(_ult_windup_ticks) / TICKS_PER_SECOND
	set(value):
		_ult_windup_ticks = -1 if value < 0.0 else floori(value * TICKS_PER_SECOND + TICK_EPSILON)
## Ticks de simulation par seconde (ADR-0006 : 60 Hz fixes).
const TICKS_PER_SECOND := 60.0
## Marge des conversions secondes → ticks : 0,7 × 60 = 41,999… compte 42 ticks, pas 43.
const TICK_EPSILON := 0.000001


## Recharge de `seconds` secondes en ticks : le premier tick où l'ancien compte en secondes atteignait 0 (arrondi
## supérieur). Exemple : 0,595 s → 36 ticks. Pure.
static func _cooldown_ticks(seconds: float) -> int:
	return maxi(0, ceili(seconds * TICKS_PER_SECOND - TICK_EPSILON))


func _ready() -> void:
	add_to_group("player")
	_setup_input_map()
	load_controller_settings()
	hero_id = Roster.valid_id(MatchSettings.hero if use_roster_selection else hero_id)
	_load_hero()
	_moves = HeroMoves.new(self, hero_id, hero.get("combos", {}), Roster.COLORS.get(hero_id, Color.WHITE))
	_ult.changed.connect(func(value: float, maximum: float) -> void: ultimate_changed.emit(value, maximum))
	_ult.filled.connect(func() -> void: _flash(Color(1.0, 0.6, 0.15)))
	# Dash propre au héros (fiche JSON > dash) ; l'attaque en dash vient de la fiche (> dash_attack, fusionnée au chargement)
	var hero_dash: Dictionary = hero.get("dash", {})
	if hero_dash.has("speed"):
		dash_speed = float(hero_dash["speed"])
		dash_ticks = int(hero_dash.get("ticks", dash_ticks))
	if hero_id == "breche":
		_ram_cfg = hero_dash
	var model := get_node_or_null("Body/Model")
	if hero_id == "fantassin" and model != null:
		# Modèle Tripo du Fantassin (version retenue), clips cuits sur son squelette (tripo_swap.gd)
		model = TripoSwap.replace_model(model as Node3D)
	if hero_id != "fantassin":
		_roster_kit = RosterKit.new(self, hero_id, hero)
		var scene: PackedScene = Roster.MODELS[hero_id]
		var visual := scene.instantiate() as Node3D
		if model != null:
			body.remove_child(model)
			model.queue_free()
		visual.name = "Model"
		body.add_child(visual)
		_model_mats = Toon.stylize(visual, _look({"outline": 0.009, "rim": 0.38}))
		_attach_weapon_auras(visual)
		if hero_id == "severe":
			_roster_kit.setup_crescents(visual)
		$DashTrail.set_model(visual, Roster.COLORS[hero_id])
		# Sévère et Brèche en rendu AAA : leurs propres traînes (comète de feu ; front du Bélier et traîne ivoire)
		# remplacent les images rémanentes communes (sur Brèche, ses grands remparts couvraient le bas de l'écran)
		$DashTrail.set("active", not ((hero_id == "severe" and SevereFx.enabled(self) and SevereFx.aaa())
			or (hero_id == "breche" and BrecheFx.enabled(self) and BrecheFx.aaa())))
		var roster_animator := RosterAnimator.new()
		roster_animator.name = "RosterAnimator"
		add_child(roster_animator)
		roster_animator.setup(self, visual, _roster_kit)
	elif model != null:
		_model_mats = Toon.stylize(model, _look({"outline": 0.012, "rim": 0.6, "rim_tint": 0.25}))
		_fit_sword(model)
		var animator := preload("res://src/gameplay/player/hero_animator.gd").new()
		animator.name = "HeroAnimator"
		add_child(animator)
		animator.setup(self, model)
		# Cape vivante (2026-11-27, présentation seule) : chaînes à ressort du GLB v27, `fantassin.json > cape`
		CapeVivante.install(model, hero.get("cape", {}))
	# Liseré d'accent : contre-jour à la couleur du héros, qui n'éclaire que son modèle (audit AAA constat 5, hero_accent.gd)
	var shown := get_node_or_null("Body/Model") as Node3D
	if shown != null:
		HeroAccent.install(self, shown, hero.get("look", {}) as Dictionary)
	_entrance = HeroEntrance.new()
	_entrance.name = "HeroEntrance"
	add_child(_entrance)
	_entrance.call("setup", self, body)
	# Penché du corps dans l'élan, le freinage et les virages (2026-12-08, présentation seule, hero_lean.gd)
	var lean := HeroLeanScript.new()
	lean.name = "HeroLean"
	add_child(lean)
	lean.call("setup", self)
	Combat.events().killed.connect(_on_combat_killed)
	Combat.events().hit_landed.connect(_on_hit_landed_for_ult)
	Combat.events().interrupted.connect(_on_combat_interrupted)
	if hero_id == "demain_9":
		Combat.events().hit_landed.connect(_on_runner_hit)
	if is_local:
		# Plans de caméra des arrivées, morts et relèves : seulement pour CE joueur (un allié n'en déclenche aucun ici)
		_seq_cam = SequenceCamera.new()
		add_child(_seq_cam)
		_seq_cam.call("setup", self, camera, body, _entrance)
		_local_input = LocalInputScript.new()
		_local_input.name = "LocalInput"
		_local_input.hero = self
		add_child(_local_input)
		# Héros local arrivé après un héros distant qui a rendu la caméra (plan multijoueur E03a) : il la reprend.
		# Sans effet quand une caméra est déjà courante (solo : la sienne ; hub, menus, captures : la leur).
		if get_viewport() != null and get_viewport().get_camera_3d() == null:
			camera.make_current()
		# Voir son héros dans la mêlée (2026-11-23) : contour, silhouette, caméra et barres de vie, côté affichage
		var readability := HeroReadability.new()
		readability.name = "HeroReadability"
		readability.setup(self)
		add_child(readability)
	else:
		# Héros distant ou bot (plan multijoueur E03a) : ni clavier, ni souris capturée, ni caméra courante. S'il est
		# entré le premier dans l'arbre, sa caméra a pu devenir courante : elle passe la main (au héros local).
		camera.current = false
	_build_shake_models()
	shake_strength = float(_shake_model.max_offset) * float(_setting_gameplay("screen_shake", 1.0))
	_progression = GameData.get_domain("progression")
	_build_stat_block()
	health = max_health
	if hub_mode:
		ult_charge = ult_max()
	spring_arm.add_excluded_object(get_rid())
	var cam_cfg: Dictionary = GameData.get_domain("hero_controller").get("camera", {})
	var pitch := start_pitch_deg if not is_nan(start_pitch_deg) else float(cam_cfg.get("pitch_deg", -10.0))
	spring_arm.rotation.x = deg_to_rad(clampf(pitch, pitch_min_deg, pitch_max_deg))
	_apply_camera_settings()
	var settings := get_node_or_null("/root/Settings")
	if settings != null:
		settings.video_changed.connect(_apply_camera_settings)
	_body_mat = ($Body/Mesh as MeshInstance3D).get_surface_override_material(0) as StandardMaterial3D


## Entrées (ADR-0010)
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Toon := preload("res://src/core/toon.gd")
var _model_mats: Array[BaseMaterial3D] = []
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")
const LocalInputScript := preload("res://src/gameplay/player/local_input.gd")
## false = héros distant ou piloté par des paquets (réseau, rejeu, bot) : aucune lecture du clavier, pas de caméra
## courante. Lu dans `_ready` : à fixer AVANT l'ajout du héros à l'arbre (plan multijoueur E03a).
@export var is_local := true
## Emplacement de joueur (1 à 4), attribué par MatchServer.register_hero ; 0 = pas encore inscrit (plan multijoueur E02b).
var slot := 0
## Réplique (invité réseau, plan multijoueur E10a) : l'hôte décide de tout ; `apply_replica_state` donne ses PV. Un héros
## répliqué ne simule rien et NetSession le place, SAUF le héros local prédit (`predicted`, E19) qui simule son mouvement.
## S'il est le héros local, sa trame d'entrées de chaque tick part vers l'hôte par le signal `replica_frame`. Posé par le
## directeur de vagues de l'invité ; toujours faux en solo et chez l'hôte.
var replica := false
signal replica_frame(frame: RefCounted)
## Réplique (E13d) : état de l'hôte montré tel quel — invulnérable, clignote, recharges du dash et de la compétence
## (parts de 0 à 1 ; −1 : rien reçu).
var _net_invulnerable := false
var _net_blink := false
var _net_dash_ratio := -1.0
var _net_skill_ratio := -1.0
## Chez l'hôte : le joueur de ce héros est coupé et peut revenir (délai de grâce, ADR-0015 §10) : héros invulnérable
## (et immobile : NetSession lui donne des trames neutres). Toujours faux en solo.
var net_absent := false
var last_frame: RefCounted
var _local_input: Node
var _frame_queue: Array = []
var _sim_tick := 0
## Chez l'hôte : tick de l'invité de la dernière trame sortie de la file (`InputFrame.origin`), renvoyé dans l'accusé de
## prédiction (E19). −1 : aucune trame d'invité appliquée.
var net_input_tick := -1

## Prédiction (invité réseau, plan multijoueur E19, ADR-0015 point 6) : ce héros LOCAL d'un invité simule son mouvement
## au tick même de l'entrée, au lieu d'attendre la position de l'hôte. Ses dégâts restent décidés par l'hôte : sans
## autorité, `Combat.apply` ne fait rien ici et `HeroKit` refuse compétence et ultime. Posé par `enable_prediction`
## (NetSession, héros listés dans net.json > prediction_heroes) ; toujours faux en solo et chez l'hôte.
var predicted := false
## Marionnette (invité réseau, retour du test coop du 2026-12-03) : héros d'un AUTRE joueur dont l'hôte envoie les
## trames (E_FRAMES). Il les rejoue au tick d'affichage pour montrer ses gestes ici (slashs, croissants de Sévère,
## coups de pied, compétences) : PRÉSENTATION SEULEMENT. Sa position reste celle de l'hôte (reposée après chaque pas),
## ses PV et ses dégâts aussi (`Combat.apply` ne fait rien sans autorité). Posé par ReplicaWorld ; faux en solo et chez
## l'hôte.
var puppet := false
## Trames de marionnette en attente au plus : au-delà, la plus ancienne est fondue dans la suivante (aucun appui perdu).
const PUPPET_FRAMES_MAX := 4
## Historique, rejeu et horloge du héros prédit (`src/net/prediction.gd`).
var prediction: RefCounted
## Source des trames du héros prédit à la place du clavier (bot du harnais réseau) ; vide : LocalInput.
var frame_source: Callable
## Stats de mouvement du héros prédit telles que l'hôte les calcule (objets, forge, pactes, ralentissements) :
## {nom de stat: valeur}. Lues par `stat` à la place du bloc local pour ces noms seulement.
var net_motion_stats := {}
var _net_acks: Array = []
var _tick_budget := 0.0
var _net_smooth_keep := 0.8
## Écart visuel restant (correction douce) et part déjà appliquée au corps et à la caméra.
var _net_offset := Vector3.ZERO
var _net_offset_applied := Vector3.ZERO
## Pas en cours du héros prédit : position au début du pas, vitesse donnée au glissement, sol avant, déplacement hors
## glissement avant lui, position juste après lui.
var _rec_from := Vector3.ZERO
var _rec_vel_in := Vector3.ZERO
var _rec_floor := false
var _rec_pre := Vector3.ZERO
var _rec_after := Vector3.ZERO
## Tick du dernier ultime lancé ici par le héros prédit (−1 : aucun) : la jauge de l'hôte n'est pas reprise pendant
## `_ult_grace_ticks` ticks, le temps qu'il reçoive l'appui (net.json > prediction_ult_grace_ticks).
var _ult_local_at := -1
## Décalage du coup du combo reçu de l'hôte, en attente de la fin du coup en cours (0 : aucun).
var _combo_resync := 0
var _ult_grace_ticks := 45
## Marge ajoutée au rayon d'un geste pour prédire son contact avec une réplique d'ennemi (net.json >
## prediction_contact_margin_m, environ le rayon d'un ennemi).
var _contact_margin := 0.45
## Avance (s) de la position d'une réplique d'ennemi pour prédire un contact : son retard d'affichage plus l'avance de
## l'invité (net.json > prediction_contact_lookahead_s).
var _contact_lookahead := 0.18
const Prediction := preload("res://src/net/prediction.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
## Chez l'hôte, héros prédit chez son invité : vrai pendant un tick sans trame reçue, le héros attend au lieu de
## répéter sa dernière trame (NetSession, E19). Toujours faux en solo.
var net_hold := false
## Chez l'hôte, héros prédit chez son invité : vrai pendant un tick où NetSession lui donne deux trames à jouer
## (rattrapage après une rafale perdue). Toujours faux en solo.
var net_extra_step := false

## Hub : aucun dégât subi (GDD Menus & hub R2)
var hub_mode := false


func is_invulnerable() -> bool:
	# La ruée invulnérable est celle du dash ; les coups chargés (Estoc, Élan) restent vulnérables (engagement)
	return hub_mode or net_absent or is_dashing or (_strike_ticks_left > 0 and _special_kind == "dash") or _hurt_ticks > 0 or _dead \
		or (_strike_ticks_left > 0 and _strike_ticks_left > _lunge_invuln_above and _lunge_invuln_above >= 0) \
		or _ult_windup_left >= 0.0 or (replica and _net_invulnerable)


func stat(key: String) -> float:
	if predicted and net_motion_stats.has(key):
		return float(net_motion_stats[key])
	return stat_block.get_stat(StringName(key))


func _build_stat_block() -> void:
	var st: Dictionary = hero.get("stats", {})
	var base := {"max_health": max_health, "armor": float(st.get("armor", 0.0))}
	for key in ["crit_chance", "knockback_resist"]:
		if st.has(key):
			base[key] = float(st[key])
	stat_block = StatCatalog.create_block(base)
	stat_block.stat_changed.connect(_on_stat_changed)


## F5 (Stats) : les PV actuels suivent le changement de PV max ; un changement de stat ne tue jamais.
func _on_stat_changed(stat_name: StringName, old_value: float, new_value: float) -> void:
	if stat_name == &"sword_reach_mult":
		_update_sword_extension()
	if stat_name != &"max_health":
		return
	var r := StatFormulas.apply_max_health_change(health, old_value, new_value)
	health = float(r["current"])
	max_health = float(r["max"])
	health_changed.emit(health, max_health)


func special_count(special: String) -> int:
	return int(specials.get(special, 0))


## Recul et tangage ajoutés à la caméra par les aides de lisibilité (mêlée, `hero_readability.gd`), présentation
## seulement : le tangage choisi par le joueur reste `spring_arm.rotation.x - camera_pitch_offset`.
var camera_extra_distance := 0.0
var _blade_ult_stop_ms := -100000
var camera_pitch_offset := 0.0
var _camera_distance := -1.0
## Vue à l'épaule (2026-11-23) : part du décalage voulu, de 1 (à l'épaule) à 0 (héros centré, mêlée).
var camera_shoulder_scale := 1.0
var _shoulder_offset := 0.0
var _shoulder_margin := 0.3
var _shoulder_k := 6.0


## Héros local : pose sur la trame la visée du viseur fixe (centre de l'écran). Le rayon de la caméra touche le décor
## ou un ennemi (sinon il s'arrête à `max_range_m`) ; le héros vise ce point depuis sa poitrine (`AimRules.aim_from`).
func _aimed(frame: RefCounted) -> RefCounted:
	if camera == null or not camera.is_inside_tree():
		return frame
	var cfg := _aim_cfg()
	var from := camera.global_position
	var dir := -camera.global_basis.z
	var reach := float(cfg.get("max_range_m", 80.0))
	var point := from + dir * reach
	var ray := PhysicsRayQueryParameters3D.create(from, point, 1 | HitQuery.LAYER_ENEMY, [get_rid()])
	var hit := get_world_3d().direct_space_state.intersect_ray(ray)
	if not hit.is_empty():
		point = hit["position"]
	var aim := AimRules.aim_from(global_position + Vector3.UP * float(cfg.get("origin_height", 1.2)), point, dir,
		float(cfg.get("min_point_m", 2.0)))
	return frame.call("with_aim", aim.x, aim.y)


func _aim_cfg() -> Dictionary:
	return GameData.get_domain("hero_controller").get("aim", {})


## Aide à la visée à la manette (viseur fixe, morceau 2 ; `AimAssistRules`, `aim > assist`) pour ce tick de stick droit
## appuyé à `stick` (0 à 1) : `{"slow": facteur de vitesse de la caméra, "pull": Vector2(lacet, tangage) de collage}`.
## Rien (`{}`) sans caméra, option coupée ou aucun ennemi visible près du centre de l'écran.
func gamepad_aim_assist(stick: float, delta: float) -> Dictionary:
	if camera == null or not camera.is_inside_tree() or not bool(_setting_gameplay("aim_assist", true)):
		return {}
	var cfg: Dictionary = _aim_cfg().get("assist", {})
	if cfg.is_empty():
		return {}
	var cam_pos := camera.global_position
	var cam_dir := -camera.global_basis.z
	var reach := float(cfg.get("max_range_m", 30.0))
	var points: Array = []
	for enemy: Node in get_tree().get_nodes_in_group("enemy"):
		var e := enemy as Node3D
		if e == null or not e.is_inside_tree() or e.get("is_dead") == true \
				or e.global_position.distance_to(global_position) > reach:
			continue
		points.append(e.global_position + Vector3.UP * float(cfg.get("target_height", 1.0)))
	var cone := float(cfg.get("cone_deg", 6.0))
	var i := AimAssistRules.pick(cam_pos, cam_dir, points, cone, reach + spring_arm.spring_length + 2.0)
	if i < 0:
		return {}
	var target: Vector3 = points[i]
	# Pas d'aide à travers un mur : la cible doit être vue depuis la caméra
	var ray := PhysicsRayQueryParameters3D.create(cam_pos, target, 1, [get_rid()])
	if not get_world_3d().direct_space_state.intersect_ray(ray).is_empty():
		return {}
	var angle := rad_to_deg(cam_dir.angle_to(target - cam_pos))
	return {"slow": AimAssistRules.slowdown(angle, cone, float(cfg.get("slow_factor", 0.55))),
		"pull": AimAssistRules.pull(AimAssistRules.error_to(cam_pos, cam_dir, target), stick,
			float(cfg.get("pull_deg_s", 14.0)), delta)}


## Tourne la caméra de `yaw` et `pitch` radians (positif = gauche, haut) sans l'inversion de l'axe vertical des options :
## sert aux corrections automatiques (aide à la visée), pas aux gestes du joueur.
func nudge_camera(yaw: float, pitch: float) -> void:
	_rotate_camera(yaw, -pitch if bool(_setting_gameplay("invert_y", false)) else pitch)


## Direction à plat de la visée (viseur fixe, morceau 2 du 2026-12-03) : compétences, charges, ultimes, plongée et
## attaque en dash partent vers le viseur, pas vers le pivot de la caméra (les deux diffèrent en vue à l'épaule). Trame
## sans visée (bot, rejeu, test d'or) : `aim_yaw` vaut le lacet du pivot, donc rien ne change.
func aim_forward() -> Vector3:
	return Vector3.FORWARD.rotated(Vector3.UP, aim_yaw)


## Distance à l'horizontale du point du sol sous le viseur, bornée à [`aim.ground_min_m`, `max_m`] : une zone posée au
## sol (Sceau de Sévère) tombe sous le viseur, sans dépasser sa portée. Viseur à l'horizontale ou vers le haut :
## `max_m` (comportement d'avant). La hauteur de la poitrine se mesure au-dessus du sol réel (Sévère qui lévite, rebord).
func aim_ground_distance(max_m: float) -> float:
	var cfg := _aim_cfg()
	var chest := global_position + Vector3.UP * float(cfg.get("origin_height", 1.2))
	var height := float(cfg.get("origin_height", 1.2))
	if is_inside_tree():
		var ray := PhysicsRayQueryParameters3D.create(chest, chest + Vector3.DOWN * 50.0, 1, [get_rid()])
		var floor_hit := get_world_3d().direct_space_state.intersect_ray(ray)
		if not floor_hit.is_empty():
			height = chest.y - float((floor_hit["position"] as Vector3).y)
	return AimRules.ground_distance(aim_pitch, height, minf(float(cfg.get("ground_min_m", 1.5)), max_m), max_m)


## Caméra : distance et hauteur depuis hero_controller.json > camera, champ de vision depuis Options > Vidéo.
func _apply_camera_settings() -> void:
	var cam_cfg: Dictionary = GameData.get_domain("hero_controller").get("camera", {})
	_camera_distance = float(cam_cfg.get("distance", spring_arm.spring_length))
	spring_arm.spring_length = _camera_distance + camera_extra_distance
	pivot.position.y = float(cam_cfg.get("pivot_height", pivot.position.y))
	_shoulder_offset = float(cam_cfg.get("shoulder_offset", 0.0))
	_shoulder_margin = float(cam_cfg.get("shoulder_wall_margin", 0.3))
	_shoulder_k = float(cam_cfg.get("shoulder_k", 6.0))
	var settings := get_node_or_null("/root/Settings")
	_base_fov = float(settings.video.get("fov", camera.fov)) if settings != null else camera.fov
	camera.fov = _base_fov


## Options de rendu « peint » du modèle : valeurs par défaut du code, remplacées par le bloc `look` des données du
## héros (outline, rim, rim_tint, brightness, glow). Exemple : `{"brightness": 1.0, "glow": 1.2}`.
func _look(defaults: Dictionary) -> Dictionary:
	return Toon.look_options(defaults, hero.get("look", {}) as Dictionary)


func _setting_gameplay(key: String, fallback: Variant) -> Variant:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return fallback
	return settings.gameplay.get(key, fallback)


func _rotate_camera(yaw_delta: float, pitch_delta: float) -> void:
	if bool(_setting_gameplay("invert_y", false)):
		pitch_delta = -pitch_delta
	pivot.rotation.y += yaw_delta
	var user_pitch := clampf(spring_arm.rotation.x - camera_pitch_offset + pitch_delta,
		deg_to_rad(pitch_min_deg), deg_to_rad(pitch_max_deg))
	set_camera_assist(camera_extra_distance, camera_pitch_offset, user_pitch)


## Aide de caméra en mêlée (`hero_readability.gd`) : `extra_distance` m ajoutés au bras, `pitch_offset` rad ajoutés au
## tangage du joueur, sans jamais sortir de [pitch_min_deg, pitch_max_deg] ; 0, 0 rend la caméra du joueur.
## `user_pitch` (interne) : tangage du joueur, par défaut celui du moment.
## Exemple : `hero.set_camera_assist(1.6, deg_to_rad(-10.0))`.
func set_camera_assist(extra_distance: float, pitch_offset: float, user_pitch := NAN) -> void:
	if is_nan(user_pitch):
		user_pitch = spring_arm.rotation.x - camera_pitch_offset
	var total := clampf(user_pitch + pitch_offset, deg_to_rad(pitch_min_deg), deg_to_rad(pitch_max_deg))
	camera_pitch_offset = total - user_pitch
	spring_arm.rotation.x = total
	camera_extra_distance = maxf(extra_distance, 0.0)
	if _camera_distance >= 0.0:
		spring_arm.spring_length = _camera_distance + camera_extra_distance


## Entrées : `LocalInput` pour le héros local ; sinon paquets injectés (réseau, rejeu, tests) via `submit_frame`.
func submit_frame(frame: RefCounted) -> void:
	_frame_queue.append(frame)


## Marionnette (`puppet`) : trame reçue de l'hôte pour ce héros, à jouer au prochain pas. File courte : en retard, la plus
## ancienne est fondue dans la suivante (ses fronts montants et ses boutons tenus sont gardés).
func submit_puppet_frame(frame: RefCounted) -> void:
	_frame_queue.append(frame)
	while _frame_queue.size() > PUPPET_FRAMES_MAX:
		var old: RefCounted = _frame_queue.pop_front()
		var nxt: RefCounted = _frame_queue[0]
		nxt.set("buttons", int(nxt.get("buttons")) | int(old.get("buttons")))
		nxt.set("held", int(nxt.get("held")) | int(old.get("held")))


## Vrai si ce héros simule ses gestes sur ce poste (solo, hôte, héros prédit, marionnette) ; faux pour une réplique qui
## ne fait que suivre l'hôte (ses effets viennent alors des événements E_HERO).
func simulates_locally() -> bool:
	return not replica or predicted or puppet


## Trame du tick : file injectée d'abord (réseau, rejeu, bots, tests), sinon le clavier/la manette du héros local.
## Sans trame ni entrée locale (paquet perdu, héros distant), la DERNIÈRE trame est répétée — direction, lacet et
## boutons tenus — sans ses fronts montants, pour ne jamais redéclencher un dash ou un saut (ADR-0015 §4, plan E02a).
func _next_frame() -> RefCounted:
	if not _frame_queue.is_empty():
		var queued: RefCounted = _frame_queue.pop_front()
		var origin: Variant = queued.get("origin")
		if origin != null:
			net_input_tick = int(origin)
		return queued
	if predicted and frame_source.is_valid():
		return frame_source.call()   # bot du harnais réseau : ses trames sont simulées ici ET envoyées à l'hôte
	if _local_input != null:
		return _aimed(_local_input.build_frame(_sim_tick, pivot.rotation.y))
	if last_frame != null:
		return InputFrame.make(_sim_tick, last_frame.move, last_frame.yaw, 0, last_frame.held).call("with_aim",
			last_frame.aim_yaw, last_frame.aim_pitch)
	return InputFrame.make(_sim_tick, Vector2.ZERO, pivot.rotation.y, 0)


func _physics_process(delta: float) -> void:
	if puppet and not predicted:
		# Marionnette : un pas pour les gestes, puis la position de l'hôte (posée par NetSession avant ce pas) est remise
		var placed := global_position
		_step(delta)
		global_position = placed
		return
	if not predicted:
		if not net_hold:
			_step(delta)
			if net_extra_step:
				_step(delta)   # chez l'hôte, rattrapage d'un invité prédit après une rafale perdue (E19)
		return
	# Héros prédit de l'invité (E19) : accusés de l'hôte d'abord, puis 0, 1 ou 2 pas selon la dilatation d'horloge
	# (±5 % au plus : un pas de plus ou de moins tous les 20 ticks au pire, jamais Engine.time_scale)
	_apply_net_acks()
	_tick_budget += float(prediction.get("dilation"))
	var steps := clampi(floori(_tick_budget), 0, 2)
	_tick_budget -= float(steps)
	for i in steps:
		_step(delta)
	if steps == 0:
		_update_camera(delta)
	_net_offset = Prediction.decay_offset(_net_offset, _net_smooth_keep)
	_apply_net_offset()


## Un pas de simulation du héros (un tick).
func _step(delta: float) -> void:
	_sim_tick += 1
	_rec_from = global_position
	if _local_input != null:
		_local_input.gamepad_look(delta)
	if replica and not predicted and not puppet:
		# Invité réseau : la trame locale part vers l'hôte, rien n'est simulé ici (la position vient de l'hôte)
		if _local_input != null:
			replica_frame.emit(_aimed(_local_input.build_frame(_sim_tick, pivot.rotation.y)))
		# Sol détecté par un petit pas vers le bas (la position vient de l'hôte) : l'animateur ne joue pas « saut » sans fin
		var shown := velocity
		velocity = Vector3(0.0, -1.0, 0.0)
		move_and_slide()
		velocity = shown
		# Même clignotement que chez l'hôte ; un héros à terre reste visible (affalé)
		body.visible = _dead or not _net_blink or (_sim_tick / 3) % 2 == 0 or _sequence_playing()
		_update_camera(delta)
		return
	var frame := _next_frame()
	if predicted:
		if not bool(prediction.call("is_aligned")):
			# Départ : tant que le premier accusé n'a pas posé le héros au point de l'hôte, il attend sans geste (un coup
			# lancé ici pendant que le héros de l'hôte tombe encore de son point d'apparition deviendrait une plongée là-bas)
			frame = InputFrame.make(frame.tick, Vector2.ZERO, frame.yaw, 0).call("with_aim", frame.aim_yaw, frame.aim_pitch)
		frame = InputChannel.as_received(frame)   # mêmes valeurs que celles que l'hôte appliquera
	last_frame = frame
	if not is_local or (predicted and frame_source.is_valid()):
		# Héros piloté par des trames (invité chez l'hôte, bot) : le lacet de la trame oriente aussi les attaques, les
		# ruées et les plongées (lues sur le pivot), comme la caméra du joueur chez lui. Sans cela, l'hôte frappait dans la
		# direction du pivot immobile et le héros prédit de l'invité divergeait à chaque coup (E19).
		pivot.rotation.y = frame.yaw
	# Visée du viseur fixe ; trame sans visée (bot, rejeu) : à l'horizontale dans l'axe du pivot, comme avant
	aim_yaw = frame.aim_yaw if bool(frame.call("has_aim")) else pivot.rotation.y
	aim_pitch = frame.aim_pitch if bool(frame.call("has_aim")) else 0.0
	if predicted:
		frame.tick = _sim_tick
		replica_frame.emit(frame)   # la trame simulée ici est celle qui part vers l'hôte
	if _dead:
		velocity.x = move_toward(velocity.x, 0.0, 20.0 * delta)
		velocity.z = move_toward(velocity.z, 0.0, 20.0 * delta)
		velocity.y -= gravity * gravity_multiplier * stat("gravity_mult") * delta
		_slide_and_record()
		_update_camera(delta)
		_record_step()
		return

	stat_block.tick()
	if _roster_kit:
		_roster_kit.tick(delta)
	_tick_entrance_lock(frame)
	_dash_cd_ticks = maxi(_dash_cd_ticks - 1, 0)
	_dash_age_ticks = mini(_dash_age_ticks + 1, 999)
	_hurt_ticks = maxi(_hurt_ticks - 1, 0)
	_stagger_ticks = maxi(_stagger_ticks - 1, 0)
	_plunge_recover = maxi(_plunge_recover - 1, 0)
	_return_cut_ticks = maxi(_return_cut_ticks - 1, 0)
	_dash_catch_ticks = maxi(_dash_catch_ticks - 1, 0)
	_rupture_ticks = maxi(_rupture_ticks - 1, 0)
	_burst_gain_lock_ticks = maxi(_burst_gain_lock_ticks - 1, 0)
	_riposte_ticks = maxi(_riposte_ticks - 1, 0)
	if _read_spent:
		_read_spent = false
		_read_ticks = 0
	else:
		_read_ticks = maxi(_read_ticks - 1, 0)
	if not is_dashing:
		_ticks_since_dash += 1
	_skill_cd_ticks = maxi(_skill_cd_ticks - 1, 0)
	if _ult_windup_ticks >= 0:
		_ult_windup_ticks -= 1
		if _ult_windup_ticks < 0:
			_release_ultimate()
	if not _demain_casting():
		_moves.tick_input(frame)
	_moves.tick_echoes()
	_tick_input_buffers(frame)
	var dash_pressed := _dash_buffer > 0
	var jump_pressed := _jump_buffer > 0
	var ram_input: bool = (hero_id == "breche" and not is_dashing and frame.has(InputFrame.DASH)
		and _dash_cd_ticks <= 0 and _stagger_ticks <= 0 and not _breche_locked()
		and (is_on_floor() or not _air_dash_used))
	if frame.has(InputFrame.ATTACK) and not ram_input:
		_request_attack()
	if frame.has(InputFrame.SKILL):
		_use_skill()
	if frame.has(InputFrame.ULTIMATE):
		_use_ultimate()
	var input_dir := HeroMovement.camera_relative_direction(frame.move, frame.yaw)
	_last_input_dir = input_dir

	if _strike_ticks_left > 0 and _special_kind == "charge" and dash_pressed and _dash_ready():
		# Audit 2026-12-04, point 56 (GDD Contrôleur règle 3, « Annule une attaque en cours » ; GDD Héros & compétences >
		# Règles communes) : le dash annule aussi la ruée d'un coup chargé (Estoc, Élan), pas seulement sa charge
		_strike_ticks_left = 0
		_cancel_attack()
		_dash_buffer = 0
		_start_dash(input_dir)
		if ram_input and frame.has(InputFrame.ATTACK):
			_request_attack()
	elif _strike_ticks_left > 0:
		_process_dash_strike()
	elif is_dashing:
		if jump_pressed and _can_jump() and not _ram_armed:
			_end_dash()          # saut pendant le dash : le dash s'arrête, l'élan horizontal est gardé
			_jump_buffer = 0
			_do_jump()
		else:
			_process_dash(delta)
	else:
		_process_attack(delta)
		_process_strike_recover()
		_process_movement(delta, input_dir, jump_pressed)
		if _plunging:
			if _plunge_windup > 0:
				# Suspension : il arme l'estoc au sommet du saut, lame pointée vers le sol, puis tombe
				_plunge_windup -= 1
				velocity = Vector3(0.0, float(_plunge_cfg.get("windup_rise", 0.0)), 0.0)
				if _plunge_windup == 0 and hero_id == "fantassin" and FantassinFx.enabled(self):
					FantassinFx.plunge_dive(self, _plunge_dir)
			else:
				velocity.y = -float(_plunge_cfg["fall_speed"])
		if _moves.diving:
			_moves.tick_dive()
		if _air_cast_left > 0:
			_process_air_cast()
		if dash_pressed and _dash_ready():
			_cancel_attack()  # dash-cancel : on garde le combo en cours (technique avancée)
			_dash_buffer = 0
			_start_dash(input_dir)
			if ram_input and frame.has(InputFrame.ATTACK):
				_request_attack()

	var dash_start := global_position
	_slide_and_record()
	if is_dashing and hero_id == "breche":
		_finish_ram_tick(dash_start)

	if _plunging and is_on_floor():
		_plunge_land()
	if _moves.diving and is_on_floor():
		_moves.dive_land()
	if is_on_floor():
		_moves.on_floor()
		_ticks_since_floor = 0
		_jumped_since_floor = false
		_air_dash_used = false
		_air_cast_used = false
	else:
		_ticks_since_floor += 1
	if is_on_floor() and not _was_on_floor:
		if levitates():
			Audio.play("severe_pose", global_position)  # elle se pose : pas d'écrasement
			_roster_kit.severe_lift_fx(true)
		else:
			_squash(Vector3(1.2, 0.8, 1.2))
		landed.emit()
	_was_on_floor = is_on_floor()

	# Clignotement pendant l'invulnérabilité après un coup reçu ; pas pendant une relève ou une réapparition jouée par le
	# squelette (HeroEntrance, 2026-11-25) : le clignotement cachait la moitié des images du relevé
	body.visible = _hurt_ticks <= 0 or (_hurt_ticks / 3) % 2 == 0 or _sequence_playing()
	if (predicted or puppet) and _net_blink and not _dead and not _sequence_playing():
		body.visible = (_sim_tick / 3) % 2 == 0   # invulnérabilité décidée chez l'hôte (coup reçu, réapparition)

	_update_body_rotation(delta, input_dir)
	_update_camera(delta)
	_record_step()


# --- Déplacement --------------------------------------------------------------

## Saut (règle « à la Smash ») : au sol, ou en l'air tant que le saut n'a pas été consommé depuis le dernier
## contact avec le sol — tomber d'une plateforme sans sauter garde le saut, même après un dash.
## Mémoire d'entrée (F7) : un appui recharge sa mémoire, qui s'use d'un tick à chaque tick sans appui. Les ticks de
## simulation sont fixes (60 Hz) : la durée est la même chez l'hôte et l'invité qui rejouent les mêmes trames.
func _tick_input_buffers(frame: RefCounted) -> void:
	var keep := _input_buffer_ticks() + 1
	_dash_buffer = keep if frame.has(InputFrame.DASH) else maxi(_dash_buffer - 1, 0)
	_jump_buffer = keep if frame.has(InputFrame.JUMP) else maxi(_jump_buffer - 1, 0)


## Mémoire d'entrée (F7) en ticks : `hero_controller.json > input > buffer_seconds`. Sert aussi au clic (audit, point 6).
func _input_buffer_ticks() -> int:
	return _sec_to_ticks(float((GameData.get_domain("hero_controller").get("input", {}) as Dictionary)
		.get("buffer_seconds", 0.0)))


func _can_jump() -> bool:
	return _stagger_ticks <= 0 and not _breche_locked() and not _runner_locked() and not _severe_casting() and not _plunging and _plunge_recover <= 0 and (is_on_floor() or not _jumped_since_floor)


func _do_jump() -> void:
	var was_attacking := is_attacking and _special_kind == "" and _combo_hit_live
	var window_open: bool = _attack_runner.combo_window_left > 0 and _combo_hit_live and _pending_combo_link == "" \
		and not is_dashing
	var was_on_floor := is_on_floor()
	_jumped_since_floor = true
	if levitates():
		# Élévation : montée lente et régulière, sans impulsion ni déformation de saut
		velocity.y = float(_levitation["rise_velocity"])
		Audio.play("severe_envol", global_position)
		_roster_kit.severe_lift_fx(false)
	else:
		velocity.y = jump_velocity * stat("jump_velocity_mult")
		_squash(Vector3(0.85, 1.2, 0.85))
	jumped.emit()
	# Clic puis saut : Lame montante, Bond du bélier, Envol de braise (combos avancés)
	_moves.on_jump(was_attacking, window_open, was_on_floor)


## Vrai pour un héros qui flotte au lieu de marcher et de sauter (réglages `levitation` dans ses données).
func levitates() -> bool:
	return not _levitation.is_empty()


## Vrai pendant l'attaque aérienne d'un héros qui lévite : il reste suspendu le temps de frapper le sol.
func is_air_casting() -> bool:
	return _air_cast_left > 0


func _process_movement(delta: float, input_dir: Vector3, jump_pressed := false) -> void:
	if jump_pressed and _can_jump():
		_jump_buffer = 0
		_do_jump()
	elif not is_on_floor():
		if levitates():
			velocity.y = maxf(velocity.y - gravity * float(_levitation["gravity_multiplier"]) * delta,
					-float(_levitation["fall_speed_max"]))
		else:
			velocity.y -= gravity * gravity_multiplier * stat("gravity_mult") * delta

	var speed := move_speed * stat("move_speed_mult") * (attack_move_factor if is_attacking else 1.0) * float(_moves.move_factor()) \
		* (float(hero.get("skill", {}).get("guard_move_mult", 1.0)) if is_guarding() else 1.0)
	if _plunge_recover > 0 or _strike_recover > 0 or _breche_locked() or _severe_casting() or _demain_casting():
		speed = 0.0
	var target := input_dir * speed
	var accel := acceleration if is_on_floor() else acceleration * air_control
	if _stagger_ticks > 0:
		target = Vector3.ZERO
		accel = KNOCKBACK_DECEL  # F5 : le recul décélère à 30 m/s²
	var horizontal := Vector3(velocity.x, 0.0, velocity.z).move_toward(target, accel * delta)
	velocity.x = horizontal.x
	velocity.z = horizontal.z


# --- Dash ---------------------------------------------------------------------

## Recharge totale du dash (GDD Contrôleur F4) : `dash_cooldown × mult`, jamais sous `dash_cooldown_min()`.
func _dash_cooldown_total() -> float:
	return maxf(dash_cooldown * stat("dash_cooldown_mult"), dash_cooldown_min())


## Plancher absolu de la recharge du dash : durée du dash + `hero_controller.json > dash > cooldown_min_extra_seconds`
## (décision de Juan David du 2026-11-21 : pas de dash enchaîné qui rend invulnérable presque tout le temps).
## Exemple : Demain-9 (dash de 10 ticks) → 10 / 60 + 0,25 = 0,417 s, même avec la réduction maximale.
func dash_cooldown_min() -> float:
	var dash_cfg: Dictionary = GameData.get_domain("hero_controller").get("dash", {})
	return float(dash_ticks) / float(Engine.physics_ticks_per_second) \
		+ float(dash_cfg.get("cooldown_min_extra_seconds", 0.25))


## Part du plancher de F4 qui reste à courir : le dash n'est jamais prêt avant `dash_cooldown_min()` après son début.
## Exemple : Fantassin (dash de 9 ticks), kill au tick du départ → 0,4 s ; 30 ticks plus tard → 0,4 − 0,5 → 0.
func _dash_floor_left() -> float:
	return maxf(dash_cooldown_min() - float(_dash_age_ticks) / TICKS_PER_SECOND, 0.0)


func refund_dash_cooldown(fraction: float) -> void:
	_dash_cooldown_left = maxf(0.0, _dash_cooldown_left - _dash_cooldown_total() * fraction)


## Rend `fraction` de la recharge totale de la compétence, sans descendre sous le plancher du héros
## (`skill.cooldown_cut_floor`, Demain-9 : 1,4 s). Augments « Boucle temporelle », « Chute ardente ».
func refund_skill_cooldown(fraction: float) -> void:
	cut_skill_cooldown(_skill_cooldown_total() * maxf(fraction, 0.0))


## Retire `seconds` à la recharge de la compétence en cours, plancher du héros respecté.
func cut_skill_cooldown(seconds: float) -> void:
	_skill_cooldown_left = HeroKit.cooldown_after_cut(_skill_cooldown_left, seconds,
		float(hero.get("skill", {}).get("cooldown_cut_floor", 0.0)))


## Remet la recharge de la compétence à zéro (augment « Trois temps » de Demain-9).
func reset_skill_cooldown() -> void:
	_skill_cooldown_left = 0.0


func _start_dash(input_dir: Vector3) -> void:
	_moves.cancel()
	_clear_combo_flags()
	_dash_direction = input_dir if input_dir.length() > 0.1 else -body.global_basis.z
	_dash_direction.y = 0.0
	_dash_direction = _dash_direction.normalized()
	is_dashing = true
	_read_this_dash = false
	Audio.play("severe_glisse" if levitates() else _attack_sfx("dash", "dash"), global_position)
	if hero_id == "severe" and SevereFx.enabled(self):
		SevereFx.dash(get_parent(), global_position, _dash_direction, self)
	elif hero_id == "demain_9" and DemainFx.enabled(self):
		DemainFx.dash(get_parent(), self, global_position, _dash_direction)
	elif hero_id == "breche" and BrecheFx.enabled(self):
		if BrecheFx.aaa():
			BrecheFx.ram_start(get_parent(), self, global_position, _dash_direction)
		else:
			BrecheFx.rift(get_parent(), global_position, 2.0, 0.9, 0.35)
			BrecheFx.float_chips(get_parent(), global_position, 5, 0.6, 0.6)
	elif hero_id != "fantassin":
		Fx.ground_hit(get_parent(), global_position, 1.4 if hero_id == "breche" else 0.65, Color(Roster.COLORS[hero_id], 0.8))
		ImpactSparks.spawn(get_parent(), global_position + Vector3(0.0, 0.4, 0.0), -_dash_direction, Roster.COLORS[hero_id], 7, 6.0, 0.3)
	elif FantassinFx.enabled(self):
		FantassinFx.dash_start(get_parent(), global_position, _dash_direction)
	_plunging = false
	_dash_ticks_left = dash_ticks
	if hero_id == "breche":
		_ram_armed = false
		_roster_kit.begin_ram()
		# Bélier blindé (audit des héros 2026-12-05, §3.2 n° 2) : la garde est consommée, son stock arme l'onde d'arrivée
		_ram_stock = _roster_kit.take_guard_for_ram()
		if _ram_stock > 0.0:
			_ram_armed = true
			combo_cue.emit("armored_ram")
		velocity = _dash_direction * dash_speed * stat("dash_speed_mult")
	if not is_on_floor():
		_air_dash_used = true
	_dash_cooldown_left = _dash_cooldown_total()
	_dash_age_ticks = 0
	_squash(Vector3(1.25, 0.8, 1.25))
	# Objet « Dague Phase » : écho qui frappe au point de départ
	var echo := special_count("dash_echo")
	if echo > 0:
		var radius := ItemDB.special_param("dash_echo", "radius", 2.8)
		_damage_area(global_position, radius, ItemDB.special_param("dash_echo", "damage", 10.0) * echo, 4.0, "dash_echo")
		Fx.ground_hit(get_parent(), global_position, radius, Color(0.6, 0.8, 1.0, 0.9))
	dashed.emit(_dash_direction)


func _process_dash(_delta: float) -> void:
	velocity = _dash_direction * dash_speed * stat("dash_speed_mult")
	if hero_id == "breche":
		return
	if hero_id == "fantassin":
		_try_dash_catch()
	_dash_ticks_left -= 1
	if _dash_ticks_left <= 0:
		_end_dash()


## Rattrapage en dash (audit des héros 2026-12-05, §3.2 n° 1 ; `combos > dash_catch`) : un dash qui passe à moins de
## `radius` m de la lame principale en vol la rattrape (remise de recharge du rattrapage) et ouvre le finisher.
func _try_dash_catch() -> void:
	var c: Dictionary = hero.get("combos", {}).get("dash_catch", {})
	if c.is_empty() or _boomerangs.is_empty() or not is_instance_valid(_boomerangs[0]):
		return
	var blade := _boomerangs[0]
	var chest := global_position + Vector3(0.0, 1.1, 0.0)
	# `min_flight_s` : une lame qui vient de partir ne compte pas (lancer puis dash collé = rattrapage gratuit)
	if float(blade.get("flight_time")) < float(c.get("min_flight_s", 0.0)) \
			or blade.global_position.distance_to(chest) > float(c.get("radius", 1.2)) or not bool(blade.call("catch_now")):
		return
	_dash_catch_ticks = int(c.get("finisher_ticks", 24))
	_combo_step = combo_damage.size() - 2
	_pulse_sword(3.5)
	combo_cue.emit("dash_catch")
	special_attack.emit("dash_catch")


func _finish_ram_tick(start: Vector3) -> void:
	_roster_kit.ram_segment(start, global_position, _ram_cfg)
	_dash_ticks_left -= 1
	if _dash_ticks_left > 0 and not is_on_wall():
		return
	_end_dash()
	if _ram_armed:
		_ram_armed = false
		_plunge_recover = int(_dash_attack_cfg["recover_ticks"])
		# Audit des héros 2026-12-05 : avec l'onde, la recharge court depuis la fin de sa récupération
		# (boucle Bélier + onde invulnérable toutes les secondes, environ 80 DPS)
		if bool(_dash_attack_cfg.get("cooldown_after_recover", false)):
			_dash_cooldown_left = _dash_cooldown_total() + float(_plunge_recover) / TICKS_PER_SECOND
		velocity.x = 0.0
		velocity.z = 0.0
		special_attack.emit("ram_impact")
		_roster_kit.ram_burst(_dash_attack_cfg, _ram_stock)
		_ram_stock = 0.0


## Vrai si un dash peut partir maintenant (recharge finie, pas étourdi, dash aérien libre, pas de verrou de héros).
func _dash_ready() -> bool:
	return _dash_cd_ticks <= 0 and _stagger_ticks <= 0 and (is_on_floor() or not _air_dash_used) \
			and not _breche_locked() and not _runner_locked() and not _severe_casting()


func _breche_locked() -> bool:
	return hero_id == "breche" and (_plunge_recover > 0 or _ult_windup_left >= 0.0)


func _severe_casting() -> bool:
	return hero_id == "severe" and (_ult_windup_left >= 0.0 or _air_cast_left > 0)


func _runner_locked() -> bool:
	return hero_id == "demain_9" and (_demain_casting() or (_strike_recover > 0 and not _dash_strike_connected))


func _demain_casting() -> bool:
	return hero_id == "demain_9" and (_ult_windup_ticks >= 0 or (_roster_kit != null and _roster_kit.ultimate_travelling()))


func _end_dash() -> void:
	is_dashing = false
	_ticks_since_dash = 0
	velocity.x = _dash_direction.x * move_speed * stat("move_speed_mult")
	velocity.z = _dash_direction.z * move_speed * stat("move_speed_mult")


# --- Attaque ------------------------------------------------------------------

func _request_attack() -> void:
	# Rupture chargée (Brèche, audit des héros 2026-12-05, §3.2 n° 3) : un clic juste après une Poussée à pleine charge
	# lance la Rupture tout de suite, sans attendre la récupération de la Poussée
	if _rupture_ticks > 0 and not _dead and _stagger_ticks <= 0 and is_on_floor() and not is_attacking and not is_dashing:
		_rupture_ticks = 0
		_plunge_recover = 0
		_combo_step = combo_damage.size() - 2
		_attack_runner.combo_window_left = maxi(_attack_runner.combo_window_left, 1)
		_start_attack()
		combo_cue.emit("charged_rupture")
		return
	if _dead or _stagger_ticks > 0 or _plunging or _plunge_recover > 0 or _breche_locked() or _severe_casting() or _demain_casting():
		return
	if _moves.charging or _moves.diving:
		return
	# Audit des héros 2026-12-05 : la garde (−75 % de dégâts subis) ne laisse plus frapper au combo ;
	# on en sort par le lancer (2e appui), le dash ou l'expiration
	if is_guarding() and not is_dashing:
		return
	if hero_id == "breche" and is_dashing:
		if not _ram_armed:
			_ram_armed = true
			special_attack.emit("dash")
		return
	# Rattrapage en dash : le clic qui suit est le finisher (pendant le dash ou juste après), pas la percée
	if _dash_catch_ticks > 0 and is_on_floor() and not is_attacking:
		_dash_catch_ticks = 0
		if is_dashing:
			_end_dash()
		_ticks_since_dash = 999
		_combo_step = combo_damage.size() - 2
		_attack_runner.combo_window_left = maxi(_attack_runner.combo_window_left, 1)
		_pause_ready = false
		_start_attack()
		return
	# Attaque en dash : pendant le dash, ou juste après (fenêtre courte) au sol
	if is_dashing or (hero_id != "breche" and _ticks_since_dash <= int(_dash_attack_cfg["window_ticks"]) and not is_attacking):
		_start_dash_attack()
		return
	# Attaque sautée : en l'air, le héros plonge et frappe la zone à l'atterrissage
	var airborne_ticks := 1 if hero_id == "severe" and _jumped_since_floor else 4
	# En l'air : aussi depuis la récupération d'un coup (clic, saut, clic : Chute du rempart, Frappe céleste…)
	var attack_done: bool = not is_attacking or (_special_kind == "" and _attack_runner.phase == AttackRunner.Phase.RECOVERY)
	if not is_on_floor() and _ticks_since_floor >= airborne_ticks and attack_done:
		if levitates():
			if not _air_cast_used:
				_start_air_cast()
		elif _moves.has_dive():
			if _moves.can_dive():
				_moves.start_dive()   # Demain-9 : Piqué (coup de pied en diagonale, rebond sur une touche)
		else:
			_start_plunge()
		return
	if is_attacking:
		# Le clic est gardé en mémoire pour un enchaînement fluide, mais seulement dans la mémoire d'entrée (F7) avant
		# la fin d'un coup du combo : un clic au début d'un finisher ne déclenche plus un coup de plus (audit, point 6).
		# Les ruées (percée, coup chargé) le gardent sur toute leur durée (GDD, « Percée enchaînée »).
		if _special_kind != "" or _attack_runner.ticks_left() <= _input_buffer_ticks():
			_attack_buffered = true
		return
	_start_attack()


## Attaque en dash = « percée » : le héros fonce à pleine vitesse sur une courte distance, invulnérable,
## et frappe chaque ennemi traversé (une fois chacun). Petite récupération à la fin : c'est un engagement.
func _start_dash_attack() -> void:
	var dir := _dash_direction if (is_dashing or _ticks_since_dash < 999) and _dash_direction.length() > 0.1 \
			else aim_forward()
	is_dashing = false
	_ticks_since_dash = 999   # une seule attaque en dash par dash
	_consume_return_cut()
	var cfg := _dash_attack_cfg.duplicate()
	cfg["tag"] = "dash_attack"
	start_lunge(dir, cfg, "dash")
	Audio.play("severe_glisse" if levitates() else _attack_sfx("dash", "dash"), global_position)
	special_attack.emit("dash")


## Ruée en ligne (attaque en dash, Estoc chargé, Élan) : le héros fonce dans `dir` pendant `strike_ticks` ticks à
## `strike_speed` m/s et frappe une fois chaque ennemi traversé. `cfg` : damage, knockback, strike_ticks,
## strike_speed, hit_radius, recover_ticks, tag, rust_marks (marques d’Emprise par touche, 1 par défaut).
func start_lunge(dir: Vector3, cfg: Dictionary, kind: String) -> void:
	_clear_combo_flags()
	_attack_buffered = false
	_special_kind = kind
	_strike_cfg = cfg
	_strike_from = global_position
	_seal_carried = false
	_dash_strike_connected = false
	_pending_combo_link = ""
	_combo_step = -1
	_attack_runner.close_combo()
	is_attacking = true
	_attack_dir = Vector3(dir.x, 0.0, dir.z).normalized()
	body.rotation.y = atan2(-_attack_dir.x, -_attack_dir.z)
	_strike_ticks_left = int(cfg.get("strike_ticks", 10))
	# Estoc chargé armé : les n premiers ticks de cette ruée sont invulnérables
	_lunge_invuln_above = _strike_ticks_left - _lunge_invuln_pending if _lunge_invuln_pending > 0 else -1
	_lunge_invuln_pending = 0
	_strike_recover = 0
	_swing_hits.reset()
	_show_sword_arc()
	if not levitates():
		_squash(Vector3(1.3, 0.8, 1.3))
	Combat.events().attack_started.emit(self, -1)


func _process_dash_strike() -> void:
	_strike_ticks_left -= 1
	var speed := float(_strike_cfg.get("strike_speed", 26.0))
	velocity.x = _attack_dir.x * speed
	velocity.z = _attack_dir.z * speed
	velocity.y = 0.0 if not is_on_floor() else velocity.y   # la percée ne tombe pas
	# Balayage entre la position actuelle et la suivante : rien ne passe entre deux ticks
	var from := global_position + Vector3(0.0, 0.9, 0.0)
	var to := from + velocity / float(Engine.physics_ticks_per_second)
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	var damage := float(_strike_cfg["damage"]) + _return_cut_bonus()
	# Sceau porté (Sévère, audit des héros 2026-12-05, §3.2 n° 1) : la Comète entraîne le Sceau qu'elle traverse
	if hero_id == "severe" and _special_kind == "dash" and not _seal_carried and _roster_kit:
		_seal_carried = _roster_kit.carry_seal(from, to, _attack_dir)
	for node in HitQuery.sweep(get_world_3d(), from, to, float(_strike_cfg.get("hit_radius", 1.3)), HitQuery.LAYER_ENEMY, [self]):
		if not _swing_hits.try_register(node):
			continue
		var crit := Combat.roll_crit(stat("crit_chance"))
		any_crit = any_crit or crit
		var landed := Combat.hit(node, damage, global_position - _attack_dir,
				float(_strike_cfg["knockback"]),
				_hero_opts({"is_crit": crit, "tag": str(_strike_cfg.get("tag", "dash_attack")), "recall_charged": _return_cut}))
		if landed <= 0:
			continue
		if _roster_kit and _special_kind == "dash":
			_roster_kit.on_dash_hit(node)
		_add_rust(node, int(_strike_cfg.get("rust_marks", 1)) + _recall_rust_extra())
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	if hit_count == 0 and (predicted or puppet) and not _dash_strike_connected and predicted_contact(from, to, float(_strike_cfg.get("hit_radius", 1.3))):
		_dash_strike_connected = true   # invité : contact prédit (récupération de la percée de Demain-9), l'hôte décide du coup
	if hit_count > 0:
		_dash_strike_connected = true
		# Revue AAA (2026-11-25) : le son de touche du héros (avant : « hit » commun) ; l'attaque en dash et le coup
		# chargé sont des coups lourds (arrêt « heavy », secousse de finisher), comme le dit `feedback.json > heavy_tags`
		Audio.play(_attack_sfx("impact", "hit"), global_position)
		# Paliers (2026-12-03) : critique > coup spécial lourd > coup pour l'arrêt ; secousse de finisher pour le spécial
		var special := _special_kind in ["dash", "charge"]
		var stop_kind := "crit" if any_crit else ("heavy" if special else "hit")
		_hit_stop(Feedback.ms(stop_kind), hit_bodies)
		add_shake(Feedback.trauma("finisher" if special else stop_kind))
		add_kick("finisher" if special else ("crit" if any_crit else "light"), _attack_dir)
	if _strike_ticks_left <= 0:
		_strike_recover = int(_strike_cfg.get("recover_ticks", 8))
		if hero_id == "demain_9" and not _dash_strike_connected and _special_kind == "dash":
			_strike_recover = int(_dash_attack_cfg["miss_recover_ticks"])
		_moves.on_strike_end(_special_kind, _strike_from, global_position, damage, float(_strike_cfg["knockback"]))
		velocity.x = _attack_dir.x * move_speed * 0.5
		velocity.z = _attack_dir.z * move_speed * 0.5


func _process_strike_recover() -> void:
	if _strike_recover <= 0:
		return
	_strike_recover -= 1
	if _strike_recover <= 0 and (_special_kind == "dash" or _special_kind == "charge"):
		var kind := _special_kind
		is_attacking = false
		_special_kind = ""
		_return_cut = false
		if _dash_strike_connected and kind == "dash":
			_combo_step = 0
			_attack_runner.cancel(true)
			_pending_combo_link = "dash"
			combo_cue.emit("dash_followup")
		elif _dash_strike_connected:
			# Coup chargé qui touche : le clic suivant est le finisher
			_combo_step = combo_damage.size() - 2
			_attack_runner.cancel(true)
			_pending_combo_link = "charge"
			combo_cue.emit("charge_followup")
		if _attack_buffered:
			_attack_buffered = false
			_start_attack()


func _start_plunge() -> void:
	_cancel_attack()
	_clear_combo_flags()
	_plunging = true
	_plunge_dir = aim_forward()
	velocity.x *= 0.3
	velocity.z *= 0.3
	_plunge_windup = int(_plunge_cfg.get("windup_ticks", 0))
	# Ancre de rempart (Brèche) : plongée lancée juste après la convergence de la Rupture
	_plunge_anchor = _roster_kit.rupture_anchor() if hero_id == "breche" else Vector3.INF
	if _plunge_windup > 0:
		velocity = Vector3(0.0, float(_plunge_cfg.get("windup_rise", 0.0)), 0.0)
		body.rotation.y = atan2(-_plunge_dir.x, -_plunge_dir.z)   # il fait face à l'endroit où la lame va se planter
	else:
		velocity.y = -float(_plunge_cfg["fall_speed"])
		_squash(Vector3(0.8, 1.25, 0.8))
		if hero_id == "fantassin" and FantassinFx.enabled(self):
			FantassinFx.plunge_dive(self, _plunge_dir)
	special_attack.emit("plunge")


## Point où la lame du Fantassin se plante à la réception de l'estoc plongeant (`plunge > stab_offset` devant lui).
func _plunge_tip() -> Vector3:
	return global_position + _plunge_dir * float(_plunge_cfg.get("stab_offset", 0.0))


## Estoc plongeant du Fantassin (2026-11-24, GDD Héros & compétences > Par héros) : c'est la lame qui frappe. Les
## ennemis sous la pointe (`stab_radius` autour de `_plunge_tip`) prennent le coup d'estoc (`stab_damage`, coup direct,
## `stab_rust_marks` marques d’Emprise) ; les autres dans le rayon prennent l'onde de choc (`damage`, coup de zone).
## Un ennemi n'est touché qu'une fois. Renvoie les ennemis touchés.
func _plunge_stab(radius: float) -> Array:
	var tip := _plunge_tip()
	var knockback := float(_plunge_cfg["knockback"])
	var damage_mult := stat("plunge_damage_mult")
	var touched: Array = []
	var devour: Dictionary = hero.get("combos", {}).get("plunge_devour", {})
	for node: Node3D in HitQuery.disc(get_world_3d(), tip, float(_plunge_cfg["stab_radius"]), HitQuery.LAYER_ENEMY, [self]):
		# Estoc dévorant (audit des héros 2026-12-05, §3.2 n° 2) : la pointe arrache l'Emprise d'une cible pleine comme
		# la lame (dégâts par marque et éclat), sans réduire la recharge de la lame
		var rip := 0.0
		if not devour.is_empty() and rust_marks_on(node) >= int(devour.get("min_marks", 3)):
			rip = rust_rip(node, false)
			if rip > 0.0:
				combo_cue.emit("plunge_devour")
		if Combat.hit(node, float(_plunge_cfg.get("stab_damage", _plunge_cfg["damage"])) * damage_mult + rip, global_position, knockback,
				_hero_opts({"tag": "estoc_devorant" if rip > 0.0 else "plunge"})) > 0:
			_add_rust(node, int(_plunge_cfg.get("stab_rust_marks", 1)))
			touched.append(node)
	for node: Node3D in HitQuery.disc(get_world_3d(), global_position, radius, HitQuery.LAYER_ENEMY, [self]):
		if node in touched:
			continue
		if Combat.hit(node, float(_plunge_cfg["damage"]) * damage_mult, global_position, knockback, _hero_opts({"area": true, "tag": "plunge"})) > 0:
			touched.append(node)
	return touched


## Attaque aérienne d'un héros qui lévite : il reste suspendu, envoie ses outils au sol (onde de choc à
## `impact_tick`), puis redescend doucement. Une seule fois par envol.
func _start_air_cast() -> void:
	var cfg: Dictionary = _levitation["air_cast"]
	_cancel_attack()
	_air_cast_used = true
	_air_cast_left = int(cfg["hover_ticks"])
	_air_cast_tick = 0
	velocity = Vector3.ZERO
	body.rotation.y = aim_yaw
	_roster_kit.severe_air_cast_begin(float(cfg["impact_tick"]) / float(Engine.physics_ticks_per_second))
	special_attack.emit("plunge")


func _process_air_cast() -> void:
	var cfg: Dictionary = _levitation["air_cast"]
	velocity = Vector3.ZERO
	_air_cast_tick += 1
	_air_cast_left -= 1
	if _air_cast_tick == int(cfg["impact_tick"]):
		var hits: int = _roster_kit.severe_plunge()
		add_shake(float(cfg.get("shake", 0.45)))
		if hits > 0:
			_hit_stop(Feedback.ms("heavy"))
		plunge_landed.emit(hits)
	if _air_cast_left <= 0:
		velocity.y = -float(cfg["descent_speed"])  # la descente repart en douceur


func _plunge_land() -> void:
	_plunging = false
	_plunge_recover = int(_plunge_cfg["recover_ticks"])
	var radius := float(_plunge_cfg["radius"])
	var stab := hero_id == "fantassin" and float(_plunge_cfg.get("stab_radius", 0.0)) > 0.0
	var circle: Array = [] if hero_id == "severe" else (_plunge_stab(radius) if stab else \
		_damage_area_nodes(global_position, radius, float(_plunge_cfg["damage"]), float(_plunge_cfg["knockback"]), "plunge"))
	var hits: int = _roster_kit.severe_plunge() if hero_id == "severe" else circle.size()
	if hero_id == "breche":
		_roster_kit.show_plunge(radius)
		# Chute du rempart : la faille court en ligne devant lui (un ennemi déjà pris dans le cercle est épargné)
		var anchor: Dictionary = hero.get("combos", {}).get("rupture_anchor", {})
		if _plunge_anchor != Vector3.INF and Vector2(_plunge_anchor.x - global_position.x, _plunge_anchor.z - global_position.z).length() \
				<= float(anchor.get("max_distance", 2.5)):
			# Ancre de rempart : la faille repart du point de convergence, plus forte
			hits += int(_moves.plunge_line(_plunge_anchor, _plunge_dir, 0.0, circle, float(anchor.get("damage_mult", 2.0)), "ancre_rempart"))
			combo_cue.emit("rupture_anchor")
		else:
			hits += int(_moves.plunge_line(global_position, _plunge_dir, radius, circle))
		_plunge_anchor = Vector3.INF
	elif hero_id == "fantassin" and FantassinFx.enabled(self):
		FantassinFx.plunge_impact(get_parent(), global_position, radius, _plunge_tip())
		_pulse_sword(4.2)
	elif hero_id == "demain_9" and DemainFx.enabled(self):
		DemainFx.dive_impact(get_parent(), global_position, radius)
	elif hero_id != "severe":
		Fx.ground_hit(get_parent(), global_position, radius, Color(0.2, 1.0, 0.85, 0.9))
		_pulse_sword(4.2)
	add_shake(0.6)
	if hero_id != "severe":   # Sévère : son de la Frappe céleste déjà joué par `severe_plunge()`
		Audio.play(_attack_sfx("plunge", "finisher" if hits > 0 else "boss_slam"), global_position)
	if hits > 0:
		# Une plongée réussie ouvre le dernier coup du combo après l'atterrissage.
		if hero_id != "severe":
			_combo_step = combo_damage.size() - 2
			_attack_runner.cancel(true)
			_attack_runner.combo_window_left = maxi(_attack_runner.combo_window_left, _plunge_recover + 14)
			_pending_combo_link = "plunge"
			combo_cue.emit("plunge_followup")
		_hit_stop(Feedback.ms("heavy"))
	velocity.x = 0.0
	velocity.z = 0.0
	plunge_landed.emit(hits)


func _start_attack() -> void:
	_attack_buffered = false
	if hero_id == "severe":
		var crescent_step: int = _roster_kit.crescents.next_step()
		if crescent_step < 0:
			# Aucun croissant prêt (retour, séparation) : le clic reste en mémoire et part au retour d'un croissant
			# (`_process_attack` le relance à chaque tick ; un dash ou un étourdissement l'efface). Audit, point 6.
			_attack_buffered = true
			return
		_combo_step = crescent_step
	_consume_return_cut()
	_combo_link = _pending_combo_link if _attack_runner.combo_window_left > 0 else ""
	_pending_combo_link = ""
	_variant = ""
	if hero_id != "severe":
		if _pause_ready and _moves.pause_finisher_ready(_combo_step, combo_damage.size(), _attack_runner.combo_window_left):
			# Clic, clic, pause, clic : finisher « pause » (Moulinet, Talon à retardement)
			_combo_step = combo_damage.size() - 1
			_variant = "pause"
		elif _attack_runner.combo_window_left > 0:
			_combo_step = (_combo_step + 1) % combo_damage.size()
		else:
			_combo_step = 0
	_attack_runner.close_combo()
	is_attacking = true
	_combo_hit_live = true
	_pause_ready = false
	var finisher := _is_finisher()
	_attack_runner.start(AttackRunner.scaled_phases(_finisher_phases if finisher else _attack_phases, stat("attack_speed_mult")))
	# On frappe vers le viseur (centre de l'écran), en hauteur aussi (décision de Juan David du 2026-12-02)
	_attack_dir = Vector3.FORWARD.rotated(Vector3.UP, aim_yaw)
	_aim_dir = AimRules.vector(aim_yaw, aim_pitch)
	body.rotation.y = aim_yaw
	if hero_id == "severe":
		_roster_kit.crescents.reserve(float(_attack_runner.phases[0]) / float(Engine.physics_ticks_per_second))
	elif hero_id != "breche":
		if hero_id == "demain_9":
			velocity += _attack_dir * (4.5 if finisher else 3.4)
		else:
			velocity += _attack_dir * (5.0 if finisher else 2.5)
		_play_slash()
	_swing_hits.reset()
	_swing_cut_done = false
	_swing_landed = false
	Combat.events().attack_started.emit(self, _combo_step)
	attacked.emit(_combo_step)
	if _variant == "pause":
		special_attack.emit("spin" if hero_id == "fantassin" else "heel_echo")


func _attack_duration_now() -> float:
	return float(AttackRunner.scaled_phases(_attack_phases, stat("attack_speed_mult")).reduce(func(acc, t): return acc + t, 0)) / 60.0


func _process_attack(_delta: float) -> void:
	var ev: String = _attack_runner.step()
	if not is_attacking:
		if _attack_buffered:
			_start_attack()
		return
	if ev == "active":
		if hero_id == "breche":
			if _attack_runner.active_index == 1:
				_fire_rempart_combo()
		elif hero_id == "severe":
			if _attack_runner.active_index == 1:
				var thrown: bool = _roster_kit.crescents.cast(_combo_step, _aim_dir)
				# Attaques AAA (2026-11-24) : souffle du lancer et flamme au poing (le finisher a son propre son)
				if thrown and _combo_step < 2 and _attack_sfx("swing") != "":
					Audio.play(_attack_sfx("swing"), global_position)
				if thrown and SevereFx.enabled(self) and SevereFx.aaa():
					SevereFx.cast_flick(get_parent(), global_position + Vector3.UP * 1.25 + _attack_dir * 0.3, _attack_dir,
						_combo_step >= 2)
		else:
			if _attack_runner.active_index == 1:
				_show_sword_arc()
			_deal_attack_hits(_attack_runner.active_index, int(_attack_runner.phases[1]))
	elif ev == "done":
		is_attacking = false
		_pause_ready = _special_kind == "" and _combo_hit_live and _combo_step == combo_damage.size() - 2 and is_on_floor()
		_special_kind = ""
		if _is_finisher():
			_attack_runner.close_combo()
		if _attack_buffered:
			if is_on_floor():
				_start_attack()
			else:
				_attack_buffered = false
				_request_attack()   # clic gardé pendant un coup puis saut : attaque sautée du héros


func _fire_rempart_combo() -> void:
	var hit := _current_hit()
	_roster_kit.rempart_combo(_aim_dir, _combo_step, attack_range, hero["attack"], {
		"damage": hit[0], "knockback": hit[1], "tag": hit[2], "combo_link": _combo_link,
	})
	if _is_finisher():
		trigger_ranged_finisher(global_position + _attack_dir * 1.5)


func trigger_ranged_finisher(center: Vector3) -> void:
	if special_count("finisher_blast") > 0:
		var radius := ItemDB.special_param("finisher_blast", "radius", 3.5)
		var damage := ItemDB.special_param("finisher_blast", "damage", 22.0) * special_count("finisher_blast")
		_damage_area(center, radius, damage, 8.0, "finisher_blast")
		Fx.ground_hit(get_parent(), center, radius, Color(1.0, 0.55, 0.15, 0.9))


func ranged_attack_connected(enemy: Node3D) -> void:
	_add_rust(enemy)
	if special_count("overcharge_chain") > 0:
		_hits_for_chain += 1
		if _hits_for_chain >= int(ItemDB.special_param("overcharge_chain", "hits_needed", 5.0)):
			_hits_for_chain = 0
			_trigger_chain()


func _cancel_attack() -> void:
	_variant = ""
	_strike_recover = 0
	_return_cut = false
	_return_cut_mult = 1.0
	_lunge_invuln_above = -1
	_pending_combo_link = ""
	_attack_runner.cancel(is_attacking and not _is_finisher() and _special_kind == "")
	is_attacking = false
	_special_kind = ""
	_attack_buffered = false


func _is_finisher() -> bool:
	return _special_kind == "" and _combo_step == combo_damage.size() - 1


## [dégâts, recul, étiquette] du coup en cours
func _current_hit() -> Array:
	if _special_kind == "dash":
		return [float(_dash_attack_cfg["damage"]) + _return_cut_bonus(), float(_dash_attack_cfg["knockback"]), "dash_attack"]
	if _variant == "pause" and hero_id == "fantassin":
		var spin: Dictionary = _moves.pause_cfg()
		return [combo_damage[_combo_step] * float(spin.get("damage_mult", 0.85)) + _return_cut_bonus(),
			float(spin.get("knockback", combo_knockback[_combo_step])), "moulinet"]
	return [combo_damage[_combo_step] + _return_cut_bonus(), combo_knockback[_combo_step], "finisher" if _is_finisher() else "combo"]


func _consume_return_cut() -> void:
	_return_cut_mult = 1.0
	_return_cut = _return_cut_ticks > 0
	_return_cut_ticks = 0
	if _return_cut:
		combo_cue.emit("return_cut_spent")


func _return_cut_bonus() -> float:
	return float(hero.get("skill", {}).get("return_cut_bonus", 6.0)) * stat("recall_cut_mult") * _return_cut_mult if _return_cut else 0.0


## Tick actif k sur n (GDD Combat F4) : secteur balayé de droite à gauche (inversé au coup 2) ;
## une cible très proche est touchée dès le premier tick ; une seule touche par cible et par coup (HitRegistry).
func _deal_attack_hits(k: int, n: int) -> void:
	var finisher := _is_finisher()
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	var world := get_world_3d()
	var hero_angle := attack_half_angle_deg
	var hero_range := attack_range
	match hero_id:
		"fantassin":
			hero_range = melee_reach()
		"demain_9":
			hero_angle = [24.0, 41.0, 61.0][_combo_step]
			hero_range *= 0.90 if _combo_step == 1 else 1.0
	var targets: Array = []
	if _variant == "pause" and hero_id == "fantassin":
		# Moulinet : tour complet, tout ce qui est à portée autour de lui est touché au premier tick actif
		if k == 1:
			# Le tour complet porte plus loin que la lame (`radius_mult`) : c'est le coup qui dégage autour de lui
			var spin_range := hero_range * float(_moves.pause_cfg().get("radius_mult", 1.0))
			targets = HitQuery.disc(world, global_position, spin_range, HitQuery.LAYER_ENEMY, [self])
			if FantassinFx.enabled(self):
				FantassinFx.moulinet(get_parent(), global_position, _attack_dir, spin_range, stat("sword_reach_mult"))
			else:
				Fx.ground_hit(get_parent(), global_position + Vector3.UP * 0.9, spin_range, Color(SWORD_ENERGY, 0.85), 0.22)
	else:
		var sec: Vector2 = AttackRunner.sector(k, n, hero_angle, _combo_step == 1)
		var sec_dir := _attack_dir.rotated(Vector3.UP, -deg_to_rad((sec.x + sec.y) * 0.5))
		var sec_half := absf(sec.y - sec.x) * 0.5 + 2.0
		# Secteur incliné vers le viseur autour de la poitrine : viser le ciel ne touche plus les ennemis au sol éloignés
		targets = HitQuery.wedge(world, global_position, sec_dir, hero_range, sec_half, HitQuery.LAYER_ENEMY, [self],
			2.6, -0.4, aim_pitch, float(_aim_cfg().get("origin_height", 1.2)))
		if k == 1:
			targets.append_array(HitQuery.disc(world, global_position, 0.4, HitQuery.LAYER_ENEMY, [self]))
	if _variant == "pause" and hero_id == "demain_9" and k == 1:
		# Talon à retardement : l'écho du talon refrappe la même zone un peu plus tard
		_moves.schedule_heel_echo(global_position, _attack_dir, hero_range, hero_angle, combo_damage[_combo_step],
			combo_knockback[_combo_step])
	for node: Node3D in targets:
		if not _swing_hits.try_register(node):
			continue
		var crit := Combat.roll_crit(stat("crit_chance"))
		any_crit = any_crit or crit
		var cur := _current_hit()
		var landed := Combat.hit(node, cur[0], global_position, cur[1], _hero_opts({
			"is_crit": crit, "tag": cur[2], "combo_link": _combo_link, "recall_charged": _return_cut,
			"type": "feu" if hero_id == "severe" else "physique",
		}))
		if landed <= 0:
			continue
		if _roster_kit:
			_roster_kit.on_melee_hit(node, finisher)
		var marks := int(_moves.pause_cfg().get("rust_marks", 1)) if _variant == "pause" and hero_id == "fantassin" else 1
		_add_rust(node, marks + _recall_rust_extra())
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	if hit_count > 0:
		_swing_landed = true
	if hit_count > 0 and not _swing_cut_done:
		# Augment « Mesure d'avance » (Demain-9) : une seule réduction par coup, quel que soit le nombre de cibles
		_swing_cut_done = true
		var cut := stat("kick_cooldown_cut")
		var shortened := HeroKit.cooldown_after_cut(_skill_cooldown_left, cut,
			float(hero.get("skill", {}).get("cooldown_cut_floor", 0.0)))
		if shortened < _skill_cooldown_left:
			_skill_cooldown_left = shortened
			combo_cue.emit("tempo_cut")
			if hero_id == "demain_9" and DemainFx.enabled(self):
				DemainFx.time_shards(get_parent(), global_position + Vector3.UP * 1.2, 4, 3.0, 0.15)
			else:
				Fx.ground_hit(get_parent(), global_position + Vector3.UP * 0.1, 0.8, Color(Roster.COLORS.get(hero_id, Color.WHITE), 0.7), 0.16)
	# Renvoyer les orbes ennemis d'un coup d'épée (zones de détection « orbe » : calque 8)
	var orb_count := 0
	for area in HitQuery.wedge(world, global_position, _attack_dir, melee_reach() + 0.5, minf(attack_half_angle_deg + 15.0, 89.0), HitQuery.LAYER_PROJECTILE, [self]):
		var orb := area.get_parent() as Node3D
		if orb != null and orb.is_in_group("enemy_projectile") and _swing_hits.try_register(orb):
			orb.call("reflect", _attack_dir, self)
			Combat.events().projectile_reflected.emit(orb, self)
			orb_count += 1
	# Objet « Finisher Explosif »
	var blast := special_count("finisher_blast")
	if finisher and blast > 0 and k == 1:
		var center := global_position + _attack_dir * 1.5
		var radius := ItemDB.special_param("finisher_blast", "radius", 3.5)
		hit_count += _damage_area(center, radius, ItemDB.special_param("finisher_blast", "damage", 22.0) * blast, 8.0, "finisher_blast")
		Fx.ground_hit(get_parent(), center, radius, Color(1.0, 0.55, 0.15, 0.9))
		add_shake(0.4)
	# Objet « Gant de Surcharge »
	if hit_count > 0 and special_count("overcharge_chain") > 0:
		_hits_for_chain += hit_count
		if _hits_for_chain >= int(ItemDB.special_param("overcharge_chain", "hits_needed", 5.0)):
			_hits_for_chain = 0
			_trigger_chain()
	if hit_count > 0:
		Audio.play(_attack_sfx("impact", str(Roster.HIT_SOUNDS.get(hero_id, "finisher" if finisher else "hit"))), global_position)
	if orb_count > 0:
		Audio.play("reflect", global_position)
	if hit_count + orb_count > 0:
		# Paliers de force de frappe (2026-12-03) : finisher > critique > coup ; arrêt, secousse et kick lus dans
		# feedback.json (hitstop_ms, shake, shake > kick). Présentation locale seulement (ADR-0005).
		var tier := "finisher" if finisher else ("crit" if any_crit else "hit")
		_hit_stop(Feedback.ms(tier), hit_bodies)
		add_shake(Feedback.trauma(tier))
		if hit_count > 0:
			add_kick("light" if tier == "hit" else tier, _attack_dir)


## Options communes des coups du héros (équipe, source, stats d'attaque).
func damage_multiplier() -> float:
	return stat("damage_mult") * (1.0 + armor_power_bonus())


## Passif « Acier résonant » (Brèche) : part de dégâts gagnée grâce à l'armure au-dessus de la base du héros.
## L'augment « Acier vivant » (`armor_power_mult`) relève le taux et le plafond. 0 pour les autres héros.
## Exemple : 40 d'armure gagnée, 0,005 par point, plafond 0,4 → 0,2 (+20 % de dégâts).
func armor_power_bonus() -> float:
	if hero_id != "breche":
		return 0.0
	var passive: Dictionary = hero.get("passive", {})
	var bonus_armor := maxf(0.0, stat("armor") - float(hero["stats"].get("armor", 0.0)))
	return HeroKit.armor_power(bonus_armor, float(passive.get("armor_damage_per_point", 0.0)),
		float(passive.get("armor_damage_cap", 0.0)), stat("armor_power_mult"))


## Portée du combo au corps à corps (augment « Rallonge d'énergie » pour le Fantassin).
func melee_reach() -> float:
	return attack_range * (stat("sword_reach_mult") if hero_id == "fantassin" else 1.0)


## Curseur de visée du HUD (2026-12-02), lecture seule : direction du prochain coup (celle de la caméra, comme
## `_start_attack`), portée, point de convergence des remparts, prochain coup du combo (`step`, −1 quand Sévère n'a
## aucun croissant prêt) et s'il s'agit du finisher. Aucun effet sur la simulation.
func aim_preview() -> Dictionary:
	var n := combo_damage.size()
	var cs := _combo_as_host()   # héros prédit : le combo tel que l'hôte le compte (il fait foi)
	var step := 0
	if _pause_ready and _moves != null and _moves.pause_finisher_ready(cs, n, _attack_runner.combo_window_left):
		step = n - 1   # clic, clic, pause : le prochain clic ouvre le finisher « pause » (comme `_start_attack`)
	elif n > 0 and cs >= 0 and (is_attacking or _attack_runner.combo_window_left > 0):
		step = (cs + 1) % n
	var reach := melee_reach()
	var convergence := 0.0
	if hero_id == "severe" and _roster_kit != null and _roster_kit.crescents != null:
		step = _roster_kit.crescents.next_step()
	elif hero_id == "breche":
		reach = attack_range * stat("rempart_range_mult")
		convergence = float(hero.get("attack", {}).get("convergence", 0.0)) * stat("rempart_range_mult")
	return {"dir": aim_forward(), "reach": reach, "convergence": convergence,
		"step": step, "finisher": n > 0 and step == n - 1, "dead": _dead}


func _hero_opts(extra: Dictionary = {}) -> Dictionary:
	var o := {"source": self, "team": "hero", "damage_stat": damage_multiplier(), "crit_damage": stat("crit_damage")}
	if _read_ticks > 0 and not bool(extra.get("soft", false)):
		# Coup renforcé par une esquive lue : bonus de dégâts, rendu comme un coup lourd
		o["damage_stat"] = float(o["damage_stat"]) * (1.0 + float(_read_cfg().get("damage_bonus", 0.0)))
		o["empowered"] = true
	o.merge(extra, true)
	return o


## Inflige des dégâts de zone à tous les ennemis dans un rayon (requête de forme). Renvoie le nombre touchés.
func _damage_area(center: Vector3, radius: float, base: float, knockback: float, tag := "area") -> int:
	return _damage_area_nodes(center, radius, base, knockback, tag).size()


## Comme `_damage_area`, mais renvoie les ennemis touchés.
func _damage_area_nodes(center: Vector3, radius: float, base: float, knockback: float, tag := "area") -> Array:
	var touched: Array = []
	for node in HitQuery.disc(get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [self]):
		if Combat.hit(node, base, center, knockback, _hero_opts({"area": true, "tag": tag})) > 0:
			touched.append(node)
	return touched


func _trigger_chain() -> void:
	var stacks := special_count("overcharge_chain")
	var max_range := ItemDB.special_param("overcharge_chain", "range", 9.0)
	var targets_count := int(ItemDB.special_param("overcharge_chain", "targets_base", 2.0)) + stacks
	var base := ItemDB.special_param("overcharge_chain", "damage", 15.0)
	var candidates: Array = HitQuery.disc(get_world_3d(), global_position, max_range, HitQuery.LAYER_ENEMY, [self])
	candidates.sort_custom(func(a: Node3D, b: Node3D) -> bool:
		return a.global_position.distance_squared_to(global_position) < b.global_position.distance_squared_to(global_position))
	var from := global_position + Vector3(0.0, 1.2, 0.0)
	for i in mini(targets_count, candidates.size()):
		var enemy := candidates[i] as Node3D
		var to := enemy.global_position + Vector3(0.0, 0.9, 0.0)
		Fx.beam(get_parent(), from, to, Color(0.55, 0.85, 1.0))
		Combat.hit(enemy, base, global_position, 2.0, _hero_opts({"type": "foudre", "tag": "chain"}))
		from = to


# --- Compétence : Lame boomerang ----------------------------------------------

func _skill_cooldown_total() -> float:
	return HeroKit.skill_cooldown(skill_cooldown, stat("skill_cooldown_mult"))


## État commun soumis aux règles de lancer (HeroKit) : le serveur décide, un client ne consomme rien (TR-heros-002).
## Le héros prédit de l'invité (E19) lance aussi compétence et ultime chez lui, tout de suite : mouvement, visuels et
## recharges y sont une PRÉDICTION ; l'hôte décide de leurs effets (dégâts : `Combat.apply` ne fait rien sans
## autorité) et ses accusés recalent recharges et jauge.
func _kit_state(extra: Dictionary) -> Dictionary:
	var state := {"authority": Rng.is_authority() or predicted or puppet, "dead": _dead, "stunned": _stagger_ticks > 0}
	state.merge(extra, true)
	return state


func _use_skill() -> void:
	var recast: bool = _roster_kit.has_recast() if _roster_kit else _has_boomerang_out()
	if HeroKit.skill_refusal(_kit_state({"cooldown_left": _skill_cooldown_left, "recast": recast,
			"locked": _breche_locked() or _severe_casting() or _demain_casting() or (hero_id == "breche" and is_dashing)})) != HeroKit.OK:
		return
	# La compétence part : charge et piqué s'arrêtent. Le rappel de la lame du Fantassin garde la charge (Estoc chargé armé)
	if _roster_kit or not recast:
		_moves.cancel()
	if _roster_kit:
		var aim := aim_forward()
		_roster_kit.use_skill(aim)
		if not recast:
			_skill_cooldown_left = _skill_cooldown_total()
		skill_used.emit()
		return
	if recast:
		var recalled_primary := false
		for i in _boomerangs.size():
			var b = _boomerangs[i]
			if is_instance_valid(b):
				var recalled: bool = b.call("recall")
				if i == 0 and recalled:
					_manual_recall = true
					recalled_primary = true
		if recalled_primary and special_count("unique_recall_blades") > 0:
			var aim := AimRules.vector(aim_yaw, maxf(aim_pitch, 0.0))   # même hauteur que la lame principale
			var count := int(ItemDB.special_param("unique_recall_blades", "count", 4.0))
			var spread := ItemDB.special_param("unique_recall_blades", "spread_rad", 0.6)
			for i in count:
				var angle := lerpf(-spread * 0.5, spread * 0.5, float(i) / maxf(count - 1, 1))
				_spawn_boomerang(aim.rotated(Vector3.UP, angle), false)
		return
	# Lame vers le viseur, en hauteur aussi (un viseur baissé la garde à plat : à 1,1 m elle touche déjà les ennemis au sol)
	var dir := AimRules.vector(aim_yaw, maxf(aim_pitch, 0.0))
	_manual_recall = false
	body.rotation.y = aim_yaw
	_boomerangs.clear()
	if _spin_throw_open():
		_spin_throw(dir)
		return
	# « Boomerang Jumeau » et « Lame de renfort » : lames supplémentaires en éventail, sans limite de nombre
	var total := 1 + special_count("twin_boomerang") + roundi(stat("blade_count_add"))
	var spread := HeroKit.blade_fan_step(total, ItemDB.special_param("twin_boomerang", "angle_deg", 22.0),
			float(hero.get("skill", {}).get("max_fan_deg", 75.0)))
	for i in total:
		_spawn_boomerang(dir.rotated(Vector3.UP, HeroKit.blade_fan_offset(i, spread)), i == 0)
	_skill_cooldown_left = _skill_cooldown_total()
	_rust_cut_left = float(hero.get("passive", {}).get("cooldown_cut_max_per_throw", -1.0))
	Audio.play(_attack_sfx("blade_throw", "blade_throw"), global_position)
	if hero_id == "fantassin" and FantassinFx.enabled(self):
		FantassinFx.blade_throw(get_parent(), global_position + Vector3.UP * 1.1, dir, stat("sword_reach_mult"))
	_squash(Vector3(1.15, 0.9, 1.15))
	skill_used.emit()


## Moulinet-Lame (audit des héros 2026-12-05, §3.2 n° 3 ; `combos > spin_throw`) : vrai pendant les ticks actifs du
## Moulinet et les `late_ticks` ticks suivants.
func _spin_throw_open() -> bool:
	var c: Dictionary = hero.get("combos", {}).get("spin_throw", {})
	if c.is_empty() or not is_attacking or _variant != "pause" or hero_id != "fantassin":
		return false
	if _attack_runner.phase == AttackRunner.Phase.ACTIVE:
		return true
	return _attack_runner.phase == AttackRunner.Phase.RECOVERY \
		and int(_attack_runner.phases[2]) - _attack_runner.ticks_left() < int(c.get("late_ticks", 6))


## Lance `blades` lames en cercle autour du héros (dégâts et portée réduits) ; la première est la lame principale.
func _spin_throw(dir: Vector3) -> void:
	var c: Dictionary = hero["combos"]["spin_throw"]
	var count := maxi(int(c.get("blades", 8)), 1)
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	for i in count:
		_spawn_boomerang(flat.rotated(Vector3.UP, TAU * float(i) / float(count)), i == 0)
		var blade := _boomerangs[_boomerangs.size() - 1]
		blade.set("damage", float(blade.get("damage")) * float(c.get("damage_mult", 0.5)))
		blade.set("max_distance", float(c.get("range", 6.0)) * stat("blade_range_mult"))
	_skill_cooldown_left = _skill_cooldown_total()
	_rust_cut_left = float(hero.get("passive", {}).get("cooldown_cut_max_per_throw", -1.0))
	Audio.play(_attack_sfx("blade_throw", "blade_throw"), global_position)
	if FantassinFx.enabled(self):
		FantassinFx.moulinet(get_parent(), global_position, flat, float(c.get("range", 6.0)) * 0.5, stat("sword_reach_mult"))
	combo_cue.emit("spin_throw")
	skill_used.emit()


## Estoc chargé armé (audit des héros 2026-12-05, §3.2 n° 4 ; `combos > armed_thrust`) : appelé au relâchement de
## l'Estoc chargé. Dans la fenêtre de rappel, le bonus de rappel est multiplié et le début de la ruée est invulnérable.
func arm_charged_thrust() -> bool:
	var c: Dictionary = hero.get("combos", {}).get("armed_thrust", {})
	if c.is_empty() or _return_cut_ticks <= 0:
		return false
	_consume_return_cut()
	_return_cut_mult = float(c.get("bonus_mult", 2.0))
	_lunge_invuln_pending = int(c.get("invulnerable_ticks", 4))   # converti par `start_lunge`, qui connaît la durée
	combo_cue.emit("armed_thrust")
	return true


func _spawn_boomerang(dir: Vector3, primary: bool) -> void:
	var boomerang := BoomerangScript.new() as Node3D
	boomerang.set("thrower", self)
	boomerang.set("direction", dir)
	boomerang.set("damage", skill_damage * stat("skill_damage_mult"))
	boomerang.set("max_distance", skill_range * stat("blade_range_mult"))
	boomerang.set("return_damage_mult", stat("blade_return_mult"))
	get_parent().add_child(boomerang)
	boomerang.global_position = global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
	if primary:
		boomerang.connect("caught", _on_boomerang_caught)
		# La croix quitte le dos du Fantassin pendant le vol (bible §5)
		_set_back_blades_visible(false)
		# Méthode liée, pas de fonction anonyme qui capture le héros : la connexion meurt avec lui (audit point 73)
		boomerang.tree_exited.connect(_set_back_blades_visible.bind(true))
	_boomerangs.append(boomerang)


func _set_back_blades_visible(on: bool) -> void:
	if not is_inside_tree():
		return
	var model := get_node_or_null("Body/Model")   # ancien ou nouveau modèle (le chemin du squelette diffère)
	var blades := model.find_child("Lames", true, false) as Node3D if model != null else null
	if blades:
		blades.visible = on


func _has_boomerang_out() -> bool:
	for b in _boomerangs:
		if is_instance_valid(b) and not b.is_queued_for_deletion():
			return true
	return false


func _on_boomerang_caught() -> void:
	Audio.play(_attack_sfx("blade_catch", "blade_catch"), global_position)
	if hero_id == "fantassin" and FantassinFx.enabled(self):
		FantassinFx.blade_catch(get_parent(), global_position + Vector3.UP * 1.2)
	_skill_cooldown_left *= 1.0 - skill_catch_refund
	if bool(_hero_light().get("body_flash_on_catch", true)):
		_flash(HERO_ENERGY)
	if _manual_recall and not _dead:
		_return_cut_ticks = int(hero.get("skill", {}).get("return_cut_ticks", 18))
		_pulse_sword(3.5)
		combo_cue.emit("return_cut_ready")
	_manual_recall = false


func get_dash_cooldown_ratio() -> float:
	if replica and not predicted and _net_dash_ratio >= 0.0:
		return _net_dash_ratio
	return _dash_cooldown_left / _dash_cooldown_total()


func get_skill_cooldown_ratio() -> float:
	if replica and not predicted and _net_skill_ratio >= 0.0:
		return _net_skill_ratio
	if _has_boomerang_out():
		return 1.0
	return _skill_cooldown_left / _skill_cooldown_total()


## Secondes de recharge restantes du dash, pour l'affichage chiffré du HUD (audit du 2026-12-04, point 39).
func get_dash_cooldown_seconds() -> float:
	return get_dash_cooldown_ratio() * _dash_cooldown_total()


## Secondes de recharge restantes de la compétence, pour l'affichage chiffré du HUD (point 39).
func get_skill_cooldown_seconds() -> float:
	return get_skill_cooldown_ratio() * _skill_cooldown_total()


func is_skill_in_flight() -> bool:
	return hero_id == "fantassin" and _has_boomerang_out()


func skill_prompt() -> String:
	if _roster_kit and _roster_kit.has_recast():
		return tr("Lancer les remparts") if hero_id == "breche" else tr("Retour")
	if hero_id == "fantassin" and _has_boomerang_out():
		return tr("Rappeler la lame")
	return str(hero.get("skill", {}).get("name", tr("Lame")))


func crescent_prompt() -> String:
	return _roster_kit.crescents.attack_hint() if hero_id == "severe" and _roster_kit.crescents else ""


func set_forged_crescents(extra: int) -> void:
	if hero_id == "severe" and _roster_kit.crescents:
		_roster_kit.crescents.set_extra_fragments(extra)


func sync_crescents() -> void:
	if hero_id == "severe":
		set_forged_crescents(roundi(stat("crescent_count_add")))


func skill_recast_ratio() -> float:
	return _roster_kit.recast_ratio() if _roster_kit else -1.0


func practice_guard_impact() -> bool:
	if not hub_mode or hero_id != "breche" or _roster_kit.guard_left <= 0.0:
		return false
	_roster_kit.store_impact(8.0)
	Audio.play(_attack_sfx("parry", "shield_block"), global_position)
	return true


# --- Esquive au dernier moment ---------------------------------------------------

## Réglages de l'esquive lue (`hero_controller.json > read_dodge`).
func _read_cfg() -> Dictionary:
	return GameData.get_domain("hero_controller").get("read_dodge", {})


## Vrai tant que le prochain coup du héros est renforcé par une esquive lue (HUD, tests).
func is_read_empowered() -> bool:
	return _read_ticks > 0


## Appelé par `Combat.apply` (serveur seulement) quand un coup est ignoré parce que le héros est invulnérable.
## Un vrai coup ennemi évité pendant le dash (ou la ruée invulnérable qui le prolonge) est « lu », une fois par dash :
## le dash redevient prêt peu après la fin du dash en cours et le prochain coup est renforcé (GDD Contrôleur du héros,
## Player Fantasy). Aucun ralenti : le multijoueur partage le temps.
func on_hit_evaded(packet: RefCounted) -> void:
	var cfg := _read_cfg()
	if _dead or not bool(cfg.get("enabled", false)):
		return
	var dodging := is_dashing or (_strike_ticks_left > 0 and _special_kind == "dash")
	if not HeroKit.is_read_dodge(dodging, _read_this_dash, packet.soft):
		return
	_read_this_dash = true
	var dash_left := float(_dash_ticks_left) / TICKS_PER_SECOND if is_dashing else 0.0
	var floor_extra := float(GameData.get_domain("hero_controller").get("dash", {}).get("cooldown_min_extra_seconds", 0.25))
	_dash_cooldown_left = HeroKit.read_dodge_cooldown(_dash_cooldown_left, dash_left,
		float(cfg.get("refill_after_dash_seconds", 0.25)), floor_extra)
	_read_ticks = _cooldown_ticks(float(cfg.get("empowered_seconds", 1.5)))
	_read_spent = false
	read_dodge.emit()
	combo_cue.emit("esquive_lue")
	var color := Color(str(cfg.get("flash_color", "#ffd25a")))
	_flash(color, float(cfg.get("flash_strength", 1.0)))
	Audio.play(str(cfg.get("sound", "esquive_lue")), global_position)
	# Éclat or de part et d'autre du buste, en travers du dash (jamais un cercle au sol : leçon du 2026-11-22)
	var sp: Dictionary = cfg.get("sparks", {})
	var side := _dash_direction.cross(Vector3.UP)
	if side.length() < 0.1:
		side = Vector3.RIGHT
	for s in [-1.0, 1.0]:
		ImpactSparks.spawn(get_parent(), global_position + Vector3(0.0, 1.1, 0.0), side * s + Vector3(0.0, 0.6, 0.0),
			color, int(float(sp.get("count", 14)) * 0.5), float(sp.get("speed", 7.5)), float(sp.get("life", 0.32)),
			float(sp.get("size", 1.0)))


## Le coup renforcé a touché `target` : étincelles or sur la première cible, bonus retiré au tick suivant.
func _spend_read_dodge(target: Object) -> void:
	if _read_spent:
		return
	_read_spent = true
	var cfg := _read_cfg()
	var hs: Dictionary = cfg.get("hit_sparks", {})
	if target is Node3D and is_instance_valid(target):
		# Gerbes sur les côtés et vers le haut : vers l'avant, la cible elle-même les cacherait à la caméra
		var at: Vector3 = (target as Node3D).global_position + Vector3(0.0, 1.0, 0.0)
		var side := (at - global_position).cross(Vector3.UP).normalized()
		if side.length() < 0.1:
			side = Vector3.RIGHT
		for s in [-1.0, 1.0]:
			ImpactSparks.spawn(get_parent(), at, side * s + Vector3(0.0, 0.8, 0.0), Color(str(cfg.get("flash_color", "#ffd25a"))),
				int(float(hs.get("count", 10)) * 0.5), float(hs.get("speed", 8.0)), float(hs.get("life", 0.28)),
				float(hs.get("size", 1.0)))


# --- Dégâts reçus -------------------------------------------------------------

## Profil lu par Combat.apply (armure en points, résistances par type, invulnérabilités).
func combat_profile() -> Dictionary:
	return {"armor": stat("armor"), "resist": StatCatalog.resistances(stat_block),
			"invulnerable": is_invulnerable(), "dead": _dead, "team": "hero"}


func incoming_multiplier(packet: RefCounted) -> float:
	# « damage_taken_mult » : dégâts subis (mutateur Sang Chaud, GDD Mutateurs F3)
	return (_roster_kit.guard_multiplier() if _roster_kit else 1.0) * stat("damage_taken_mult") * _front_block(packet)


## Mur d'acier (Brèche, clic maintenu) : multiplicateur des dégâts d'un coup venu de face pendant la charge.
func _front_block(packet: RefCounted) -> float:
	if not is_charging() or not (hero.get("combos", {}) as Dictionary).get("charge", {}).has("front_block"):
		return 1.0
	# Seuls les coups d'un ennemi sont parés : pas les dégâts sur la durée ni les pièges du décor. Les orbes des tireurs
	# (`projectile`, sans source : le tireur peut être mort) sont des coups d'ennemi venus de face (audit 2026-12-04, point 22)
	if packet.soft:
		return 1.0
	var enemy_shot: bool = packet.tag == "projectile" and packet.team == "enemy"
	if not enemy_shot and (packet.source == null or not is_instance_valid(packet.source)):
		return 1.0
	var c: Dictionary = hero["combos"]["charge"]
	return HeroMoves.front_block_multiplier(global_position, aim_forward(),
		packet.origin, float(c.get("front_half_angle_deg", 70.0)), float(c.get("front_block", 0.6)))


## Vrai pendant une charge de clic maintenu (combos avancés).
func is_charging() -> bool:
	return _moves != null and _moves.charging


## Vrai pendant la garde des Remparts (Brèche) : les ennemis proches y voient une provocation (GDD Multijoueur PVE S1).
func is_guarding() -> bool:
	return _roster_kit != null and float(_roster_kit.get("guard_left")) > 0.0


## Le combo de base n'est plus « en cours » : plus de saut du combo ni de finisher « pause ».
func _clear_combo_flags() -> void:
	_combo_hit_live = false
	_pause_ready = false


## Appelé par Combat.apply avec les dégâts finaux (entiers) : PV, recul, réactions.
func on_damage(final: int, packet: RefCounted) -> void:
	var dmg := float(final)
	var from: Vector3 = packet.origin
	var knockback: float = packet.knockback
	var soft: bool = packet.soft
	_ult.take_damage(dmg)
	# Légendaire « Cape du Dernier Souffle » (Second souffle) : le coup mortel laisse à 1 PV et ouvre une riposte
	if health - dmg <= 0.0 and special_count("last_breath") > 0 and _breath_kills_left <= 0:
		_second_wind()
		return
	health = maxf(health - dmg, 0.0)
	health_changed.emit(health, max_health)
	if not soft and health > 0.0:
		_try_bulwark_pulse()
	if _roster_kit and _roster_kit.guard_left > 0.0:
		# Audit des héros 2026-12-05 : le stock part du coup reçu avant la garde et l'armure (`packet.base`),
		# sinon plus Brèche avait d'armure, moins elle stockait
		_roster_kit.store_impact(maxf(float(packet.base), dmg), soft, packet.source)
		Audio.play(_attack_sfx("parry", "shield_block"), global_position)
		if health <= 0.0:
			_die()
		return
	if _front_block(packet) < 1.0:
		# Mur d'acier : le coup de face est encaissé sans recul ni étourdissement, la charge continue
		Audio.play("shield_block", global_position)
		_flash(Color(0.62, 0.32, 1.0))
		if health <= 0.0:
			_die()
		return
	if soft:
		_flash(Color(1.0, 0.5, 0.1))
		if health <= 0.0:
			_die()
		return
	var dir := global_position - from
	dir.y = 0.0
	apply_knockback(dir, knockback)
	velocity.y = 3.0
	_hurt_ticks = hurt_iframes_ticks
	apply_stagger(hurt_stagger_ticks)
	_cancel_attack()
	_moves.cancel()
	_flash(Color(1.0, 0.15, 0.1))
	Audio.play("hurt", global_position)
	add_shake(Feedback.trauma("hurt"))
	_hit_stop(Feedback.ms("hurt"))
	hurt.emit(from, knockback)
	if health <= 0.0:
		_die()


# --- Interface imposée au contrôleur (GDD Combat, story combat-005) ---------------------------------

## Étourdit le héros `ticks` ticks (pas de déplacement voulu, ni attaque, ni dash).
func apply_stagger(ticks: int) -> void:
	_stagger_ticks = maxi(_stagger_ticks, ticks)


## Recul F5 : vitesse horizontale K × (1 − résistance au recul), décélération 30 m/s² pendant l'étourdissement.
func apply_knockback(direction: Vector3, k: float) -> void:
	var flat := Vector3(direction.x, 0.0, direction.z)
	if flat.length() < 0.001 or k <= 0.0:
		return
	var v := k * (1.0 - clampf(stat("knockback_resist"), 0.0, 0.8))
	var h := flat.normalized() * v
	velocity.x = h.x
	velocity.z = h.z


## Ralentissement temporaire (couche mult de la vitesse, source « slow »).
func set_slowed(factor: float, ticks: int) -> void:
	stat_block.remove_source("slow")
	if factor < 1.0 and ticks > 0:
		stat_block.add_modifier(&"move_speed_mult", "mult", clampf(factor, 0.1, 1.0), "slow", ticks)


## Oriente le corps vers une direction (finishers, réapparition…).
func face_direction(direction: Vector3) -> void:
	if Vector3(direction.x, 0.0, direction.z).length() > 0.001:
		body.rotation.y = atan2(-direction.x, -direction.z)


static func _sec_to_ticks(seconds: float) -> int:
	return maxi(0, roundi(seconds * 60.0))


## Réglages du plan d'ultime du héros (vide = aucun) : `heroes/<héros>.json > vfx > aaa > ult_camera`, seulement en
## rendu AAA du héros, sur la caméra de CE poste (jamais pour un héros distant ou un bot) et si la secousse n'est pas
## coupée dans les options.
func _cast_camera_cfg() -> Dictionary:
	if not camera.current or _motion_scale() <= 0.0:
		return {}
	var v: Dictionary = hero.get("vfx", {})
	if str(v.get("style", "aaa")) != "aaa":
		return {}
	return (v.get("aaa", {}) as Dictionary).get("ult_camera", {})


## Part de mouvement d'écran voulue par le joueur (Options > secousse de l'écran, 0..1).
func _motion_scale() -> float:
	return clampf(float(_setting_gameplay("screen_shake", 1.0)), 0.0, 1.0)


func _start_cast_camera(windup: float) -> void:
	var c := _cast_camera_cfg()
	if c.is_empty() or puppet:
		return   # marionnette : l'ultime d'un autre joueur ne prend ni la caméra ni l'écran de ce poste
	_cast_cam.begin(windup, c)
	if _screen_punch == null:
		_screen_punch = ScreenPunch.attach(self)
	_screen_punch.call("charge", windup, c, _motion_scale())


func _release_cast_camera() -> void:
	if not _cast_cam.active():
		return
	var c := _cast_camera_cfg()
	_cast_cam.release(c)
	if _screen_punch != null:
		_screen_punch.call("release", c, _motion_scale())


func _die() -> void:
	_entrance_lock_ticks = 0
	_cast_cam.cancel()
	if _screen_punch != null:
		_screen_punch.call("stop")
	_dead = true
	Audio.play_voice("hero_death", global_position, hero_id)   # réplique de mort (R10, vide tant qu'aucune voix n'est livrée)
	_moves.cancel(true)
	_clear_combo_flags()
	_air_cast_left = 0
	# Tous les héros (audit 2026-11-13) : tué en pleine plongée, le héros réapparaissait en frappant le sol
	_plunging = false
	_plunge_recover = 0
	if hero_id == "breche":
		is_dashing = false
		_ram_armed = false
	# Tous les héros (audit 2026-12-04, point 21) : tué pendant un coup ou une ruée (Estoc chargé, attaque en dash), le
	# héros reprenait ce coup à sa réapparition
	_cancel_attack()
	_strike_ticks_left = 0
	if _roster_kit:
		_roster_kit.reset()
	_ult_windup_left = -1.0
	for b in _boomerangs:
		if is_instance_valid(b):
			b.queue_free()
	_boomerangs.clear()
	body.visible = true
	died.emit()
	# Mort propre à chaque héros : vrai clip de squelette (HeroEntrance, 2026-11-25). Sans données, le clip de mort du
	# modèle joué par l'animateur (signal `died`). Le corps n'est plus jamais aplati.
	if _entrance != null:
		_entrance.call("play", "death")


## Réplique (invité réseau, plan multijoueur E10a) : PV, PV max et état « à terre » donnés par l'hôte. Affichage seulement
## (HUD, corps à terre) : ni signal `died`, ni réapparition, ni effet de gameplay. Sans effet hors réplique.
func apply_replica_state(hp: float, hp_max: float, dead: bool) -> void:
	if not replica:
		return
	if hp != health or hp_max != max_health:
		max_health = hp_max
		health = hp
		health_changed.emit(health, max_health)
	if dead != _dead:
		_dead = dead
		if not dead and hp < hp_max:
			Audio.play("coop_revive", global_position)
		# Même mort et même relève que chez l'hôte, sans signal (2026-11-25 : plus de corps aplati)
		if _entrance != null:
			if dead:
				_entrance.call("play", "death")
			elif not bool(_entrance.call("play", "revive" if hp < hp_max else "respawn")):
				_entrance.call("stop")


## Réplique (E13d) : transformation `id` gagnée chez l'hôte. Seulement ce qui se voit (taille, aura, éclat, bannière
## du HUD) : les stats et effets restent ceux de l'hôte.
func apply_replica_transformation(id: String) -> void:
	if not replica or transformations.has(id):
		return
	var catalog := ItemDB.data()
	var found := Transformations.awakening_def(catalog, hero_id)
	if str(found.get("id", "")) != id:
		found = {}
		for family: String in (Transformations.config(catalog).get("families", {}) as Dictionary):
			var def := Transformations.family_def(catalog, family)
			if str(def.get("id", "")) == id:
				found = def
				break
	if found.is_empty():
		return
	transformations.append(id)
	var scale_mult := float(found.get("scale", 1.0))
	if scale_mult != 1.0 and body != null:
		body.scale *= scale_mult
	var color := Color(str(found.get("color", "#ffffff")))
	if _transfo_aura == null:
		_transfo_aura = TransformationAura.new()
		_transfo_aura.name = "AuraTransformations"
		add_child(_transfo_aura)
	_transfo_aura.call("add_transformation", color)
	_flash(color)
	if is_inside_tree() and get_parent() != null:
		ItemPickupFx.transformation(get_parent(), self, found)
	transformation_gained.emit(found)


## Réplique (E13d) : `flags` (SnapshotCodec.HERO_*), jauge d'ultime et recharges de l'hôte (parts de 0 à 1). Le HUD
## de l'invité lit ces valeurs comme en solo ; les autres joueurs voient l'invulnérabilité (clignotement).
func apply_replica_status(flags: int, ult_ratio: float, dash_ratio: float, skill_ratio: float) -> void:
	if not replica:
		return
	_net_invulnerable = flags & 16 != 0
	_net_blink = flags & 32 != 0
	_net_dash_ratio = dash_ratio
	_net_skill_ratio = skill_ratio
	var top: float = _ult.max_charge
	var charge: float = ult_ratio * top
	if predicted and _ult_local_at >= 0 and _sim_tick - _ult_local_at < _ult_grace_ticks and charge > float(_ult.charge):
		return   # ultime lancé ici il y a un instant : la jauge encore pleine de l'hôte (pas encore informé) ne revient pas
	# Demi-pas de quantification (la jauge arrive sur 8 bits) : un pas plein, comparé à lui-même, ne passait pas toujours
	# (254/255 restait affiché quand l'hôte était plein, et l'ultime prédit était refusé ici)
	if absf(charge - float(_ult.charge)) > top / 510.0:
		_ult.set_charge(charge)
		ultimate_changed.emit(float(_ult.charge), top)


## `move_and_slide()` du pas ; le héros prédit note en plus la vitesse donnée, le sol avant le pas et la position
## obtenue (historique du rejeu, E19).
func _slide_and_record() -> void:
	if not predicted:
		move_and_slide()
		return
	_rec_vel_in = velocity
	_rec_floor = is_on_floor()
	_rec_pre = global_position - _rec_from   # pas du kit avant le glissement (Aller-retour de Demain-9 : move_and_collide)
	move_and_slide()
	_rec_after = global_position


## Héros prédit, fin du pas : note le tick dans l'historique du rejeu (E19), avec ce qui l'a déplacé hors du glissement.
func _record_step() -> void:
	if predicted:
		_apply_combo_resync()
		prediction.call("record", _sim_tick, _rec_vel_in, _rec_floor, global_position, _combo_as_host(), _dash_cd_ticks,
			_skill_cd_ticks, _rec_pre, global_position - _rec_after, net_lock_ticks(), velocity, _ult_windup_ticks)


## Invité réseau (plan multijoueur E19) : ce héros LOCAL passe en prédiction (voir `predicted`). `cfg` : net.json
## (réglages prediction_*). Crée le corps fantôme du rejeu : mêmes formes de collision, calque 0 (rien ne le heurte),
## même masque que le héros. Sans effet hors réplique ou déjà fait.
func enable_prediction(cfg: Dictionary) -> void:
	if not replica or predicted:
		return
	prediction = Prediction.new()
	prediction.call("configure", cfg)
	var ghost := CharacterBody3D.new()
	ghost.name = "PredictionGhost"
	ghost.top_level = true
	ghost.collision_layer = 0
	ghost.collision_mask = collision_mask
	for prop in ["floor_snap_length", "floor_max_angle", "safe_margin", "max_slides", "floor_stop_on_slope",
			"floor_block_on_wall", "floor_constant_speed", "slide_on_ceiling", "wall_min_slide_angle", "up_direction"]:
		ghost.set(prop, get(prop))
	for child in get_children():
		if child is CollisionShape3D:
			ghost.add_child((child as CollisionShape3D).duplicate())
	add_child(ghost)
	ghost.global_position = global_position
	ghost.add_collision_exception_with(self)
	prediction.set("ghost", ghost)
	_net_smooth_keep = float(cfg.get("prediction_smooth_keep", _net_smooth_keep))
	_ult_grace_ticks = int(cfg.get("prediction_ult_grace_ticks", _ult_grace_ticks))
	_contact_margin = float(cfg.get("prediction_contact_margin_m", _contact_margin))
	_contact_lookahead = float(cfg.get("prediction_contact_lookahead_s", _contact_lookahead))
	_tick_budget = 0.5
	predicted = true


## Héros prédit : accusé de l'hôte (`Prediction.decode_ack`), appliqué au début du prochain tick.
func queue_net_ack(ack: Dictionary) -> void:
	if predicted:
		_net_acks.append(ack)


## Chez l'hôte : stats de mouvement de ce héros (`Prediction.MOTION_STATS`), envoyées au héros prédit de son invité.
func motion_stats() -> Dictionary:
	var out := {}
	for key: String in Prediction.MOTION_STATS:
		out[key] = stat_block.get_stat(StringName(key))
	return out


func _apply_net_acks() -> void:
	for ack: Dictionary in _net_acks:
		prediction.call("on_depth", float(ack.get("depth", 0.0)), int(ack.get("starved", 0)))
		prediction.set("gravity", gravity * gravity_multiplier * stat("gravity_mult"))
		prediction.set("lock_decel_floor", acceleration)
		prediction.set("lock_decel_air", acceleration * air_control)
		var r: Dictionary = prediction.call("reconcile", ack, global_position)
		_resync_discrete(ack)
		if r.is_empty():
			continue
		global_position = r["pos"]
		var stagger := int(r["stagger"])
		if stagger > 0:
			if _stagger_ticks <= 0:
				# Coup reçu chez l'hôte, pas encore vu ici : même arrêt que chez l'hôte (attaque et combo coupés)
				_cancel_attack()
				_moves.cancel()
			_stagger_ticks = stagger
			velocity = r["vel"]
		elif bool(r.get("carried", false)):
			# Élan vertical de l'hôte (rebond du piqué, chute) rejoué : le héros le reprend, sinon il retombait de sa vitesse
			# prédite et chaque accusé suivant le recorrigeait (yo-yo de Demain-9 en coop, 2026-12-03). Rebond chez l'hôte
			# seulement : le piqué prédit ici s'arrête (il imposait sa vitesse vers le bas à chaque tick).
			velocity = r["vel"]
			if _moves.diving and velocity.y > 0.0:
				_moves.diving = false
		# Correction douce : le corps et la caméra restent où ils étaient et rejoignent le héros en quelques ticks
		_net_offset = Vector3.ZERO if bool(r["snap"]) else _net_offset - (r["move"] as Vector3)
	_net_acks.clear()


## Héros prédit : recale le coup du combo et les recharges du dash et de la compétence sur l'hôte quand ils différaient
## au tick confirmé (geste refusé ou décalé chez lui). Sans ce recalage, un seul coup décalé changeait le coup final de
## toute la série suivante, et donc le pas en avant de chaque coup (mesuré au harnais, 2026-11-22).
func _resync_discrete(ack: Dictionary) -> void:
	var t := int(ack.get("tick", -1))
	var then: Array = prediction.call("discrete_at", t)
	if then.is_empty():
		return
	var n := combo_damage.size()
	var combo_delta := 0
	if n > 0 and int(ack.get("combo", -1)) != int(then[0]):
		# −1 (aucun coup) se lit comme le dernier coup du combo : dans les deux cas, le suivant est le premier
		combo_delta = posmod(posmod(int(ack.get("combo", -1)), n) - posmod(int(then[0]), n), n)
		if combo_delta != 0:
			# Jamais au milieu d'un coup : ses phases ont été choisies à son départ (coup final plus long) ; le décalage
			# attend la fin du coup (`_apply_combo_resync`)
			_combo_resync = posmod(_combo_resync + combo_delta, n)
			_apply_combo_resync()
	var dash_delta := int(ack.get("dash_cd", int(then[1]))) - int(then[1])
	_dash_cd_ticks = maxi(_dash_cd_ticks + dash_delta, 0)
	var skill_delta := int(ack.get("skill_cd", int(then[2]))) - int(then[2])
	_skill_cd_ticks = maxi(_skill_cd_ticks + skill_delta, 0)
	# Blocage (récupération d'une percée, d'un piqué raté, d'une ruée) : sa durée dépend du contact, décidé chez l'hôte
	var lock_delta := int(ack.get("lock", int(then[3]))) - int(then[3])
	if lock_delta != 0:
		if int(ack.get("lock", 0)) > 0:
			_dash_strike_connected = int(ack.get("flags", 0)) & Prediction.ACK_CONNECTED != 0
		if _plunge_recover > _strike_recover:
			_plunge_recover = maxi(_plunge_recover + lock_delta, 0)
		elif _strike_recover > 0:
			# jamais 0 d'un coup : la fin de la percée (combo qui suit, fin de l'attaque) doit passer par son dernier tick
			_strike_recover = maxi(_strike_recover + lock_delta, 1)
		else:
			_strike_recover = maxi(lock_delta, 0)
	if combo_delta != 0 or dash_delta != 0 or skill_delta != 0 or lock_delta != 0:
		prediction.call("shift_discrete", t, combo_delta, n, dash_delta, skill_delta, lock_delta)
	# Ultime : lancé chez l'hôte et pas ici (jauge pas encore pleine ici), ou l'inverse (refusé chez l'hôte)
	var host_ult := int(ack.get("ultw", -1))
	if host_ult >= 0 and int(then[4]) == -1 and _ult_windup_ticks < 0 and not _dead:
		_begin_ultimate(maxi(host_ult - (_sim_tick - t), 0), false)
		prediction.call("mark_ult", t)
	elif host_ult < 0 and int(then[4]) >= 0 and _ult_windup_ticks >= 0:
		_ult_windup_ticks = -1   # refusé chez l'hôte : la préparation s'arrête ici aussi
		_cast_cam.cancel()
		spring_arm.spring_length = _camera_distance + camera_extra_distance
		if _screen_punch != null:
			_screen_punch.call("stop")
		prediction.call("mark_ult", t)


## Héros prédit (E19) : vrai si une réplique d'ennemi vivante touche le segment `from` → `to` élargi de `radius` + la
## marge de contact. Chez l'invité, les répliques n'ont pas de collision (les balayages de coups n'y trouvent rien) : les
## gestes dont le MOUVEMENT dépend du contact (piqué qui rebondit, percée qui touche) le prédisent ainsi. L'hôte décide du
## coup réel ; son accusé corrige la position si la réplique, montrée un peu en retard, n'était plus là.
func predicted_contact(from: Vector3, to: Vector3, radius: float) -> bool:
	var reach := radius + _contact_margin
	for n in get_tree().get_nodes_in_group("enemy"):
		var e := n as Node3D
		var dead: Variant = e.get("is_dead") if e != null and is_instance_valid(e) else true
		if e == null or (dead != null and bool(dead)):
			continue
		# La réplique est montrée en retard (interpolation) et l'invité vit en avance : position prolongée par sa vitesse
		var c := e.global_position + Vector3.UP * 0.9
		if e is CharacterBody3D:
			c += (e as CharacterBody3D).velocity * Vector3(1.0, 0.0, 1.0) * _contact_lookahead
		if Geometry3D.get_closest_point_to_segment(c, from, to).distance_to(c) <= reach:
			return true
	return false


## Ticks où ce héros reste bloqué sur place (récupération d'une percée ou d'un piqué raté, préparation de l'ultime de
## Sévère ou de Brèche) : envoyé dans l'accusé (hôte) et noté dans l'historique (invité), E19.
func net_lock_ticks() -> int:
	var lock := maxi(_strike_recover, _plunge_recover)
	if _ult_windup_ticks >= 0 and hero_id in ["severe", "breche", "demain_9"]:
		lock = maxi(lock, _ult_windup_ticks + 1)
	return lock


## Héros prédit : applique le décalage de combo en attente dès qu'aucun coup n'est en cours.
func _apply_combo_resync() -> void:
	var n := combo_damage.size()
	if _combo_resync == 0 or n <= 0 or is_attacking:
		return
	_combo_step = posmod(posmod(_combo_step, n) + _combo_resync, n)
	_combo_resync = 0


## Coup du combo tel que l'hôte le voit : celui du héros, plus le décalage pas encore appliqué (noté dans l'historique).
func _combo_as_host() -> int:
	var n := combo_damage.size()
	return _combo_step if _combo_resync == 0 or n <= 0 else posmod(posmod(_combo_step, n) + _combo_resync, n)


## Décale le corps et la caméra de l'écart visuel restant (correction douce de la prédiction).
func _apply_net_offset() -> void:
	var d := _net_offset - _net_offset_applied
	if d == Vector3.ZERO or body.top_level:
		return   # corps figé par un arrêt sur coup (Feedback.hitstop) : l'écart sera posé à sa libération
	body.position += d
	pivot.position += d
	_net_offset_applied = _net_offset


## Écouteur Objets/ultime : un ennemi tué par ce héros (ou ses lames) — Combat.events().killed.
func _on_runner_hit(packet: RefCounted, target: Object) -> void:
	if packet.source == self and not _dead and target is Node3D and is_instance_valid(target):
		_roster_kit.runner_heal(packet, target)


func _on_combat_killed(victim: Object, killer: Object) -> void:
	if replica:
		return   # réplique réseau : charge d'ultime, vampirisme… se décident chez l'hôte (jauge reçue par l'instantané)
	if killer == self and victim != self and is_instance_valid(victim) and victim is Node3D:
		on_enemy_killed(victim as Node3D)


## Réactions du héros à un kill (charge d'ultime, vampirisme, sablier)
func on_enemy_killed(_enemy: Node3D) -> void:
	if _dead:
		return
	_ult.gain("kill")
	var vampire := special_count("vampire_kill")
	if vampire > 0:
		health = minf(health + ItemDB.special_param("vampire_kill", "heal", 2.0) * vampire, max_health)
		health_changed.emit(health, max_health)
	var hourglass := special_count("hourglass")
	if hourglass > 0:
		var cut := ItemDB.special_param("hourglass", "cooldown_cut", 0.5) * hourglass
		# Plancher de F4 (Contrôleur du héros) pour le dash, audit du 2026-12-04 point 58
		_dash_cooldown_left = HeroKit.cooldown_after_cut(_dash_cooldown_left, cut, _dash_floor_left())
		# Le plancher de recharge du héros (Demain-9 : 1 s) vaut aussi pour le Sablier
		_skill_cooldown_left = HeroKit.cooldown_after_cut(_skill_cooldown_left, cut,
			float(hero.get("skill", {}).get("cooldown_cut_floor", 0.0)))
	if _breath_kills_left > 0:
		_breath_kills_left = HeroKit.breath_kills_after(_breath_kills_left, 1)
		if _breath_kills_left == 0:
			# La cape se réarme : éclair doré bref, le joueur sait qu'il a de nouveau un filet
			_flash(Color(1.0, 0.85, 0.3))
			Fx.ground_hit(get_parent(), global_position, 1.4, Color(1.0, 0.85, 0.3, 0.85), 0.3)
			combo_cue.emit("second_wind_ready")


## Second souffle (Cape du Dernier Souffle) : 1 PV, invulnérabilité courte, onde qui repousse, puis riposte
## pendant laquelle chaque coup porté soigne. La cape se réarme après `recharge_kills` kills (special_params).
func _second_wind() -> void:
	health = 1.0
	health_changed.emit(health, max_health)
	_hurt_ticks = _sec_to_ticks(ItemDB.special_param("last_breath", "invuln", 1.5))
	_riposte_left = ItemDB.special_param("last_breath", "riposte_time", 4.0)
	_riposte_healed = 0.0
	_breath_kills_left = int(ItemDB.special_param("last_breath", "recharge_kills", 30.0))
	var radius := ItemDB.special_param("last_breath", "burst_radius", 4.0)
	for enemy in HitQuery.disc(get_world_3d(), global_position, radius, HitQuery.LAYER_ENEMY, [self]):
		Combat.hit(enemy, ItemDB.special_param("last_breath", "burst_damage", 15.0), global_position,
			ItemDB.special_param("last_breath", "burst_knockback", 16.0), _hero_opts({"area": true, "tag": "second_souffle"}))
	_flash(Color(1.0, 0.85, 0.3))
	Fx.ground_hit(get_parent(), global_position, radius, Color(1.0, 0.85, 0.3, 0.9))
	Fx.pillar(get_parent(), global_position, Color(1.0, 0.85, 0.3), 1.6, 9.0, 0.8)
	add_shake(0.8)
	combo_cue.emit("second_wind")


## Soin de riposte : une part des dégâts infligés, plafonnée par riposte à `riposte_heal_cap` × PV max.
func _riposte_heal(dealt: float) -> void:
	var cap := ItemDB.special_param("last_breath", "riposte_heal_cap", 0.5) * max_health
	var amount := HeroKit.riposte_heal(dealt, ItemDB.special_param("last_breath", "riposte_heal", 0.6),
		cap - _riposte_healed, max_health - health)
	if amount <= 0.0:
		return
	_riposte_healed += amount
	health += amount
	health_changed.emit(health, max_health)


## Second souffle prêt (aucun kill restant à faire) et kills restants : lu par le HUD et les tests.
func second_wind_kills_left() -> int:
	return _breath_kills_left


# --- Expérience et objets -----------------------------------------------------

func get_pickup_radius() -> float:
	return float(_progression.get("pickup_radius", 3.0)) + stat("pickup_radius_add")


func xp_needed() -> int:
	return XpMath.cost(level, _progression)


func add_xp(amount: int) -> void:
	if _dead:
		return
	var r := XpMath.add_xp(level, xp, amount, _progression)
	xp = int(r["xp"])
	for i in int(r["levels_gained"]):
		level += 1
		_apply_level_bonus(level)
		Audio.play("level_up")
		Audio.play_voice("hero_level_up", global_position, hero_id)
		Fx.ground_hit(get_parent(), global_position, 3.0, Color(0.4, 0.9, 1.0, 0.9))
		Fx.pillar(get_parent(), global_position, Color(0.45, 0.92, 1.0), 0.8, 6.0, 0.6)
		leveled_up.emit(level)
	xp_changed.emit(xp, xp_needed(), level)


## F3 (XP & niveaux) : bonus fixe par niveau gagné, sous la source « level:<n> ».
func _apply_level_bonus(new_level: int) -> void:
	var bonus := XpMath.level_bonus(_progression)
	var source := "level:%d" % new_level
	stat_block.add_modifier(&"max_health", "flat", float(bonus["max_health_flat"]), source)
	stat_block.add_modifier(&"damage_mult", "add", float(bonus["damage_add"]), source)


func add_item(item: Dictionary) -> void:
	picked_items.append(item.duplicate(true))
	var id := str(item.get("id", ""))
	inventory[id] = int(inventory.get(id, 0)) + 1
	StatCatalog.apply_item(stat_block, item)
	sync_crescents()
	var special := str(item.get("special", ""))
	if special != "":
		specials[special] = special_count(special) + 1
	if not _replaying_items:
		_flash(Color(str(ItemDB.rarity_info(str(item.get("rarity", "commun"))).get("color", "#66e6ff"))))
		if is_inside_tree() and get_parent() != null:
			var now := Time.get_ticks_msec()
			var text_ms := int(float((ItemDB.data().get("pickup_fx", {}) as Dictionary).get("text_seconds", 1.6)) * 1000.0)
			_pickup_text_ms = _pickup_text_ms.filter(func(t: int) -> bool: return now - t < text_ms)
			ItemPickupFx.play(get_parent(), self, item, ItemDB.data(), _pickup_text_ms.size())
			_pickup_text_ms.append(now)
			if _is_local_hero():
				var fx := ItemPickupFx.rarity_fx(ItemDB.data(), str(item.get("rarity", "commun")))
				Audio.play(str(fx.get("sound", "item_gain")))
	item_added.emit(item)
	_check_transformations()


## Vrai si ce héros est celui du joueur local (sons d'interface, secousses) ; vrai hors partie (tests).
func _is_local_hero() -> bool:
	var local: Variant = Feedback.local_hero() if Feedback.has_method("local_hero") else null
	return local == null or local == self


## R14, R15 : applique les transformations nouvellement atteintes (stats sous `transfo:<id>`, +1 à l'effet),
## une seule fois par partie, puis aura, éclat, son et signal (sans éclat ni son pendant une reprise).
func _check_transformations() -> void:
	for t: Dictionary in Transformations.newly_reached(picked_items, hero_id, ItemDB.data(), transformations):
		var id := str(t.get("id", ""))
		transformations.append(id)
		StatCatalog.apply_item(stat_block, t, {}, Transformations.source(t))
		var special := str(t.get("special", ""))
		if special != "":
			specials[special] = special_count(special) + 1
		var scale_mult := float(t.get("scale", 1.0))
		if scale_mult != 1.0 and body != null:
			body.scale *= scale_mult
		var color := Color(str(t.get("color", "#ffffff")))
		if _transfo_aura == null:
			_transfo_aura = TransformationAura.new()
			_transfo_aura.name = "AuraTransformations"
			add_child(_transfo_aura)
		_transfo_aura.call("add_transformation", color)
		if not _replaying_items:
			_flash(color)
			if is_inside_tree() and get_parent() != null:
				ItemPickupFx.transformation(get_parent(), self, t)
			if _is_local_hero():
				Audio.play("transformation", global_position)
				add_shake(0.5)
		transformation_gained.emit(t)
	sync_crescents()


## Bastion (`bulwark_pulse`) : un coup reçu libère une onde de choc autour du héros (dégâts de base + part de
## l'armure), au plus une fois par `cooldown` secondes de simulation.
func _try_bulwark_pulse() -> void:
	var stacks := special_count("bulwark_pulse")
	if stacks <= 0 or _sim_tick < _bulwark_ready_tick or not is_inside_tree():
		return
	var cooldown := ItemDB.special_param("bulwark_pulse", "cooldown", 1.5)
	_bulwark_ready_tick = _sim_tick + roundi(cooldown * Engine.physics_ticks_per_second)
	var damage := (ItemDB.special_param("bulwark_pulse", "damage", 18.0)
		+ stat("armor") * ItemDB.special_param("bulwark_pulse", "armor_ratio", 0.25)) * stacks
	var radius := ItemDB.special_param("bulwark_pulse", "radius", 3.2)
	_damage_area(global_position, radius, damage, ItemDB.special_param("bulwark_pulse", "knockback", 10.0), "bulwark_pulse")
	Fx.ground_hit(get_parent(), global_position, radius, Color(0.73, 0.78, 0.85), 0.32)
	Audio.play("bulwark_pulse", global_position)


# --- Feedback ("juice") --------------------------------------------------------

## Remplace la lame du modèle animé par l'épée d'énergie (`wpn_epee_fantassin.glb`, même attache de main droite :
## +Y vers la pointe, poignée à l'origine), à l'échelle de `weapon.scale` (plus fine que le modèle source), avec un
## liseré et un reflet bleus, et la rallonge d'énergie qui suit `sword_reach_mult`.
## `weapon.model_blade` (2026-11-27, modèle v22) : garde l'épée du modèle animé (sa matière, à `model_glow_rest`) au
## lieu de la remplacer ; pulsations, aura et rallonge d'énergie restent les mêmes.
func _fit_sword(model: Node) -> void:
	var weapon: Dictionary = hero.get("weapon", {})
	var size: Array = weapon.get("scale", [1.0, 1.0, 1.0])
	var keep := bool(weapon.get("model_blade", false))
	_sword_glow_rest = float(weapon.get("model_glow_rest" if keep else "glow_rest", _sword_glow_rest))
	var source := SWORD_MODEL.instantiate()
	var blade := source.find_child("Epee", true, false) as MeshInstance3D
	if blade == null and source is MeshInstance3D:
		blade = source as MeshInstance3D
	for mi: MeshInstance3D in model.find_children("Epee*", "MeshInstance3D", true, false):
		if blade == null:
			break
		var base := mi.get_active_material(0) as StandardMaterial3D
		if not keep or base == null:
			mi.mesh = blade.mesh
			mi.scale = Vector3(float(size[0]), float(size[1]), float(size[2]))
			for surface in mi.get_surface_override_material_count():
				mi.set_surface_override_material(surface, null)
			base = blade.mesh.surface_get_material(0) as StandardMaterial3D
		_sword_energy = base.duplicate() as StandardMaterial3D
		_sword_energy.emission_energy_multiplier = _sword_glow_rest
		mi.set_surface_override_material(0, _sword_energy)
		_weapon_aura = WeaponAura.attach(mi, WeaponAura.BLADE)
		_sword_mesh = mi
		# L'épée compte comme une partie du héros pour le contour et la silhouette (2026-11-23) : sans cela, elle
		# n'écrit pas le stencil du héros et la silhouette vue à travers les obstacles dessinait le bras par-dessus
		# la lame quand l'épée passait devant lui (« on voit à travers l'épée »).
		_model_mats.append(_sword_energy)
	source.free()
	_update_sword_extension()


## Rallonge d'énergie : lame de lumière fine qui prolonge la lame d'acier, d'autant plus longue que la portée du
## combo a augmenté (`sword_reach_mult`). Elle part de l'endroit où la pointe d'acier commence à s'effiler, avec la
## largeur et l'épaisseur de la lame à cet endroit, et s'effile jusqu'au nouveau bout : la silhouette de l'épée
## s'allonge, sans marche d'épaisseur (avant le 2026-11-14 : pyramide plus large que la pointe, « flèche »).
## Lame à pointe en biseau (épée du splash art, 2026-11-23) : la rallonge part du milieu de la lame à sa base et penche
## jusqu'à finir dans l'axe de la pointe d'acier (`lean` du shader), au lieu de sortir du milieu du biseau.
## Invisible sans bonus de portée. Présentation seulement.
func _update_sword_extension() -> void:
	if _sword_mesh == null or not is_instance_valid(_sword_mesh):
		return
	var weapon: Dictionary = hero.get("weapon", {})
	var reach_mult := stat("sword_reach_mult") if stat_block != null else 1.0
	var world_length := HeroKit.energy_extension_length(reach_mult, attack_range,
		float(weapon.get("extension_per_reach", 0.45)))
	var box := _sword_mesh.mesh.get_aabb()
	# borné sous la pointe : la rallonge garde une base posée sur l'acier (fondu d'entrée du shader)
	var base := lerpf(box.position.y, box.end.y, clampf(float(weapon.get("extension_from", 0.8)), 0.0, 0.98))
	if _sword_extension == null:
		var section := _blade_section(_sword_mesh.mesh, base, box.size.y * 0.02)
		_sword_extension = MeshInstance3D.new()
		_sword_extension.name = "RallongeEnergie"
		_sword_extension.mesh = _energy_blade_mesh(section.y / maxf(section.x, 0.001))
		_extension_aura = ShaderMaterial.new()
		_extension_aura.shader = ENERGY_BLADE_SHADER
		_extension_aura.set_shader_parameter("color", SWORD_ENERGY)
		_extension_aura.set_meta("rest", 1.0)
		_sword_extension.material_override = _extension_aura
		_sword_extension.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_extension_width = section.x * float(weapon.get("extension_width_ratio", 1.0))
		_extension_base_x = _blade_middle_x(_sword_mesh.mesh, base, box.size.y * 0.02)
		var tip_x := _blade_middle_x(_sword_mesh.mesh, box.end.y, box.size.y * 0.02)
		_extension_aura.set_shader_parameter("lean", (tip_x - _extension_base_x) / maxf(_extension_width, 0.001))
		_sword_extension.extra_cull_margin = absf(tip_x - _extension_base_x)
		_sword_mesh.add_child(_sword_extension)
	var local_length := world_length / maxf(_sword_mesh.global_basis.get_scale().y, 0.001)
	var overlap := box.end.y - base
	_sword_extension.visible = world_length > 0.01
	_sword_extension.scale = Vector3(_extension_width, overlap + maxf(local_length, 0.001), _extension_width)
	_sword_extension.position = Vector3(_extension_base_x, base, 0.0)
	_extension_aura.set_shader_parameter("overlap", overlap / (overlap + maxf(local_length, 0.001)))


## Largeur (x) et épaisseur (z) de la lame à la hauteur `y` du maillage de l'épée (repère local), mesurées sur les
## sommets à ± `band` de cette hauteur.
static func _blade_section(mesh: Mesh, y: float, band: float) -> Vector2:
	var lo := Vector2(INF, INF)
	var hi := Vector2(-INF, -INF)
	for surface in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(surface)
		if arrays.size() <= Mesh.ARRAY_VERTEX or not (arrays[Mesh.ARRAY_VERTEX] is PackedVector3Array):
			continue
		for v: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
			if absf(v.y - y) <= band:
				lo = Vector2(minf(lo.x, v.x), minf(lo.y, v.z))
				hi = Vector2(maxf(hi.x, v.x), maxf(hi.y, v.z))
	return (hi - lo) if hi.x > lo.x else Vector2(0.1, 0.03)


## Milieu de la lame en largeur (x) à la hauteur `y` du maillage de l'épée, mesuré sur les sommets à ± `band` ;
## 0 si aucun sommet n'y tombe. Vaut 0 pour une lame symétrique, se décale vers la pointe pour une lame en biseau.
static func _blade_middle_x(mesh: Mesh, y: float, band: float) -> float:
	var lo := INF
	var hi := -INF
	for surface in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(surface)
		if arrays.size() <= Mesh.ARRAY_VERTEX or not (arrays[Mesh.ARRAY_VERTEX] is PackedVector3Array):
			continue
		for v: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
			if absf(v.y - y) <= band:
				lo = minf(lo, v.x)
				hi = maxf(hi, v.x)
	return (lo + hi) * 0.5 if hi >= lo else 0.0


## Deux rubans croisés de hauteur 1 (base en y = 0) : le large dans le plan de la lame, l'étroit dans son épaisseur
## (`thickness` = épaisseur / largeur). UV.x en travers, UV.y de la base au bout (energy_blade.gdshader).
static func _energy_blade_mesh(thickness: float) -> ArrayMesh:
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	for side: Vector3 in [Vector3(0.5, 0.0, 0.0), Vector3(0.0, 0.0, 0.5 * thickness)]:
		for corner: Vector2 in [Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 0), Vector2(1, 1), Vector2(0, 1)]:
			verts.append(side * (corner.x * 2.0 - 1.0) + Vector3(0.0, corner.y, 0.0))
			uvs.append(corner)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


## Auras des armes des héros du roster : voile violet des remparts de Brèche, flammes des croissants de Sévère.
func _attach_weapon_auras(visual: Node3D) -> void:
	match hero_id:
		"breche":
			for wall_name in ["RempartL", "RempartR"]:
				var wall := visual.find_child(wall_name, true, false) as MeshInstance3D
				if wall != null:
					var stone := wall.get_surface_override_material(0) as BaseMaterial3D
					if stone != null:
						stone.albedo_color = Color(0.8, 0.78, 0.76)  # l'ivoire garde son relief sous l'éclairage de l'arène
					var aura := WeaponAura.attach(wall, WeaponAura.RAMPART)
					if _weapon_aura == null:
						_weapon_aura = aura
					else:
						wall.get_node("Aura").material_override = _weapon_aura
		"severe":
			# éclats d'obsidienne fins à la place des cornes du modèle ; lueur de braise collée à la pierre
			var shape: Dictionary = hero.get("crescent_shape", {})
			var pieces := visual.find_children("Fragment*", "MeshInstance3D", true, false)
			for i in pieces.size():
				var piece := pieces[i] as MeshInstance3D
				piece.mesh = ObsidianShard.build(i, shape)
				piece.material_override = null
				for surface in piece.get_surface_override_material_count():
					piece.set_surface_override_material(surface, null)
				var glow := WeaponAura.attach(piece, WeaponAura.OBSIDIAN)
				if _weapon_aura == null:
					_weapon_aura = glow
				else:
					piece.get_node("Aura").material_override = _weapon_aura




## Réglages de la lumière des attaques (`feedback.json > hero_light`) ; vide si les données ne sont pas chargées.
func _hero_light() -> Dictionary:
	return HeroLight.cfg()


## Montée brève de l'éclat de l'épée sur un coup. Retenue (`feedback.json > hero_light`, 2026-12-08) : la lumière du
## coup vient de la traîne et de l'impact, pas de l'arme qui s'allumait à 3,7-5,8 à chaque coup.
func _pulse_sword(strength: float) -> void:
	var aura_peak := HeroLight.aura_peak(_hero_light(), 0.6 + strength * 0.42)
	WeaponAura.pulse(self, _weapon_aura, aura_peak, 0.34)
	if _sword_extension != null and _sword_extension.visible:
		WeaponAura.pulse(self, _extension_aura, aura_peak, 0.34)
	if _sword_energy == null:
		return
	if _sword_pulse:
		_sword_pulse.kill()
	_sword_energy.emission_energy_multiplier = HeroLight.weapon_emission(_hero_light(), _sword_glow_rest, strength)
	_sword_pulse = create_tween()
	_sword_pulse.tween_property(_sword_energy, "emission_energy_multiplier", _sword_glow_rest, 0.3)


## Son d'attaque propre au héros (`assets/data/heroes/<héros>.json > sfx > <key>`), sinon `fallback` (son commun).
## Permet de donner à chaque héros ses propres sons de coup sans toucher au code (chantier attaques AAA, 2026-11-23).
func _attack_sfx(key: String, fallback := "") -> String:
	return str((hero.get("sfx", {}) as Dictionary).get(key, fallback))


## Mémorise le sens du coup ; l'arc est affiché au premier tick actif (synchro avec l'impact de l'animation).
func _play_slash() -> void:
	_slash_side = 1.0 if _combo_step % 2 == 0 else -1.0


func _show_sword_arc() -> void:
	var origin := global_position + Vector3(0.0, 1.0, 0.0)
	var accent: Color = Roster.COLORS[hero_id]
	if hero_id != "fantassin":
		var side := Vector3(_attack_dir.z, 0.0, -_attack_dir.x)
		var hl := _hero_light()
		WeaponAura.pulse(self, _weapon_aura, float(hl.get("swing_aura_peak_finisher", 2.6)) if _is_finisher() \
			else float(hl.get("swing_aura_peak", 1.9)), 0.4)
		match hero_id:
			"breche":
				if BrecheFx.enabled(self):
					BrecheFx.swing(get_parent(), global_position + _attack_dir * 1.5, _attack_dir, _is_finisher())
				else:
					for sign_side in [-1.0, 1.0]:
						Fx.beam(get_parent(), origin + side * sign_side * 0.8, origin + _attack_dir * 2.0 + side * sign_side * 0.5, Color(accent, 0.9), 0.24)
					Fx.ground_hit(get_parent(), global_position + _attack_dir * 1.5, 1.5 if _is_finisher() else 0.85, Color(accent, 0.8))
			"severe":
				if SevereFx.enabled(self) and SevereFx.aaa() and _special_kind == "dash":
					# Attaque en dash : comète de feu sur la longueur de la ruée (vitesse × durée)
					SevereFx.comet(get_parent(), self, origin + Vector3.UP * 0.1, _attack_dir,
						float(_strike_cfg.get("strike_speed", 20.0)) * float(_strike_cfg.get("strike_ticks", 9)) \
						/ float(Engine.physics_ticks_per_second))
				elif SevereFx.enabled(self):
					SevereFx.cast_flick(get_parent(), origin + Vector3.UP * 0.2, _attack_dir, _is_finisher())
				else:
					Fx.beam(get_parent(), origin, origin + _attack_dir * (2.6 if _is_finisher() else 1.8), Color(accent, 0.9), 0.2, 0.25)
					Fx.ground_hit(get_parent(), global_position + _attack_dir * 1.8, 1.3 if _is_finisher() else 0.7, Color(1.0, 0.25, 0.06, 0.9))
			"demain_9":
				if DemainFx.enabled(self):
					DemainFx.kick(get_parent(), self, origin, _attack_dir, _slash_side, _combo_step, _is_finisher(),
						_special_kind)
					return
				var shoe_light := Color(0.74, 0.96, 0.30)
				if _is_finisher() or _combo_step == 1:
					SwordArc.spawn(get_parent(), origin - Vector3.UP * 0.28, _attack_dir,
						1.85, 62.0 if _is_finisher() else 41.0, _slash_side, -12.0, 0.22, 0.17, shoe_light)
				else:
					Fx.beam(get_parent(), origin - Vector3.UP * 0.58 + side * 0.22,
						origin + _attack_dir * 1.65 - Vector3.UP * 0.25, Color(shoe_light, 0.82), 0.13, 0.15)
		return
	_pulse_sword(5.8 if _return_cut else (4.8 if _is_finisher() else 3.7))
	# Souffle de la lame, au moment où l'entaille se trace (le son du coup qui touche est joué à l'impact)
	var swing := _attack_sfx("thrust" if _special_kind == "charge" else ("spin" if _variant == "pause" else \
		("finisher" if _is_finisher() and _special_kind != "dash" else "swing")))
	if swing != "":
		Audio.play(swing, global_position)
	if FantassinFx.enabled(self):
		_fantassin_slash_fx(origin)
		return
	# Éclats d'énergie arrachés à la lame dans le sens du coup
	var sweep := Vector3(_attack_dir.z, 0.0, -_attack_dir.x) * _slash_side
	ImpactSparks.spawn(get_parent(), origin + _attack_dir * attack_range * 0.7 + Vector3.UP * 0.1,
			(_attack_dir + sweep * 0.8).normalized(), SWORD_ENERGY.lightened(0.35), 9 if _is_finisher() else 5, 6.5, 0.24, 0.8)
	if _special_kind == "dash":
		SwordArc.spawn(get_parent(), origin, _attack_dir, 2.4, 55.0, 1.0, -8.0,
				1.08 if _return_cut else 0.7, 0.32 if _return_cut else 0.22, SWORD_ENERGY)
	elif _is_finisher():
		SwordArc.spawn(get_parent(), origin + Vector3(0, 0.2, 0), _attack_dir, melee_reach() + 0.6, 75.0, 1.0, 30.0, 1.3, 0.32, SWORD_ENERGY)
	else:
		SwordArc.spawn(get_parent(), origin, _attack_dir, melee_reach(), attack_half_angle_deg, _slash_side,
				24.0 * _slash_side, 1.14 if _return_cut else 0.9, 0.32 if _return_cut else 0.27, SWORD_ENERGY)


## Effets du Fantassin refaits le 2026-11-22 (`src/vfx/fantassin_fx.gd`) : entaille qui se trace, finisher qui fend
## la dalle. Le rendu « Classique » des options garde l'ancien arc (`SwordArc`) pour comparer.
func _fantassin_slash_fx(origin: Vector3) -> void:
	var tilts: Array = FantassinFx.cfg().get("tilt_deg", [22.0, -18.0, 72.0])
	if _special_kind == "charge":
		var reach := float(_strike_cfg.get("strike_speed", 26.0)) * float(_strike_cfg.get("strike_ticks", 10)) / 60.0
		FantassinFx.thrust(get_parent(), global_position, _attack_dir, reach, clampf(reach / 6.0, 0.0, 1.0))
	elif _special_kind == "dash":
		FantassinFx.slash(get_parent(), origin, _attack_dir, 2.4, 60.0, 1.0, -8.0, FantassinFx.DASH)
	elif _variant == "pause":
		pass   # Moulinet : ses entailles en tour complet sont tracées au premier tick actif du coup
	elif _is_finisher():
		# Revue AAA (2026-11-25) : finisher moins haut (il occupait plus de 40 % de la hauteur de l'écran)
		var fin: Dictionary = FantassinFx.cfg().get("finisher", {})
		FantassinFx.slash(get_parent(), origin + Vector3(0.0, 0.25, 0.0), _attack_dir,
			melee_reach() + float(fin.get("slash_radius_add", 0.5)), float(fin.get("slash_half_deg", 80.0)), 1.0,
			float(tilts[2]), FantassinFx.FINISHER, stat("sword_reach_mult"))
		FantassinFx.finisher_impact(get_parent(), global_position, _attack_dir, melee_reach())
	else:
		FantassinFx.slash(get_parent(), origin, _attack_dir, melee_reach(), attack_half_angle_deg, _slash_side,
			float(tilts[_combo_step % 2]) * _slash_side, FantassinFx.COMBO, stat("sword_reach_mult"))


func _update_body_rotation(delta: float, input_dir: Vector3) -> void:
	if _severe_casting():
		body.rotation.y = aim_yaw
		return
	var look_dir := input_dir
	if is_charging():
		look_dir = aim_forward()   # la charge vise le viseur
	elif _moves != null and _moves.diving:
		look_dir = _moves.dive_dir
	elif is_dashing:
		look_dir = _dash_direction
	elif is_attacking:
		look_dir = _attack_dir
	if look_dir.length() > 0.1:
		var target_yaw := atan2(-look_dir.x, -look_dir.z)
		body.rotation.y = lerp_angle(body.rotation.y, target_yaw, 1.0 - exp(-turn_speed * delta))


## FOV visé hors caméra d'ultime : base du joueur, plus le kick du dash réduit par l'option « Secousse de l'écran »
## (audit 2026-12-04, point 34 : à 0, le dash n'élargit plus le champ de vision).
func _dash_fov_target(dashing: bool) -> float:
	return _base_fov + (dash_fov_kick * _motion_scale() if dashing else 0.0)


func _update_camera(delta: float) -> void:
	_update_shoulder(delta)
	var target_fov := _dash_fov_target(is_dashing)
	var fov_rate := fov_lerp_k
	if _cast_cam.active():
		var o := _cast_cam.tick(delta) * _motion_scale()
		target_fov += o.x
		fov_rate = 40.0   # l'éjection doit être franche
		spring_arm.spring_length = _camera_distance + camera_extra_distance + o.y
		if _screen_punch != null and _screen_punch.visible and camera.is_inside_tree():
			var vp := get_viewport().get_visible_rect().size
			_screen_punch.call("set_center", camera.unproject_position(global_position + Vector3.UP * 1.2) / vp)
		if not _cast_cam.active():
			spring_arm.spring_length = _camera_distance + camera_extra_distance
	camera.fov = lerpf(camera.fov, target_fov, 1.0 - exp(-fov_rate * delta))
	# Secousse F2 (2026-12-03) : décroissance et bruit lisse du ShakeModel (même horloge que le roulis de
	# Feedback._apply_roll), plus le kick directionnel ; horloge réelle : la caméra bouge pendant l'arrêt sur image.
	if _shake_model == null:
		_build_shake_models()
	_shake = maxf(_shake - delta * float(_shake_model.decay), 0.0)
	_shake_model.trauma = _shake
	var now_s := Time.get_ticks_msec() / 1000.0
	var o: Vector3 = _shake_model.offset(now_s, shake_strength / maxf(float(_shake_model.max_offset), 0.001))
	var k: Vector2 = _kick.offset(now_s, _motion_scale())
	camera.h_offset = o.x + k.x
	camera.v_offset = o.y + k.y


## Décalage d'épaule voulu (m) : `offset × part` (part bornée à [0, 1]), réduit pour garder `margin` m devant un
## obstacle à `free_distance` m à droite du héros (INF = rien). Jamais négatif. Pure.
## Exemple : `shoulder_target(0.75, 1.0, 0.6, 0.3)` → 0,3.
static func shoulder_target(offset: float, part: float, free_distance: float, margin: float) -> float:
	var want := offset * clampf(part, 0.0, 1.0)
	if want <= 0.0:
		return 0.0
	return clampf(minf(want, free_distance - margin), 0.0, want)


## Vue à l'épaule : glisse le bras de caméra à droite du pivot (le héros passe à gauche de l'écran). Un rayon depuis le
## pivot vers la droite réduit le décalage devant un mur, pour que la caméra ne le traverse pas. Affichage seulement.
func _update_shoulder(delta: float) -> void:
	var free := INF
	var want := _shoulder_offset * clampf(camera_shoulder_scale, 0.0, 1.0)
	if want > 0.0 and is_inside_tree():
		var from := pivot.global_position
		var q := PhysicsRayQueryParameters3D.create(from, from + pivot.global_basis.x * (want + _shoulder_margin),
			spring_arm.collision_mask, [get_rid()])
		var hit := get_world_3d().direct_space_state.intersect_ray(q)
		if not hit.is_empty():
			free = from.distance_to(hit["position"])
	var target := shoulder_target(_shoulder_offset, camera_shoulder_scale, free, _shoulder_margin)
	# Devant un mur on rentre tout de suite ; sinon glissement doux
	var x := target if target < spring_arm.position.x else \
		lerpf(spring_arm.position.x, target, 1.0 - exp(-_shoulder_k * delta))
	spring_arm.position.x = x


func add_shake(amount: float) -> void:
	_shake = minf(_shake + amount, 1.0)


## Coup de caméra directionnel (« kick ») d'un coup du héros : `kind` = "light", "crit" ou "finisher"
## (`feedback.json > shake > kick > <kind>_m`), `world_dir` = sens du coup. Réduit ou coupé par Options > Secousse de
## l'écran (appliqué dans `_update_camera`). Présentation locale seulement (ADR-0005).
##   add_kick("crit", _attack_dir)
func add_kick(kind: String, world_dir: Vector3) -> void:
	if not is_local or camera == null:
		return
	if _kick == null:
		_build_shake_models()
	var amount := float(_kick_cfg().get(kind + "_m", 0.0))
	_kick.kick(Time.get_ticks_msec() / 1000.0, amount, CameraKickModel.screen_dir(world_dir, camera.global_basis))


## Réglages du kick : `feedback.json > shake > kick` ({} si absent : pas de kick).
func _kick_cfg() -> Dictionary:
	var sh: Variant = Feedback.cfg.get("shake", {})
	var kc: Variant = (sh as Dictionary).get("kick", {}) if sh is Dictionary else {}
	return kc if kc is Dictionary else {}


func _build_shake_models() -> void:
	var fb: Dictionary = Feedback.cfg
	_shake_model = ShakeModel.new(float(fb.get("shake_max_offset", 0.35)), float(fb.get("shake_max_roll_deg", 2.0)),
			float(fb.get("shake_decay_per_s", 2.5)))
	var kc := _kick_cfg()
	_kick = CameraKickModel.new(float(kc.get("in_s", 0.03)), float(kc.get("out_s", 0.12)))


## Arrêt sur image LOCAL (ADR-0005) : fige l'affichage du corps du héros (arme comprise) et des cibles touchées ;
## la caméra continue de suivre la visée (audit 2026-12-04 point 33). La simulation n'est jamais ralentie.
func _hit_stop(duration_ms: int, extra_nodes: Array = []) -> void:
	var nodes: Array = [body]
	nodes.append_array(extra_nodes)
	Feedback.hitstop(duration_ms, nodes)


## `strength` : part de l'éclat habituel (0,6 pour l'esquive lue : le visage et le bras restent lisibles).
func _flash(color: Color, strength := 1.0) -> void:
	var intensity := Feedback.flash_strength(false) * strength
	if intensity <= 0.0:
		return
	if not _model_mats.is_empty():
		Toon.flash(self, _model_mats, color, Feedback.enemy_flash_time(), 1.6 * intensity)
		return
	if _body_mat == null:
		return
	_body_mat.emission_enabled = true
	_body_mat.emission = color
	_body_mat.emission_energy_multiplier = 3.0 * intensity
	create_tween().tween_property(_body_mat, "emission_energy_multiplier", 0.0, 0.25)


func _squash(amount: Vector3) -> void:
	body.scale = amount
	var tween := create_tween()
	tween.tween_property(body, "scale", Vector3.ONE, 0.25) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


# --- Touches ------------------------------------------------------------------
# Touches "physiques" : W/A/S/D en QWERTY = Z/Q/S/D en AZERTY, automatiquement.

func _setup_input_map() -> void:
	# L'InputMap est possédée par l'autoload Settings (ADR-0010) ; repli si absent (tests unitaires).
	var settings := get_node_or_null("/root/Settings")
	if settings != null:
		settings.apply_input()
		return
	_add_key_action("move_forward", KEY_W)
	_add_key_action("move_back", KEY_S)
	_add_key_action("move_left", KEY_A)
	_add_key_action("move_right", KEY_D)
	_add_key_action("jump", KEY_SPACE)
	_add_key_action("dash", KEY_SHIFT)
	_add_mouse_action("attack", MOUSE_BUTTON_LEFT)
	_add_mouse_action("skill", MOUSE_BUTTON_RIGHT)
	_add_key_action("ultimate", KEY_E)


func _add_key_action(action: StringName, physical_key: Key) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventKey.new()
	ev.physical_keycode = physical_key
	InputMap.action_add_event(action, ev)


func _add_mouse_action(action: StringName, button: MouseButton) -> void:
	if InputMap.has_action(action):
		return
	InputMap.add_action(action)
	var ev := InputEventMouseButton.new()
	ev.button_index = button
	InputMap.action_add_event(action, ev)


# --- Fiche du héros ---------------------------------------------------------------

## Réglages communs du contrôleur (audit, point 52) : `hero_controller.json > movement, jump, dash`. Les valeurs
## `@export` ne sont que des valeurs de secours. Appelé au début de `_ready()`, avant `_load_hero()` : la fiche du
## héros (`dash.speed`, `dash.ticks`) garde le dernier mot.
func load_controller_settings() -> void:
	var cfg: Dictionary = GameData.get_domain("hero_controller")
	var mv: Dictionary = cfg.get("movement", {})
	acceleration = float(mv.get("acceleration", acceleration))
	air_control = float(mv.get("air_control", air_control))
	turn_speed = float(mv.get("turn_speed", turn_speed))
	var jp: Dictionary = cfg.get("jump", {})
	jump_velocity = float(jp.get("velocity", jump_velocity))
	gravity_multiplier = float(jp.get("gravity_multiplier", gravity_multiplier))
	var ds: Dictionary = cfg.get("dash", {})
	dash_speed = float(ds.get("speed", dash_speed))
	dash_ticks = int(ds.get("duration_ticks", dash_ticks))
	dash_fov_kick = float(ds.get("fov_kick_deg", dash_fov_kick))
	fov_lerp_k = float(ds.get("fov_lerp_k", fov_lerp_k))


func _load_hero() -> void:
	hero = GameData.get_domain("hero_%s" % hero_id)
	if hero.is_empty():
		return
	if hero_id == "fantassin":
		BoomerangScript.prewarm()   # audit 2026-11-13 : le premier lancer lisait le modèle des lames (≈ 29 ms)
	var st: Dictionary = hero.get("stats", {})
	max_health = float(st.get("max_health", max_health))
	move_speed = float(st.get("move_speed", move_speed))
	dash_cooldown = float(st.get("dash_cooldown", dash_cooldown))
	var atk: Dictionary = hero.get("attack", {})
	if atk.has("combo_damage"):
		combo_damage.assign(atk["combo_damage"])
	if atk.has("combo_knockback"):
		combo_knockback.assign(atk["combo_knockback"])
	attack_range = float(atk.get("range", attack_range))
	attack_half_angle_deg = float(atk.get("half_angle_deg", attack_half_angle_deg))
	attack_duration = float(atk.get("duration", attack_duration))
	combo_window = float(atk.get("combo_window", combo_window))
	_attack_phases = atk.get("phases", AttackRunner.DEFAULT_PHASES)
	_dash_attack_cfg.merge(hero.get("dash_attack", {}), true)
	_plunge_cfg.merge(hero.get("plunge", {}), true)
	_levitation = hero.get("levitation", {})
	_finisher_phases = atk.get("finisher_phases", AttackRunner.DEFAULT_FINISHER_PHASES)
	_attack_runner.combo_window_ticks = int(atk.get("combo_window_ticks", roundi(combo_window * 60.0)))
	attack_move_factor = float(atk.get("move_factor", attack_move_factor))
	_ult.configure(hero.get("ultimate", {}))
	var sk: Dictionary = hero.get("skill", {})
	skill_cooldown = float(sk.get("cooldown", skill_cooldown))
	skill_catch_refund = float(sk.get("catch_refund", skill_catch_refund))
	skill_damage = float(sk.get("damage", skill_damage))
	skill_range = float(sk.get("range", skill_range))


# --- Passif : Emprise ---------------------------------------------------------

## Marques de CE Fantassin sur `enemy` (plan multijoueur E07, GDD Héros & compétences CA-12) : un nœud par héros,
## « RustMarks » pour le joueur 1 (et hors partie), « RustMarks<emplacement> » pour les autres ; seules celles du héros
## local sont affichées. Deux Fantassins sur le même ennemi gardent ainsi chacun leurs marques.
func _rust_label(enemy: Node3D, create: bool) -> Label3D:
	var node_name: String = RustMarksScript.node_name_for(slot)
	var label := enemy.get_node_or_null(node_name) as Label3D
	if label == null and create:
		label = RustMarksScript.attach(enemy, node_name, slot, is_local,
			float(hero.get("passive", {}).get("mark_duration", 4.0)))
	return label


## Marques d'Emprise posées par ce héros sur `enemy` (0 sans marque).
func rust_marks_on(enemy: Node3D) -> int:
	var label := _rust_label(enemy, false) if is_instance_valid(enemy) else null
	return int(label.get("count")) if label != null else 0


func _add_rust(enemy: Node3D, count := 1) -> void:
	# Marques d’Emprise : uniquement sur de vrais ennemis (pas le mannequin du hub)
	if hero_id != "fantassin" or not is_instance_valid(enemy) or not enemy.is_in_group("enemy") or enemy.get("is_dead") == true:
		return
	var label := _rust_label(enemy, true)
	var base_marks := int(hero.get("passive", {}).get("max_marks", 3))
	for i in maxi(count, 1):
		label.call("add_mark", base_marks + int(stat("rust_marks_add")), base_marks)


## Augment « Tranche dévorante » : marques en plus posées par un coup armé par le rappel de la lame.
func _recall_rust_extra() -> int:
	return roundi(stat("recall_rust_marks")) if _return_cut else 0


## Touche de lame (boomerang) : arrache l’Emprise ; pendant la Tempête dévorante, le légendaire « Tempête
## d’Emprise » les arrache puis les repose (`special_params.storm_rust.marks`).
func blade_rust(enemy: Node3D, from_ult: bool) -> float:
	if from_ult and special_count("storm_rust") > 0:
		var bonus := rust_rip(enemy, false)
		_add_rust(enemy, int(ItemDB.special_param("storm_rust", "marks", 3.0)))
		return bonus
	return rust_rip(enemy, not from_ult)


## Appelé par la lame quand elle touche : arrache les marques et renvoie les dégâts bonus.
func rust_rip(enemy: Node3D, reduce_cooldown: bool) -> float:
	var label := _rust_label(enemy, false)
	if label == null:
		return 0.0
	var marks := int(label.call("take_all"))
	if marks <= 0:
		return 0.0
	var p: Dictionary = hero.get("passive", {})
	# Consumé (audit des héros 2026-12-05) : il dévore l'énergie arrachée, `passive.heal_per_mark` PV par marque
	var heal := float(p.get("heal_per_mark", 0.0)) * marks
	if heal > 0.0 and not _dead and health < max_health:
		health = minf(health + heal, max_health)
		health_changed.emit(health, max_health)
	if reduce_cooldown:
		# Plafond par lancer (`passive.cooldown_cut_max_per_throw`) : un groupe très marqué ne rend pas la lame aussitôt
		var cut := HeroKit.capped_cut(float(p.get("cooldown_cut_per_mark", 0.3)) * marks, _rust_cut_left)
		if _rust_cut_left >= 0.0:
			_rust_cut_left -= cut
		_skill_cooldown_left = maxf(_skill_cooldown_left - cut, 0.0)
	var new_fx := FantassinFx.enabled(self)
	if new_fx:
		# Emprise arrachée : la brume de l'ennemi file vers le Fantassin qui la dévore
		FantassinFx.emprise_rip(get_parent(), enemy.global_position, marks, self)
	if _attack_sfx("emprise_rip") != "":
		Audio.play(_attack_sfx("emprise_rip"), enemy.global_position)
	if not new_fx:
		Fx.ground_hit(get_parent(), enemy.global_position + Vector3(0, 0.1, 0), 0.6 + 0.3 * marks, Color(HERO_ENERGY, 0.9), 0.2)
	if marks >= int(p.get("max_marks", 3)):
		# L'Emprise éclate autour de l'ennemi
		var radius := float(p.get("burst_radius", 2.5))
		var burst := float(p.get("burst_damage", 16.0))
		var others := HitQuery.disc(get_world_3d(), enemy.global_position, radius, HitQuery.LAYER_ENEMY, [self, enemy])
		for other in others:
			Combat.hit(other, burst, enemy.global_position, 4.0, _hero_opts({"area": true, "tag": "rust_burst"}))
		if new_fx:
			FantassinFx.emprise_burst(get_parent(), enemy.global_position, radius)
		else:
			Fx.ground_hit(get_parent(), enemy.global_position, radius, Color(HERO_ENERGY.lightened(0.3), 0.95))
		if _attack_sfx("emprise_burst") != "":
			Audio.play(_attack_sfx("emprise_burst"), enemy.global_position)
		add_shake(0.3)
		# Audit des héros 2026-12-05 : un éclat dans le vide ne charge plus l'ultime (un ultime toutes les 18 s sur un boss)
		if _burst_gain_lock_ticks <= 0 and not others.is_empty():
			_ult.gain("burst")
	return float(p.get("rip_damage_per_mark", 12.0)) * marks * stat("skill_damage_mult")


## La lame (ou l'ultime) a touché un ennemi. La jauge est remplie par `_on_hit_landed_for_ult` (tous les coups).
## Lame boomerang qui touche (revue AAA du 2026-11-25) : elle était muette et sans arrêt sur image. Son de touche du
## héros et arrêt léger ; les lames de la Tempête (ultime) donnent un arrêt lourd, au plus une fois par
## `blade_ult_hitstop_gap_s` (`feedback.json`), le budget par seconde faisant le reste. Présentation seulement.
func on_blade_hit(from_ult: bool) -> void:
	if _attack_sfx("impact") != "":
		Audio.play(_attack_sfx("impact"), global_position)
	if not from_ult:
		_hit_stop(Feedback.ms("hit"))
		return
	var now := Time.get_ticks_msec()
	if now - _blade_ult_stop_ms >= int(float(Feedback.cfg.get("blade_ult_hitstop_gap_s", 0.35)) * 1000.0):
		_blade_ult_stop_ms = now
		_hit_stop(Feedback.ms("heavy"))


# --- Ultime : Tempête dévorante ----------------------------------------------------------

func ult_max() -> float:
	return _ult.max_charge


## Ajout brut à la jauge (hub, outils) ; les gains de combat passent par les écouteurs ci-dessous.
func add_ult_charge(amount: float) -> void:
	_ult.add(amount)


## F2 : +gain_hit par ennemi touché par ce héros (combo, compétence, zones), sauf les coups de l'ultime.
## Combat n'émet `hit_landed` que sur le serveur : la jauge est tenue par l'autorité (TR-heros-002).
func _on_hit_landed_for_ult(packet: RefCounted, target: Object) -> void:
	if packet.source == self and not _dead and target != self:
		_ult.gain_hit(packet.tag)
		# Seul un coup qui a vraiment reçu le bonus dépense l'esquive lue (audit 2026-12-04 point 24)
		if _read_ticks > 0 and packet.empowered:
			_spend_read_dodge(target)
		if _riposte_left > 0.0:
			_riposte_heal(float(packet.final_damage))


## F2 : +gain_interrupt quand un coup de ce héros interrompt une préparation ennemie.
func _on_combat_interrupted(_target: Object, source: Object) -> void:
	if source == self and not _dead:
		_ult.gain("interrupt")


func _use_ultimate() -> void:
	if HeroKit.ultimate_refusal(_kit_state({"gauge_full": _ult.is_full(), "casting": _ult_windup_left >= 0.0,
			"locked": _breche_locked() or _demain_casting() or (hero_id in ["breche", "severe", "demain_9"] and (is_dashing or _plunging or _strike_ticks_left > 0))})) != HeroKit.OK:
		return
	_begin_ultimate(-1, true)


## Départ de l'ultime (préparation, visuels, arrêt ou bond). `windup_ticks` < 0 : la préparation des données du héros ;
## sinon celle qui reste (héros prédit qui apprend par l'accusé que l'hôte a lancé l'ultime, E19). `hop` : le bond du
## Fantassin (sans lui pour un départ tardif : le rejeu de l'accusé a déjà donné la vitesse de l'hôte).
func _begin_ultimate(windup_ticks: int, hop: bool) -> void:
	var u: Dictionary = hero.get("ultimate", {})
	_moves.cancel()   # l'ultime part : charge et piqué s'arrêtent
	_ult.consume()
	_ult_local_at = _sim_tick
	_ult_windup_left = float(u.get("windup", 0.3))
	if windup_ticks >= 0:
		_ult_windup_ticks = windup_ticks
	ultimate_windup.emit(_ult_windup_left)
	_start_cast_camera(_ult_windup_left)
	_cancel_attack()
	Audio.play(_attack_sfx("ult_windup", "ultimate"), global_position)
	Audio.play_voice("hero_ult", global_position, hero_id)   # réplique d'ultime (R10, vide tant qu'aucune voix n'est livrée)
	if hero_id == "severe":
		velocity.x = 0.0
		velocity.z = 0.0
		_roster_kit.crescents.charge_ultimate()
	elif hero_id == "breche":
		velocity.x = 0.0
		velocity.z = 0.0
		_squash(Vector3(1.12, 0.84, 1.12))
	elif hero_id == "demain_9":
		velocity.x = 0.0
		velocity.z = 0.0
		special_attack.emit("demain_ultimate_windup")
	else:
		if hop:
			velocity.y = 5.0
		_squash(Vector3(0.8, 1.3, 0.8))
	# Brèche en rendu AAA : éclat ivoire-améthyste sombre (ni violet Faille, ni blanc : l'ivoire pur blanchissait tout son corps).
	# 2026-12-08 : coupé par défaut (`hero_light > body_flash_on_ultimate`) : c'est l'effet de l'ultime qui éclaire, pas le corps
	if bool(_hero_light().get("body_flash_on_ultimate", true)):
		_flash(BrecheFx.GEM.lerp(BrecheFx.LIGHT, 0.4).darkened(0.55) if hero_id == "breche" and BrecheFx.enabled(self) and BrecheFx.aaa() else Roster.COLORS[hero_id])
	# Montée en charge : les fissures turquoise s'embrasent, colonne d'énergie autour du héros
	if hero_id == "severe" and SevereFx.enabled(self):
		SevereFx.crown_windup(get_parent(), global_position, float(u.get("windup", 0.3)),
			aim_forward())
	elif hero_id == "breche" and BrecheFx.enabled(self):
		BrecheFx.citadel_windup(get_parent(), global_position, float(u.get("windup", 0.3)),
			aim_forward())
	elif hero_id == "demain_9" and DemainFx.enabled(self):
		DemainFx.ultimate_windup(self, float(u.get("windup", 0.3)))
	elif hero_id == "fantassin" and FantassinFx.enabled(self):
		FantassinFx.ult_windup(get_parent(), global_position, int(u.get("blades", 8)),
			float(FantassinFx.cfg().get("ultimate", {}).get("windup_radius", 1.3)), float(u.get("windup", 0.3)) + 0.1,
			BoomerangScript._blade_mesh(), BoomerangScript._energy_material(0.8))
	else:
		if hero_id != "severe":
			Fx.ring(get_parent(), global_position, 1.6, Color(Roster.COLORS[hero_id], 0.9), float(u.get("windup", 0.3)))
		Fx.pillar(get_parent(), global_position, Color(Roster.COLORS[hero_id], 0.7), 0.6, 4.5, float(u.get("windup", 0.3)) + 0.15)


func _release_ultimate() -> void:
	var u: Dictionary = hero.get("ultimate", {})
	_release_cast_camera()
	_hurt_ticks = maxi(_hurt_ticks, _sec_to_ticks(float(u.get("invulnerability", 0.5)) - float(u.get("windup", 0.3))))
	if _roster_kit:
		_roster_kit.ultimate(aim_forward())
		if hero_id == "severe" and SevereFx.enabled(self):
			SevereFx.crown_release(get_parent(), global_position, aim_forward(),
				float(u.get("half_angle_deg", 33.0)))
		elif hero_id == "breche" and BrecheFx.enabled(self):
			pass   # l'onde de la Citadelle porte déjà tout l'effet (pics, déchirures, éclats)
		elif hero_id == "demain_9" and DemainFx.enabled(self):
			DemainFx.ultimate_release(self)
		else:
			Fx.pillar(get_parent(), global_position, Roster.COLORS[hero_id], 0.9, 8.0, 0.6)
			Fx.nova(get_parent(), global_position, 4.5, Roster.COLORS[hero_id], 8)
		add_shake(0.6)
		ultimate_used.emit()
		if hero_id == "demain_9" and not _roster_kit.ultimate_travelling():
			special_attack.emit("demain_ultimate_land")
		if hub_mode:
			add_ult_charge(ult_max())
		return
	# Objet « Tempête élargie » (pièce `ultimate` du Fantassin, GDD R8) : lames supplémentaires
	var storm_bonus := 1.0 + (ItemDB.special_param("storm_rust", "damage_bonus", 0.5) if special_count("storm_rust") > 0 else 0.0)
	var count := int(u.get("blades", 8)) + special_count("storm_blades") * int(ItemDB.special_param("storm_blades", "blades_add", 4.0))
	for i in count:
		var dir := Vector3.FORWARD.rotated(Vector3.UP, TAU * float(i) / float(count))
		var start := global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
		_spawn_storm_blade(u, start, dir, storm_bonus)
	if special_count("storm_undertow") > 0:
		_spawn_storm_undertow(u, storm_bonus)
	# Légendaire « Tempête d’Emprise » : la lame est prête aussitôt, et les éclats ne rechargent pas la jauge un moment
	if special_count("storm_rust") > 0:
		_skill_cooldown_left = 0.0
		_burst_gain_lock_ticks = _sec_to_ticks(ItemDB.special_param("storm_rust", "burst_gain_lock", 5.0))
	if _attack_sfx("ult_release") != "":
		Audio.play(_attack_sfx("ult_release"), global_position)
	if FantassinFx.enabled(self):
		FantassinFx.ult_release(get_parent(), global_position, count)
	else:
		Fx.ground_hit(get_parent(), global_position, 4.0, Color(HERO_ENERGY, 0.95))
		Fx.ground_hit(get_parent(), global_position, 7.0, Color(0.75, 0.96, 1.0, 0.5), 0.45)   # onde de choc pâle
		Fx.pillar(get_parent(), global_position, HERO_ENERGY, 0.9, 8.0, 0.6)
		Fx.nova(get_parent(), global_position, 5.0, HERO_ENERGY, 8)
	add_shake(0.6)
	_hit_stop(Feedback.ms("ultimate"))
	ultimate_used.emit()
	if hub_mode:
		add_ult_charge(ult_max())


func _spawn_storm_blade(config: Dictionary, start: Vector3, direction: Vector3, power: float,
		convergence_hits: RefCounted = null) -> void:
	var blade := BoomerangScript.new()
	blade.thrower = self
	blade.direction = direction
	blade.damage = float(config.get("damage", 18.0)) * stat("skill_damage_mult") * power
	blade.max_distance = float(config.get("distance", 9.0))
	blade.knockback = float(config.get("knockback", 5.0))
	blade.from_ult = true
	blade.convergence_hits = convergence_hits
	get_parent().add_child(blade)
	blade.global_position = start
	if convergence_hits != null:
		blade.recall()


## Légendaire « Ressac d’acier », refait après l'audit des héros (2026-12-05) : lames à pleine puissance, bonus de la
## Tempête d’Emprise compris (`storm_bonus`), elles arrachent l'Emprise, et le ressac aspire les ennemis du cercle
## vers le héros (`pull_force`, boss exclus) pour regrouper la meute.
func _spawn_storm_undertow(config: Dictionary, storm_bonus := 1.0) -> void:
	var count := int(ItemDB.special_param("storm_undertow", "blades", 4.0))
	var radius := ItemDB.special_param("storm_undertow", "radius", 6.0)
	var power := ItemDB.special_param("storm_undertow", "damage_ratio", 0.65) * storm_bonus
	var pull := ItemDB.special_param("storm_undertow", "pull_force", 0.0)
	var hits := HitRegistry.new()
	var center := global_position + Vector3.UP * 1.1
	if pull > 0.0:
		for enemy in HitQuery.disc(get_world_3d(), global_position, radius, HitQuery.LAYER_ENEMY, [self]):
			if enemy.has_method("pull_toward"):
				enemy.pull_toward(global_position, pull)
	for i in count:
		var outward := Vector3.FORWARD.rotated(Vector3.UP, TAU * (float(i) + 0.5) / float(count))
		var query := PhysicsRayQueryParameters3D.create(center, center + outward * radius, 1)
		var wall := get_world_3d().direct_space_state.intersect_ray(query)
		var start: Vector3 = wall["position"] - outward * 0.2 if not wall.is_empty() else query.to
		if start.distance_squared_to(center) > 1.0:
			_spawn_storm_blade(config, start, -outward, power, hits)


func get_ultimate_ratio() -> float:
	return _ult.ratio()


# --- Arrivée sur l'arène ----------------------------------------------------------------------

## Début de partie (MatchServer) : joue l'arrivée du héros et verrouille ses commandes pendant `entrance.arrival.lock_s`.
## Le verrou réutilise l'étourdissement (pas de déplacement ni d'attaque) ; aucun ennemi n'est là pendant la
## préparation. Tout est en ticks, donc identique chez l'hôte à chaque partie. Sans bloc `entrance` dans les données, ne fait rien.
func begin_entrance() -> void:
	var block: Variant = (hero.get("entrance", {}) as Dictionary).get("arrival", {})
	if not (block is Dictionary) or (block as Dictionary).is_empty() or _entrance == null:
		return
	var ticks := _sec_to_ticks(float((block as Dictionary).get("lock_s", 0.0)))
	_stagger_ticks = maxi(_stagger_ticks, ticks)
	_entrance_lock_ticks = ticks
	_entrance.call("play", "arrival")


## Ticks restants du verrou de commandes de l'arrivée (0 = contrôle rendu). Lu par la caméra de séquence.
func entrance_lock_ticks() -> int:
	return _entrance_lock_ticks


## Un tick du verrou de l'arrivée : retenu (verrou et immobilité prolongés) tant que l'arrivée attend derrière l'écran
## de chargement ; sinon décompté au même rythme que `_stagger_ticks`. Le joueur local peut passer l'arrivée (attaque
## ou dash, après `feedback.json > sequence_camera > skip > min_s` s de séquence visible) : le verrou tombe à
## `skip > blend_s` s, la séquence du héros file vers sa pose finale et la caméra raccorde dans ce temps.
func _tick_entrance_lock(frame: RefCounted) -> void:
	if _entrance_lock_ticks <= 0:
		return
	if _entrance != null and bool(_entrance.call("is_waiting")):
		_stagger_ticks = maxi(_stagger_ticks, _entrance_lock_ticks + 1)   # + 1 : décompté juste après
		return
	var skip: Dictionary = GameData.get_domain("feedback").get("sequence_camera", {}).get("skip", {})
	var shown := float(_entrance.call("time")) if _entrance != null and str(_entrance.call("current_phase")) == "arrival" else 0.0
	var short := _sec_to_ticks(float(skip.get("blend_s", 0.3)))
	if _local_input != null and frame != null and (frame.has(InputFrame.ATTACK) or frame.has(InputFrame.DASH)) \
			and shown >= float(skip.get("min_s", 0.5)) and _entrance_lock_ticks > short + 1 and bool(skip.get("enabled", true)):
		_entrance_lock_ticks = short + 1
		_stagger_ticks = _entrance_lock_ticks
		_entrance.call("hurry", float(short) / float(Engine.physics_ticks_per_second))
	_entrance_lock_ticks -= 1


# --- Réapparition (solo) ------------------------------------------------------------------

## Réapparition (MatchServer) : en `at`, `invulnerability` s d'invulnérabilité, `health_ratio` × PV max
## (1 = réapparition ; 0,5 = relevé par un allié en coop, GDD Multijoueur PVE M3).
func respawn(at: Vector3, invulnerability: float, health_ratio := 1.0) -> void:
	_dead = false
	last_respawn_revived = health_ratio < 1.0
	_moves.cancel(true)
	_clear_combo_flags()
	_cancel_attack()   # sécurité (audit 2026-12-04, point 21) : aucun coup en cours ne survit à la réapparition
	_strike_ticks_left = 0
	_dash_buffer = 0
	_jump_buffer = 0
	_combo_step = -1
	global_position = at
	velocity = Vector3.ZERO
	health = max_health if health_ratio >= 1.0 else max_health * clampf(health_ratio, 0.01, 1.0)
	_dash_cooldown_left = 0.0
	_skill_cooldown_left = 0.0
	_stagger_ticks = 0
	_entrance_lock_ticks = 0
	_hurt_ticks = _sec_to_ticks(invulnerability)
	body.visible = true
	health_changed.emit(health, max_health)
	respawned.emit()
	# Sans séquence du héros (HeroEntrance), le pilier de lumière commun ; avec, ses propres effets : le pilier cachait le
	# relevé joué par le squelette (2026-11-25)
	if not _sequence_playing():
		Fx.ground_hit(get_parent(), global_position, 3.0, Color(0.6, 0.9, 1.0, 0.9))
		Fx.pillar(get_parent(), global_position, Color(0.6, 0.9, 1.0), 1.4, 9.0, 0.7)


## Vrai pendant une arrivée, une mort, une réapparition ou une relève jouée par le squelette (présentation).
func _sequence_playing() -> bool:
	return _entrance != null and bool(_entrance.call("is_playing"))


# --- Coop : couleur du joueur ------------------------------------------------------------------------

## Contour de ce héros à la couleur de son joueur (GDD Multijoueur PVE L5, CA-14) sur les matériaux de son modèle
## (ni auras ni effets) ; `thickness` en mètres, 0 l'enlève. Posé par le HUD des alliés en coop (`hud_allies.gd`),
## et en solo pour le héros local (`hero_readability.gd`). Avec les aides de lisibilité actives
## (`feedback.json > hero_readability`), la silhouette du héros reste visible quand un ennemi ou le décor le cache.
func set_player_outline(color: Color, thickness: float) -> void:
	var cfg := HeroReadability.config(get_tree() if is_inside_tree() else null)
	var xray: Dictionary = cfg.get("xray", {}) if bool(cfg.get("enabled", false)) and cfg.get("xray") is Dictionary else {}
	# La silhouette redessine le modèle du héros : coupée sous la qualité d'effets minimale des données (Options > Vidéo)
	if not xray.is_empty() and Feedback.fx_quality() < int(xray.get("min_fx_quality", 1)):
		xray = {}
	if bool(cfg.get("enabled", false)):
		color.a = float(cfg.get("outline_alpha", 1.0))   # trait adouci sur le rendu peint
	PlayerOutline.apply(_model_mats, color, thickness, xray)


# --- Suspension -------------------------------------------------------------------------------------

func save_state() -> Dictionary:
	return {"health": health, "level": level, "xp": xp, "items": picked_items, "ult": ult_charge,
		"skill_cd": _skill_cooldown_left, "breath_kills_left": _breath_kills_left,
		"guard_armor": _roster_kit.guard_armor if _roster_kit else 0.0}


## Rejoue les objets dans l'ordre (les stats se recalculent), puis remet niveau, XP, PV et jauge.
func load_state(state: Dictionary) -> void:
	_replaying_items = true
	for item: Dictionary in state.get("items", []):
		add_item(item)
	_replaying_items = false
	level = int(state.get("level", 1))
	for l in range(2, level + 1):
		_apply_level_bonus(l)
	xp = int(state.get("xp", 0))
	health = clampf(float(state.get("health", max_health)), 1.0, max_health)
	_ult.set_charge(float(state.get("ult", 0.0)))
	# Anciennes suspensions : « cape utilisée » = cape à recharger entièrement
	var legacy_used := bool(state.get("last_breath_used", false))
	_breath_kills_left = int(state.get("breath_kills_left",
		ItemDB.special_param("last_breath", "recharge_kills", 30.0) if legacy_used else 0.0))
	if _roster_kit:
		_roster_kit.set_guard_armor(float(state.get("guard_armor", 0.0)))
	health_changed.emit(health, max_health)
	xp_changed.emit(xp, xp_needed(), level)
