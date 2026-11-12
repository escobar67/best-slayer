extends RefCounted
## Mesures d'une partie utiles aux objectifs de maîtrise (GDD Méta-progression) : vague atteinte, série maximale,
## boss vaincus, meilleur temps de boss. Tenu par `MatchServer` (autorité), sans effet sur le jeu.
## Exemple : `stats.note_boss_spawn(600.0); stats.note_boss_kill(648.5)` → `best_boss_time` = 48,5 s.

var wave := 0
var max_streak := 0
var bosses_killed := 0
## Temps du boss vaincu le plus vite, en secondes (0 = aucun boss vaincu).
var best_boss_time := 0.0
var _boss_started := -1.0


## Vague la plus haute commencée.
func note_wave(w: int) -> void:
	wave = maxi(wave, w)


## Série de kills courante : garde la plus longue.
func note_streak(streak: int) -> void:
	max_streak = maxi(max_streak, streak)


## Un boss apparaît à l'horloge de partie `clock` (secondes).
func note_boss_spawn(clock: float) -> void:
	_boss_started = clock


## Le boss tombe à l'horloge `clock` : compte le boss et garde le meilleur temps.
func note_boss_kill(clock: float) -> void:
	bosses_killed += 1
	if _boss_started >= 0.0:
		var t := maxf(clock - _boss_started, 0.01)
		if best_boss_time <= 0.0 or t < best_boss_time:
			best_boss_time = t
	_boss_started = -1.0


## État sérialisable (suspension de partie, envoi au profil).
func to_dict() -> Dictionary:
	return {"wave": wave, "max_streak": max_streak, "bosses_killed": bosses_killed,
		"best_boss_time": best_boss_time, "boss_started": _boss_started}


## Restaure l'état d'une partie suspendue ; les clés absentes gardent leur valeur.
func from_dict(data: Dictionary) -> void:
	wave = int(data.get("wave", wave))
	max_streak = int(data.get("max_streak", max_streak))
	bosses_killed = int(data.get("bosses_killed", bosses_killed))
	best_boss_time = float(data.get("best_boss_time", best_boss_time))
	_boss_started = float(data.get("boss_started", _boss_started))
