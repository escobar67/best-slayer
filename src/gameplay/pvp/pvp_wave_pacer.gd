extends RefCounted
## Débordement : chaque équipe joue ses vagues à SON rythme (choix de Juan David du 2026-12-18, retour de partie : « une
## fois qu'on a battu les premiers monstres de la première vague, le temps d'attente est monstrueusement long »).
##
## Règle (`arena_waves.json > modes > debordement`, `team_paced`) : dès qu'une moitié est vide (file sortie, plus aucun
## monstre de sa vague en vie ni retenu), sa vague suivante arrive `early_break_s` s plus tard. Une équipe qui traîne
## reçoit quand même la suivante au bout de `wave_duration` + `break_time` s (l'horloge du PvE, GDD multijoueur-pvp.md
## D2 R2). Les deux équipes reçoivent les MÊMES vagues (même composition, mêmes Élites, mêmes affixes, mêmes vagues
## spéciales) : chaque vague est tirée une seule fois, par la première équipe qui l'atteint, puis rejouée telle quelle
## pour l'autre. Une équipe rapide monte donc plus vite (monstres plus solides, plus de Rancune) ; la lente garde la
## pression de l'horloge.
##
## Exemple :
##   var pacer := PvpWavePacer.new(wave_manager, mode_cfg, cfg)
##   pacer.begin()            # vague 1 dans les deux moitiés
##   pacer.tick(delta)        # à chaque pas de physique, pendant la phase WAVE

const DebordementRules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const Rng := preload("res://src/core/rng.gd")

var wm: Node
var cfg: Dictionary
var mode_cfg: Dictionary
## Vague en cours de chaque moitié (0 = pas encore commencée).
var wave := {"rouge": 0, "bleu": 0}
## Secondes depuis le début de la vague en cours de chaque moitié.
var age := {"rouge": 0.0, "bleu": 0.0}
## Secondes depuis que la moitié est vide (-1 = pas encore vide).
var clear_age := {"rouge": -1.0, "bleu": -1.0}
## Monstres de la vague en cours qui restent à sortir, par moitié.
var queue := {"rouge": [], "bleu": []}
var _group_timer := {"rouge": 0.0, "bleu": 0.0}
## Vagues déjà tirées : index w - 1 → {"queue": Array, "special": String}. La 2e équipe rejoue la même.
var _drawn: Array = []


func _init(manager: Node, mode: Dictionary, waves_cfg: Dictionary) -> void:
	wm = manager
	mode_cfg = mode
	cfg = waves_cfg


## Le mode demande-t-il des vagues au rythme de chaque équipe ?
static func enabled(mode: Dictionary) -> bool:
	return bool(mode.get("team_paced", false))


## Pause après une moitié vidée, puis délai maximal d'une vague (horloge du PvE).
func early_break() -> float:
	return float(mode_cfg.get("early_break_s", 6.0))


func max_wave_time() -> float:
	return float(cfg.get("wave_duration", 65.0)) + float(cfg.get("break_time", 6.0))


## Faut-il lancer la vague suivante de la moitié ? Pure : `age_s` depuis le début de la vague, `clear_s` depuis qu'elle
## est vide (-1 = pas vide).
static func next_due(age_s: float, clear_s: float, early_s: float, max_s: float) -> bool:
	return (clear_s >= 0.0 and clear_s >= early_s) or age_s >= max_s


## Début de partie : vague 1 dans les deux moitiés.
func begin() -> void:
	for zone: String in DebordementRules.TEAMS:
		_next(zone)


## Vague la plus avancée des deux moitiés (prix des envois, boss commun, statistiques).
func max_wave() -> int:
	return maxi(int(wave["rouge"]), int(wave["bleu"]))


## Plus rien à sortir pour la vague en cours de la moitié (file vide, aucun retenu, aucune arrivée annoncée).
func done_spawning(zone: String) -> bool:
	if not (queue[zone] as Array).is_empty() or int(wm.call("versus_backlog_size", zone)) > 0:
		return false
	return (wm.get("_announced") as Array).filter(func(a: Dictionary) -> bool:
		var e: Dictionary = a["entry"]
		return str(e.get("_zone", "")) == zone and not e.has("_sent_by")).is_empty()


func _alive_of_wave(zone: String) -> int:
	var w := int(wave[zone])
	return wm.get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool:
		return wm.get_parent().is_ancestor_of(e) and str(e.get_meta("pvp_zone", "")) == zone \
			and not e.has_meta("pvp_sent_by") and int(e.get_meta("spawn_wave", -1)) == w).size()


func tick(delta: float) -> void:
	for zone: String in DebordementRules.TEAMS:
		age[zone] = float(age[zone]) + delta
		_spawn_step(zone, delta)
		if float(clear_age[zone]) >= 0.0:
			clear_age[zone] = float(clear_age[zone]) + delta
		elif done_spawning(zone) and _alive_of_wave(zone) == 0:
			clear_age[zone] = 0.0
			wm.call("pvp_zone_cleared", zone, int(wave[zone]))
		if next_due(float(age[zone]), float(clear_age[zone]), early_break(), max_wave_time()):
			_next(zone)


func _draw(w: int) -> Dictionary:
	while _drawn.size() < w:
		var n := _drawn.size() + 1
		var special := str(wm.call("_pick_special", n))
		_drawn.append({"queue": wm.call("compose_wave", n, special, int(wm.call("_team_size"))), "special": special})
	return _drawn[w - 1]


func _next(zone: String) -> void:
	var w := int(wave[zone]) + 1
	var drawn := _draw(w)
	var list: Array = []
	for e: Dictionary in drawn["queue"]:
		var twin := e.duplicate()
		twin["_zone"] = zone
		twin["_wave"] = w   # PV et dégâts de SA vague (`_spawn_enemy`)
		list.append(twin)
	queue[zone] = list
	wave[zone] = w
	age[zone] = 0.0
	clear_age[zone] = -1.0
	_group_timer[zone] = 0.0
	wm.call("pvp_zone_wave_started", zone, w, str(drawn["special"]))


func _spawn_step(zone: String, delta: float) -> void:
	var list: Array = queue[zone]
	if list.is_empty() or not bool(wm.call("_any_hero_alive")):
		return
	_group_timer[zone] = float(_group_timer[zone]) - delta
	if float(_group_timer[zone]) > 0.0:
		return
	var room := int(wm.call("versus_room", zone)) - int(wm.call("versus_backlog_size", zone))
	if room <= 0:
		return
	_group_timer[zone] = float(cfg.get("group_interval", 0.7))
	var spawns := Rng.stream("spawns")
	var first: Dictionary = list[0]
	var size := 1 if bool(first["elite"]) else spawns.int_range(1, int(cfg.get("group_size_max", 4)))
	size = mini(size, room)
	var center: Vector3 = wm.call("_versus_release_spot", zone, wm.call("_pick_spawn_position"))
	var placed := 0
	while placed < size and not list.is_empty():
		var entry: Dictionary = list[0]
		if placed > 0 and (bool(entry["elite"]) or str(entry["type"]) != str(first["type"])):
			break
		list.pop_front()
		var at := center
		if placed > 0:
			at = wm.call("_versus_release_spot", zone, SpawnPlacer.group_member(center, wm.call("_hero_positions"),
				wm.call("_hazard_positions"), cfg, spawns, Callable(wm, "_spawn_floor_free")))
		wm.call("_spawn_with_marker", entry, wm.call("_clamp_to_arena", at))
		placed += 1
	if placed > 0:
		wm.call("_announce_group_sound", center)


## État pour la reprise d'une partie et l'instantané réseau.
func snapshot() -> Dictionary:
	return {"wave": wave.duplicate(), "age": age.duplicate(), "clear_age": clear_age.duplicate()}
