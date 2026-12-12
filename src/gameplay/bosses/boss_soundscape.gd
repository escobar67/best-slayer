extends Node3D
## Présence sonore continue d'un boss (2026-12-12, retour de Juan David : « le boss ne fait aucun bruit, aucun ») :
## des boucles collées au boss (moteur et scies du Grand Recycleur, chaîne du Contremaître, bourdon psychique de
## l'Astrarique, gargouillis de la Mère-Crachat), plus fortes quand il marche, et une voix de temps en temps
## (croassement, soupape, plainte d'outre-Faille).
##
## Réglages : `audio.json > boss_soundscape > <boss_id>` :
##   loops : [{event, db, moving_db, pitch_from ("" ou "rpm"), rpm_ref, pitch_min, pitch_max}]
##     `db` = niveau au repos, `moving_db` = ajouté à pleine vitesse de marche ; `pitch_from = "rpm"` : la hauteur
##     suit la vitesse des rouages (rouages_vivants.gd), `rpm_ref` tours/min = hauteur 1.
##   idle_vocal_s : [min, max] secondes entre deux voix (`audio.json > boss_vocals`), tirées d'un hachage (pas de
##     hasard de jeu) ; absent = pas de voix au repos.
## Atténuation : la même que le service audio (plein ≤ 5 m, silence ≥ 40 m), recalculée à chaque image depuis la
## caméra de jeu. Présentation seulement (ADR-0005, ADR-0013) : ne lit que la position et la vitesse du boss.
##
## Exemple : `BossSoundscape.install(modele_du_boss, boss, "grand_recycleur", rouages)` ; à la mort, `fade_out()`.

const VoiceModel := preload("res://src/core/audio_voice_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const SFX_DIR := "res://assets/audio/sfx/"

var boss: Node3D
var boss_id := ""
var cfg := {}
var rouages: Node
var _players: Array[AudioStreamPlayer3D] = []
var _loops: Array = []
var _vocal_left := 0.0
var _vocal_n := 0
var _fade := 1.0
var _fading := false
var _last_pos := Vector3.ZERO


## Pose la présence sonore sous `parent` (le modèle du boss). Null si le boss n'en a pas ou sans audio (serveur).
static func install(parent: Node, p_boss: Node3D, p_boss_id: String, p_rouages: Node = null) -> Node:
	var all: Dictionary = GameData.get_domain("audio").get("boss_soundscape", {})
	var c: Dictionary = all.get(p_boss_id, {})
	if c.is_empty() or parent == null:
		return null
	var node: Node3D = load("res://src/gameplay/bosses/boss_soundscape.gd").new()
	node.name = "BossSoundscape"
	node.set("boss", p_boss)
	node.set("boss_id", p_boss_id)
	node.set("cfg", c)
	node.set("rouages", p_rouages)
	parent.add_child(node)
	return node


## Attente (s) avant la voix `n` : dans les bornes `span`, hachage déterministe (même suite à chaque partie).
static func vocal_delay(n: int, span: Array) -> float:
	var x := sin(float(n) * 91.345 + 7.13) * 43758.5453
	return lerpf(float(span[0]), float(span[1]), x - floor(x))


## Niveau (dB) d'une boucle : repos `db`, plus `moving_db` en proportion de la vitesse (0 à 1). Pur.
static func loop_db(loop: Dictionary, move_share: float) -> float:
	return float(loop.get("db", -10.0)) + float(loop.get("moving_db", 0.0)) * clampf(move_share, 0.0, 1.0)


## Hauteur d'une boucle qui suit la vitesse des rouages : `rpm / rpm_ref`, bornée. Pur.
static func loop_pitch(loop: Dictionary, rpm: float) -> float:
	if str(loop.get("pitch_from", "")) != "rpm":
		return 1.0
	var ref := maxf(float(loop.get("rpm_ref", 600.0)), 1.0)
	return clampf(absf(rpm) / ref, float(loop.get("pitch_min", 0.8)), float(loop.get("pitch_max", 1.6)))


## Éteint les boucles en `seconds` s (mort du boss), puis se libère.
func fade_out(seconds := 1.5) -> void:
	if _fading:
		return
	_fading = true
	var tw := create_tween()
	tw.tween_property(self, "_fade", 0.0, maxf(seconds, 0.05))
	tw.tween_callback(queue_free)


func _ready() -> void:
	if DisplayServer.get_name() == "headless":
		return
	for loop: Dictionary in cfg.get("loops", []):
		var stream := _loop_stream(str(loop.get("event", "")))
		if stream == null:
			continue
		var p := AudioStreamPlayer3D.new()
		p.stream = stream
		p.attenuation_model = AudioStreamPlayer3D.ATTENUATION_DISABLED
		p.process_mode = Node.PROCESS_MODE_PAUSABLE
		p.bus = Audio.resolve_bus("Effets")
		p.volume_db = -80.0
		add_child(p)
		# Départ décalé dans la boucle : deux boss identiques ne sonnent pas en phase
		p.play(fposmod(float(_players.size()) * 1.37, maxf(stream.get_length() - 0.1, 0.1)))
		_players.append(p)
		_loops.append(loop)
	_vocal_left = vocal_delay(0, cfg.get("idle_vocal_s", [6.0, 11.0])) * 0.5
	if is_instance_valid(boss):
		_last_pos = boss.global_position


func _loop_stream(event_id: String) -> AudioStreamWAV:
	var ev: Dictionary = (GameData.get_domain("audio").get("events", {}) as Dictionary).get(event_id, {})
	var files: Array = ev.get("files", [])
	if files.is_empty() or not ResourceLoader.exists(SFX_DIR + str(files[0])):
		return null
	var s := (load(SFX_DIR + str(files[0])) as AudioStreamWAV).duplicate() as AudioStreamWAV
	s.loop_mode = AudioStreamWAV.LOOP_FORWARD
	s.loop_begin = 0
	s.loop_end = roundi(s.get_length() * s.mix_rate)
	return s


func _process(delta: float) -> void:
	if _players.is_empty() and not cfg.has("idle_vocal_s"):
		return
	var alive := is_instance_valid(boss)
	if not alive and not _fading:
		fade_out(0.6)
	var speed := 0.0
	if alive and delta > 0.0:
		var flat := boss.global_position - _last_pos
		flat.y = 0.0
		speed = flat.length() / delta
		_last_pos = boss.global_position
	var move_ref := maxf(float(boss.get("move_speed")) if alive and "move_speed" in boss else 4.0, 0.5)
	var move_share := clampf(speed / move_ref, 0.0, 1.0)
	var rpm := float(rouages.call("rpm_of", 0)) if rouages != null and is_instance_valid(rouages) else 0.0
	var dist_db := _distance_db()
	var trim := Audio.bus_trim_db("Effets")
	for i in _players.size():
		var loop: Dictionary = _loops[i]
		var p := _players[i]
		var target := loop_db(loop, move_share) + dist_db + trim + linear_to_db(maxf(_fade, 0.0001))
		p.volume_db = lerpf(p.volume_db, target, clampf(delta * 6.0, 0.0, 1.0))
		p.pitch_scale = loop_pitch(loop, rpm)
	if alive and not _fading and cfg.has("idle_vocal_s"):
		_vocal_left -= delta
		var state := int(boss.get("state")) if "state" in boss else 0
		if _vocal_left <= 0.0:
			_vocal_n += 1
			_vocal_left = vocal_delay(_vocal_n, cfg["idle_vocal_s"])
			# Pas par-dessus une préparation (elle a déjà sa voix) : seulement au repos ou en marche
			if state == 1 or state == 7:
				Audio.play_boss_vocal(boss_id, boss.global_position)


func _distance_db() -> float:
	var cam := get_viewport().get_camera_3d() if get_viewport() else null
	var d := cam.global_position.distance_to(global_position) if cam != null else 0.0
	var s: Dictionary = GameData.get_domain("audio").get("spatial", {})
	return VoiceModel.attenuation_db(d, 3, float(s.get("full_m", 5.0)), float(s.get("silent_m", 40.0)), -80.0)
