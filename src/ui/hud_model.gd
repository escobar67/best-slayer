extends RefCounted
## Logique pure du HUD (GDD HUD & hub) : tri des objets par rareté, lignes de stats avec détail par source,
## flèche de danger hors écran. Sans nœud : testable.

const RARITY_ORDER := ["unique", "legendaire", "epique", "super_rare", "rare", "commun"]

## key, libellé, format : "mult" (×1,23), "pct" (12 %), "int", "num", "armor" (points + % de réduction)
const STAT_ROWS: Array[Dictionary] = [
	{"key": "max_health", "label": "PV max", "fmt": "int"},
	{"key": "damage_mult", "label": "Dégâts", "fmt": "mult"},
	{"key": "attack_speed_mult", "label": "Vitesse d'attaque", "fmt": "mult"},
	{"key": "move_speed_mult", "label": "Vitesse de déplacement", "fmt": "mult"},
	{"key": "crit_chance", "label": "Chance de critique", "fmt": "pct"},
	{"key": "crit_damage", "label": "Dégâts critiques", "fmt": "mult"},
	{"key": "armor", "label": "Armure", "fmt": "armor"},
	{"key": "skill_damage_mult", "label": "Dégâts de la lame", "fmt": "mult"},
	{"key": "skill_cooldown_mult", "label": "Recharge de la lame", "fmt": "mult"},
	{"key": "dash_cooldown_mult", "label": "Recharge du dash", "fmt": "mult"},
	{"key": "luck", "label": "Chance", "fmt": "num"},
	{"key": "knockback_resist", "label": "Résistance au recul", "fmt": "pct"},
	{"key": "resist_feu", "label": "Résistance feu", "fmt": "pct"},
	{"key": "resist_foudre", "label": "Résistance foudre", "fmt": "pct"},
	{"key": "resist_faille", "label": "Résistance faille", "fmt": "pct"},
]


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


static func format_value(fmt: String, value: float) -> String:
	match fmt:
		"mult": return "×%.2f" % value
		"pct": return "%.0f %%" % (value * 100.0)
		"int": return "%d" % roundi(value)
		"armor":
			var red := minf(value / (value + 100.0), 0.6) if value > 0.0 else 0.0
			return "%d  (−%.0f %% dégâts physiques)" % [roundi(value), red * 100.0]
	return "%.1f" % value


## Nom lisible d'une source de modificateur.
static func source_label(source: String, item_names: Dictionary = {}) -> String:
	if source.begins_with("item:"):
		var id := source.substr(5)
		return str(item_names.get(id, id))
	if source.begins_with("level:"):
		return "Niveau %s" % source.substr(6)
	match source:
		"streak": return "Série de kills"
		"wave", "growth": return "Croissance"
		"hero", "base": return "Héros"
	return source


## Détail d'une stat : [{source, layer, value}] agrégé par source+couche, trié par |valeur| décroissante.
static func breakdown_lines(breakdown: Dictionary, item_names: Dictionary = {}) -> Array:
	var agg := {}
	for m: Dictionary in breakdown.get("modifiers", []):
		var label := source_label(str(m.get("source", "")), item_names)
		var key := "%s|%s" % [label, m.get("layer", "")]
		if not agg.has(key):
			agg[key] = {"source": label, "layer": str(m.get("layer", "")), "value": 0.0}
		agg[key]["value"] += float(m.get("value", 0.0))
	var out: Array = agg.values()
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return absf(a["value"]) > absf(b["value"]))
	return out


static func format_modifier(layer: String, value: float, fmt: String) -> String:
	var sign := "+" if value >= 0.0 else "−"
	var v := absf(value)
	if layer == "mult":
		return "×%.2f" % value   # couche mult : la valeur est le facteur
	match fmt:
		"pct", "mult": return "%s%.0f %%" % [sign, v * 100.0]
		"int": return "%s%d" % [sign, roundi(v)]
	return "%s%.1f" % [sign, v]


## Ligne de stats complète : [{key, label, fmt, text, at_cap, lines}] pour toutes les stats connues du bloc.
static func stat_rows(block: Object, item_names: Dictionary = {}) -> Array:
	var out: Array = []
	for row in STAT_ROWS:
		var key: StringName = StringName(row["key"])
		if not block.has_stat(key):
			continue
		var bd: Dictionary = block.get_breakdown(key)
		out.append({"key": row["key"], "label": row["label"], "fmt": row["fmt"],
			"text": format_value(row["fmt"], float(bd["value"])), "at_cap": bool(bd["at_cap"]),
			"lines": breakdown_lines(bd, item_names)})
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
	return "Série ×%d   +%.0f %% dégâts" % [streak, bonus * 100.0]


# --- Aperçu d'un objet (écran d'amélioration) ---------------------------------------

## Stats qui changeraient si `item` était pris : [{label, before, after, better}] (texte formaté).
## `apply_item` : Callable(block, item) — injecté pour ne pas dépendre du catalogue ici.
static func item_preview(block: Object, item: Dictionary, apply_item: Callable) -> Array:
	var copy: Object = block.duplicate_block()
	apply_item.call(copy, item)
	var out: Array = []
	for row in STAT_ROWS:
		var key: StringName = StringName(row["key"])
		if not block.has_stat(key):
			continue
		var before: float = block.get_stat(key)
		var after: float = copy.get_stat(key)
		if is_equal_approx(before, after):
			continue
		var is_cd: bool = str(row["key"]).ends_with("cooldown_mult")
		var better: bool = after < before if is_cd else after > before
		out.append({"label": row["label"], "before": format_value(row["fmt"], before),
			"after": format_value(row["fmt"], after), "better": better})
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
