extends RefCounted
## Aura d'énergie d'une arme (épée du Fantassin, remparts de Brèche, croissants de Sévère) : une coque additive
## posée en enfant du maillage, qui le suit partout (y compris ses copies lancées). Présentation seulement.
##
## Exemple :
##   var aura := WeaponAura.attach(sword, WeaponAura.BLADE)
##   WeaponAura.pulse(self, aura, 2.4, 0.3)   # flambée brève sur un coup

const SHADER := preload("res://assets/shaders/weapon_aura.gdshader")

## Lame du Fantassin : liseré d'énergie collé au tranchant et reflet qui court vers la pointe (la lame brille,
## sans halo autour). Sur la lame seule, pas la garde ni la poignée.
const BLADE := {
	"color": Color(0.16, 0.62, 1.0), "core": Color(0.86, 0.98, 1.0), "width": 0.012, "intensity": 0.8,
	"speed": 2.2, "density": 9.0, "flow": Vector3.UP, "mask": Vector2(0.14, 0.34), "swell": 0.2,
	"glint": 1.6, "glint_range": Vector2(0.32, 1.17), "glint_speed": 0.55, "glint_width": 0.07,
}
## Remparts de Brèche : fin liseré violet lent, collé à la pierre au repos. Ancien réglage (largeur 0,03, intensité
## 0,8, coque gonflée) : sur ces grandes pièces courbes vues de biais, la coque additive couvrait toute la surface et
## rendait les remparts blanc-lavande, comme lumineux (retour de Juan David, 2026-12-10). Les coups font toujours
## monter l'aura (`pulse_sword`).
const RAMPART := {
	"color": Color(0.58, 0.26, 1.0), "core": Color(0.93, 0.80, 1.0), "width": 0.012, "intensity": 0.3,
	"speed": 0.7, "density": 4.5, "flow": Vector3.UP, "world": true, "swell": 0.3,
}
## Éclats d'obsidienne de Sévère : lueur de braise collée à la pierre (pas de halo), reflet qui file vers la pointe.
const OBSIDIAN := {
	"color": Color(1.0, 0.42, 0.12), "core": Color(1.0, 0.86, 0.55), "width": 0.012, "intensity": 1.15,
	"speed": 1.4, "density": 14.0, "flow": Vector3.FORWARD, "swell": 0.35,
	"glint": 1.8, "glint_range": Vector2(-0.28, 0.28), "glint_speed": 0.85, "glint_width": 0.06,
}


## Ajoute l'aura à `weapon` et renvoie son matériau (partagé par les copies du nœud).
static func attach(weapon: MeshInstance3D, config: Dictionary) -> ShaderMaterial:
	var material := ShaderMaterial.new()
	material.shader = SHADER
	material.set_shader_parameter("color", config["color"])
	material.set_shader_parameter("core", config["core"])
	material.set_shader_parameter("width", config["width"])
	material.set_shader_parameter("intensity", config["intensity"])
	material.set_shader_parameter("speed", config["speed"])
	material.set_shader_parameter("density", config["density"])
	material.set_shader_parameter("flow", config["flow"])
	material.set_shader_parameter("world_flow", config.get("world", false))
	if config.has("mask"):
		material.set_shader_parameter("mask_from", (config["mask"] as Vector2).x)
		material.set_shader_parameter("mask_to", (config["mask"] as Vector2).y)
	material.set_shader_parameter("swell", float(config.get("swell", 1.0)))
	if config.has("glint"):
		material.set_shader_parameter("glint", float(config["glint"]))
		material.set_shader_parameter("glint_from", (config["glint_range"] as Vector2).x)
		material.set_shader_parameter("glint_to", (config["glint_range"] as Vector2).y)
		material.set_shader_parameter("glint_speed", float(config.get("glint_speed", 0.6)))
		material.set_shader_parameter("glint_width", float(config.get("glint_width", 0.08)))
	material.set_meta("rest", float(config["intensity"]))
	var shell := MeshInstance3D.new()
	shell.name = "Aura"
	shell.mesh = weapon.mesh
	shell.material_override = material
	shell.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	weapon.add_child(shell)
	return material


## Flambée brève : l'aura monte à `peak` fois son niveau de repos puis y revient en `duration` secondes.
static func pulse(host: Node, material: ShaderMaterial, peak: float, duration := 0.3) -> void:
	if material == null or host == null or not host.is_inside_tree():
		return
	var rest := float(material.get_meta("rest", 1.0))
	if material.has_meta("tween"):
		var running: Tween = material.get_meta("tween")
		if running != null and running.is_valid():
			running.kill()
	material.set_shader_parameter("intensity", rest * peak)
	var tween := host.create_tween()
	tween.tween_method(func(value: float) -> void: material.set_shader_parameter("intensity", value),
			rest * peak, rest, duration).set_ease(Tween.EASE_OUT)
	material.set_meta("tween", tween)
