extends RefCounted
## Réanimation par un allié en coop (GDD Multijoueur PVE, règles M3 à M5, formule F10 ; plan multijoueur E04b).
## Logique pure, en ticks (60 Hz), sans scène : MatchServer tient une stèle par héros mort et appelle `step` une fois
## par tick, AVANT le combat (ordre du tick : réapparitions → combat → morts → victoire → défaite).
##
## État d'une stèle (Dictionary) :
##   "progress" : ticks déjà remplis ; "pause" : ticks de pause restants (coups reçus par le sauveteur) ;
##   "rescuer"  : emplacement du sauveteur compté (0 = aucun) ; "duration" : ticks à remplir ; "done" : relevé.
##
## Règles :
## - un seul sauveteur compte (deux alliés ne vont pas plus vite) : on garde le sauveteur en cours tant qu'il reste dans
##   le rayon, sinon le plus petit emplacement présent (déterministe) ;
## - le compteur appartient au sauveteur : s'il sort du rayon ou meurt, le compteur repart de 0 (M3 ; Edge Cases « le
##   sauveteur meurt pendant la réanimation : la progression est perdue »), même si un autre allié prend le relais ;
## - chaque coup reçu par le sauveteur AJOUTE `hit_pause` s de pause (F10) : le compteur ne bouge pas pendant la pause ;
## - pendant `phase_lock` s après un changement de phase de boss (M5), le compteur est gelé (ni progrès ni remise à 0).
##
## Exemple :
##   var rcfg := ReviveRules.config(GameData.get_domain("arena_waves"))
##   var st := ReviveRules.new_state(ReviveRules.to_ticks(ReviveRules.duration_seconds(rcfg, 0)))
##   st = ReviveRules.step(st, [2], {2: 0}, ReviveRules.to_ticks(float(rcfg["hit_pause"])), false)

const TICKS_PER_SECOND := 60

## Valeurs de repli si le bloc `revive` manque (identiques à arena_waves.json > revive, GDD Tuning Knobs).
const DEFAULTS := {"time": 3.0, "time_growth": 1.5, "time_max": 6.0, "radius": 2.5, "health": 0.5, "invuln": 2.0,
	"hit_pause": 0.5, "phase_lock": 1.5}


## Réglages de réanimation lus dans la configuration des vagues (`arena_waves.json > revive`), complétés par DEFAULTS.
static func config(arena_cfg: Dictionary) -> Dictionary:
	var out := DEFAULTS.duplicate()
	var block: Variant = arena_cfg.get("revive", {})
	if block is Dictionary:
		for key: String in block:
			out[key] = block[key]
	return out


## F10 : durée de la réanimation en secondes, `min(time + time_growth × r ; time_max)`, r = réanimations déjà reçues.
static func duration_seconds(rcfg: Dictionary, revives_received: int) -> float:
	return minf(float(rcfg.get("time", 3.0)) + float(rcfg.get("time_growth", 1.5)) * float(maxi(revives_received, 0)),
		float(rcfg.get("time_max", 6.0)))


## Secondes → ticks (arrondi au plus proche, jamais négatif).
static func to_ticks(seconds: float) -> int:
	return maxi(0, roundi(seconds * TICKS_PER_SECOND))


## Nouvelle stèle à remplir en `duration_ticks` ticks.
static func new_state(duration_ticks: int) -> Dictionary:
	return {"progress": 0, "pause": 0, "rescuer": 0, "duration": maxi(duration_ticks, 1), "done": false}


## Sauveteur compté : `current` s'il est encore dans le rayon, sinon le plus petit emplacement de `in_radius`, 0 si vide.
static func pick_rescuer(current: int, in_radius: Array) -> int:
	if current > 0 and in_radius.has(current):
		return current
	var best := 0
	for s in in_radius:
		if int(s) > 0 and (best == 0 or int(s) < best):
			best = int(s)
	return best


## Avance la stèle d'un tick. `in_radius` : emplacements des alliés vivants dans le rayon ; `hits_by_slot` : coups
## reçus depuis le tick précédent, par emplacement ; `pause_per_hit` : ticks de pause par coup ; `locked` : vrai pendant
## un changement de phase de boss (M5). Renvoie un NOUVEL état (l'entrée n'est pas modifiée).
static func step(state: Dictionary, in_radius: Array, hits_by_slot: Dictionary, pause_per_hit: int,
		locked: bool) -> Dictionary:
	var out := state.duplicate()
	if bool(out.get("done", false)):
		return out
	var rescuer := pick_rescuer(int(out.get("rescuer", 0)), in_radius)
	if rescuer != int(out.get("rescuer", 0)):
		# Sortie du rayon, mort du sauveteur ou relais par un autre allié : le compteur repart de 0
		out["progress"] = 0
		out["pause"] = 0
		out["rescuer"] = rescuer
	if rescuer == 0:
		return out
	out["pause"] = int(out["pause"]) + maxi(int(hits_by_slot.get(rescuer, 0)), 0) * maxi(pause_per_hit, 0)
	if locked:
		return out
	if int(out["pause"]) > 0:
		out["pause"] = int(out["pause"]) - 1
		return out
	out["progress"] = int(out["progress"]) + 1
	out["done"] = int(out["progress"]) >= int(out["duration"])
	return out


## Part de la barre remplie (0 à 1), pour la stèle et le HUD.
static func ratio(state: Dictionary) -> float:
	return clampf(float(state.get("progress", 0)) / float(maxi(int(state.get("duration", 1)), 1)), 0.0, 1.0)


## Part des PV max rendue au relevé (M3 : 50 %), bornée à ]0 ; 1].
static func health_ratio(rcfg: Dictionary) -> float:
	return clampf(float(rcfg.get("health", 0.5)), 0.01, 1.0)


## Vrai si `pos` est dans le rayon de la stèle `center`, mesuré au sol (la hauteur ne compte pas : saut, estrade).
static func in_range(pos: Vector3, center: Vector3, radius: float) -> bool:
	return Vector2(pos.x - center.x, pos.z - center.z).length() <= radius
