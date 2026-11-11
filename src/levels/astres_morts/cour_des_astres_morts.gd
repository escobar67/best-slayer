extends "res://src/levels/fonderie/fonderie_test.gd"

const ASTRARIQUE := preload("res://src/gameplay/bosses/astrarique.tscn")
const COUR := "res://src/levels/astres_morts/cour_des_astres_morts.tscn"

@onready var _status: Label = $TestUI/Encounter
var _astrarique: Node3D


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo:
		if key.physical_keycode == KEY_R:
			get_tree().change_scene_to_file(COUR)
			return
		if key.physical_keycode == KEY_F6:
			if not is_instance_valid(_astrarique) and not bool(player.get("_dead")):
				_start_encounter()
			return
		if key.physical_keycode in [KEY_F7, KEY_F8, KEY_B]:
			return
	super._unhandled_input(event)


func _start_encounter() -> void:
	_spawn_test_boss(ASTRARIQUE)
	_astrarique = _boss_encounter.get_child(0) as Node3D
	_astrarique.connect("died", func(_boss: Node3D) -> void:
		_status.text = "L’ASTRARIQUE VAINCU  ·  R : rejouer")
	_update_status()


func _process(_delta: float) -> void:
	if bool(player.get("_dead")):
		_status.text = "DÉFAITE  ·  R : rejouer"
	elif is_instance_valid(_astrarique) and not bool(_astrarique.get("is_dead")):
		_update_status()


func _update_status() -> void:
	var state: int = _astrarique.get("state")
	var invulnerable: bool = _astrarique.call("is_invulnerable_now")
	var cue := "Cœur protégé" if invulnerable else "Cœur exposé"
	_status.text = "L’ASTRARIQUE  ·  Phase %d  ·  %d / %d PV  ·  %s" % [
		int(_astrarique.get("phase")), ceili(float(_astrarique.get("health"))),
		ceili(float(_astrarique.get("max_health"))), "Apparition" if state == 0 else cue,
	]
