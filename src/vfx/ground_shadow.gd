extends RefCounted
## Ombre de contact au sol des héros, ennemis et boss (demande de Juan David, 2026-12-14 ; direction artistique
## globale, design/art/direction-artistique.md § 6). L'ombre portée de la lune est douce et diluée par l'ambiance :
## de la caméra de jeu, les personnages semblaient flotter. Cette tache assombrit le sol juste sous les pieds, comme
## l'occlusion de contact d'un rendu AAA ; elle ne remplace pas l'ombre portée, elle l'ancre.
## Decal attaché au personnage : sa boîte commence juste au-dessus des pieds (`lip`) et descend de `depth` m ; au saut,
## le sol s'éloigne dans la boîte et l'ombre pâlit et s'élargit seule (fondu bas du Decal). Bord diffus, sans anneau
## (règle « aucun cercle plat au sol », 2026-12-10 : c'est une ombre, pas un repère).
## Réglages : `feedback.json > ground_shadow`. Présentation seule (ni collision ni gameplay).

const NODE_NAME := "OmbreSol"

static var _tex: GradientTexture2D
static var _light_scene := 0
static var _light_dir := Vector3.ZERO


## Décalage horizontal de l'ombre (m) à l'opposé de la lumière principale : `light_forward` = direction où éclaire la
## lumière (−Z de la DirectionalLight3D), `amount` = part du rayon. Lumière verticale ou absente : aucun décalage. Pure.
##   shadow_offset(Vector3(0, -1, -1).normalized(), 1.0, 0.5) == Vector3(0, 0, -0.5)
static func shadow_offset(light_forward: Vector3, radius: float, amount: float) -> Vector3:
	var flat := Vector3(light_forward.x, 0.0, light_forward.z)
	if flat.length() < 0.05:
		return Vector3.ZERO
	return flat.normalized() * radius * amount


## Rayon de l'ombre (m) d'après la forme de collision du personnage (capsule, cylindre, sphère, boîte) ×
## `radius_factor`, au moins `min_radius`. Pure.
##   radius_for(0.45, {"radius_factor": 1.6, "min_radius": 0.4}) == 0.72
static func radius_for(body_radius: float, cfg: Dictionary) -> float:
	return maxf(body_radius * float(cfg.get("radius_factor", 1.6)), float(cfg.get("min_radius", 0.4)))


## Rayon de la première forme de collision directe de `host` (0 si aucune forme lisible).
static func body_radius(host: Node) -> float:
	for c in host.get_children():
		if c is CollisionShape3D and (c as CollisionShape3D).shape != null:
			var s: Shape3D = (c as CollisionShape3D).shape
			var k := (c as Node3D).scale.x
			if s is CapsuleShape3D:
				return (s as CapsuleShape3D).radius * k
			if s is CylinderShape3D:
				return (s as CylinderShape3D).radius * k
			if s is SphereShape3D:
				return (s as SphereShape3D).radius * k
			if s is BoxShape3D:
				var b := (s as BoxShape3D).size
				return maxf(b.x, b.z) * 0.5 * k
	return 0.0


## Pose (ou remplace) l'ombre sous `host`, d'origine aux pieds. `kind` : « hero », « enemy » ou « boss » (facteur
## d'opacité `opacity_<kind>` éventuel). Renvoie le Decal, ou null si l'ombre est coupée.
## Exemple : `GroundShadow.attach(self, GameData.get_domain("feedback").get("ground_shadow", {}), "enemy")`.
static func attach(host: Node3D, cfg: Dictionary, kind := "enemy") -> Decal:
	if host == null or not bool(cfg.get("enabled", false)):
		return null
	var old := host.get_node_or_null(NODE_NAME)
	if old != null:
		old.queue_free()
	var r := radius_for(body_radius(host), cfg)
	var d := Decal.new()
	d.name = NODE_NAME
	var depth := float(cfg.get("depth", 2.5))
	var lip := float(cfg.get("lip", 0.08))
	d.size = Vector3(r * 2.0, depth + lip, r * 2.0 * float(cfg.get("stretch", 1.0)))
	d.position = Vector3(0.0, lip - (depth + lip) * 0.5, 0.0) \
			+ shadow_offset(_main_light_forward(host), r, float(cfg.get("light_offset", 0.0)))
	d.texture_albedo = texture(float(cfg.get("softness", 0.55)))
	var alpha := float(cfg.get("opacity", 0.55)) * float(cfg.get("opacity_" + kind, 1.0))
	d.modulate = Color(Color.html(str(cfg.get("color", "#0B0D12"))), clampf(alpha, 0.0, 1.0))
	d.albedo_mix = 1.0
	d.upper_fade = float(cfg.get("upper_fade", 0.05))
	d.lower_fade = float(cfg.get("lower_fade", 0.6))
	host.add_child(d)
	return d


## Direction où éclaire la première DirectionalLight3D visible de la scène de `host` (mise en cache par scène).
static func _main_light_forward(host: Node3D) -> Vector3:
	if not host.is_inside_tree() or host.get_tree().current_scene == null:
		return Vector3.ZERO
	var scene := host.get_tree().current_scene
	if scene.get_instance_id() != _light_scene:
		_light_scene = scene.get_instance_id()
		_light_dir = Vector3.ZERO
		for n in scene.find_children("*", "DirectionalLight3D", true, false):
			var l := n as DirectionalLight3D
			if l.visible and l.shadow_enabled:
				_light_dir = -l.global_basis.z
				break
	return _light_dir


## Fondu de l'ombre (mort d'un personnage) en `duration` s, puis retrait.
static func fade_out(host: Node, duration := 0.4) -> void:
	var d := host.get_node_or_null(NODE_NAME) as Decal if host != null else null
	if d == null or not d.is_inside_tree():
		return
	var tw := d.create_tween()
	tw.tween_property(d, "modulate:a", 0.0, duration)
	tw.tween_callback(d.queue_free)


## Texture radiale partagée : noir au centre, fondu progressif vers un bord nul (aucun anneau). `softness` (0-1) :
## part du rayon occupée par le fondu.
static func texture(softness: float) -> GradientTexture2D:
	if _tex != null:
		return _tex
	var g := Gradient.new()
	var core := clampf(1.0 - softness, 0.0, 0.9)
	g.offsets = PackedFloat32Array([0.0, core, core + (1.0 - core) * 0.5, 1.0])
	g.colors = PackedColorArray([Color(0, 0, 0, 1), Color(0, 0, 0, 0.85), Color(0, 0, 0, 0.3), Color(0, 0, 0, 0)])
	_tex = GradientTexture2D.new()
	_tex.gradient = g
	_tex.fill = GradientTexture2D.FILL_RADIAL
	_tex.fill_from = Vector2(0.5, 0.5)
	_tex.fill_to = Vector2(1.0, 0.5)
	_tex.width = 128
	_tex.height = 128
	return _tex
