extends RefCounted
## Portraits des alliés en coop (GDD HUD de combat R1 « haut droite » : vie, niveau, état ; GDD Multijoueur PVE L5
## couleur de joueur, offres 14 « ◆2 » ; plan multijoueur E22). Calcul pur : le HUD (`hud_allies.gd`) lit le serveur de
## partie (héros, `downed`, `team_info`) et affiche ce que rend `rows`. Chez l'invité réseau, ces valeurs viennent de
## l'hôte (répliques, E_DOWNS, E_TEAM).
##
## Exemple :
##   AllyHudModel.rows([{"slot": 2, "hero_id": "breche", "hp": 40.0, "hp_max": 80.0}], 1, [], {2: {"level": 3, "offers": 1}})
##   # [{"slot": 2, "hero_id": "breche", "hp_ratio": 0.5, "level": 3, "offers": 1, "down": false, "seconds_left": -1.0,
##   #   "revive": 0.0}]


## Une ligne par allié (tous les héros sauf `local_slot`), par emplacement croissant. `heroes` : [{"slot", "hero_id",
## "hp", "hp_max"}] ; `downs` : forme de MatchServer.downed ; `team` : forme de MatchServer.team_info.
static func rows(heroes: Array, local_slot: int, downs: Array, team: Dictionary) -> Array:
	var down_by_slot := {}
	for d: Dictionary in downs:
		down_by_slot[int(d.get("slot", 0))] = d
	var out: Array = []
	for h: Dictionary in heroes:
		var slot := int(h.get("slot", 0))
		if slot == local_slot or slot < 1:
			continue
		var hp_max := maxf(float(h.get("hp_max", 1.0)), 1.0)
		var info: Dictionary = team.get(slot, {})
		var down: Dictionary = down_by_slot.get(slot, {})
		out.append({"slot": slot, "hero_id": str(h.get("hero_id", "")),
			"hp_ratio": clampf(float(h.get("hp", 0.0)) / hp_max, 0.0, 1.0) if down.is_empty() else 0.0,
			"level": int(info.get("level", 1)), "offers": int(info.get("offers", 0)), "down": not down.is_empty(),
			"seconds_left": float(down.get("seconds_left", -1.0)), "revive": float(down.get("revive", 0.0)),
			"absent": bool(h.get("absent", false))})
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a["slot"]) < int(b["slot"]))
	return out


## État d'un allié à terre (texte, jamais la couleur seule) : "" s'il est debout ; sinon « À terre · retour 12 s », « À terre ·
## à relever » (pas de retour automatique, Cauchemar) et la part de réanimation en cours. `translate` : `tr`.
static func state_text(row: Dictionary, translate: Callable) -> String:
	if bool(row.get("absent", false)) and not bool(row.get("down", false)):
		return str(translate.call("hud.ally.absent"))   # réseau coupé : héros immobile et invulnérable (E26)
	if not bool(row.get("down", false)):
		return ""
	var seconds := float(row.get("seconds_left", -1.0))
	var text := str(translate.call("hud.ally.revive_only")) if seconds < 0.0 \
		else str(translate.call("hud.ally.down")).format({"seconds": ceili(seconds)})
	var revive := float(row.get("revive", 0.0))
	if revive > 0.0:
		text += "  ·  " + str(translate.call("hud.ally.reviving")).format({"percent": roundi(revive * 100.0)})
	return text
