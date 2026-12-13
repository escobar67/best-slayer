extends RefCounted
## Logique pure du HUD (GDD HUD & hub) : tri des objets par rareté, lignes de stats avec détail par source,
## flèche de danger hors écran. Sans nœud : testable.

const RARITY_ORDER := ["unique", "legendaire", "epique", "super_rare", "rare", "commun"]
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const SeedCode := preload("res://src/core/seed_code.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const Loc := preload("res://src/core/loc.gd")

## key, libellé, format : "mult" (×1,23), "pct" (12 %), "int", "num", "armor" (points + % de réduction)
const STAT_ROWS: Array[Dictionary] = [
	{"key": "max_health", "label": "PV max", "fmt": "int"},
	{"key": "damage_mult", "label": "Dégâts", "fmt": "mult"},
	{"key": "attack_speed_mult", "label": "Vitesse d'attaque", "fmt": "mult"},
	{"key": "move_speed_mult", "label": "Vitesse de déplacement", "fmt": "mult"},
	{"key": "crit_chance", "label": "Chance de critique", "fmt": "pct"},
	{"key": "crit_damage", "label": "Dégâts critiques", "fmt": "mult"},
	{"key": "armor", "label": "Armure", "fmt": "armor"},
	{"key": "pickup_radius_add", "label": "Rayon de ramassage de l’XP", "fmt": "m"},
	{"key": "skill_damage_mult", "label": "Dégâts de compétence", "fmt": "mult"},
	{"key": "skill_cooldown_mult", "label": "Recharge de compétence", "fmt": "mult"},
	{"key": "dash_cooldown_mult", "label": "Recharge du dash", "fmt": "mult"},
	{"key": "luck", "label": "Chance", "fmt": "num"},
	{"key": "knockback_resist", "label": "Résistance au recul", "fmt": "pct"},
	{"key": "resist_physique", "label": "Résistance physique", "fmt": "pct"},
	{"key": "resist_feu", "label": "Résistance feu", "fmt": "pct"},
	{"key": "resist_foudre", "label": "Résistance foudre", "fmt": "pct"},
	{"key": "resist_faille", "label": "Résistance faille", "fmt": "pct"},
]

## Clé de traduction (assets/i18n/fr.po) de la ligne « dégâts gagnés grâce à l'armure ».
const ARMOR_POWER_LABEL := "sheet.armor_power"
## Clé de traduction de la ligne « rendements décroissants » du détail d'une stat (GDD Multijoueur PVE F12).
const SOFT_CAP_LABEL := "sheet.source_soft_cap"

const AUGMENT_ROWS: Array[Dictionary] = [
	{"key": "plunge_damage_mult", "label": "sheet.plunge_damage", "fmt": "mult", "hero": "fantassin"},
	{"key": "ram_damage_mult", "label": "sheet.ram_damage", "fmt": "mult", "hero": "breche"},
	{"key": "eruption_damage_mult", "label": "sheet.eruption_damage", "fmt": "mult", "hero": "severe"},
	{"key": "pique_damage_mult", "label": "sheet.pique_damage", "fmt": "mult", "hero": "demain_9"},
	{"key": "rempart_range_mult", "label": "Portée des remparts", "fmt": "mult", "hero": "breche"},
	{"key": "seisme_radius_mult", "label": "Portée du séisme", "fmt": "mult", "hero": "breche"},
	{"key": "rempart_guard_mult", "label": "Impact maximal stocké", "fmt": "mult", "hero": "breche"},
	{"key": "blade_range_mult", "label": "Portée de la lame", "fmt": "mult", "hero": "fantassin"},
	{"key": "blade_return_mult", "label": "Dégâts de retour de la lame", "fmt": "mult", "hero": "fantassin"},
	{"key": "blade_count_add", "label": "sheet.blades", "fmt": "int", "hero": "fantassin"},
	{"key": "braise_radius_mult", "label": "Rayon du Sceau de braise", "fmt": "mult", "hero": "severe"},
	{"key": "braise_detonation_mult", "label": "Dégâts de base de la détonation", "fmt": "mult", "hero": "severe"},
	{"key": "crescent_count_add", "label": "Croissants par enchaînement", "fmt": "int", "hero": "severe"},
	{"key": "anchor_time_mult", "label": "Fenêtre de retour", "fmt": "mult", "hero": "demain_9"},
	{"key": "echo_damage_mult", "label": "Dégâts des échos", "fmt": "mult", "hero": "demain_9"},
	{"key": "runner_heal_mult", "label": "Soin de Temps volé", "fmt": "mult", "hero": "demain_9"},
	{"key": "runner_dash_refund", "label": "Recharge de dash récupérée au retour", "fmt": "pct", "hero": "demain_9"},
	{"key": "ram_wave_mult", "label": "Rayon de l’onde du Bélier", "fmt": "mult", "hero": "breche"},
	{"key": "braise_interval_mult", "label": "Intervalle entre les pulsations", "fmt": "mult", "hero": "severe", "lower_is_better": true},
	{"key": "recall_cut_mult", "label": "Dégâts bonus de base du coup de rappel", "fmt": "mult", "hero": "fantassin"},
	{"key": "sword_reach_mult", "label": "sheet.sword_reach", "fmt": "mult", "hero": "fantassin"},
	{"key": "rust_marks_add", "label": "sheet.rust_marks", "fmt": "int", "hero": "fantassin"},
	{"key": "armor_power_mult", "label": "sheet.armor_power_cap", "fmt": "pct", "hero": "breche"},
	{"key": "guard_armor_add", "label": "sheet.guard_armor", "fmt": "int", "hero": "breche"},
	{"key": "shard_count_add", "label": "sheet.shards", "fmt": "int", "hero": "severe"},
	{"key": "ember_count_add", "label": "sheet.embers", "fmt": "int", "hero": "severe"},
	{"key": "couronne_echo_mult", "label": "sheet.crown_echo", "fmt": "pct", "hero": "severe"},
	{"key": "kick_cooldown_cut", "label": "sheet.kick_cooldown", "fmt": "s", "hero": "demain_9"},
	# Augments revus le 2026-11-13 (design/audits/augments-2026-11-13/revue.md)
	{"key": "recall_rust_marks", "label": "sheet.recall_marks", "fmt": "int", "hero": "fantassin"},
	{"key": "perfect_guard_time", "label": "sheet.perfect_guard", "fmt": "s", "hero": "breche"},
	{"key": "citadel_stock_mult", "label": "sheet.citadel_stock", "fmt": "mult", "hero": "breche"},
	{"key": "braise_pulses_add", "label": "sheet.seal_pulses", "fmt": "int", "hero": "severe"},
	{"key": "seal_contained_mult", "label": "sheet.seal_contained", "fmt": "pct", "hero": "severe"},
	{"key": "return_skill_refund", "label": "sheet.loop_refund", "fmt": "pct", "hero": "demain_9"},
]


## Texte traduit d'un libellé de ligne (ADR-0014). Une clé absente du catalogue est renvoyée telle quelle.
static func _t(msgid: String) -> String:
	return str(TranslationServer.translate(msgid))


static func stat_context(player: Node) -> Dictionary:
	var hero: Dictionary = player.get("hero")
	var skill: Dictionary = hero.get("skill", {})
	var ultimate: Dictionary = hero.get("ultimate", {})
	var dash_attack: Dictionary = player.get("_dash_attack_cfg")
	return {
		"hero_id": player.get("hero_id"),
		"move_speed_mult": [player.get("move_speed"), 0.0, "m/s"],
		"skill_cooldown_mult": [player.get("skill_cooldown"), 0.0, "s"],
		"dash_cooldown_mult": [player.get("dash_cooldown"), 0.0, "s", float(player.call("dash_cooldown_min"))],
		"pickup_radius_add": [1.0, float(player.call("get_pickup_radius")) - float(player.call("stat", "pickup_radius_add")), "m"],
		"braise_interval_mult": [skill.get("pulse_interval", 0.35), 0.0, "s"],
		"braise_radius_mult": [skill.get("radius", 2.5), 0.0, "m"],
		"braise_detonation_mult": [skill.get("detonation_damage", 26.0), 0.0, "PV"],
		"crescent_count_add": [1.0, 2.0, "int"],
		"blade_count_add": [1.0, 1.0 + float(player.call("special_count", "twin_boomerang")), "int"],
		"blade_range_mult": [player.get("skill_range"), 0.0, "m"],
		"rempart_range_mult": [player.get("attack_range"), 0.0, "m"],
		"rempart_guard_mult": [skill.get("impact_cap", 32.0), 0.0, "pts"],
		"ram_wave_mult": [dash_attack.get("radius", 0.0), 0.0, "m"],
		"seisme_radius_mult": [ultimate.get("distance", 6.0), 0.0, "m"],
		"anchor_time_mult": [skill.get("return_time", 1.35), 0.0, "s"],
		"recall_cut_mult": [skill.get("return_cut_bonus", 6.0), 0.0, "PV"],
		"sword_reach_mult": [player.get("attack_range"), 0.0, "m"],
		"rust_marks_add": [1.0, float(hero.get("passive", {}).get("max_marks", 3)), "int"],
		"armor_power_mult": [float(hero.get("passive", {}).get("armor_damage_cap", 0.0)), 0.0, "pct"],
		# Acier résonant (Brèche) : gain de dégâts actuel, affiché sous la ligne Armure ; absent pour les autres héros
		"armor_power": armor_power_context(player),
		"guard_armor_add": [float(skill.get("guard_armor_step", 0.0)), 0.0, "int"],
		"kick_cooldown_cut": [1.0, 0.0, "s"],
		"recall_rust_marks": [1.0, 1.0, "int"],
		"braise_pulses_add": [1.0, float(skill.get("pulses", 3)), "int"],
	}


## Données du passif « armure → puissance » pour la fiche et les cartes : {} si le héros n'en a pas, sinon
## {base_armor, per_point, cap}. Le gain se calcule avec `armor_power_gain`.
static func armor_power_context(player: Node) -> Dictionary:
	var hero: Dictionary = player.get("hero")
	var passive: Dictionary = hero.get("passive", {})
	if not passive.has("armor_damage_per_point"):
		return {}
	return {"base_armor": float(hero.get("stats", {}).get("armor", 0.0)),
		"per_point": float(passive["armor_damage_per_point"]), "cap": float(passive.get("armor_damage_cap", 0.0))}


## Gain de dégâts du passif « armure → puissance » pour un bloc de stats donné (0 si `power` est vide).
## Exemple : armure 72, base 32, 0,005 par point, plafond 0,4 → 0,2.
static func armor_power_gain(block: Object, power: Dictionary) -> float:
	if power.is_empty():
		return 0.0
	var scale: float = block.get_stat(&"armor_power_mult") if block.has_stat(&"armor_power_mult") else 1.0
	return HeroKit.armor_power(block.get_stat(&"armor") - float(power["base_armor"]), float(power["per_point"]),
		float(power["cap"]), scale)


static func format_stat(key: String, fmt: String, value: float, context: Dictionary) -> String:
	var measure: Array = context.get(key, [])
	if measure.is_empty():
		return format_value(fmt, value)
	var total := value * float(measure[0]) + float(measure[1])
	if measure.size() > 3:  # plancher absolu (ex. recharge du dash : durée du dash + 0,25 s)
		total = maxf(total, float(measure[3]))
	return format_value(str(measure[2]), total)


static func rarity_rank(rarity: String) -> int:
	var i := RARITY_ORDER.find(rarity)
	return i if i >= 0 else RARITY_ORDER.size()


## Regroupe les objets ramassés par id et trie : rareté décroissante, puis nombre d'exemplaires, puis nom.
## Renvoie [{id, name, rarity, count, description}].
static func group_items(picked: Array) -> Array:
	var by_id := {}
	for item: Dictionary in picked:
		var id := str(item.get("id", ""))
		if not by_id.has(id):
			by_id[id] = {"id": id, "name": str(item.get("name", id)), "rarity": str(item.get("rarity", "commun")),
				"count": 0, "description": str(item.get("description", ""))}
		by_id[id]["count"] += 1
	var out: Array = by_id.values()
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		var ra := rarity_rank(a["rarity"])
		var rb := rarity_rank(b["rarity"])
		if ra != rb:
			return ra < rb
		if a["count"] != b["count"]:
			return a["count"] > b["count"]
		return str(a["name"]) < str(b["name"]))
	return out


## Découpe la liste de `group_items` en sections par rareté, dans l'ordre d'affichage (GDD HUD R4) :
## [{rarity, count (exemplaires au total), items}]. Les raretés sans objet n'ont pas de section.
static func rarity_sections(grouped: Array) -> Array:
	var out: Array = []
	for it: Dictionary in grouped:
		if out.is_empty() or out[-1]["rarity"] != it["rarity"]:
			out.append({"rarity": it["rarity"], "count": 0, "items": []})
		out[-1]["items"].append(it)
		out[-1]["count"] += int(it["count"])
	return out


## Ligne « Graine : BS-… » du tableau de bord (GDD HUD R4) : le code partageable de la partie en cours.
static func seed_line(master_seed: int) -> String:
	return _t("Graine : %s") % SeedCode.encode(master_seed)


## Ligne d'un mutateur (bandeau, fiche Tab) : `fmt` attend le nom puis la description (« Mutateur : %s — %s »).
static func mutator_line(fmt: String, line: Dictionary) -> String:
	return fmt % [str(line.get("label", "")), str(line.get("desc", ""))]


static func format_value(fmt: String, value: float) -> String:
	match fmt:
		"mult": return "×" + Loc.decimal("%.2f" % value)
		"pct": return Loc.decimal(String.num(value * 100.0, 2)) + Loc.percent_sign()
		"int": return "%d" % roundi(value)
		"s", "m", "m/s", "PV", "pts": return Loc.decimal("%.2f" % value) + " " + fmt
		"armor":
			var red := minf(value / (value + 100.0), 0.6) if value > 0.0 else 0.0
			return _t("%d  (−%.0f %% dégâts physiques)") % [roundi(value), red * 100.0]
	return "%.1f" % value


## Nom lisible d'une source de modificateur.
static func source_label(source: String, item_names: Dictionary = {}) -> String:
	if source.begins_with("item:"):
		var id := source.substr(5)
		return str(item_names.get(id, id))
	if source.begins_with("mutator:"):
		return str(item_names.get(source, source.substr(8)))
	if source.begins_with("level:"):
		return _t("Niveau %s") % source.substr(6)
	match source:
		"kit:blindage_reactif": return _t("sheet.source_guard_armor")
		"forge:arme": return _t("Forge")
		"streak": return _t("Série d'éliminations")
		"wave", "growth": return _t("Croissance")
		"hero", "base": return _t("Héros")
	return source


## Détail d'une stat : [{source, layer, value}] agrégé par source+couche, trié par |valeur| décroissante, puis la
## ligne « rendements décroissants » (négative, couche add) si la stat en subit (GDD Multijoueur PVE F12).
static func breakdown_lines(breakdown: Dictionary, item_names: Dictionary = {}) -> Array:
	var agg := {}
	for m: Dictionary in breakdown.get("modifiers", []):
		var label := source_label(str(m.get("source", "")), item_names)
		var key := "%s|%s" % [label, m.get("layer", "")]
		if not agg.has(key):
			agg[key] = {"source": label, "layer": str(m.get("layer", "")),
				"value": 1.0 if m["layer"] == "mult" else 0.0}
		if m["layer"] == "mult":
			agg[key]["value"] *= float(m["value"])
		else:
			agg[key]["value"] += float(m["value"])
	var out: Array = agg.values()
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return absf(a["value"]) > absf(b["value"]))
	# Rendements décroissants (F12) : dernière ligne, négative, pour que le détail explique la valeur réelle
	var soft := float(breakdown.get("soft_cap_delta", 0.0))
	if soft < -0.00001:
		out.append({"source": _t(SOFT_CAP_LABEL), "layer": "add", "value": soft})
	return out


static func format_modifier(layer: String, value: float, fmt: String) -> String:
	var sign := "+" if value >= 0.0 else "−"
	var v := absf(value)
	if layer == "mult":
		return format_value("mult", value)
	if layer == "add":
		return _t("%s%.0f %% de base") % [sign, v * 100.0]
	match fmt:
		"pct", "mult": return "%s%.0f" % [sign, v * 100.0] + Loc.percent_sign()
		"int": return "%s%d" % [sign, roundi(v)]
		"m": return sign + format_value("m", v)
	return "%s%.1f" % [sign, v]


## Ligne de stats complète : [{key, label, fmt, text, at_cap, lines}] pour toutes les stats connues du bloc.
static func stat_rows(block: Object, item_names: Dictionary = {}, context: Dictionary = {}) -> Array:
	var out: Array = []
	for row in STAT_ROWS + AUGMENT_ROWS:
		if row.has("hero") and row["hero"] != context.get("hero_id", ""):
			continue
		var key: StringName = StringName(row["key"])
		if not block.has_stat(key):
			continue
		var bd: Dictionary = block.get_breakdown(key)
		out.append({"key": row["key"], "label": _t(str(row["label"])), "fmt": row["fmt"],
			"text": format_stat(row["key"], row["fmt"], float(bd["value"]), context), "at_cap": bool(bd["at_cap"]),
			"lines": breakdown_lines(bd, item_names)})
		var power: Dictionary = context.get("armor_power", {})
		if row["key"] == "armor" and not power.is_empty():
			var gain := armor_power_gain(block, power)
			var scale: float = block.get_stat(&"armor_power_mult") if block.has_stat(&"armor_power_mult") else 1.0
			out.append({"key": "armor_power", "label": _t(ARMOR_POWER_LABEL), "fmt": "pct",
				"text": "+" + format_value("pct", gain), "at_cap": gain >= float(power["cap"]) * scale - 0.0001, "lines": []})
	return out


# --- Flèche de danger ---------------------------------------------------------------

static func is_offscreen(p: Vector2, size: Vector2, behind: bool) -> bool:
	return behind or p.x < 0.0 or p.y < 0.0 or p.x > size.x or p.y > size.y


## Point du bord de l'écran (avec marge) dans la direction de la cible, et angle de la flèche.
## `target` est la position écran de la cible ; si elle est derrière la caméra, la direction est inversée.
static func edge_arrow(target: Vector2, size: Vector2, margin: float, behind: bool) -> Dictionary:
	var c := size * 0.5
	var dir := target - c
	if behind:
		dir = -dir
		if dir.length() < 1.0:
			dir = Vector2(0, 1)  # pile derrière : flèche vers le bas
	if dir.length() < 0.001:
		dir = Vector2.DOWN
	var half := c - Vector2(margin, margin)
	var sx := INF if absf(dir.x) < 0.0001 else half.x / absf(dir.x)
	var sy := INF if absf(dir.y) < 0.0001 else half.y / absf(dir.y)
	var s := minf(sx, sy)
	return {"pos": c + dir * s, "angle": dir.angle()}


## Opacité selon la distance : pleine à `near`, nulle à `far`.
static func danger_alpha(distance: float, near: float, far: float) -> float:
	return clampf(inverse_lerp(far, near, distance), 0.0, 1.0)


## Texte de l'indicateur de série : "" si aucune.
static func streak_text(streak: int, bonus: float) -> String:
	if streak <= 0:
		return ""
	return _t("Série ×%d   +%.0f %% dégâts") % [streak, bonus * 100.0]


# --- Aperçu d'un objet (écran d'amélioration) ---------------------------------------

## Stats qui changeraient si `item` était pris : [{label, before, after, better}] (texte formaté).
## `apply_item` : Callable(block, item) — injecté pour ne pas dépendre du catalogue ici.
static func item_preview(block: Object, item: Dictionary, apply_item: Callable, context: Dictionary = {}) -> Array:
	var copy: Object = block.duplicate_block()
	apply_item.call(copy, item)
	var affected := {}
	for item_key: String in item.get("stats", {}):
		var target := StatCatalog.item_target(item_key)
		if not target.is_empty():
			affected[target["stat"]] = true
	var out: Array = []
	for row in STAT_ROWS + AUGMENT_ROWS:
		var key: StringName = StringName(row["key"])
		if not block.has_stat(key):
			continue
		var before: float = block.get_stat(key)
		var after: float = copy.get_stat(key)
		var unchanged := is_equal_approx(before, after)
		if unchanged and not affected.has(str(key)):
			continue
		var lower_is_better: bool = row.get("lower_is_better", str(row["key"]).ends_with("cooldown_mult"))
		var better: bool = after < before if lower_is_better else after > before
		out.append({"label": _t(str(row["label"])), "before": format_stat(str(key), row["fmt"], before, context),
			"after": format_stat(str(key), row["fmt"], after, context), "better": better, "unchanged": unchanged})
	# Passif « armure → puissance » : une carte qui change l'armure (ou le passif) montre aussi le gain de dégâts
	var power: Dictionary = context.get("armor_power", {})
	if not power.is_empty():
		var gain_before := armor_power_gain(block, power)
		var gain_after := armor_power_gain(copy, power)
		var same := is_equal_approx(gain_before, gain_after)
		# Toujours montrée pour une carte d'armure ou de passif : « inchangé » dit que la carte n'apporte rien pour l'instant
		if not same or affected.has("armor") or affected.has("armor_power_mult"):
			out.append({"label": _t(ARMOR_POWER_LABEL), "before": "+" + format_value("pct", gain_before),
				"after": "+" + format_value("pct", gain_after), "better": gain_after > gain_before, "unchanged": same})
	return out


## Le clic/validation est-il autorisé ? (délai anti-clic accidentel, temps réel en ms)
static func input_unlocked(now_ms: int, opened_ms: int, delay_s: float = 0.3) -> bool:
	return now_ms - opened_ms >= int(delay_s * 1000.0)


## Verrou anti-clic de l'écran d'amélioration : les cartes restent verrouillées au moins `min_s` après l'ouverture,
## PUIS jusqu'à ce que le joueur ait arrêté de cliquer pendant `quiet_s` ; jamais plus de `max_s` au total.
## (Un joueur qui mitraille le clic d'attaque ne choisit donc pas une carte par accident.)
static func offer_unlocked(now_ms: int, opened_ms: int, last_press_ms: int, min_s: float, quiet_s: float, max_s: float) -> bool:
	var elapsed := now_ms - opened_ms
	if elapsed < int(min_s * 1000.0):
		return false
	if elapsed >= int(max_s * 1000.0):
		return true
	return now_ms - last_press_ms >= int(quiet_s * 1000.0)
