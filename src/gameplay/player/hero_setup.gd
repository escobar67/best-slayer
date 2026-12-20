extends RefCounted
## Montage du héros à son entrée dans l'arbre (ancien `_ready` de `player.gd`) : touches et fiche, mouvements du
## héros, jauge d'ultime et Catalyseur (`skill_used`), dash propre au héros, modèle (Tripo du Fantassin ou modèle du
## roster, armes, traînes, animateurs, cape, liseré d'accent), arrivée et penché, écoute de Combat (kills, coups,
## interruptions), entrées, caméra de séquence et lisibilité du héros local, caméra, stats et PV.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 4) : même ordre ;
## les nœuds enfants sont toujours ajoutés au héros et Combat reste connecté aux méthodes du héros.
##
## Exemple (fait par `player.gd > _ready`) :
##   HeroSetup.new(hero).ready()

const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const HeroAccent := preload("res://src/vfx/hero_accent.gd")
const HeroGlowLight := preload("res://src/vfx/hero_glow_light.gd")
const HeroKeyLight := preload("res://src/vfx/hero_key_light.gd")
const HeroEntrance := preload("res://src/gameplay/player/hero_entrance.gd")
const HeroLeanScript := preload("res://src/gameplay/player/hero_lean.gd")
const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")
const HeroReadability := preload("res://src/vfx/hero_readability.gd")
const LocalInputScript := preload("res://src/gameplay/player/local_input.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const RosterKit := preload("res://src/gameplay/player/roster_kit.gd")
const SequenceCamera := preload("res://src/gameplay/camera/sequence_camera.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const TripoSwap := preload("res://src/gameplay/player/tripo_swap.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Montage complet du héros, dans l'ordre de l'ancien `_ready` (appelé une fois par `player.gd > _ready`).
func ready() -> void:
	_h.add_child(_h._hit_fx)
	_h.add_child(_h._net_pred)
	_h.add_to_group("player")
	_h._setup_input_map()
	_h.load_controller_settings()
	_h.hero_id = Roster.valid_id(MatchSettings.hero if _h.use_roster_selection else _h.hero_id)
	_h._load_hero()
	_h._moves = HeroMoves.new(_h, _h.hero_id, _h.hero.get("combos", {}), Roster.COLORS.get(_h.hero_id, Color.WHITE))
	_h._ult.changed.connect(func(value: float, maximum: float) -> void: _h.ultimate_changed.emit(value, maximum))
	_h.skill_used.connect(_h._item_fx.on_skill_used)   # Catalyseur (skill_empower)
	_h.item_added.connect(_h._pvp_fx.on_item_added)   # objets PvP : crochets activés à la première prise
	_h.ultimate_used.connect(_h._pvp_fx.on_ultimate_used)   # Sceau d'ultime
	_h.skill_used.connect(_h._pvp_fx.on_skill_used)   # Compétence voisine
	_h.skill_used.connect(_h._stealth.break_now)   # P-Furtif : une compétence rompt la furtivité
	_h.ultimate_used.connect(_h._stealth.break_now)
	_h._ult.filled.connect(func() -> void: _h._flash(Color(1.0, 0.6, 0.15)))
	# Dash propre au héros (fiche JSON > dash) ; l'attaque en dash vient de la fiche (> dash_attack, fusionnée au chargement)
	var hero_dash: Dictionary = _h.hero.get("dash", {})
	if hero_dash.has("speed"):
		_h.dash_speed = float(hero_dash["speed"])
		_h.dash_ticks = int(hero_dash.get("ticks", _h.dash_ticks))
	if _h.hero_id == "breche":
		_h._ram_cfg = hero_dash
	var model := _h.get_node_or_null("Body/Model")
	if _h.hero_id == "fantassin" and model != null:
		# Modèle Tripo du Fantassin (version retenue), clips cuits sur son squelette (tripo_swap.gd)
		model = TripoSwap.replace_model(model as Node3D)
		(model as Node3D).scale *= Roster.model_scale("fantassin")
	if _h.hero_id != "fantassin":
		_h._roster_kit = RosterKit.new(_h, _h.hero_id, _h.hero)
		var scene: PackedScene = Roster.MODELS[_h.hero_id]
		var visual := scene.instantiate() as Node3D
		if model != null:
			_h.body.remove_child(model)
			model.queue_free()
		visual.name = "Model"
		visual.scale *= Roster.model_scale(_h.hero_id)
		_h.body.add_child(visual)
		_h._model_mats = PaintedLook.stylize(visual, _h._look({"outline": 0.009, "rim": 0.38}))
		_h._hit_fx.attach_weapon_auras(visual)
		if _h.hero_id == "severe":
			_h._roster_kit.setup_crescents(visual)
		_h.get_node("DashTrail").set_model(visual, Roster.COLORS[_h.hero_id])
		# Sévère et Brèche en rendu AAA : leurs propres traînes (comète de feu ; front du Bélier et traîne ivoire)
		# remplacent les images rémanentes communes (sur Brèche, ses grands remparts couvraient le bas de l'écran)
		_h.get_node("DashTrail").set("active", not ((_h.hero_id == "severe" and SevereFx.enabled(_h) and SevereFx.aaa())
			or (_h.hero_id == "breche" and BrecheFx.enabled(_h) and BrecheFx.aaa())))
		var roster_animator := RosterAnimator.new()
		roster_animator.name = "RosterAnimator"
		_h.add_child(roster_animator)
		roster_animator.setup(_h, visual, _h._roster_kit)
	elif model != null:
		_h._model_mats = PaintedLook.stylize(model, _h._look({"outline": 0.012, "rim": 0.6, "rim_tint": 0.25}))
		_h._hit_fx.fit_sword(model)
		var animator := preload("res://src/gameplay/player/hero_animator.gd").new()
		animator.name = "HeroAnimator"
		_h.add_child(animator)
		animator.setup(_h, model)
		# Cape vivante (2026-11-27, présentation seule) : chaînes à ressort du GLB v27, `fantassin.json > cape`
		CapeVivante.install(model, _h.hero.get("cape", {}))
	# Liseré d'accent : contre-jour à la couleur du héros, qui n'éclaire que son modèle (audit AAA constat 5, hero_accent.gd)
	var shown := _h.get_node_or_null("Body/Model") as Node3D
	if shown != null:
		HeroAccent.install(_h, shown, _h.hero.get("look", {}) as Dictionary)
		# Lueur de repos de la lame ou des gemmes, sur le héros et un peu au sol (hero_glow_light.gd, 2026-12-10)
		HeroGlowLight.install(shown, _h.hero.get("look", {}) as Dictionary)
		# Lumière principale à ombre fine dans l'axe du soleil : ombres du héros sur lui-même (hero_key_light.gd)
		HeroKeyLight.install(_h, shown, _h.hero.get("look", {}) as Dictionary)
	_h._entrance = HeroEntrance.new()
	_h._entrance.name = "HeroEntrance"
	_h.add_child(_h._entrance)
	_h._entrance.call("setup", _h, _h.body)
	# Penché du corps dans l'élan, le freinage et les virages (2026-12-08, présentation seule, hero_lean.gd)
	var lean := HeroLeanScript.new()
	lean.name = "HeroLean"
	_h.add_child(lean)
	lean.call("setup", _h)
	Combat.events().killed.connect(_h._on_combat_killed)
	Combat.events().hit_landed.connect(_h._on_hit_landed_for_ult)
	Combat.events().interrupted.connect(_h._on_combat_interrupted)
	if _h.hero_id == "demain_9":
		Combat.events().hit_landed.connect(_h._on_runner_hit)
	if _h.is_local:
		# Plans de caméra des arrivées, morts et relèves : seulement pour CE joueur (un allié n'en déclenche aucun ici)
		_h._seq_cam = SequenceCamera.new()
		_h.add_child(_h._seq_cam)
		_h._seq_cam.call("setup", _h, _h.camera, _h.body, _h._entrance)
		_h._local_input = LocalInputScript.new()
		_h._local_input.name = "LocalInput"
		_h._local_input.hero = _h
		_h.add_child(_h._local_input)
		# Héros local arrivé après un héros distant qui a rendu la caméra (plan multijoueur E03a) : il la reprend.
		# Sans effet quand une caméra est déjà courante (solo : la sienne ; hub, menus, captures : la leur).
		if _h.get_viewport() != null and _h.get_viewport().get_camera_3d() == null:
			_h.camera.make_current()
		# Voir son héros dans la mêlée (2026-11-23) : contour, silhouette, caméra et barres de vie, côté affichage
		var readability := HeroReadability.new()
		readability.name = "HeroReadability"
		readability.setup(_h)
		_h.add_child(readability)
	else:
		# Héros distant ou bot (plan multijoueur E03a) : ni clavier, ni souris capturée, ni caméra courante. S'il est
		# entré le premier dans l'arbre, sa caméra a pu devenir courante : elle passe la main (au héros local).
		_h.camera.current = false
	_h.add_child(_h._cam_rig)
	_h._cam_rig.setup_shake()
	_h._progression = GameData.get_domain("progression")
	_h._build_stat_block()
	_h.health = _h.max_health
	if _h.hub_mode:
		_h.ult_charge = _h.ult_max()
	_h._cam_rig.setup_view()
	_h._body_mat = (_h.get_node("Body/Mesh") as MeshInstance3D).get_surface_override_material(0) as StandardMaterial3D
