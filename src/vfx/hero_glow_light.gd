extends RefCounted
## Petite lumière de repos des pièces lumineuses d'un héros (fil « Éclairer et ombrer les héros comme dans l'arène »,
## 2026-12-10) : la lame turquoise du Fantassin, les gemmes des remparts de Brèche. Demande de Juan David : « sa lumière
## pourrait se refléter très légèrement sur lui, et faire un tout petit peu de lumière au sol ; pas un lampadaire ».
## Une OmniLight3D faible et courte, sans ombre, posée au centre de la pièce (elle suit l'os qui la porte), éclaire le
## héros et le sol tout près ; elle ne change jamais pendant les coups (la lumière des attaques reste celle de
## l'impact, de la traîne et des zones : `hero_light.gd`). Présentation locale seulement (ADR-0005).
## Réglages : `heroes/<id>.json > look > glow_lights`, une entrée par pièce :
##   {"node": "Epee*", "color": "#40F2D9", "energy": 0.35, "range": 1.6, "attenuation": 1.4, "specular": 0.1,
##    "offset": [0, 0, 0], "fog": 0.0}
## `node` : motif de nom (find_children) des MeshInstance3D porteurs, une lumière par maillage trouvé ; `offset` en
## mètres, repère du maillage, ajouté au centre de sa boîte englobante.
##   var lights := HeroGlowLight.install(model, hero.get("look", {}))

## Nom donné à chaque lumière posée (tests, diagnostic).
const LIGHT_NAME := "LueurPiece"


## Entrées valides de `look > glow_lights` : un nœud, une énergie positive, une couleur lisible. Pure.
##   entries({"glow_lights": [{"node": "Epee*", "energy": 0.3, "color": "#40F2D9"}, {"node": ""}]}).size() == 1
static func entries(look: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var raw: Variant = look.get("glow_lights", [])
	if not (raw is Array):
		return out
	for e: Variant in raw:
		if not (e is Dictionary):
			continue
		var d := e as Dictionary
		if str(d.get("node", "")).is_empty() or float(d.get("energy", 0.0)) <= 0.0:
			continue
		if not Color.html_is_valid(str(d.get("color", ""))):
			continue
		out.append(d)
	return out


## Lumière réglée d'après une entrée (sans parent ni position). Pure à part l'allocation du nœud.
static func make_light(e: Dictionary) -> OmniLight3D:
	var light := OmniLight3D.new()
	light.name = LIGHT_NAME
	light.light_color = Color.html(str(e["color"]))
	light.light_energy = float(e["energy"])
	light.omni_range = float(e.get("range", 1.6))
	light.omni_attenuation = float(e.get("attenuation", 1.4))
	light.light_specular = float(e.get("specular", 0.1))
	light.shadow_enabled = false
	# Pas de halo dans le brouillard volumétrique : une lueur, pas un projecteur
	light.light_volumetric_fog_energy = float(e.get("fog", 0.0))
	return light


## Pose les lumières de `look > glow_lights` sous les maillages de `model` qu'elles désignent. Renvoie les lumières
## posées (vide si rien n'est réglé ou si aucun maillage ne correspond).
static func install(model: Node3D, look: Dictionary) -> Array[OmniLight3D]:
	var out: Array[OmniLight3D] = []
	if model == null:
		return out
	for e in entries(look):
		var o: Array = e.get("offset", [0.0, 0.0, 0.0])
		var offset := Vector3(float(o[0]), float(o[1]), float(o[2])) if o.size() == 3 else Vector3.ZERO
		for n in model.find_children(str(e["node"]), "MeshInstance3D", true, false):
			var mi := n as MeshInstance3D
			if mi.mesh == null or mi.get_node_or_null(LIGHT_NAME) != null:
				continue
			var light := make_light(e)
			light.position = mi.mesh.get_aabb().get_center() + offset
			mi.add_child(light)
			out.append(light)
	return out
