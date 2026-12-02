extends SceneTree
## Contrôle en jeu des sons de préparation propres à chaque ennemi (GDD Sons & musique R6, CA-06 ; 2026-12-02).
## On ne peut pas écouter depuis le cloud : l'outil lance la vraie arène, fait apparaître chaque type d'ennemi seul face
## au héros avec sa vraie IA, et note, à chaque passage en Préparation (WINDUP), le fichier que le service Audio a
## réellement mis en lecture au même instant. Il prend aussi une capture pendant la préparation de chaque type.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/ecoute_telegraphes.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/ecoute_telegraphes.gd
## Sortie : production/qa/evidence/ecoute-telegraphes-2026-12-02.txt (+ une capture par type).

const OUT := "res://production/qa/evidence/"
const DATE := "2026-12-02"
const EnemyPhases := preload("res://src/gameplay/enemies/enemy_phases.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
}
## Distance d'apparition devant le héros (m) : à portée d'attaque de chaque type
const DIST := {"faucheur": 4.0, "tireur": 10.0, "tank": 3.5}
const WINDUPS_PER_TYPE := 2
## Garde-fou en images rendues (à 60 images/s : 12 s), pas en temps de jeu : le rendu logiciel du cloud est lent
const TIMEOUT_S := 12.0

var _player: Node3D
var _lines: PackedStringArray = []
var _seen := {}  # id d'instance des lecteurs déjà notés


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _log(line: String) -> void:
	print(line)
	_lines.append(line)


## Lecteurs créés par le service Audio depuis le dernier appel : [nom de fichier, ...].
func _new_streams() -> Array:
	var out := []
	for child in root.get_node("Audio").get_children():
		if _seen.has(child.get_instance_id()):
			continue
		_seen[child.get_instance_id()] = true
		var stream := child.get("stream") as AudioStream
		if stream != null:
			out.append(stream.resource_path.get_file())
	return out


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	var file := "ecoute-telegraphes-%s-%s.png" % [name, DATE]
	_log("CAPTURE %s %d" % [file, img.save_png(ProjectSettings.globalize_path(OUT + file))])


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	_log("Écoute des préparations — %s, pilote audio %s" % [DATE, AudioServer.get_driver_name()])
	var ok := true
	for type: String in SCENES:
		_new_streams()
		var e := (load(SCENES[type]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 50.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(DIST[type])
		var count := 0
		var t := 0.0
		var frames := 0
		var was_windup := false
		var heard: Array = []
		while count < WINDUPS_PER_TYPE and t < TIMEOUT_S:
			await process_frame
			t += 1.0 / 60.0
			frames += 1
			_player.set("health", _player.get("max_health"))
			var windup := int(e.get("ai_phase")) == EnemyPhases.Phase.WINDUP
			var streams := _new_streams()
			if windup and not was_windup:
				count += 1
				var tele := streams.filter(func(f: String) -> bool: return f.begins_with("telegraph"))
				heard.append_array(tele)
				_log("%-9s préparation %d (image %d après l'apparition) → %s" % [type, count, frames, ", ".join(tele) if not tele.is_empty() else "AUCUN son de préparation"])
				if count == 1:
					await _wait(6)
					await _shot(type)
			was_windup = windup
		var own := heard.all(func(f: String) -> bool: return f.begins_with("telegraph_%s_" % type))
		if count == 0 or heard.is_empty() or not own:
			ok = false
		_log("%-9s %d préparation(s) observée(s), sons : %s" % [type, count, ", ".join(heard)])
		e.queue_free()
		await _wait(30)
	_log("RÉSULTAT : %s" % ("chaque type joue sa préparation propre" if ok else "ÉCART — voir les lignes ci-dessus"))
	var f := FileAccess.open(OUT + "ecoute-telegraphes-%s.txt" % DATE, FileAccess.WRITE)
	f.store_string("\n".join(_lines) + "\n")
	f.close()
	quit(0 if ok else 1)
