extends RefCounted
## File des annonces du HUD (audit complet du 2026-12-04, point 41 : les annonces s'écrasaient au centre de l'écran).
## Modèle pur, sans nœud : au plus `max_visible` annonces à l'écran, empilées en bande haute sans chevauchement, les
## autres attendent dans une file bornée à `max_pending`. Ordre : priorité décroissante (boss > vague > ramassage),
## puis ordre d'arrivée. Une annonce plus prioritaire chasse la moins prioritaire affichée quand la bande est pleine ;
## quand la file d'attente est pleine, la moins prioritaire (la plus ancienne à égalité) est abandonnée.
## Réglages : `hud.json > announce`.
##
##   var q := AnnounceQueue.new(cfg)
##   q.push("wave", "VAGUE 3", "", 2, 2.0, 70.0)
##   q.tick(delta)
##   for e in q.visible: e["y"]   # haut de la ligne, en pixels de la référence 1080p

## Annonces affichées, triées (priorité décroissante, puis arrivée) ; chaque entrée porte `y` après `layout`.
var visible: Array[Dictionary] = []
## Annonces en attente, même tri.
var pending: Array[Dictionary] = []
var max_visible := 3
var max_pending := 3
## Écart vertical entre deux lignes (px).
var gap_px := 8.0
var _serial := 0


func _init(cfg: Dictionary = {}) -> void:
	max_visible = maxi(int(cfg.get("max_visible", 3)), 1)
	max_pending = maxi(int(cfg.get("max_pending", 3)), 0)
	gap_px = float(cfg.get("gap_px", 8.0))


## Ajoute une annonce. `seconds` < 0 = persistante (jusqu'à `clear`). `height` : hauteur de sa ligne (px). Renvoie
## l'entrée créée, ou {} si elle est abandonnée (file pleine de plus prioritaires).
func push(kind: String, title: String, sub: String, priority: int, seconds: float, height: float,
		extra: Dictionary = {}) -> Dictionary:
	_serial += 1
	var e := {"kind": kind, "title": title, "sub": sub, "priority": priority, "seconds": seconds,
		"left": seconds, "age": 0.0, "height": height, "serial": _serial, "y": 0.0}
	e.merge(extra)
	if visible.size() < max_visible:
		_insert(visible, e)
		return e
	var lowest: Dictionary = visible[visible.size() - 1]
	if priority > int(lowest["priority"]):
		# Plus prioritaire que la dernière ligne : elle cède sa place (abandonnée, elle a déjà été vue)
		visible.remove_at(visible.size() - 1)
		_insert(visible, e)
		return e
	_insert(pending, e)
	if pending.size() > max_pending:
		var dropped: Dictionary = pending.pop_back()
		if dropped == e:
			return {}
	return e


## Fait avancer le temps : les annonces échues sortent, les premières en attente prennent leur place.
func tick(delta: float) -> void:
	for e: Dictionary in visible:
		e["age"] = float(e["age"]) + delta
		if float(e["seconds"]) >= 0.0:
			e["left"] = float(e["left"]) - delta
	visible = visible.filter(func(e: Dictionary) -> bool: return float(e["seconds"]) < 0.0 or float(e["left"]) > 0.0)
	while visible.size() < max_visible and not pending.is_empty():
		_insert(visible, pending.pop_front())


## Calcule `y` de chaque ligne affichée à partir de `top` (px) : lignes empilées, `gap_px` entre deux.
func layout(top: float) -> void:
	var y := top
	for e: Dictionary in visible:
		e["y"] = y
		y += float(e["height"]) + gap_px


## Retire une annonce d'un genre (ex. « boss_card » quand le boss meurt).
func remove_kind(kind: String) -> void:
	visible = visible.filter(func(e: Dictionary) -> bool: return e["kind"] != kind)
	pending = pending.filter(func(e: Dictionary) -> bool: return e["kind"] != kind)
	tick(0.0)


## Vide tout (fin de partie : l'écran de fin prend la place).
func clear() -> void:
	visible.clear()
	pending.clear()


## Opacité d'une ligne : fondu de sortie sur les `fade_s` dernières secondes.
static func alpha_of(e: Dictionary, fade_s: float) -> float:
	if float(e["seconds"]) < 0.0 or fade_s <= 0.0:
		return 1.0
	return clampf(float(e["left"]) / fade_s, 0.0, 1.0)


static func _insert(list: Array[Dictionary], e: Dictionary) -> void:
	var i := 0
	while i < list.size() and _before(list[i], e):
		i += 1
	list.insert(i, e)


static func _before(a: Dictionary, b: Dictionary) -> bool:
	if int(a["priority"]) != int(b["priority"]):
		return int(a["priority"]) > int(b["priority"])
	return int(a["serial"]) < int(b["serial"])
