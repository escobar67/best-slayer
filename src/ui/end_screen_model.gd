extends RefCounted
## Modèle pur de l'écran de fin refait (retour de Juan David du 2026-12-10 : « pas récompensant, pas satisfaisant ») :
## en-tête (boss terrassé, titre, ligne de contexte), tuiles du bilan, bloc Maîtrise détaillé (objectifs un par un,
## barre de rang avant / après), sources de dégâts regroupées, et minutage de l'entrée animée.
## Maquette validée : /mnt/project-files/ecran-victoire/maquette-victoire-v1.png (option « telle quelle »).
## Aucune donnée nouvelle : tout vient de `combat_hud_model.end_summary`, `ProfileService.last_meta_report` et
## `EndRecapModel.build`. Le minutage vient de `hud.json > end_screen_anim`.
## Exemple : `var tiles := EndScreenModel.tiles(true, 754.0, 495, 294271, 2, {})`

const CombatHudModel := preload("res://src/ui/combat_hud_model.gd")


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Accroche au-dessus du titre : « BOSS FINAL TERRASSÉ · LE CONTREMAÎTRE » à la victoire (nom du boss tel que
## `bosses.json > name`), "" sans boss connu ; la défaite garde sa cause (ligne rouge de `cause_label`).
static func kicker(won: bool, boss_name: String) -> String:
	if not won or boss_name.strip_edges() == "":
		return ""
	return _t("end.boss_fallen") % boss_name.to_upper()


## Ligne de contexte sous le titre : héros, carte, vague atteinte / total, niveau. Les morceaux vides sont omis.
static func subtitle(hero_name: String, map_name: String, wave: int, total_waves: int, level: int) -> String:
	var parts: Array[String] = []
	if hero_name != "":
		parts.append(hero_name)
	if map_name != "":
		parts.append(map_name)
	if wave > 0:
		parts.append(_t("end.sub_wave") % [wave, total_waves] if total_waves > 0 else _t("end.sub_wave_only") % wave)
	if level > 0:
		parts.append(_t("end.sub_level") % level)
	return "  ·  ".join(parts)


## Nombre écrit avec des espaces fines entre les milliers (« 294 271 »).
static func group_digits(n: int) -> String:
	var s := str(absi(n))
	var out := ""
	while s.length() > 3:
		out = " " + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return ("-" if n < 0 else "") + s + out


## Tuiles du bilan : [{id, label, value (int ; secondes pour le temps), kind: "number" | "clock", big}].
## La première (dégâts) est la grande ; `mine` non vide = partie à plusieurs (libellés d'équipe). `damage` < 0 : pas de
## tuile de dégâts. `bosses` < 0 : pas de tuile de boss.
static func tiles(won: bool, time_s: float, kills: int, damage: int, bosses: int, mine: Dictionary) -> Array:
	var team := not mine.is_empty()
	var out: Array = []
	if damage >= 0:
		out.append({"id": "damage", "label": _t("end.tile_team_damage" if team else "end.tile_damage"),
			"value": damage, "kind": "number", "big": true})
	out.append({"id": "time", "label": _t("end.tile_time"), "value": int(time_s), "kind": "clock", "big": false})
	out.append({"id": "kills", "label": _t("end.tile_team_kills" if team else "end.tile_kills"), "value": kills,
		"kind": "number", "big": false})
	if bosses >= 0:
		out.append({"id": "bosses", "label": _t("end.tile_bosses"), "value": bosses, "kind": "number", "big": false})
	return out


## Texte d'une tuile pour la valeur `value` (déjà interpolée pendant le décompte).
static func tile_text(kind: String, value: float) -> String:
	if kind == "clock":
		return CombatHudModel.format_clock(value)
	return group_digits(int(round(value)))


## Ligne personnelle en coop : « Vous : 120 éliminations · 45 000 dégâts » ; "" en solo.
static func me_line(mine: Dictionary) -> String:
	if mine.is_empty():
		return ""
	return _t("end.me_line") % [int(mine.get("kills", 0)), group_digits(int(mine.get("damage", 0)))]


## Bloc Maîtrise détaillé depuis le bilan de `MetaModel.apply_match` :
## {visible, gained, capped, objectives: [{label, pm}], rank_text, ratio_before, ratio_after, progress_text, next_text,
## banner_names: [String], rank_up}. `ratio_before` = place de la barre avant la partie (0 après un changement de rang).
static func mastery(report: Dictionary) -> Dictionary:
	if report.is_empty():
		return {"visible": false, "gained": 0, "capped": false, "objectives": [], "rank_text": "", "ratio_before": 0.0,
			"ratio_after": 0.0, "progress_text": "", "next_text": "", "banner_names": [], "rank_up": false}
	var gained := int(report.get("pm_gained", 0))
	var objectives: Array = []
	for o: Variant in report.get("accomplished", []):
		if o is Dictionary:
			objectives.append({"label": str((o as Dictionary).get("label", "")), "pm": int((o as Dictionary).get("pm", 0))})
	if int(report.get("victory_bonus", 0)) > 0:
		objectives.append({"label": _t("end.victory_objective"), "pm": int(report["victory_bonus"])})
	var before := int(report.get("rank_before", 0))
	var after := int(report.get("rank_after", 0))
	var progress: Dictionary = report.get("progress", {})
	var lo := int(progress.get("floor", 0))
	var hi := int(progress.get("next", 0))
	var total := int(report.get("pm_total", 0))
	var maxed := hi <= lo
	var ratio_after := 1.0 if maxed else float(progress.get("ratio", 0.0))
	var ratio_before := 0.0
	if after == before and not maxed:
		ratio_before = clampf(float(total - gained - lo) / float(hi - lo), 0.0, ratio_after)
	elif maxed and after == before:
		ratio_before = 1.0
	var names: Array = []
	for u: Variant in report.get("unlocked", []):
		if u is Dictionary:
			names.append(str((u as Dictionary).get("name", (u as Dictionary).get("id", ""))))
	return {
		"visible": true, "gained": gained, "capped": bool(report.get("capped", false)), "objectives": objectives,
		"rank_text": (_t("meta.rank_up") % [before, after]) if after > before else (_t("meta.rank") % after),
		"ratio_before": ratio_before, "ratio_after": ratio_after,
		"progress_text": _t("meta.rank_max") if maxed else _t("meta.rank_progress") % [total, hi],
		"next_text": "" if maxed else _t("end.rank_next") % [maxi(hi - total, 0), after + 1],
		"banner_names": names, "rank_up": after > before,
	}


## Sources de dégâts compactes : les `keep` premières telles quelles, puis le reste regroupé en une ligne
## « N autres sources » (kind « other »). `rows` = `EndRecapModel.sources`.
static func compact_sources(rows: Array, keep: int) -> Array:
	if rows.size() <= keep + 1:
		return rows.duplicate()
	var out: Array = rows.slice(0, keep)
	var rest := 0.0
	for i in range(keep, rows.size()):
		rest += float((rows[i] as Dictionary).get("share", 0.0))
	out.append({"label": _t("end.other_sources") % (rows.size() - keep), "share": rest, "kind": "other"})
	return out


## Avancement 0 → 1 d'une étape qui commence à `start` et dure `duration` secondes, au temps `t` ; adouci (sortie en
## douceur, cubique). Une durée nulle donne 0 avant le début, 1 ensuite.
static func step(t: float, start: float, duration: float) -> float:
	if duration <= 0.0:
		return 1.0 if t >= start else 0.0
	var x := clampf((t - start) / duration, 0.0, 1.0)
	return 1.0 - pow(1.0 - x, 3.0)


## Valeur d'un compteur qui défile de 0 à `target` pendant son étape.
static func count(target: float, t: float, start: float, duration: float) -> float:
	return target * step(t, start, duration)


## Échelle du titre qui « tombe » : de `from` à 1 avec un léger rebond (sortie « back »).
static func slam_scale(t: float, start: float, duration: float, from: float) -> float:
	if duration <= 0.0 or t >= start + duration:
		return 1.0
	if t <= start:
		return from
	var x := (t - start) / duration
	var c1 := 1.70158
	var c3 := c1 + 1.0
	var back := 1.0 + c3 * pow(x - 1.0, 3.0) + c1 * pow(x - 1.0, 2.0)
	return lerpf(from, 1.0, back)


## Intensité du flash d'or (0 → pic → 0) autour de `at`, sur `duration` secondes.
static func flash(t: float, at: float, duration: float) -> float:
	if duration <= 0.0 or t < at or t > at + duration:
		return 0.0
	return pow(1.0 - (t - at) / duration, 2.0)
