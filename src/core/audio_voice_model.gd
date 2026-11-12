extends RefCounted
## Gestionnaire de voix (GDD Sons & musique R2, R3, R4 ; CA-02, CA-04 ; ADR-0013). Logique pure, sans moteur audio :
## décide si un son peut jouer et quelles voix couper. `AudioService` crée et coupe les lecteurs selon ses réponses.
##
## Priorités (même échelle que le Feedback) : 1 télégraphes et alertes de vie, 2 coups reçus, 3 coups portés /
## compétences / objets, 4 ambiance et gemmes. Plus le nombre est petit, plus le son est important.
##   - au plus `max_per_sound` instances d'un même son : la plus ancienne est remplacée si le nouveau son est au moins
##     aussi important, sinon le nouveau est refusé ;
##   - au plus `max_voices` voix : la moins importante (puis la plus ancienne) est volée si elle ne l'est pas plus que
##     le nouveau son ; une voix P1 n'est JAMAIS volée — un P1 joue toujours, quitte à dépasser la limite.
##
## Exemple :
##   var voices := AudioVoiceModel.new(48, 4)
##   var r := voices.request("explosion", 2, Time.get_ticks_msec())
##   if r["ok"]: for id in r["stop"]: _stop(id) ; puis jouer et garder r["id"] ; voices.release(id) à la fin

const P1 := 1

var max_voices := 48
var max_per_sound := 4
## Voix actives : {"id": int, "event": String, "priority": int, "started": int}
var _voices: Array[Dictionary] = []
var _next_id := 1


func _init(voices: int = 48, per_sound: int = 4) -> void:
	max_voices = maxi(voices, 1)
	max_per_sound = maxi(per_sound, 1)


## Demande de jouer `event`. Renvoie {"ok": bool, "id": int, "stop": Array[int]} : `stop` = voix à couper d'abord.
func request(event: String, priority: int, now_ms: int) -> Dictionary:
	var stop: Array[int] = []
	# 1) Limite par son
	var same := _voices.filter(func(v: Dictionary) -> bool: return v["event"] == event)
	if same.size() >= max_per_sound:
		var oldest: Dictionary = same[0]
		for v: Dictionary in same:
			if int(v["started"]) < int(oldest["started"]):
				oldest = v
		if priority > int(oldest["priority"]):
			return {"ok": false, "id": -1, "stop": stop}
		stop.append(int(oldest["id"]))
	# 2) Limite globale (sans compter la voix déjà libérée par la limite par son)
	if _voices.size() - stop.size() >= max_voices:
		var victim := _steal_candidate(stop)
		if victim.is_empty() or int(victim["priority"]) < priority:
			if priority > P1:
				return {"ok": false, "id": -1, "stop": [] as Array[int]}
		else:
			stop.append(int(victim["id"]))
	for id in stop:
		release(id)
	var entry := {"id": _next_id, "event": event, "priority": priority, "started": now_ms}
	_next_id += 1
	_voices.append(entry)
	return {"ok": true, "id": int(entry["id"]), "stop": stop}


## Voix la moins importante (priorité la plus haute), puis la plus ancienne ; jamais un P1. {} si aucune.
func _steal_candidate(excluded: Array[int]) -> Dictionary:
	var best: Dictionary = {}
	for v: Dictionary in _voices:
		if int(v["priority"]) <= P1 or excluded.has(int(v["id"])):
			continue
		if best.is_empty() or int(v["priority"]) > int(best["priority"]) \
				or (int(v["priority"]) == int(best["priority"]) and int(v["started"]) < int(best["started"])):
			best = v
	return best


## La voix `id` est terminée ou coupée.
func release(id: int) -> void:
	for i in _voices.size():
		if int(_voices[i]["id"]) == id:
			_voices.remove_at(i)
			return


func count() -> int:
	return _voices.size()


func count_of(event: String) -> int:
	var n := 0
	for v: Dictionary in _voices:
		if v["event"] == event:
			n += 1
	return n


func has_voice(id: int) -> bool:
	for v: Dictionary in _voices:
		if int(v["id"]) == id:
			return true
	return false


## Index de variante (R4) : jamais la même que `last` quand il y en a plusieurs. `u` ∈ [0, 1[ vient du hasard cosmétique.
static func pick_variant(variants: int, last: int, u: float) -> int:
	if variants <= 1:
		return 0
	var i := clampi(int(u * float(variants - 1)), 0, variants - 2)
	if last >= 0 and i >= last:
		i += 1
	return i


## Variation de hauteur et de volume (R4) : `u_pitch`, `u_volume` ∈ [−1, 1] (hasard cosmétique).
## Renvoie {"pitch": 1 ± pitch_var, "volume_db": ± volume_var / 2}.
static func variation(u_pitch: float, u_volume: float, pitch_var: float, volume_var_db: float) -> Dictionary:
	return {"pitch": 1.0 + clampf(u_pitch, -1.0, 1.0) * pitch_var,
		"volume_db": clampf(u_volume, -1.0, 1.0) * volume_var_db * 0.5}


# --- Doublons (un même déclencheur entendu par deux chemins) -------------------------------------

## Dernier départ de chaque son : événement -> {"t": ms, "pos": Variant (Vector3 ou null)}
var _recent := {}


## Vrai si `event` a déjà démarré il y a moins de `window_ms`, au même endroit (≤ `radius` m) ou sans position.
## Sert quand un appel direct et un écouteur de signal de combat jouent le même son pour le même coup.
func is_duplicate(event: String, pos: Variant, now_ms: int, window_ms: int, radius: float) -> bool:
	if not _recent.has(event):
		return false
	var last: Dictionary = _recent[event]
	if now_ms - int(last["t"]) >= window_ms:
		return false
	if pos == null or last["pos"] == null:
		return pos == null and last["pos"] == null
	return (pos as Vector3).distance_to(last["pos"] as Vector3) <= radius


func note_started(event: String, pos: Variant, now_ms: int) -> void:
	_recent[event] = {"t": now_ms, "pos": pos}


# --- Ducking (R2, CA-03) ----------------------------------------------------------------------------

## Fin du ducking en cours (ms) : la musique et les sons P4 baissent tant que `now < _duck_until`.
var _duck_until := -1


## Un télégraphe de boss commence : ducking pendant `duration_ms` (prolongé si un autre est déjà en cours).
func start_duck(now_ms: int, duration_ms: int) -> void:
	_duck_until = maxi(_duck_until, now_ms + maxi(duration_ms, 0))


## Atténuation à appliquer maintenant : `depth_db` (négatif, −4 par défaut) pendant le ducking, 0 sinon.
func duck_db(now_ms: int, depth_db: float = -4.0) -> float:
	return depth_db if now_ms < _duck_until else 0.0


## Le son `event` déclenche-t-il le ducking ? `rule` vient de `audio.json` : true, "boss" (seulement si un boss est là)
## ou absent / false.
static func ducks(rule: Variant, boss_present: bool) -> bool:
	if rule is bool:
		return rule
	return str(rule) == "boss" and boss_present


# --- Atténuation 3D (F2) ---------------------------------------------------------------------------

## F2 : volume plein jusqu'à `full_m`, décroissance (amplitude linéaire) jusqu'à `silent_m`, silence au-delà ;
## un P1 ne descend jamais sous `p1_floor_db` (il reste audible hors champ et indique la direction).
## Renvoie l'atténuation en dB (0 = plein, −80 = silence).
static func attenuation_db(distance: float, priority: int, full_m: float, silent_m: float, p1_floor_db: float) -> float:
	var db := 0.0
	if distance >= silent_m:
		db = -80.0
	elif distance > full_m:
		var amp := 1.0 - (distance - full_m) / maxf(silent_m - full_m, 0.001)
		db = maxf(linear_to_db(maxf(amp, 0.0001)), -80.0)
	if priority <= P1:
		db = maxf(db, p1_floor_db)
	return db
