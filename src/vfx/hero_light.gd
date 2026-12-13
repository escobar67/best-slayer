extends RefCounted
## Règles de la lumière des attaques des héros (fil « Corriger la lumière des attaques », 2026-12-08).
## Règle de Juan David : la lumière vient de ce qui se passe à l'écran (impact, zone, trajectoire), jamais du héros ni
## de son arme. Réglages `feedback.json > hero_light`. Nuance (Juan David, 2026-12-10) : au repos, la lame du Fantassin et
## les gemmes de Brèche portent une très faible lueur, fixe, sur le héros et le sol tout près (`hero_glow_light.gd`) ;
## elle ne monte jamais pendant les coups. Présentation locale seulement (ADR-0005) : rien ici ne touche
## aux dégâts ni à la simulation.
##   var e := HeroLight.weapon_emission(HeroLight.cfg(), 3.0, 4.8)   # éclat de l'épée au pic d'un coup

const GameData := preload("res://src/core/game_data.gd")

## Lumières portées par les éclats de feu de Sévère allumées en ce moment (plafond `bolt_light > max`).
static var _bolt_lights := 0


## Réglages `feedback.json > hero_light` ; vide si les données ne sont pas chargées (ancien comportement).
static func cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	var hl: Variant = GameData.get_domain("feedback").get("hero_light", {})
	return hl if hl is Dictionary else {}


## Émission de l'arme au pic d'un coup : seule une part (`weapon_emission_mix`) de la montée au-dessus du repos est
## gardée (1 = ancienne flambée, 0 = l'arme reste à son éclat de repos). Pure.
##   weapon_emission({"weapon_emission_mix": 0.15}, 3.0, 5.0) == 3.3
static func weapon_emission(c: Dictionary, rest: float, strength: float) -> float:
	return lerpf(rest, maxf(strength, rest), clampf(float(c.get("weapon_emission_mix", 1.0)), 0.0, 1.0))


## Pic de l'aura de l'arme (multiplicateur de son repos) : seule une part (`weapon_aura_mix`) de la montée au-dessus
## de 1 est gardée. Pure.
##   aura_peak({"weapon_aura_mix": 0.25}, 3.0) == 1.5
static func aura_peak(c: Dictionary, peak: float) -> float:
	return 1.0 + maxf(peak - 1.0, 0.0) * clampf(float(c.get("weapon_aura_mix", 1.0)), 0.0, 1.0)


## Petite lumière portée par un éclat de feu en vol (`bolt_light`) : elle suit la trajectoire et s'éteint avec
## l'éclat. Renvoie null si l'énergie est nulle ou si le plafond d'éclats éclairés est atteint.
static func attach_bolt_light(bolt: Node3D, color: Color) -> OmniLight3D:
	var b: Dictionary = cfg().get("bolt_light", {})
	var energy := float(b.get("energy", 0.0))
	if bolt == null or energy <= 0.0 or _bolt_lights >= int(b.get("max", 4)):
		return null
	var light := OmniLight3D.new()
	light.name = "LumiereEclat"
	light.light_color = color
	light.light_energy = energy
	light.omni_range = float(b.get("range", 2.6))
	light.shadow_enabled = false
	bolt.add_child(light)
	_bolt_lights += 1
	light.tree_exiting.connect(func() -> void: _bolt_lights = maxi(_bolt_lights - 1, 0), CONNECT_ONE_SHOT)
	return light


## Nombre de lumières d'éclats allumées (tests et diagnostic).
static func bolt_lights_alive() -> int:
	return _bolt_lights
