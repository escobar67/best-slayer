extends CharacterBody3D
## Best Slayer — contrôleur du joueur.
## Déplacement, saut, dash invulnérable, combo x3, Lame boomerang (clic droit),
## points de vie, expérience, objets et leurs effets spéciaux.
## Réglages de base : Inspecteur de Godot. Objets et progression : dossier data/.

const HeroLeanScript := preload("res://src/gameplay/player/hero_lean.gd")
const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")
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
const ItemBehaviors := preload("res://src/gameplay/items/item_behaviors.gd")
const PvpItemBehaviors := preload("res://src/gameplay/items/pvp_item_behaviors.gd")
const PvpStealth := preload("res://src/gameplay/items/pvp_stealth.gd")
const HeroAccent := preload("res://src/vfx/hero_accent.gd")

## Fiche du héros (GDD Héros & compétences) : assets/data/heroes/<id>.json
@export var hero_id := "fantassin"
## Équipe de PvP (« » hors Débordement, sinon « rouge » ou « bleu ») : voir `pvp_hero_combat.gd`.
var pvp_team := ""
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
## Débordement (lot 9, `pvp.json > combat`) : ticks d'invulnérabilité face aux héros adverses seulement (réapparition,
## Second souffle, fin d'ultime) ; `_hurt_ticks` reste le compteur face aux monstres. Voir `HeroHurt.invulnerable_to_heroes`.
var _duel_invuln_ticks := 0
## Débordement (P-Soins) : ticks pendant lesquels les soins sont réduits après un coup d'un héros (`heal_wound_*`).
var _pvp_wound_ticks := 0
## Débordement (F-P8) : tick de partie auquel le Second souffle utilisé se recharge seul (−1 : pas en recharge).
var _breath_pvp_ready_tick := -1
## Ticks restants de l'invulnérabilité de réapparition en PvP : rompue par `break_spawn_guard` dès que le héros attaque.
var _spawn_guard_ticks := 0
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
## Caméra du héros (bras, épaule, champ de vision, secousse, plan d'ultime, visée) : `hero_camera.gd`, nœud enfant
## « HeroCamera » (audit AAA 2026-12-09, constat 24). Créée avec le héros : les relais marchent avant `_ready`.
var _cam_rig: Node = HeroCameraScript.new(self)
## Champ de vision de base du joueur (relais de `HeroCamera.base_fov`).
var _base_fov: float:
	get:
		return _cam_rig.base_fov
	set(value):
		_cam_rig.base_fov = value
var _was_on_floor := true
## Traumatisme de secousse (relais de `HeroCamera.shake`, lu par `Feedback._apply_roll`).
var _shake: float:
	get:
		return _cam_rig.shake
	set(value):
		_cam_rig.shake = value
var _body_mat: StandardMaterial3D
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const HeroCameraScript := preload("res://src/gameplay/player/hero_camera.gd")
const SequenceCamera := preload("res://src/gameplay/camera/sequence_camera.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const HitPresentScript := preload("res://src/gameplay/player/hero_hit_present.gd")
## Énergie bleue de l'épée du Fantassin (trace des coups, aura de la lame)
const SWORD_ENERGY := HitPresentScript.SWORD_ENERGY
## Présentation des coups (épée et rallonge d'énergie, auras des armes, arcs et entailles) : `hero_hit_present.gd`,
## nœud enfant « HeroHitPresent » (audit AAA 2026-12-09, constat 24).
var _hit_fx: Node = HitPresentScript.new(self)
const HeroUltimateScript := preload("res://src/gameplay/player/hero_ultimate.gd")
const HeroEmpriseScript := preload("res://src/gameplay/player/hero_emprise.gd")
const HeroSkillScript := preload("res://src/gameplay/player/hero_skill.gd")
const HeroHurtScript := preload("res://src/gameplay/player/hero_hurt.gd")
const HeroItemsScript := preload("res://src/gameplay/player/hero_items.gd")
const HeroSheetScript := preload("res://src/gameplay/player/hero_sheet.gd")
## Parties du héros sorties de `player.gd` (audit AAA 2026-12-09, constat 24, partie 2) : ultime, passif Emprise,
## compétence et lames, dégâts reçus et esquive lue, objets et transformations, fiche et touches. Modules sans nœud
## (RefCounted) créés avec le héros : les relais marchent avant `_ready` ; l'état reste sur le héros.
var _ult_part: RefCounted = HeroUltimateScript.new(self)
var _rust_part: RefCounted = HeroEmpriseScript.new(self)
var _skill_part: RefCounted = HeroSkillScript.new(self)
var _hurt_part: RefCounted = HeroHurtScript.new(self)
var _items_part: RefCounted = HeroItemsScript.new(self)
var _sheet_part: RefCounted = HeroSheetScript.new(self)
const HeroAttackScript := preload("res://src/gameplay/player/hero_attack.gd")
const HeroPlungeScript := preload("res://src/gameplay/player/hero_plunge.gd")
const HeroRushScript := preload("res://src/gameplay/player/hero_rush.gd")
## Partie 3 (même forme) : attaque de base, attaque sautée, ruées et dash.
var _attack_part: RefCounted = HeroAttackScript.new(self)
var _plunge_part: RefCounted = HeroPlungeScript.new(self)
var _rush_part: RefCounted = HeroRushScript.new(self)
const HeroSetupScript := preload("res://src/gameplay/player/hero_setup.gd")
const HeroProgressScript := preload("res://src/gameplay/player/hero_progress.gd")
const HeroLifeScript := preload("res://src/gameplay/player/hero_life.gd")
## Partie 4 (même forme) : montage du héros, kills et XP, arrivée, réapparition et répliques réseau.
var _setup_part: RefCounted = HeroSetupScript.new(self)
var _progress_part: RefCounted = HeroProgressScript.new(self)
var _life_part: RefCounted = HeroLifeScript.new(self)
## Pas de simulation (`hero_tick.gd`, partie 4).
var _tick_part: RefCounted = preload("res://src/gameplay/player/hero_tick.gd").new(self)
## Lame d'acier et rallonge d'énergie de l'épée du Fantassin (relais de `HeroHitPresent`, lus par les tests et outils).
var _sword_mesh: MeshInstance3D:
	get:
		return _hit_fx.sword_mesh
var _sword_extension: MeshInstance3D:
	get:
		return _hit_fx.sword_extension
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
## Effets de comportement des légendaires génériques (audit AAA 2026-12-09, constat 8 ; `item_behaviors.gd`)
var _item_fx: RefCounted = ItemBehaviors.new(self)
## Effets des objets spéciaux PvP du Débordement (`pvp_item_behaviors.gd`) ; inactif sans objet PvP
var _pvp_fx: RefCounted = PvpItemBehaviors.new(self)
## Cape de fumée et règle P-Furtif (`pvp_stealth.gd`) ; inactive sans la cape
var _stealth: RefCounted = PvpStealth.new(self)
var _dash_from := Vector3.ZERO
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


## Montage du héros à son entrée dans l'arbre (`hero_setup.gd`, audit AAA 2026-12-09, constat 24, partie 4).
func _ready() -> void:
	_setup_part.ready()


## Entrées (ADR-0010)
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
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
## Prédiction de l'invité (accusés, rejeu, correction douce, contact prédit) : `hero_prediction.gd`, nœud enfant
## « HeroPrediction » (audit AAA 2026-12-09, constat 24).
var _net_pred: Node = HeroPredictionScript.new(self)
## Pas en réserve du héros prédit (relais de `HeroPrediction.tick_budget`, posé par les tests du lien réseau).
var _tick_budget: float:
	get:
		return _net_pred.tick_budget
	set(value):
		_net_pred.tick_budget = value
## Tick du dernier ultime lancé ici par le héros prédit (−1 : aucun) : la jauge de l'hôte n'est pas reprise pendant
## `_ult_grace_ticks` ticks, le temps qu'il reçoive l'appui (net.json > prediction_ult_grace_ticks).
var _ult_local_at := -1
var _ult_grace_ticks := 45
const Prediction := preload("res://src/net/prediction.gd")
const HeroPredictionScript := preload("res://src/gameplay/player/hero_prediction.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
## Chez l'hôte, héros prédit chez son invité : vrai pendant un tick sans trame reçue, le héros attend au lieu de
## répéter sa dernière trame (NetSession, E19). Toujours faux en solo.
var net_hold := false
## Chez l'hôte, héros prédit chez son invité : vrai pendant un tick où NetSession lui donne deux trames à jouer
## (rattrapage après une rafale perdue). Toujours faux en solo.
var net_extra_step := false

## Hub : aucun dégât subi (GDD Menus & hub R2)
var hub_mode := false


func _notification(what: int) -> void:
	if what != NOTIFICATION_PREDELETE:
		return
	for rig in [_cam_rig, _hit_fx, _net_pred]:
		if is_instance_valid(rig) and rig.get_parent() == null:
			rig.free()


func is_invulnerable() -> bool:
	# La ruée invulnérable est celle du dash ; les coups chargés (Estoc, Élan) restent vulnérables (engagement)
	return hub_mode or net_absent or is_dashing or (_strike_ticks_left > 0 and _special_kind == "dash") or _hurt_ticks > 0 or _dead \
		or (_strike_ticks_left > 0 and _strike_ticks_left > _lunge_invuln_above and _lunge_invuln_above >= 0) \
		or _ult_windup_left >= 0.0 or (replica and _net_invulnerable)


## Débordement : vrai si un héros adverse ne peut pas toucher ce héros (relais de `HeroHurt.invulnerable_to_heroes`).
func is_invulnerable_to_heroes() -> bool:
	return _hurt_part.invulnerable_to_heroes()


## Débordement (P-Soins) : multiplicateur des soins reçus, `heal_wound_mult` pendant `heal_wound_time_s` après un coup
## d'un héros adverse, sinon 1 (toujours 1 hors PvP). Exemple : soin de 10 PV 2 s après un coup → 5 PV.
func pvp_heal_mult() -> float:
	if _pvp_wound_ticks <= 0:
		return 1.0
	return float(GameData.get_domain("pvp").get("combat", {}).get("heal_wound_mult", 1.0))


## Ticks de clignotement du corps (« on ne peut pas me toucher ») : en partie PvP, l'invulnérabilité face aux HÉROS
## (réapparition, Second souffle, fin d'ultime), pour ne pas mentir à l'adversaire ; sinon celle face aux monstres.
func blink_ticks() -> int:
	return _duel_invuln_ticks if pvp_team != "" else _hurt_ticks


## Débordement (P-Réapparition) : le héros attaque, son invulnérabilité de réapparition s'arrête (sans effet sinon).
## Appelé par les seules attaques voulues par le joueur : coup du combo, compétence, départ d'ultime, attaque en dash.
## Un effet passif d'objet (écho de dash, onde du Second souffle…) ne la rompt pas.
func break_spawn_guard() -> void:
	if _spawn_guard_ticks <= 0:
		return
	_spawn_guard_ticks = 0
	_duel_invuln_ticks = 0
	_hurt_ticks = 0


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
		_hit_fx.update_sword_extension()
	if stat_name != &"max_health":
		return
	var r := StatFormulas.apply_max_health_change(health, old_value, new_value)
	health = float(r["current"])
	max_health = float(r["max"])
	health_changed.emit(health, max_health)


func special_count(special: String) -> int:
	return int(specials.get(special, 0))


## Multiplicateur des dégâts d'un coup de ce héros sur `target`, lu par `Combat.apply` (objets PvP : Pari du combat,
## Coup de grâce, recul d'Armure en colère ; relais de `PvpItemBehaviors.outgoing_multiplier`). 1 sans objet PvP.
func outgoing_multiplier(packet: RefCounted, target: Object) -> float:
	return _pvp_fx.outgoing_multiplier(packet, target)


## Recul et tangage ajoutés à la caméra par les aides de lisibilité (mêlée, `hero_readability.gd`), présentation
## seulement : le tangage choisi par le joueur reste `spring_arm.rotation.x - camera_pitch_offset`. Relais de
## `HeroCamera` (extra_distance, pitch_offset, shoulder_scale).
var camera_extra_distance: float:
	get:
		return _cam_rig.extra_distance
	set(value):
		_cam_rig.extra_distance = value
var camera_pitch_offset: float:
	get:
		return _cam_rig.pitch_offset
	set(value):
		_cam_rig.pitch_offset = value
## Vue à l'épaule (2026-11-23) : part du décalage voulu, de 1 (à l'épaule) à 0 (héros centré, mêlée).
var camera_shoulder_scale: float:
	get:
		return _cam_rig.shoulder_scale
	set(value):
		_cam_rig.shoulder_scale = value


## Héros local : visée du viseur fixe posée sur la trame (`HeroCamera.aimed`).
func _aimed(frame: RefCounted) -> RefCounted:
	return _cam_rig.aimed(frame)


func _aim_cfg() -> Dictionary:
	return GameData.get_domain("hero_controller").get("aim", {})


## Aide à la visée à la manette pour ce tick (`HeroCamera.gamepad_aim_assist`, lu par `LocalInput`).
func gamepad_aim_assist(stick: float, delta: float) -> Dictionary:
	return _cam_rig.gamepad_aim_assist(stick, delta)


## Correction automatique de la caméra (aide à la visée), sans l'inversion de l'axe vertical (`HeroCamera.nudge`).
func nudge_camera(yaw: float, pitch: float) -> void:
	_cam_rig.nudge(yaw, pitch)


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


## Options de rendu « peint » du modèle : valeurs par défaut du code, remplacées par le bloc `look` des données du
## héros (outline, rim, rim_tint, brightness, glow). Exemple : `{"brightness": 1.0, "glow": 1.2}`.
func _look(defaults: Dictionary) -> Dictionary:
	return PaintedLook.look_options(defaults, hero.get("look", {}) as Dictionary)


func _setting_gameplay(key: String, fallback: Variant) -> Variant:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return fallback
	return settings.gameplay.get(key, fallback)


## Geste du joueur sur la caméra (souris, stick droit ; `HeroCamera.turn`).
func _rotate_camera(yaw_delta: float, pitch_delta: float) -> void:
	_cam_rig.turn(yaw_delta, pitch_delta)


## Aide de caméra en mêlée (`hero_readability.gd`) : `extra_distance` m ajoutés au bras, `pitch_offset` rad ajoutés au
## tangage du joueur, bornés à [pitch_min_deg, pitch_max_deg] ; 0, 0 rend la caméra du joueur (`HeroCamera.set_assist`).
## Exemple : `hero.set_camera_assist(1.6, deg_to_rad(-10.0))`.
func set_camera_assist(extra_distance: float, pitch_offset: float, user_pitch := NAN) -> void:
	_cam_rig.set_assist(extra_distance, pitch_offset, user_pitch)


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
		if net_hold:
			# Héros d'invité gelé faute de trame : ses protections face aux héros décomptent quand même, comme
			# l'horloge de la partie (sinon un gel réseau prolonge une invulnérabilité de réapparition)
			_duel_invuln_ticks = maxi(_duel_invuln_ticks - 1, 0)
			_spawn_guard_ticks = maxi(_spawn_guard_ticks - 1, 0)
		else:
			_step(delta)
			if net_extra_step:
				_step(delta)   # chez l'hôte, rattrapage d'un invité prédit après une rafale perdue (E19)
		return
	# Héros prédit de l'invité (E19) : accusés de l'hôte, 0, 1 ou 2 pas, correction douce (`HeroPrediction`)
	_net_pred.physics_step(delta)


## Un pas de simulation du héros (un tick) (relais de `HeroTick.step`).
func _step(delta: float) -> void:
	_tick_part.step(delta)


# --- Déplacement --------------------------------------------------------------


## Mémoire d'entrée (F7) en ticks : `hero_controller.json > input > buffer_seconds`. Sert aussi au clic (audit, point 6).
func _input_buffer_ticks() -> int:
	return _sec_to_ticks(float((GameData.get_domain("hero_controller").get("input", {}) as Dictionary)
		.get("buffer_seconds", 0.0)))


func _can_jump() -> bool:
	return _stagger_ticks <= 0 and not _breche_locked() and not _rush_part.runner_locked() and not _severe_casting() and not _plunging and _plunge_recover <= 0 and (is_on_floor() or not _jumped_since_floor)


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
# Recharges et verrous du dash, départ, pas et fin : `hero_rush.gd` (audit AAA 2026-12-09, constat 24, parties 3 et 4).

## Plancher absolu de la recharge du dash, en secondes (relais de `HeroRush.cooldown_min`).
func dash_cooldown_min() -> float:
	return _rush_part.cooldown_min()


## Recharge totale du dash (GDD Contrôleur F4) : `dash_cooldown × mult`, jamais sous `dash_cooldown_min()`.
func _dash_cooldown_total() -> float:
	var total := maxf(dash_cooldown * stat("dash_cooldown_mult"), dash_cooldown_min())
	if pvp_team != "":
		# Débordement (F-P6) : la recharge ne descend pas sous `dash_cooldown_floor_mult` × sa base
		total = maxf(total, dash_cooldown * float(GameData.get_domain("pvp").get("combat", {}).get("dash_cooldown_floor_mult", 0.0)))
	return total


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


## Départ du dash vers `input_dir` (relais de `HeroRush.start_dash`).
func _start_dash(input_dir: Vector3) -> void:
	_rush_part.start_dash(input_dir)


## Rattrapage de la lame en vol pendant le dash (relais de `HeroRush.try_dash_catch`).
func _try_dash_catch() -> void:
	_rush_part.try_dash_catch()


## Attaque en dash (« percée ») (relais de `HeroRush.start_dash_attack`).
func _start_dash_attack() -> void:
	_rush_part.start_dash_attack()


## Ruée en ligne dans `dir` (percée, Estoc chargé, Élan) (relais de `HeroRush.start_lunge`).
func start_lunge(dir: Vector3, cfg: Dictionary, kind: String) -> void:
	_rush_part.start_lunge(dir, cfg, kind)


## Un tick de ruée : balayage et touches (relais de `HeroRush.process_strike`).
func _process_dash_strike() -> void:
	_rush_part.process_strike()


func _breche_locked() -> bool:
	return hero_id == "breche" and (_plunge_recover > 0 or _ult_windup_left >= 0.0)


func _severe_casting() -> bool:
	return hero_id == "severe" and (_ult_windup_left >= 0.0 or _air_cast_left > 0)


func _demain_casting() -> bool:
	return hero_id == "demain_9" and (_ult_windup_ticks >= 0 or (_roster_kit != null and _roster_kit.ultimate_travelling()))


# --- Attaque ------------------------------------------------------------------
# Attaque de base : `hero_attack.gd` ; attaque sautée : `hero_plunge.gd` (audit AAA 2026-12-09, constat 24, partie 3).

## Appui d'attaque : coup du combo, percée, attaque sautée ou clic gardé (relais de `HeroAttack.request`).
func _request_attack() -> void:
	_attack_part.request()


## Lance le coup suivant du combo (relais de `HeroAttack.start`).
func _start_attack() -> void:
	break_spawn_guard()
	_attack_part.start()


## Coupe le coup en cours (relais de `HeroAttack.cancel`).
func _cancel_attack() -> void:
	_attack_part.cancel()


## Vrai si le coup en cours est le finisher du combo (relais de `HeroAttack.is_finisher`).
func _is_finisher() -> bool:
	return _attack_part.is_finisher()


## Arme ou désarme la coupe de retour au départ d'un coup (relais de `HeroAttack.consume_return_cut`).
func _consume_return_cut() -> void:
	_attack_part.consume_return_cut()


## Dégâts bonus de la coupe de retour armée (relais de `HeroAttack.return_cut_bonus`).
func _return_cut_bonus() -> float:
	return _attack_part.return_cut_bonus()


## Finisher d'un héros à distance : Finisher Explosif au point `center` (relais de `HeroAttack.trigger_ranged_finisher`).
func trigger_ranged_finisher(center: Vector3) -> void:
	_attack_part.trigger_ranged_finisher(center)


## Un tir du héros a touché `enemy` : Emprise, légendaires, Gant de Surcharge (relais de `HeroAttack.ranged_attack_connected`).
func ranged_attack_connected(enemy: Node3D) -> void:
	_attack_part.ranged_attack_connected(enemy)


## Curseur de visée du HUD, lecture seule (relais de `HeroAttack.aim_preview`).
func aim_preview() -> Dictionary:
	return _attack_part.aim_preview()


## Estoc plongeant : frappe la pointe puis l'onde de choc, renvoie les ennemis touchés (relais de `HeroPlunge.stab`).
func _plunge_stab(radius: float) -> Array:
	return _plunge_part.stab(radius)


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


## Appui sur la compétence : lancer, rappel ou compétence du roster (relais de `HeroSkill.use`).
func _use_skill() -> void:
	_skill_part.use()


## Estoc chargé armé : vrai si le rappel de la lame l'arme (relais de `HeroSkill.arm_charged_thrust`).
func arm_charged_thrust() -> bool:
	return _skill_part.arm_charged_thrust()


## Lance une lame boomerang vers `dir` (relais de `HeroSkill.spawn_boomerang`).
func _spawn_boomerang(dir: Vector3, primary: bool) -> void:
	_skill_part.spawn_boomerang(dir, primary)


## Vrai tant qu'une lame lancée est en vol (relais de `HeroSkill.has_boomerang_out`).
func _has_boomerang_out() -> bool:
	return _skill_part.has_boomerang_out()


func get_dash_cooldown_ratio() -> float:
	if replica and not predicted and _net_dash_ratio >= 0.0:
		return _net_dash_ratio
	return _dash_cooldown_left / _dash_cooldown_total()


## Part de recharge restante de la compétence (0 à 1, HUD) (relais de `HeroSkill.cooldown_ratio`).
func get_skill_cooldown_ratio() -> float:
	return _skill_part.cooldown_ratio()


## Secondes de recharge restantes du dash, pour l'affichage chiffré du HUD (audit du 2026-12-04, point 39).
func get_dash_cooldown_seconds() -> float:
	return get_dash_cooldown_ratio() * _dash_cooldown_total()


## Secondes de recharge restantes de la compétence, pour l'affichage chiffré du HUD (point 39).
func get_skill_cooldown_seconds() -> float:
	return get_skill_cooldown_ratio() * _skill_cooldown_total()


func is_skill_in_flight() -> bool:
	return hero_id == "fantassin" and _has_boomerang_out()


## Texte de l'invite de la compétence (HUD) (relais de `HeroSkill.prompt`).
func skill_prompt() -> String:
	return _skill_part.prompt()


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


## Hub : coup du mannequin encaissé par la garde de Brèche (relais de `HeroSkill.practice_guard_impact`).
func practice_guard_impact() -> bool:
	return _skill_part.practice_guard_impact()


# --- Esquive au dernier moment ---------------------------------------------------

## Réglages de l'esquive lue (`hero_controller.json > read_dodge`).
func _read_cfg() -> Dictionary:
	return GameData.get_domain("hero_controller").get("read_dodge", {})


## Vrai tant que le prochain coup du héros est renforcé par une esquive lue (HUD, tests).
func is_read_empowered() -> bool:
	return _read_ticks > 0


## Combat : coup ignoré pendant l'invulnérabilité (esquive lue) (relais de `HeroHurt.on_hit_evaded`).
func on_hit_evaded(packet: RefCounted) -> void:
	_hurt_part.on_hit_evaded(packet)
	_stealth.on_hit_evaded(packet)   # Cape de fumée (objet PvP)


## Vrai pendant la furtivité de la Cape de fumée (hôte : décompte ; réplique : drapeau reçu ; `PvpStealth`).
func is_stealthed() -> bool:
	return _stealth.is_active()


## P-Furtif : vrai si ce héros doit être caché au héros `viewer` (adversaire à plus de 4 m pendant la furtivité) :
## losange, barre de vie et ciblage des bots. Exemple : `if foe.call("hidden_from", me): continue`.
func hidden_from(viewer: Node) -> bool:
	return _stealth.hidden_from(viewer)


## Les monstres peuvent-ils viser ce héros ? Faux pendant la furtivité (« les monstres te perdent »).
func is_targetable_by_monsters() -> bool:
	return not _stealth.is_active()


## Le coup renforcé par l'esquive lue a touché `target` (relais de `HeroHurt.spend_read_dodge`).
func _spend_read_dodge(target: Object) -> void:
	_hurt_part.spend_read_dodge(target)


# --- Dégâts reçus -------------------------------------------------------------

## Profil lu par Combat.apply (armure, résistances, invulnérabilités) (relais de `HeroHurt.combat_profile`).
func combat_profile() -> Dictionary:
	return _hurt_part.combat_profile()


## Multiplicateur des dégâts reçus (garde, mutateurs, Mur d'acier) (relais de `HeroHurt.incoming_multiplier`).
func incoming_multiplier(packet: RefCounted) -> float:
	return _hurt_part.incoming_multiplier(packet)


## Mur d'acier (Brèche) : multiplicateur d'un coup venu de face (relais de `HeroHurt.front_block`).
func _front_block(packet: RefCounted) -> float:
	return _hurt_part.front_block(packet)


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


## Appelé par Combat.apply avec les dégâts finaux (entiers) : PV, recul, réactions (relais de `HeroHurt.on_damage`).
func on_damage(final: int, packet: RefCounted) -> void:
	_hurt_part.on_damage(final, packet)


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


## Part de mouvement d'écran voulue par le joueur (Options > secousse de l'écran, 0..1).
func _motion_scale() -> float:
	return _cam_rig.motion_scale()


## Mort du héros (relais de `HeroHurt.die`).
func _die() -> void:
	_hurt_part.die()


## Réplique : PV, PV max et état « à terre » donnés par l'hôte (relais de `HeroLife.apply_replica_state`).
func apply_replica_state(hp: float, hp_max: float, dead: bool) -> void:
	_life_part.apply_replica_state(hp, hp_max, dead)


## Réplique : drapeaux, jauge d'ultime et recharges de l'hôte (relais de `HeroLife.apply_replica_status`).
func apply_replica_status(flags: int, ult_ratio: float, dash_ratio: float, skill_ratio: float) -> void:
	_life_part.apply_replica_status(flags, ult_ratio, dash_ratio, skill_ratio)


## Réplique (E13d) : transformation `id` gagnée chez l'hôte, montrée seulement (relais de `HeroItems.apply_replica_transformation`).
func apply_replica_transformation(id: String) -> void:
	_items_part.apply_replica_transformation(id)


## Glissement du pas, noté pour le rejeu du héros prédit (`HeroPrediction.slide_and_record`).
func _slide_and_record() -> void:
	_net_pred.slide_and_record()


## Héros prédit, fin du pas : tick noté dans l'historique du rejeu (`HeroPrediction.record_step`).
func _record_step() -> void:
	_net_pred.record_step()


## Invité réseau (plan multijoueur E19) : ce héros LOCAL passe en prédiction (voir `predicted`). `cfg` : net.json
## (réglages prediction_*). Sans effet hors réplique ou déjà fait (`HeroPrediction.enable`).
func enable_prediction(cfg: Dictionary) -> void:
	_net_pred.enable(cfg)


## Héros prédit : accusé de l'hôte (`Prediction.decode_ack`), appliqué au début du prochain tick.
func queue_net_ack(ack: Dictionary) -> void:
	_net_pred.queue_ack(ack)


## Chez l'hôte : stats de mouvement de ce héros (`Prediction.MOTION_STATS`), envoyées au héros prédit de son invité.
func motion_stats() -> Dictionary:
	var out := {}
	for key: String in Prediction.MOTION_STATS:
		out[key] = stat_block.get_stat(StringName(key))
	return out


## Héros prédit (E19) : vrai si une réplique d'ennemi vivante touche le segment `from` → `to` élargi de `radius` + la
## marge de contact (`HeroPrediction.predicted_contact`).
func predicted_contact(from: Vector3, to: Vector3, radius: float) -> bool:
	return _net_pred.predicted_contact(from, to, radius)


## Ticks où ce héros reste bloqué sur place (récupération d'une percée ou d'un piqué raté, préparation de l'ultime de
## Sévère ou de Brèche) : envoyé dans l'accusé (hôte) et noté dans l'historique (invité), E19.
func net_lock_ticks() -> int:
	var lock := maxi(_strike_recover, _plunge_recover)
	if _ult_windup_ticks >= 0 and hero_id in ["severe", "breche", "demain_9"]:
		lock = maxi(lock, _ult_windup_ticks + 1)
	return lock


## Coup du combo tel que l'hôte le voit : celui du héros, plus le décalage pas encore appliqué (noté dans l'historique).
func _combo_as_host() -> int:
	return _net_pred.combo_as_host()


## Écouteur de Combat (Demain-9) : soin de course sur un coup porté (relais de `HeroProgress.on_runner_hit`).
func _on_runner_hit(packet: RefCounted, target: Object) -> void:
	_progress_part.on_runner_hit(packet, target)


## Écouteur de Combat : un kill de ce héros (relais de `HeroProgress.on_combat_killed`).
func _on_combat_killed(victim: Object, killer: Object) -> void:
	_progress_part.on_combat_killed(victim, killer)


## Réactions du héros à un kill (relais de `HeroProgress.on_enemy_killed`).
func on_enemy_killed(_enemy: Node3D) -> void:
	_progress_part.on_enemy_killed(_enemy)


## Second souffle (Cape du Dernier Souffle) (relais de `HeroHurt.second_wind`).
func _second_wind() -> void:
	_hurt_part.second_wind()


## Soin de riposte du Second souffle (relais de `HeroHurt.riposte_heal`).
func _riposte_heal(dealt: float) -> void:
	_hurt_part.riposte_heal(dealt)


## Second souffle prêt (aucun kill restant à faire) et kills restants : lu par le HUD et les tests.
func second_wind_kills_left() -> int:
	return _breath_kills_left


# --- Expérience et objets -----------------------------------------------------

func get_pickup_radius() -> float:
	return float(_progression.get("pickup_radius", 3.0)) + stat("pickup_radius_add")


func xp_needed() -> int:
	return XpMath.cost(level, _progression)


## Gain d'XP : niveaux, bonus, son et éclat (relais de `HeroProgress.add_xp`).
func add_xp(amount: int) -> void:
	_progress_part.add_xp(amount)


## F3 : bonus fixe d'un niveau gagné (relais de `HeroProgress.apply_level_bonus`).
func _apply_level_bonus(new_level: int) -> void:
	_progress_part.apply_level_bonus(new_level)


## Objet pris : stats, effet spécial, éclat, puis transformations atteintes (relais de `HeroItems.add`).
func add_item(item: Dictionary) -> void:
	_items_part.add(item)


## Bastion : onde de choc sur un coup reçu (relais de `HeroItems.try_bulwark_pulse`).
func _try_bulwark_pulse() -> void:
	_items_part.try_bulwark_pulse()


# --- Feedback ("juice") --------------------------------------------------------

## Réglages de la lumière des attaques (`feedback.json > hero_light`) ; vide si les données ne sont pas chargées.
func _hero_light() -> Dictionary:
	return HeroLight.cfg()


## Montée brève de l'éclat de l'arme sur un coup (`HeroHitPresent.pulse_sword`, appelée aussi par le kit).
func _pulse_sword(strength: float) -> void:
	_hit_fx.pulse_sword(strength)


## Son d'attaque propre au héros (`assets/data/heroes/<héros>.json > sfx > <key>`), sinon `fallback` (son commun).
## Permet de donner à chaque héros ses propres sons de coup sans toucher au code (chantier attaques AAA, 2026-11-23).
func _attack_sfx(key: String, fallback := "") -> String:
	return str((hero.get("sfx", {}) as Dictionary).get(key, fallback))


## Effets du coup en cours au premier tick actif (`HeroHitPresent.show_sword_arc`).
func _show_sword_arc() -> void:
	_hit_fx.show_sword_arc()


## FOV visé hors caméra d'ultime (`HeroCamera.dash_fov_target`).
func _dash_fov_target(dashing: bool) -> float:
	return _cam_rig.dash_fov_target(dashing)


## Un pas de caméra (`HeroCamera.update`) : épaule, champ de vision, secousse et kick.
func _update_camera(delta: float) -> void:
	_cam_rig.update(delta)


## Décalage d'épaule voulu (m), pur : `HeroCamera.shoulder_target`.
static func shoulder_target(offset: float, part: float, free_distance: float, margin: float) -> float:
	return HeroCameraScript.shoulder_target(offset, part, free_distance, margin)


## Secousse de caméra (`HeroCamera.add_shake`), appelée par les coups, le kit et `Feedback`.
func add_shake(amount: float) -> void:
	_cam_rig.add_shake(amount)


## Secousse plancher des impacts de boss (`HeroCamera.raise_shake`) : monte à `amount` sans s'additionner.
func raise_shake(amount: float) -> void:
	_cam_rig.raise_shake(amount)


## Coup de caméra directionnel (« kick ») d'un coup du héros : `kind` = "light", "crit" ou "finisher"
## (`HeroCamera.add_kick`).
##   add_kick("crit", _attack_dir)
func add_kick(kind: String, world_dir: Vector3) -> void:
	_cam_rig.add_kick(kind, world_dir)


## Coup de caméra directionnel d'amplitude libre en m (`HeroCamera.add_kick_m`) : chocs du monde, porte de forge.
func add_kick_m(amount_m: float, world_dir: Vector3) -> void:
	_cam_rig.add_kick_m(amount_m, world_dir)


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
		PaintedLook.flash(self, _model_mats, color, Feedback.enemy_flash_time(), 1.6 * intensity)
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

## Touches de secours (l'InputMap appartient à Settings, ADR-0010) (relais de `HeroSheet.setup_input_map`).
func _setup_input_map() -> void:
	_sheet_part.setup_input_map()


# --- Fiche du héros ---------------------------------------------------------------

## Réglages communs du contrôleur (`hero_controller.json`), avant la fiche du héros (relais de `HeroSheet.load_controller_settings`).
func load_controller_settings() -> void:
	_sheet_part.load_controller_settings()


## Fiche du héros (`heroes/<id>.json`) : stats, attaque, compétence, ultime (relais de `HeroSheet.load_hero`).
func _load_hero() -> void:
	_sheet_part.load_hero()


# --- Passif : Emprise ---------------------------------------------------------

## Étiquette des marques de ce héros sur `enemy` (relais de `HeroEmprise.marks_label`).
func _rust_label(enemy: Node3D, create: bool) -> Label3D:
	return _rust_part.marks_label(enemy, create)


## Marques d'Emprise posées par ce héros sur `enemy` (0 sans marque) (relais de `HeroEmprise.marks_on`).
func rust_marks_on(enemy: Node3D) -> int:
	return _rust_part.marks_on(enemy)


## Pose `count` marques d'Emprise sur `enemy` (relais de `HeroEmprise.add`).
func _add_rust(enemy: Node3D, count := 1) -> void:
	_rust_part.add(enemy, count)


## Augment « Tranche dévorante » : marques en plus posées par un coup armé par le rappel de la lame.
func _recall_rust_extra() -> int:
	return roundi(stat("recall_rust_marks")) if _return_cut else 0


## Touche de lame : arrache l'Emprise (et la repose pendant la Tempête d'Emprise) (relais de `HeroEmprise.blade_rust`).
func blade_rust(enemy: Node3D, from_ult: bool) -> float:
	return _rust_part.blade_rust(enemy, from_ult)


## Arrache les marques de `enemy` et renvoie les dégâts bonus (relais de `HeroEmprise.rip`).
func rust_rip(enemy: Node3D, reduce_cooldown: bool) -> float:
	return _rust_part.rip(enemy, reduce_cooldown)


## La lame (ou l'ultime) a touché : son et arrêt sur image (relais de `HeroEmprise.on_blade_hit`).
func on_blade_hit(from_ult: bool) -> void:
	_rust_part.on_blade_hit(from_ult)


# --- Ultime : Tempête dévorante ----------------------------------------------------------

func ult_max() -> float:
	return _ult.max_charge


## Ajout brut à la jauge (hub, outils) ; les gains de combat passent par les écouteurs ci-dessous.
func add_ult_charge(amount: float) -> void:
	_ult.add(amount)


## F2 : charge d'ultime d'un coup porté par ce héros (relais de `HeroUltimate.on_hit_landed`).
func _on_hit_landed_for_ult(packet: RefCounted, target: Object) -> void:
	_ult_part.on_hit_landed(packet, target)


## F2 : +gain_interrupt quand un coup de ce héros interrompt une préparation ennemie.
func _on_combat_interrupted(_target: Object, source: Object) -> void:
	if source == self and not _dead:
		_ult.gain("interrupt")


## Appui sur l'ultime : refusé ou lancé (relais de `HeroUltimate.use`).
func _use_ultimate() -> void:
	_ult_part.use()


## Départ de l'ultime (préparation, visuels, arrêt ou bond) (relais de `HeroUltimate.begin`).
func _begin_ultimate(windup_ticks: int, hop: bool) -> void:
	_ult_part.begin(windup_ticks, hop)


## Fin de la préparation : l'ultime frappe (relais de `HeroUltimate.release`).
func _release_ultimate() -> void:
	_ult_part.release()


func get_ultimate_ratio() -> float:
	return _ult.ratio()


# --- Arrivée sur l'arène ----------------------------------------------------------------------


## Début de partie : arrivée du héros et verrou des commandes (relais de `HeroLife.begin_entrance`).
func begin_entrance() -> void:
	_life_part.begin_entrance()


## Ticks restants du verrou de commandes de l'arrivée (0 = contrôle rendu). Lu par la caméra de séquence.
func entrance_lock_ticks() -> int:
	return _entrance_lock_ticks


# --- Réapparition (solo) ------------------------------------------------------------------


## Réapparition ou relève en `at` (relais de `HeroLife.respawn`).
func respawn(at: Vector3, invulnerability: float, health_ratio := 1.0) -> void:
	_life_part.respawn(at, invulnerability, health_ratio)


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
