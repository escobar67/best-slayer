extends RefCounted
## Onde de choc des coups lourds, commune à la boîte à outils AAA (2026-11-24) : l'air se déforme sur un anneau qui
## s'élargit au ras du sol (shader fx_shockwave), avec un liseré de poussière très léger à la teinte voulue. JAMAIS
## d'anneau coloré (réservé aux télégraphes des ennemis). Qualité d'effets moyenne et haute seulement (elle relit
## l'image de l'écran). Le Fantassin garde sa propre copie (`fantassin_fx.gd > shockwave`), réglée avec Juan David.
## Présentation seulement (ADR-0005).
##
## Exemple : `FxShock.spawn(get_parent(), centre, 3.0, 0.45, 1.0, Color("#8A6F60"))`

const SHOCK_SHADER := preload("res://assets/shaders/fx_shockwave.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")

static var _plane: PlaneMesh
## Matériau unique des ondes : vie, distorsion et poussière sont des `instance uniform` (audit point 48)
static var _mat: ShaderMaterial


## Lance une onde jusqu'à `radius` m en `life` s. Renvoie le nœud, ou null si la qualité d'effets est basse.
## `dust` règle le liseré de poussière (valeur du shader, 0,08 par défaut depuis le 2026-11-25 ; < 0 garde le défaut, 0 = air seul).
static func spawn(parent: Node, center: Vector3, radius: float, life := 0.45, strength := 1.0,
		dust_color := Color(0.75, 0.78, 0.85), dust := -1.0) -> MeshInstance3D:
	# Parent encore en train de préparer ses enfants : `add_child()` serait refusé (audit du 2026-11-30)
	if parent == null or not parent.is_inside_tree() or not parent.is_node_ready() or quality(parent) < 1:
		return null
	if _plane == null:
		_plane = PlaneMesh.new()
		_plane.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _plane
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.material_override = shared_material()
	mi.set_instance_shader_parameter("distortion", 0.03 * strength)
	mi.set_instance_shader_parameter("dust_color", dust_color)
	if dust >= 0.0:
		mi.set_instance_shader_parameter("dust", dust)
	mi.set_instance_shader_parameter("life", 0.0)
	parent.add_child(mi)
	mi.global_position = center + Vector3.UP * 0.06
	mi.scale = Vector3(radius, 1.0, radius)
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mi.set_instance_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(mi.queue_free)
	return mi


## Matériau partagé par toutes les ondes (créé au premier appel).
static func shared_material() -> ShaderMaterial:
	if _mat == null:
		_mat = ShaderMaterial.new()
		_mat.shader = SHOCK_SHADER
		_mat.set_shader_parameter("noise_tex", NOISE_TEX)
	return _mat


## Qualité d'effets des options vidéo (0 basse, 1 moyenne, 2 haute) ; haute hors partie (captures, tests).
static func quality(node: Node) -> int:
	var fb := node.get_node_or_null("/root/Feedback") if node != null and node.is_inside_tree() else null
	return int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
