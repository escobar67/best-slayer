extends RefCounted
## Objets et transformations du héros (GDD Objets & raretés R14, R15) : prise d'un objet (stats, effet spécial,
## éclat, texte et son), transformations de build atteintes, leur copie sur une réplique réseau (E13d), et onde du
## Bastion.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 2) : l'état
## (`inventory`, `specials`, `picked_items`, `transformations`, `_transfo_aura`…) reste sur le héros, lu et écrit
## ici par `_h`. Le héros garde des relais (`add_item`, `apply_replica_transformation`, `_try_bulwark_pulse`).
##
## Exemple (fait par MatchServer par le héros) :
##   var items := HeroItems.new(hero)
##   items.add(item)   # stats, effet, éclat, puis transformations atteintes

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Fx := preload("res://src/core/fx.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")
const ItemPickupFx := preload("res://src/vfx/item_pickup_fx.gd")
const TransformationAura := preload("res://src/vfx/transformation_aura.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Objet pris : stats, effet spécial, éclat, texte et son (sauf pendant une reprise), puis transformations.
func add(item: Dictionary) -> void:
	_h.picked_items.append(item.duplicate(true))
	var id := str(item.get("id", ""))
	_h.inventory[id] = int(_h.inventory.get(id, 0)) + 1
	StatCatalog.apply_item(_h.stat_block, item)
	_h.sync_crescents()
	var special := str(item.get("special", ""))
	if special != "":
		_h.specials[special] = _h.special_count(special) + 1
	if not _h._replaying_items:
		_h._flash(Color(str(ItemDB.rarity_info(str(item.get("rarity", "commun"))).get("color", "#66e6ff"))))
		if _h.is_inside_tree() and _h.get_parent() != null:
			var now := Time.get_ticks_msec()
			var text_ms := int(float((ItemDB.data().get("pickup_fx", {}) as Dictionary).get("text_seconds", 1.6)) * 1000.0)
			_h._pickup_text_ms = _h._pickup_text_ms.filter(func(t: int) -> bool: return now - t < text_ms)
			ItemPickupFx.play(_h.get_parent(), _h, item, ItemDB.data(), _h._pickup_text_ms.size())
			_h._pickup_text_ms.append(now)
			if is_local_hero():
				var fx := ItemPickupFx.rarity_fx(ItemDB.data(), str(item.get("rarity", "commun")))
				Audio.play(str(fx.get("sound", "item_gain")))
	_h.item_added.emit(item)
	check_transformations()


## Vrai si ce héros est celui du joueur local (sons d'interface, secousses) ; vrai hors partie (tests).
func is_local_hero() -> bool:
	var local: Variant = Feedback.local_hero() if Feedback.has_method("local_hero") else null
	return local == null or local == _h


## R14, R15 : applique les transformations nouvellement atteintes (stats sous `transfo:<id>`, +1 à l'effet),
## une seule fois par partie, puis aura, éclat, son et signal (sans éclat ni son pendant une reprise).
func check_transformations() -> void:
	for t: Dictionary in Transformations.newly_reached(_h.picked_items, _h.hero_id, ItemDB.data(), _h.transformations):
		var id := str(t.get("id", ""))
		_h.transformations.append(id)
		StatCatalog.apply_item(_h.stat_block, t, {}, Transformations.source(t))
		var special := str(t.get("special", ""))
		if special != "":
			_h.specials[special] = _h.special_count(special) + 1
		var scale_mult := float(t.get("scale", 1.0))
		if scale_mult != 1.0 and _h.body != null:
			_h.body.scale *= scale_mult
		var color := Color(str(t.get("color", "#ffffff")))
		if _h._transfo_aura == null:
			_h._transfo_aura = TransformationAura.new()
			_h._transfo_aura.name = "AuraTransformations"
			_h.add_child(_h._transfo_aura)
		_h._transfo_aura.call("add_transformation", color)
		if not _h._replaying_items:
			_h._flash(color)
			if _h.is_inside_tree() and _h.get_parent() != null:
				ItemPickupFx.transformation(_h.get_parent(), _h, t)
			if is_local_hero():
				Audio.play("transformation", _h.global_position)
				_h.add_shake(0.5)
		_h.transformation_gained.emit(t)
	_h.sync_crescents()


## Réplique (E13d) : transformation `id` gagnée chez l'hôte. Seulement ce qui se voit (taille, aura, éclat, bannière
## du HUD) : les stats et effets restent ceux de l'hôte.
func apply_replica_transformation(id: String) -> void:
	if not _h.replica or _h.transformations.has(id):
		return
	var catalog := ItemDB.data()
	var found := Transformations.awakening_def(catalog, _h.hero_id)
	if str(found.get("id", "")) != id:
		found = {}
		for family: String in (Transformations.config(catalog).get("families", {}) as Dictionary):
			var def := Transformations.family_def(catalog, family)
			if str(def.get("id", "")) == id:
				found = def
				break
	if found.is_empty():
		return
	_h.transformations.append(id)
	var scale_mult := float(found.get("scale", 1.0))
	if scale_mult != 1.0 and _h.body != null:
		_h.body.scale *= scale_mult
	var color := Color(str(found.get("color", "#ffffff")))
	if _h._transfo_aura == null:
		_h._transfo_aura = TransformationAura.new()
		_h._transfo_aura.name = "AuraTransformations"
		_h.add_child(_h._transfo_aura)
	_h._transfo_aura.call("add_transformation", color)
	_h._flash(color)
	if _h.is_inside_tree() and _h.get_parent() != null:
		ItemPickupFx.transformation(_h.get_parent(), _h, found)
	_h.transformation_gained.emit(found)


## Bastion (`bulwark_pulse`) : un coup reçu libère une onde de choc autour du héros (dégâts de base + part de
## l'armure), au plus une fois par `cooldown` secondes de simulation.
func try_bulwark_pulse() -> void:
	var stacks: int = _h.special_count("bulwark_pulse")
	if stacks <= 0 or _h._sim_tick < _h._bulwark_ready_tick or not _h.is_inside_tree():
		return
	var cooldown := ItemDB.special_param("bulwark_pulse", "cooldown", 1.5)
	_h._bulwark_ready_tick = _h._sim_tick + roundi(cooldown * Engine.physics_ticks_per_second)
	var damage: float = (ItemDB.special_param("bulwark_pulse", "damage", 18.0)
		+ _h.stat("armor") * ItemDB.special_param("bulwark_pulse", "armor_ratio", 0.25)) * stacks
	var radius := ItemDB.special_param("bulwark_pulse", "radius", 3.2)
	_h._damage_area(_h.global_position, radius, damage, ItemDB.special_param("bulwark_pulse", "knockback", 10.0), "bulwark_pulse")
	Fx.ground_hit(_h.get_parent(), _h.global_position, radius, Color(0.73, 0.78, 0.85), 0.32)
	Audio.play("bulwark_pulse", _h.global_position)
