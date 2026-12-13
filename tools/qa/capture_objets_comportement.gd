extends SceneTree
## Captures des légendaires de comportement (audit AAA 2026-12-09, constat 8) : cartes d'offre, puis chaque effet
## déclenché en arène au milieu d'une vague, depuis la caméra de jeu.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_objets_comportement.gd
## Fichiers : production/qa/evidence/objets-comportement-2026-12-09/<sujet>.jpg (planche-effets.jpg assemblée à part)
## Lot 2 (épiques de famille) : ajouter `-- epiques` ; fichiers dans production/qa/evidence/objets-epiques-2026-12-10/.
## Lot 3 (super rares de famille) : ajouter `-- super_rares` ; fichiers dans production/qa/evidence/objets-super-rares-2026-12-11/.

const OUT_LEGENDAIRES := "res://production/qa/evidence/objets-comportement-2026-12-09/"
const OUT_EPIQUES := "res://production/qa/evidence/objets-epiques-2026-12-10/"
const OUT_SUPER_RARES := "res://production/qa/evidence/objets-super-rares-2026-12-11/"
var OUT := OUT_LEGENDAIRES
const ARENA := "res://src/levels/arena/arena.tscn"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")

var _player: CharacterBody3D


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name + ".jpg"), 0.88))


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## Groupe posé devant la caméra : [type, distance, décalage latéral] (comme capture_dash_heros.gd).
const GROUP := [["faucheur", 3.5, -1.2], ["faucheur", 4.0, 1.2], ["faucheur", 5.5, 0.0], ["faucheur", 6.5, -2.2], ["tireur", 9.0, -3.5],
	["tireur", 9.5, 3.5], ["tank", 7.5, 2.6], ["petard", 5.0, -3.0], ["petard", 6.0, 3.2]]


func _wait_s(seconds: float) -> void:
	var timer := create_timer(seconds)
	while timer.time_left > 0.0:
		var ui := current_scene.get_node_or_null("LevelUpUI") if current_scene != null else null
		if ui != null and bool(ui.get("_open")):
			ui.set("_opened_ms", -100000)
			ui.call("_pick", 0)
		if paused:
			paused = false
		await process_frame


func _open(hero: String) -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(ARENA)
	await _wait(12)
	_player = get_first_node_in_group("player") as CharacterBody3D
	_player.set("_hurt_left", 9999.0)


## Pose un groupe d'ennemis (PV × 3) devant la caméra ; le gestionnaire de vagues est arrêté.
func _spawn_group() -> Array:
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	var foes: Array = []
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 3.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
		foes.append(e)
	_player.set("_attack_dir", fwd)
	return foes


func _run() -> void:
	if OS.get_cmdline_user_args().has("epiques"):
		await _run_epics()
		return
	if OS.get_cmdline_user_args().has("super_rares"):
		await _run_super_rares()
		return
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	await _cards()
	await _effect("lame-du-carnage", "puissance_legendaire", func(foes: Array) -> void:
		if not foes.is_empty():
			Combat.hit(foes[0], 99999.0, _player.global_position, 0.0, _player.call("_hero_opts", {})))
	await _effect("lame-tempete", "cadence_legendaire", func(_foes: Array) -> void:
		_player.get("_item_fx").call("on_hits", int(ItemDB.special_param("blade_wave", "hits_needed", 6.0)), _player.global_position))
	await _effect("pas-de-foudre", "recharge_legendaire", func(_foes: Array) -> void:
		var fwd: Vector3 = _player.get("_attack_dir")
		var from := _player.global_position
		_player.get("_item_fx").call("on_dash_end", from, from + fwd * 10.0))
	await _effect("carapace-d-epines", "armure_legendaire", func(foes: Array) -> void:
		for foe: Node3D in foes.slice(0, 3):
			foe.global_position = _player.global_position + (foe.global_position - _player.global_position).normalized() * 1.6
			var packet := DamagePacket.make(20.0, foe.global_position, 0.0)
			packet.source = foe
			packet.team = "enemy"
			_player.get("_item_fx").call("on_damage_taken", 12.0, packet, _player.get("health")), 2.0)
	await _effect("catalyseur", "canalisation_legendaire", func(foes: Array) -> void:
		_player.emit_signal("skill_used")
		if not foes.is_empty():
			_player.get("_item_fx").call("on_hits", 1, (foes[0] as Node3D).global_position))
	await _effect("coeur-de-titan", "vitalite_legendaire", func(_foes: Array) -> void:
		var max_hp: float = _player.get("max_health")
		_player.set("health", max_hp * 0.3)
		_player.get("_item_fx").call("on_damage_taken", 1.0, DamagePacket.make(1.0, _player.global_position, 0.0), max_hp * 0.4), 2.5)
	quit()


## Lot 2 : cartes des épiques, puis chaque effet déclenché sur son événement.
func _run_epics() -> void:
	OUT = OUT_EPIQUES
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	await _cards(["puissance_epique", "cadence_epique", "recharge_epique"], "cartes-1")
	await _cards(["vitalite_epique", "armure_epique", "canalisation_epique"], "cartes-2")
	await _effect("eclats-du-bourreau", "puissance_epique", func(foes: Array) -> void:
		if not foes.is_empty():
			Combat.hit(foes[2], 99999.0, _player.global_position, 0.0, _player.call("_hero_opts", {})))
	await _effect("danse-des-lames", "cadence_epique", func(foes: Array) -> void:
		for foe: Node3D in foes.slice(0, 4):
			foe.global_position = _player.global_position + (foe.global_position - _player.global_position).normalized() * 2.2
		_player.get("_item_fx").call("on_hits", int(ItemDB.special_param("whirl_cleave", "hits_needed", 10.0)), _player.global_position))
	await _effect("arrivee-fracassante", "recharge_epique", func(_foes: Array) -> void:
		var fwd: Vector3 = _player.get("_attack_dir")
		var from := _player.global_position
		_player.get("_item_fx").call("on_dash_end", from, from + fwd * 4.5))
	await _effect("plaques-reactives", "armure_epique", func(foes: Array) -> void:
		for foe: Node3D in foes.slice(0, 3):
			foe.global_position = _player.global_position + (foe.global_position - _player.global_position).normalized() * 2.0
		var packet := DamagePacket.make(5.0, _player.global_position, 0.0)
		packet.source = foes[0]
		packet.team = "enemy"
		for i in int(ItemDB.special_param("guard_shock", "blows_needed", 3.0)):
			_player.get("_item_fx").call("on_damage_taken", 5.0, packet, _player.get("health")))
	await _effect("resonance", "canalisation_epique", func(foes: Array) -> void:
		for foe: Node3D in foes.slice(0, 3):
			foe.global_position = _player.global_position + (foe.global_position - _player.global_position).normalized() * 2.4
		_player.emit_signal("skill_used"))
	await _effect("sang-de-la-meute", "vitalite_epique", func(foes: Array) -> void:
		for foe: Node3D in foes.slice(0, 3):
			foe.global_position = _player.global_position + (foe.global_position - _player.global_position).normalized() * 2.2
		_player.set("health", float(_player.get("max_health")) * 0.5)
		for i in int(ItemDB.special_param("kill_pulse", "kills_needed", 5.0)):
			_player.get("_item_fx").call("on_kill", null))
	quit()


## Lot 3 : cartes des super rares, puis chaque effet déclenché sur son événement.
func _run_super_rares() -> void:
	OUT = OUT_SUPER_RARES
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	await _cards(["puissance_super_rare", "cadence_super_rare", "recharge_super_rare"], "cartes-1")
	await _cards(["vitalite_super_rare", "armure_super_rare", "canalisation_super_rare"], "cartes-2")
	await _effect("elan-du-bourreau", "puissance_super_rare", func(foes: Array) -> void:
		var fx: RefCounted = _player.get("_item_fx")
		fx.call("on_dash_end", _player.global_position, _player.global_position)
		fx.call("on_hits", 1, (foes[2] as Node3D).global_position))
	await _effect("lames-en-eventail", "cadence_super_rare", func(_foes: Array) -> void:
		_player.emit_signal("skill_used"))
	await _effect("sursaut", "recharge_super_rare", func(_foes: Array) -> void:
		_player.set("_dash_cooldown_left", 2.0)
		_player.emit_signal("skill_used"))
	await _effect("egide", "armure_super_rare", func(_foes: Array) -> void:
		_player.emit_signal("skill_used"))
	await _effect("contre-courant", "canalisation_super_rare", func(foes: Array) -> void:
		var packet := DamagePacket.make(5.0, _player.global_position, 0.0)
		packet.source = foes[0]
		packet.team = "enemy"
		_player.get("_item_fx").call("on_damage_taken", 5.0, packet, _player.get("health")))
	await _effect("seve-de-combat", "vitalite_super_rare", func(_foes: Array) -> void:
		_player.set("health", float(_player.get("max_health")) * 0.5)
		_player.get("_item_fx").call("on_hits", int(ItemDB.special_param("hit_mend", "hits_needed", 15.0)), _player.global_position))
	quit()


func _cards(ids: Array = ["puissance_legendaire", "cadence_legendaire", "recharge_legendaire"], name := "cartes") -> void:
	await _open("fantassin")
	var ui: Node = current_scene.get_node("LevelUpUI")
	_player.emit_signal("leveled_up", 2)
	var model: RefCounted = ui.get("model")
	var items: Array = ids.map(func(id: Variant) -> Dictionary: return _item(str(id)))
	model.call("set_items", int(model.get("current")["id"]), items)
	ui.call("_show_cards")
	ui.set("_opened_ms", -100000)
	await _wait(30)
	await _shot(name)
	ui.call("hide")


func _effect(name: String, item_id: String, fire: Callable, _dist := 4.0) -> void:
	await _open("fantassin")
	_player.call("add_item", _item(item_id))
	var foes := _spawn_group()
	await _wait_s(1.8)   # texte de prise d'objet effacé, ennemis posés
	fire.call(foes)
	await _wait(2)
	await _shot(name)
