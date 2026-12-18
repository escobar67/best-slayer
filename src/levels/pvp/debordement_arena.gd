extends Node3D
## Arène du mode Débordement (PvP, GDD multijoueur-pvp.md D2 ; 2026-12-13) : la cour de La Fonderie agrandie à 60 × 60 m
## (`arena_debordement.json`), coupée par un mur bas, avec la fosse du boss commun au centre, les Brèches et deux
## Fanaux (`debordement_layout.gd`). Le directeur de vagues crée le directeur du mode et l'interface (`_setup_versus`).
##
## Scène d'essai : lancée seule depuis l'éditeur (F6), sans liste de joueurs, elle pose une partie 2v2 locale : toi
## (emplacement 1, équipe rouge) + un allié bot contre deux bots (équipe bleue, qui envoient aussi des monstres).
## `two_vs_two` faux : duel 1v1. `pvp_clock_offset_s` : commencer plus loin dans la partie (ex. 140 = Brèche dans 10 s,
## 1190 = mort subite dans 10 s). Lancée depuis le salon 2v2 du menu (`MatchSettings.pvp_roster`, plan PvP lot 6), elle
## joue les équipes choisies ; une liste de joueurs déjà posée par ailleurs (`MatchSettings.players`) est gardée telle quelle.

const GameData := preload("res://src/core/game_data.gd")
const DebordementLayout := preload("res://src/levels/pvp/debordement_layout.gd")
const DebordementYard := preload("res://src/levels/pvp/debordement_yard.gd")
const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")

## Vrai : 2v2 (1 et 3 rouges contre 2 et 4 bleus) ; faux : duel 1v1 (scène d'essai seulement).
@export var two_vs_two := true
## Héros des bots, dans l'ordre des emplacements 2, 3, 4 (scène d'essai seulement).
@export var bot_heroes: Array[String] = ["breche", "severe", "demain_9"]
## Décalage de l'horloge du mode pour les essais (s).
@export var pvp_clock_offset_s := 0.0

var _test_roster := false
var _prev_mode := ""
## Liste posée par cette arène depuis le salon, et héros local d'avant (rendus à la sortie).
var _lobby_roster: Array = []
var _prev_hero := ""
## Difficulté du solo, rendue à la sortie : le Débordement se joue toujours en « normal ».
var _prev_difficulty := ""


func _enter_tree() -> void:
	if not (MatchSettings.pvp_roster as Array).is_empty():
		_lobby_roster = (MatchSettings.pvp_roster as Array).duplicate(true)
		MatchSettings.players = _lobby_roster
		_prev_hero = str(MatchSettings.hero)
		for e: Dictionary in _lobby_roster:
			if bool(e.get("is_local", false)):
				MatchSettings.hero = str(e.get("hero_id", MatchSettings.hero))
	elif (MatchSettings.players as Array).is_empty():
		_test_roster = true
		var players: Array = [{"slot": 1, "hero_id": MatchSettings.hero, "is_local": true, "bot": false}]
		for i in (3 if two_vs_two else 1):
			players.append({"slot": i + 2, "hero_id": bot_heroes[i % bot_heroes.size()], "is_local": false, "bot": true})
		MatchSettings.players = players
	MatchSettings.team_mode = "pvp"
	_prev_difficulty = str(MatchSettings.difficulty)
	MatchSettings.difficulty = "normal"
	_prev_mode = str(MatchSettings.mode)
	MatchSettings.mode = "debordement"


func _ready() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var data: Dictionary = GameData.get_domain("arena_debordement")
	var terrain := get_node_or_null("Terrain")
	var decor: Node = terrain.get("decor") if terrain != null else null
	var mats := {}
	if decor != null:
		mats = {"steel": decor.get("steel"), "rust": decor.get("rust"), "decor": decor}
	var layout := DebordementLayout.new()
	add_child(layout)
	layout.build(data.get("layout", {}), (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}),
		float(data.get("half", 30.0)), mats)
	layout.set_meta("half", float(data.get("half", 30.0)))
	if decor != null:
		tame_decor(decor, data.get("decor_tame", {}), float((data.get("layout", {}) as Dictionary).get("fanal_x", 24.0)))
	# Ombre de la lune sur les remparts lointains (juge v7 : bande haute « pixelisée », marches de texels d'ombre en
	# contre-ciel) : biais de normale plus fort et cascades fondues (`sun_shadow`)
	var sh: Dictionary = data.get("sun_shadow", {})
	var sun := get_node_or_null("Sun") as DirectionalLight3D
	if sun != null and not sh.is_empty():
		sun.shadow_normal_bias = float(sh.get("normal_bias", sun.shadow_normal_bias))
		sun.shadow_bias = float(sh.get("bias", sun.shadow_bias))
		sun.directional_shadow_blend_splits = bool(sh.get("blend_splits", true))
		if sh.has("max_distance_m"):
			sun.directional_shadow_max_distance = float(sh["max_distance_m"])
	# objets au sol de la cour (voies de wagonnets, éclats) : sans collision, fusionnés (`arena_debordement.json > yard`)
	if decor != null:
		var fer := PvpFurniture.material("fer", (data.get("layout", {}) as Dictionary).get("materials", {}))
		DebordementYard.build(layout, data.get("yard", {}),
			{"rail": fer, "sleeper": decor.get("rust"), "debris": decor.get("stone")})


## Décor de La Fonderie remis à sa place autour des Fanaux (juge extérieur du 2026-12-18 : il volait leurs signaux) :
## plus de vapeur à moins de `steam_clear_m` d'un Fanal (elle ressemblait à la fumée d'une tour blessée), feux de forge
## ramenés à `forge_mult` (lumière et flamme). Renvoie le nombre de jets de vapeur coupés.
## Exemple : `tame_decor(decor, {"steam_clear_m": 12.0, "forge_mult": 0.5}, 24.0)`.
static func tame_decor(decor: Node, cfg: Dictionary, fanal_x: float) -> int:
	if cfg.is_empty():
		return 0
	var clear := float(cfg.get("steam_clear_m", 0.0))
	var cut := 0
	var steam_mat: Material = decor.call("_steam_material") if decor.has_method("_steam_material") else null
	for ps: CPUParticles3D in decor.find_children("*", "CPUParticles3D", true, false):
		var q := ps.mesh as QuadMesh
		if q == null or steam_mat == null or q.material != steam_mat or not ps.is_inside_tree():
			continue
		var p := ps.global_position
		for fx: float in [-fanal_x, fanal_x]:
			if Vector2(p.x - fx, p.z).length() < clear:
				ps.emitting = false
				ps.visible = false
				cut += 1
				break
	var mult := float(cfg.get("forge_mult", 1.0))
	var forges := decor.get_node_or_null("Forges")
	if forges != null and not is_equal_approx(mult, 1.0):
		for l: OmniLight3D in forges.find_children("*", "OmniLight3D", true, false):
			if l.has_meta(&"base_energy"):
				l.set_meta(&"base_energy", float(l.get_meta(&"base_energy")) * mult)
			l.light_energy *= mult
		for mi: MeshInstance3D in forges.find_children("*", "MeshInstance3D", true, false):
			var sm := mi.material_override as ShaderMaterial
			if sm != null and sm.get_shader_parameter("energy") != null:
				sm = sm.duplicate() as ShaderMaterial
				for param: StringName in [&"energy", &"core_energy"]:
					if sm.get_shader_parameter(param) != null:
						sm.set_shader_parameter(param, float(sm.get_shader_parameter(param)) * mult)
				mi.material_override = sm
	# Braseros éteints près des Fanaux (`forge_cold_m`) : le feu orange de l'alcôve volait le regard à la tour
	var cold := float(cfg.get("forge_cold_m", 0.0))
	if forges != null and cold > 0.0:
		for n: Node3D in forges.find_children("*", "Node3D", true, false):
			if not (n is OmniLight3D or (n is MeshInstance3D and (n as MeshInstance3D).material_override is ShaderMaterial
					and ((n as MeshInstance3D).material_override as ShaderMaterial).get_shader_parameter("core_energy") != null)):
				continue
			if not n.is_inside_tree():
				continue
			var q := n.global_position
			for fx: float in [-fanal_x, fanal_x]:
				if Vector2(q.x - fx, q.z).length() < cold:
					if n is OmniLight3D:
						n.set_meta(&"base_energy", 0.0)
						(n as OmniLight3D).light_energy = 0.0
					n.visible = false
					break
	# Lampes des alcôves : froides et plus sourdes près des Fanaux (l'ambre des arcades se confondait avec l'adversaire)
	if cfg.has("alcove_color") and decor.has_method("_alcoves"):
		var warm := Color(str((decor.call("_alcoves") as Dictionary).get("light_color", "#DBEDFF")))
		for l: OmniLight3D in decor.find_children("*", "OmniLight3D", true, false):
			if l.name == &"PorteAlcove" or not l.light_color.is_equal_approx(warm):
				continue
			if forges != null and forges.is_ancestor_of(l):
				continue
			l.light_color = Color(str(cfg["alcove_color"]))
			l.light_energy *= float(cfg.get("alcove_mult", 1.0))
	# Fond des alcôves plus clair et lampe basse une travée sur deux (juge v7 : les arcades restaient des trous noirs,
	# 30 % de l'écran sans information) ; `arch_fill` = couleur, énergie, portée (m), hauteur (m), recul depuis le fond
	if cfg.has("alcove_back_color") and "stone_dark" in decor and decor.get("stone_dark") is StandardMaterial3D:
		(decor.get("stone_dark") as StandardMaterial3D).albedo_color = Color(str(cfg["alcove_back_color"]))
	var fill: Dictionary = cfg.get("arch_fill", {})
	if not fill.is_empty() and cfg.has("alcove_color"):
		var back := float(decor.get_script().get_script_constant_map().get("ALCOVE", 6.5))
		var cool := Color(str(cfg["alcove_color"]))
		var lamps: Array[OmniLight3D] = []
		for l: OmniLight3D in decor.find_children("*", "OmniLight3D", true, false):
			if l.light_color.is_equal_approx(cool) and l.name != &"PorteAlcove" and l.get_parent() is Node3D:
				lamps.append(l)
		var every := maxi(int(fill.get("every", 2)), 1)
		for i in lamps.size():
			if i % every != 0:
				continue
			var src := lamps[i]
			var f := OmniLight3D.new()
			f.name = "LampeBasse"
			f.light_color = Color(str(fill.get("color", cfg["alcove_color"])))
			f.light_energy = float(fill.get("energy", 1.5))
			f.omni_range = float(fill.get("range_m", 6.0))
			f.light_specular = 0.1
			f.shadow_enabled = false
			src.get_parent().add_child(f)
			f.position = Vector3(src.position.x, float(fill.get("y_m", 3.0)), back - float(fill.get("back_m", 1.2)))
	# Lueur de la porte de forge (braise orange qui restait seule à l'écran, juge v8) : `door_color` × `door_mult`
	if cfg.has("door_color"):
		for l: OmniLight3D in decor.find_children("PorteAlcove", "OmniLight3D", true, false):
			l.light_color = Color(str(cfg["door_color"]))
			l.light_energy *= float(cfg.get("door_mult", 1.0))
	# Néons sous les arcs : plus sourds et d'un gris chaud (juge v2 : l'ambre des tubes concurrençait le Fanal)
	var nm := decor.get("neon") as StandardMaterial3D if "neon" in decor else null
	if nm != null:
		nm.emission_energy_multiplier *= float(cfg.get("neon_mult", 1.0))
		if cfg.has("neon_color"):
			nm.emission = Color(str(cfg["neon_color"]))
	return cut


func _exit_tree() -> void:
	if _test_roster:
		MatchSettings.reset_players()
	elif not _lobby_roster.is_empty():
		# Seulement si la liste est encore la nôtre (une arène relancée a pu déjà poser la sienne)
		if is_same(MatchSettings.players, _lobby_roster):
			MatchSettings.reset_players()
			MatchSettings.hero = _prev_hero
	if _prev_difficulty != "":
		MatchSettings.difficulty = _prev_difficulty
	MatchSettings.mode = _prev_mode if _prev_mode != "debordement" else "complete"
