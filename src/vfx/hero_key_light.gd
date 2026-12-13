extends Node3D
## Lumière principale du héros, avec ombres sur lui-même (fil « Éclairer et ombrer les héros comme dans l'arène »,
## 2026-12-10). Retour de Juan David : « ils n'ont pas d'ombre en eux-mêmes ; une ombre au sol, mais pas d'ombre sur
## eux qui les rendrait bien plus réalistes ». Le soleil de l'arène porte bien une ombre, mais à 80 m de portée et
## adoucie : sur 2 m de héros elle ne dessine ni le bras sur le buste, ni la cape, ni les cheveux sur le visage.
## Un projecteur à ombre fine suit donc le héros et n'éclaire QUE son modèle (calque de rendu propre, celui du liseré
## d'accent), à la couleur du soleil de l'arène. Il vient du côté de la caméra de jeu, en trois quarts (`side_deg` sur
## le côté, `elevation_deg` de plongée) : le soleil de la Fonderie arrive de face, et la caméra, derrière le héros,
## ne voyait que son côté à l'ombre, éclairé par des appoints sans ombre ; la lumière du soleil seul (`mode` « sun »)
## éclairait un côté que l'on ne voit pas. Le sol garde l'ombre du soleil seule, pas de double ombre, et le décor ne fait pas d'ombre au héros
## depuis cette lumière (`shadow_caster_mask` = calque du héros).
## Présentation locale seulement (ADR-0005) : rien ici ne touche à la simulation, aux dégâts ni au réseau.
## Réglages : `feedback.json > hero_key_light` (énergie, distance, angle, élévation minimale, biais d'ombre) et, par
## héros, `heroes/<id>.json > look > key_energy` (multiplicateur). `enabled: false` = pas de lumière.
##   var key := HeroKeyLight.install(player, model, hero.get("look", {}))

const GameData := preload("res://src/core/game_data.gd")
const HeroAccent := preload("res://src/vfx/hero_accent.gd")

## Réglages fusionnés de cette instance.
var cfg: Dictionary = {}
## Projecteur (null si coupé).
var light: SpotLight3D
var _hero: Node3D
var _sun: DirectionalLight3D
var _sun_retry := 0.0


## Réglages communs `feedback.json > hero_key_light` ; vide si les données ne sont pas chargées (pas de lumière).
static func shared_config() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	var c: Variant = GameData.get_domain("feedback").get("hero_key_light", {})
	return c if c is Dictionary else {}


## Réglages d'un héros : bloc commun (clés « _ » ignorées), énergie × `look > key_energy`. Pure.
##   config({"energy": 2.0, "enabled": true}, {"key_energy": 0.5})["energy"] == 1.0
static func config(shared: Dictionary, look: Dictionary) -> Dictionary:
	var out := {}
	for key: String in shared:
		if not key.begins_with("_"):
			out[key] = shared[key]
	out["energy"] = float(out.get("energy", 0.0)) * float(look.get("key_energy", 1.0))
	return out


## Vrai si la lumière doit être posée. Pure.
static func active(c: Dictionary) -> bool:
	return bool(c.get("enabled", false)) and float(c.get("energy", 0.0)) > 0.0


## Direction d'éclairage (vers où va la lumière) d'après celle du soleil `sun_dir`, relevée pour plonger d'au moins
## `min_elev_deg` degrés : un soleil rasant ne dessinerait que des ombres horizontales. Pure.
##   key_direction(Vector3(1, 0, 0), 40.0).y < -0.64
static func key_direction(sun_dir: Vector3, min_elev_deg: float) -> Vector3:
	var flat := Vector3(sun_dir.x, 0.0, sun_dir.z)
	if flat.length_squared() < 0.0001:
		return Vector3.DOWN
	var elev := maxf(asin(clampf(-sun_dir.normalized().y, -1.0, 1.0)), deg_to_rad(min_elev_deg))
	return flat.normalized() * cos(elev) + Vector3.DOWN * sin(elev)


## Direction d'éclairage venant du côté de la caméra : `cam_forward` (regard de la caméra) tourné de `side_deg` degrés
## autour de la verticale (positif : la lumière arrive de la droite de l'écran), plongeant de `elevation_deg`. Pure.
##   camera_direction(Vector3(0, 0, -1), 0.0, 90.0) == Vector3.DOWN
static func camera_direction(cam_forward: Vector3, side_deg: float, elevation_deg: float) -> Vector3:
	var flat := Vector3(cam_forward.x, 0.0, cam_forward.z)
	flat = flat.normalized() if flat.length_squared() > 0.0001 else Vector3.FORWARD
	flat = flat.rotated(Vector3.UP, deg_to_rad(side_deg))
	var e := deg_to_rad(clampf(elevation_deg, 0.0, 90.0))
	var d := flat * cos(e) + Vector3.DOWN * sin(e)
	return Vector3.DOWN if d.length_squared() < 0.0001 else d.normalized()


## Pose la lumière sur le héros `hero` dont le modèle est `model`. Renvoie le nœud ajouté, ou null si coupée.
static func install(hero: Node3D, model: Node3D, look: Dictionary) -> Node3D:
	var c := config(shared_config(), look)
	if hero == null or model == null or not active(c):
		return null
	var node: Node3D = (load("res://src/vfx/hero_key_light.gd") as GDScript).new()
	node.name = "HeroKeyLight"
	hero.add_child(node)
	node.call("setup", hero, model, c)
	return node


## Branche le projecteur : calque du héros (celui du liseré d'accent) sur tous ses maillages, lumière et ombres
## limitées à ce calque.
func setup(hero: Node3D, model: Node3D, c: Dictionary) -> void:
	cfg = c
	_hero = hero
	var mask := HeroAccent.layer_mask(HeroAccent.shared_config())
	for vi in model.find_children("*", "VisualInstance3D", true, false):
		if not (vi is Light3D):
			(vi as VisualInstance3D).layers |= mask
	light = SpotLight3D.new()
	light.name = "LumierePrincipaleHeros"
	light.light_energy = float(c.get("energy", 0.0))
	light.light_specular = float(c.get("specular", 0.3))
	light.spot_range = float(c.get("range", 8.0))
	light.spot_angle = float(c.get("angle_deg", 22.0))
	light.spot_attenuation = 0.0
	light.spot_angle_attenuation = float(c.get("angle_attenuation", 0.5))
	light.light_cull_mask = mask
	light.shadow_caster_mask = mask
	light.shadow_enabled = true
	light.shadow_bias = float(c.get("shadow_bias", 0.03))
	light.shadow_normal_bias = float(c.get("shadow_normal_bias", 0.6))
	light.shadow_blur = float(c.get("shadow_blur", 1.0))
	light.shadow_opacity = float(c.get("shadow_opacity", 1.0))
	# Le brouillard volumétrique ignore le masque de calques : sans ceci, un cône de lumière apparaîtrait dans la brume
	light.light_volumetric_fog_energy = 0.0
	light.top_level = true
	light.visible = false
	add_child(light)


func _process(delta: float) -> void:
	if light == null or _hero == null:
		return
	if _sun == null or not is_instance_valid(_sun) or not _sun.is_inside_tree():
		_sun = null
		# Soleil cherché au plus deux fois par seconde (pas de parcours de l'arbre à chaque image)
		_sun_retry -= delta
		if _sun_retry <= 0.0:
			_sun_retry = 0.5
			_sun = _find_sun()
	light.visible = _sun != null and _sun.visible and _sun.light_energy > 0.0
	if not light.visible:
		return
	light.light_color = _sun.light_color
	var dir := key_direction(-_sun.global_basis.z, float(cfg.get("min_elevation_deg", 35.0)))
	if str(cfg.get("mode", "camera")) == "camera":
		var cam := get_viewport().get_camera_3d()
		if cam == null:
			light.visible = false
			return
		dir = camera_direction(-cam.global_basis.z, float(cfg.get("side_deg", 45.0)),
			float(cfg.get("elevation_deg", 45.0)))
	var target := _hero.global_position + Vector3.UP * float(cfg.get("target_height_m", 1.0))
	light.global_position = target - dir * float(cfg.get("distance_m", 4.0))
	light.global_basis = Basis.looking_at(dir, Vector3.UP if absf(dir.y) < 0.99 else Vector3.FORWARD)


## Soleil de la scène : la première DirectionalLight3D qui porte des ombres (celle de l'arène), sinon null.
func _find_sun() -> DirectionalLight3D:
	var scene := get_tree().current_scene if is_inside_tree() else null
	if scene == null:
		return null
	for n in scene.find_children("*", "DirectionalLight3D", true, false):
		var d := n as DirectionalLight3D
		if d.shadow_enabled:
			return d
	return null
