extends Node3D
## Portail en couches (audit AAA 2026-12-09, constat 16, retour de Juan David du 2026-12-10 : « tout est encore trop
## primaire, même le portail d'apparition ») : la déchirure rouge d'apparition des vagues (`SHAPE_TEAR`, posée par
## `wave_gate_marker.gd`) et le portail violet de la Faille (`SHAPE_VORTEX`, `RiftDirector.portal_visual`, aussi tutoriel,
## Brèche et invité). Couches, de l'arrière vers l'avant :
##   Distortion  l'espace se tord autour de la fente (relit l'écran ; qualité d'effets ≥ `distortion_min_quality`)
##   Rift        la fente : fissure qui court puis se déchire, lisière incandescente, vide intérieur, éclairs internes
##               (vortex tournant pour la Faille) — fx_portal_rift.gdshader
##   Bloom       grande lueur douce derrière la fente (flare_01, Kenney CC0)
##   Ground      sol brûlé et veines incandescentes (cercle de runes tournant pour la Faille), onde à chaque apparition
##   Suction     traits aspirés vers la fente (qualité ≥ `suction_min_quality`)
##   Embers      braises qui s'échappent des lèvres
##   Burst       gerbe d'une apparition (éjectée vers −Z local : vers le centre de l'arène)
##   Flash       étoile blanche d'une apparition
##   Light       lumière dynamique qui pulse et éclaire le sol (pic à l'ouverture, à chaque apparition, à la fermeture)
## Deux façons de piloter : `drive(open, energy)` à chaque image (la porte de vague garde son minutage), ou seule
## (`auto_open`) : s'ouvre en `open_time`, se referme et se libère après `collapse()`.
## Apparition lisible : `watch_spawns` vrai, le portail repère tout nouvel ennemi (groupe `enemy`) né à moins de
## `spawn_radius` m et joue `burst()` (hôte comme invité : les répliques sont dans le même groupe, rien ne passe par le
## réseau). Mode photosensible (`Feedback.photosensitive`) : pas d'éclairs internes, flash et pic de lumière
## réduits à `photo_flash`, au plus un flash toutes les `burst_min_gap` s.
## Présentation seulement (ADR-0005) : hasard du GPU et du temps du shader, aucun état de partie lu ni écrit.
## Réglages : `arena_waves.json > gates > look > fx` (déchirures) et `arena_waves.json > rift > look` (Faille).
##
## Exemple :
##   var fx := FxPortal.new()
##   fx.configure(look["fx"], Color("#c81e2e"), FxPortal.SHAPE_TEAR)
##   add_child(fx)
##   fx.drive(0.5, 1.0)   # à chaque image

const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const RIFT_SHADER := preload("res://assets/shaders/fx_portal_rift.gdshader")
const DISTORT_SHADER := preload("res://assets/shaders/fx_portal_distort.gdshader")
const GROUND_SHADER := preload("res://assets/shaders/fx_portal_ground.gdshader")
const SPRITE_SHADER := preload("res://assets/shaders/fx_portal_sprite.gdshader")
const MOTE_SHADER := preload("res://assets/shaders/fx_portal_mote.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
const CRACK_TEX := preload("res://assets/vfx/textures/fx_cracks.png")
const BOLT_TEX := preload("res://assets/vfx/textures/kenney/lightning_atlas.png")
const SWIRL_TEX := preload("res://assets/vfx/textures/kenney/twirl_02.png")
const RUNE_TEX := preload("res://assets/vfx/textures/kenney/magic_02.png")
const TRACE_TEX := preload("res://assets/vfx/textures/kenney/trace_01.png")
const FLARE_TEX := preload("res://assets/vfx/textures/kenney/flare_01.png")
const STAR_TEX := preload("res://assets/vfx/textures/kenney/star_06.png")

## Déchirure en fuseau (portes des vagues).
const SHAPE_TEAR := 0
## Vortex ovale (Faille).
const SHAPE_VORTEX := 1

## Réglages retenus (lus par les tests).
var cfg := {}
var shape := SHAPE_TEAR
var color := Color(0.784, 0.118, 0.18)
## Ouverture (0 fermée → 1 ouverte) et énergie (0 éteinte → 1 pleine) affichées.
var open := 0.0
var energy := 0.0
## Vrai : le portail s'ouvre et se referme seul (Faille) ; faux : `drive()` à chaque image (porte de vague).
var auto_open := false
## Vrai : repère les ennemis qui naissent près de lui et joue `burst()`.
var watch_spawns := false
## Apparitions jouées (tests) ; présentation seulement.
var bursts := 0

var _rift_mat: ShaderMaterial
var _distort_mat: ShaderMaterial
var _ground_mat: ShaderMaterial
var _bloom_mat: ShaderMaterial
var _flash_mat: ShaderMaterial
var _flash: MeshInstance3D
var _light: OmniLight3D
var _suction: GPUParticles3D
var _embers: GPUParticles3D
var _burst: GPUParticles3D
var _time := 0.0
var _flare := 0.0
var _ring := -1.0
var _spike := 0.0
var _last_burst := -100.0
var _collapsing := false
var _linger := -1.0
var _pinched := false
var _seen := {}
var _scan_left := 0.0
var _photo := false
var _was_open := false
var _ripped := false
## Nœud à libérer avec le portail quand il s'est refermé (son porteur `Voile`, après `release`).
var _free_root: Node


## Prépare le portail : `fx_cfg` = bloc de réglages, `tint` = couleur (rouge des apparitions, violet de la Faille),
## `portal_shape` = `SHAPE_TEAR` ou `SHAPE_VORTEX`. À appeler avant `add_child`.
func configure(fx_cfg: Dictionary, tint: Color, portal_shape := SHAPE_TEAR) -> void:
	cfg = fx_cfg
	color = Color(tint, 1.0)
	shape = portal_shape
	name = "PortalFx"


## Longueur de la fente (m).
func length_m() -> float:
	return float(cfg.get("length", 4.0))


## Demi-largeur de la fente à pleine ouverture (m).
func half_width() -> float:
	return float(cfg.get("half_width", 0.5))


## Hauteur du milieu de la fente au-dessus du sol (m).
func center_height() -> float:
	return float(cfg.get("lift", 0.15)) + length_m() * 0.5


func _ready() -> void:
	_photo = _photosensitive()
	var quality := _quality()
	var L := length_m()
	var hw := half_width()
	var halo := float(cfg.get("halo", 0.55))
	var cy := center_height()
	var seed := fposmod(float(get_instance_id() % 9973) * 0.137, 1.0)
	# --- distorsion (derrière la fente)
	if quality >= int(cfg.get("distortion_min_quality", 1)) and float(cfg.get("distortion", 0.018)) > 0.0:
		_distort_mat = ShaderMaterial.new()
		_distort_mat.shader = DISTORT_SHADER
		_distort_mat.render_priority = -1
		_distort_mat.set_shader_parameter("noise_tex", NOISE_TEX)
		_distort_mat.set_shader_parameter("strength", float(cfg.get("distortion", 0.018)))
		_distort_mat.set_shader_parameter("length_m", L)
		_distort_mat.set_shader_parameter("half_w", hw)
		_distort_mat.set_shader_parameter("reach_m", float(cfg.get("distortion_reach", 1.0)))
		_distort_mat.set_shader_parameter("shape", shape)
		var reach := float(cfg.get("distortion_reach", 1.0))
		_quad("Distortion", Vector2((hw + reach * 3.0) * 2.0, L + reach * 2.0), cy, _distort_mat)
	# --- fente
	_rift_mat = ShaderMaterial.new()
	_rift_mat.shader = RIFT_SHADER
	_rift_mat.set_shader_parameter("noise_tex", NOISE_TEX)
	_rift_mat.set_shader_parameter("bolt_tex", BOLT_TEX)
	_rift_mat.set_shader_parameter("swirl_tex", SWIRL_TEX)
	_rift_mat.set_shader_parameter("length_m", L)
	_rift_mat.set_shader_parameter("half_w", hw)
	_rift_mat.set_shader_parameter("rim_m", float(cfg.get("rim", 0.07)))
	_rift_mat.set_shader_parameter("halo_m", halo)
	_rift_mat.set_shader_parameter("glow", float(cfg.get("glow", 4.0)))
	_rift_mat.set_shader_parameter("bolts", 0.0 if _photo else float(cfg.get("bolts", 0.8)))
	_rift_mat.set_shader_parameter("shape", shape)
	_rift_mat.set_shader_parameter("hot_mix", float(cfg.get("hot_mix", 0.8)))
	_rift_mat.set_shader_parameter("seed", seed)
	var side := hw * (2.4 if shape == SHAPE_TEAR else 1.2) + halo * 3.0
	_quad("Rift", Vector2(side * 2.0, L + halo * 2.0), cy, _rift_mat)
	# --- lueur diffuse
	_bloom_mat = _sprite_mat(FLARE_TEX)
	var bloom := _quad("Bloom", Vector2.ONE * float(cfg.get("bloom_size", 5.0)), cy, _bloom_mat)
	bloom.scale.y = L / maxf(float(cfg.get("bloom_size", 5.0)), 0.01) * 1.3
	# --- sol
	_ground_mat = ShaderMaterial.new()
	_ground_mat.shader = GROUND_SHADER
	_ground_mat.set_shader_parameter("noise_tex", NOISE_TEX)
	_ground_mat.set_shader_parameter("rune_tex", RUNE_TEX)
	_ground_mat.set_shader_parameter("crack_tex", CRACK_TEX)
	_ground_mat.set_shader_parameter("crack_scale_m", float(cfg.get("crack_scale", 4.0)))
	var gs := float(cfg.get("ground_size", 3.0))
	var fk := float(cfg.get("ground_forward", 1.0))
	_ground_mat.set_shader_parameter("size_m", gs)
	_ground_mat.set_shader_parameter("forward_k", fk)
	_ground_mat.set_shader_parameter("glow", float(cfg.get("ground_glow", 3.0)))
	_ground_mat.set_shader_parameter("rune", 1.0 if shape == SHAPE_VORTEX else 0.0)
	_ground_mat.set_shader_parameter("rune_spin", float(cfg.get("rune_spin", 0.25)))
	_ground_mat.set_shader_parameter("seed", seed)
	var ground := MeshInstance3D.new()
	ground.name = "Ground"
	var plane := PlaneMesh.new()
	plane.size = Vector2(gs * 2.0, gs * (1.0 + fk))
	ground.mesh = plane
	ground.position = Vector3(0.0, 0.035, -gs * (fk - 1.0) * 0.5)
	ground.material_override = _ground_mat
	ground.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ground)
	# --- particules
	if quality >= int(cfg.get("suction_min_quality", 1)) and int(cfg.get("suction_count", 28)) > 0:
		_suction = _suction_emitter(cy)
	if int(cfg.get("embers_count", 20)) > 0:
		_embers = _ember_emitter(cy)
	if int(cfg.get("burst_count", 40)) > 0:
		_burst = _burst_emitter(cy)
	# --- flash d'apparition
	_flash_mat = _sprite_mat(STAR_TEX)
	_flash = _quad("Flash", Vector2.ONE * float(cfg.get("flash_size", 3.2)), cy, _flash_mat)
	_flash.visible = false
	# --- lumière
	_light = OmniLight3D.new()
	_light.name = "Light"
	_light.light_color = color
	_light.omni_range = float(cfg.get("light_range", 7.0))
	_light.shadow_enabled = false
	_light.position = Vector3(0.0, float(cfg.get("light_height", 1.4)), -float(cfg.get("light_forward", 0.8)))
	add_child(_light)
	if watch_spawns:
		_remember_enemies()
	set_color(color)
	_apply()


## Pilote le portail pour cette image : `open_amount` 0 → 1 (ouverture de la fente), `glow_amount` 0 → 1 (énergie).
func drive(open_amount: float, glow_amount: float) -> void:
	open = clampf(open_amount, 0.0, 1.0)
	energy = maxf(glow_amount, 0.0)


## Couleur de toutes les couches (vague de Faille : violet).
func set_color(c: Color) -> void:
	color = Color(c, 1.0)
	if _rift_mat == null:
		return
	_rift_mat.set_shader_parameter("color", color)
	_ground_mat.set_shader_parameter("color", color)
	_bloom_mat.set_shader_parameter("color", color)
	_flash_mat.set_shader_parameter("color", color.lerp(Color.WHITE, 0.6))
	_light.light_color = color
	for p: GPUParticles3D in [_suction, _embers, _burst]:
		if p != null:
			(p.process_material as ParticleProcessMaterial).color = color


## Apparition : flash, gerbe éjectée vers −Z local (`dir` monde si non nul), onde au sol, pic de lumière.
## Au plus une toutes les `burst_gap` s ; en mode photosensible, toutes les `burst_min_gap` s, éclat réduit.
func burst(dir := Vector3.ZERO) -> void:
	# un groupe qui sort d'un coup ne relance pas la gerbe à chaque ennemi (`burst_gap` ; photosensible : `burst_min_gap`)
	var gap := float(cfg.get("burst_min_gap", 0.34)) if _photo else float(cfg.get("burst_gap", 0.15))
	if _time - _last_burst < gap:
		return
	_last_burst = _time
	bursts += 1
	var k := float(cfg.get("photo_flash", 0.35)) if _photo else 1.0
	_flare = k
	_ring = 0.0
	_spike = float(cfg.get("burst_light", 2.5)) * k
	if _flash != null:
		_flash.visible = true
	if _burst != null and is_inside_tree():
		if dir.length() > 0.01:
			var local := (global_transform.basis.inverse() * dir).normalized()
			(_burst.process_material as ParticleProcessMaterial).direction = local
		_burst.restart()
		FxFreeze.mark(_burst)


## Fermeture du portail autonome : la fente se résorbe en `close_time` s, implose, puis le nœud se libère.
func collapse() -> void:
	auto_open = true
	_collapsing = true
	watch_spawns = false


## Détache le portail (`Voile`) de son porteur qui va disparaître (portail de la Faille libéré chez l'hôte ou chez
## l'invité) et le laisse se refermer sur place. Sans portail : rien.
static func release(holder: Node) -> void:
	if holder == null or not is_instance_valid(holder) or holder.get_parent() == null:
		return
	for fx: Node in holder.find_children("PortalFx", "", true, false):
		var root := fx.get_parent() as Node3D
		if root == null:
			continue
		var at := root.global_transform if root.is_inside_tree() else root.transform
		root.get_parent().remove_child(root)
		holder.get_parent().add_child(root)
		root.global_transform = at
		root.set_process(false)
		fx.call("collapse")
		fx.set("_free_root", root)



func _process(delta: float) -> void:
	_time += delta
	if auto_open:
		var goal := 0.0 if _collapsing else 1.0
		var t := float(cfg.get("close_time", 0.6)) if _collapsing else float(cfg.get("open_time", 1.2))
		open = move_toward(open, goal, delta / maxf(t, 0.01))
		energy = move_toward(energy, goal, delta / maxf(t * 0.6, 0.01))
	if watch_spawns and open > 0.4:
		_scan_left -= delta
		if _scan_left <= 0.0:
			_scan_left = float(cfg.get("spawn_scan_s", 0.1))
			_scan_spawns()
	_flare = move_toward(_flare, 0.0, delta / maxf(float(cfg.get("flash_time", 0.35)), 0.01))
	_spike = move_toward(_spike, 0.0, delta * float(cfg.get("burst_light", 2.5)) / maxf(float(cfg.get("flash_time", 0.35)), 0.01))
	if _ring >= 0.0:
		_ring += delta / maxf(float(cfg.get("ring_time", 0.55)), 0.01)
		if _ring >= 1.0:
			_ring = -1.0
	# Fermeture : quand la fente s'est résorbée, une implosion (petit éclat), puis le temps aux particules de mourir
	if open <= 0.02 and (_collapsing or energy <= 0.02) and _time > 0.1 and not _pinched and _was_open:
		_pinched = true
		var k := float(cfg.get("photo_flash", 0.35)) if _photo else 1.0
		_flare = 0.6 * k
		_spike = float(cfg.get("burst_light", 2.5)) * 0.6 * k
		if _flash != null:
			_flash.visible = true
		_linger = float(cfg.get("linger_s", 0.6))
	# Instant où les lèvres se déchirent (la fissure a fini de courir) : éclat bref et pic de lumière
	if not _ripped and not _collapsing and open >= float(cfg.get("rip_at", 0.42)):
		_ripped = true
		var kr := float(cfg.get("photo_flash", 0.35)) if _photo else 1.0
		_flare = maxf(_flare, float(cfg.get("rip_flash", 0.7)) * kr)
		_spike = maxf(_spike, float(cfg.get("burst_light", 2.5)) * 0.8 * kr)
		_ring = 0.0
	if open > 0.5:
		_was_open = true
	if _linger >= 0.0:
		_linger -= delta
		if _linger < 0.0 and _collapsing:
			var target: Node = _free_root if _free_root != null and is_instance_valid(_free_root) else self
			target.queue_free()
	_apply()



## Vrai quand la fente s'est refermée et que son implosion est finie (la porte de vague peut se libérer).
func finished() -> bool:
	return _pinched and _linger < 0.0


func _apply() -> void:
	if _rift_mat == null:
		return
	var pulse := 1.0 + float(cfg.get("light_pulse", 0.2)) * sin(_time * 5.3) * 0.7 \
		+ float(cfg.get("light_pulse", 0.2)) * 0.3 * sin(_time * 13.7)
	_rift_mat.set_shader_parameter("open", open)
	_rift_mat.set_shader_parameter("energy", energy)
	_rift_mat.set_shader_parameter("flare", _flare)
	if _distort_mat != null:
		_distort_mat.set_shader_parameter("open", open)
		_distort_mat.set_shader_parameter("energy", minf(energy, 1.0) + _flare)
	_ground_mat.set_shader_parameter("open", open)
	_ground_mat.set_shader_parameter("energy", energy)
	_ground_mat.set_shader_parameter("flare", _flare)
	_ground_mat.set_shader_parameter("ring_t", _ring)
	var shown := smoothstep(0.0, 0.5, open) * minf(energy, 1.2)
	_bloom_mat.set_shader_parameter("intensity", float(cfg.get("bloom", 0.9)) * (shown * pulse + _flare))
	_flash_mat.set_shader_parameter("intensity", float(cfg.get("flash", 6.0)) * _flare)
	_flash_mat.set_shader_parameter("spin", _time * 0.6)
	if _flash != null:
		_flash.scale = Vector3.ONE * (0.4 + 0.9 * _flare)
		_flash.visible = _flare > 0.01
	var e := float(cfg.get("light_energy", 3.0)) * (smoothstep(0.0, 0.6, open) * minf(energy, 1.2) * pulse) + _spike
	_light.light_energy = e
	_light.visible = e > 0.02
	# vortex en planche animée de la Faille (frère du portail, PR 303) : grandit et se résorbe avec la fente
	var swirl := get_parent().get_node_or_null(^"Flipbook_rift_portal") as Node3D if get_parent() != null else null
	if swirl != null:
		var k := smoothstep(0.3, 1.0, open)
		swirl.scale = Vector3.ONE * maxf(k * float(cfg.get("flipbook_scale", 1.0)), 0.01)
		swirl.visible = k > 0.02
	if _suction != null:
		_suction.emitting = open > 0.35 and not _collapsing and energy > 0.1
	if _embers != null:
		_embers.emitting = open > 0.15 and energy > 0.1


func _scan_spawns() -> void:
	if not is_inside_tree():
		return
	var r := float(cfg.get("spawn_radius", 3.5))
	var here := global_position
	for e: Node in get_tree().get_nodes_in_group(&"enemy"):
		var id := e.get_instance_id()
		if _seen.has(id):
			continue
		_seen[id] = true
		var n := e as Node3D
		if n == null:
			continue
		var d := Vector2(n.global_position.x - here.x, n.global_position.z - here.z)
		if d.length() <= r:
			burst(Vector3(d.x, 0.0, d.y) if d.length() > 0.3 else Vector3.ZERO)


func _remember_enemies() -> void:
	if not is_inside_tree():
		return
	for e: Node in get_tree().get_nodes_in_group(&"enemy"):
		_seen[e.get_instance_id()] = true


func _quad(node_name: String, size: Vector2, y: float, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = node_name
	var q := QuadMesh.new()
	q.size = size
	mi.mesh = q
	mi.position.y = y
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.extra_cull_margin = 2.0   # les quads tournent face à la caméra dans le shader
	add_child(mi)
	return mi


func _sprite_mat(tex: Texture2D) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = SPRITE_SHADER
	m.set_shader_parameter("tex", tex)
	m.set_shader_parameter("color", color)
	m.set_shader_parameter("intensity", 0.0)
	return m


func _mote_mat(tex: Texture2D, align: bool, glow: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = MOTE_SHADER
	m.set_shader_parameter("tex", tex)
	m.set_shader_parameter("align", 1.0 if align else 0.0)
	m.set_shader_parameter("energy", glow)
	return m


func _ramp(points: Array) -> GradientTexture1D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array(points.map(func(p: Array) -> float: return float(p[0])))
	g.colors = PackedColorArray(points.map(func(p: Array) -> Color: return Color(1, 1, 1, float(p[1]))))
	var t := GradientTexture1D.new()
	t.gradient = g
	return t


func _emitter(node_name: String, amount: int, life: float, mesh_size: Vector2, mat: ShaderMaterial) -> GPUParticles3D:
	var p := GPUParticles3D.new()
	p.name = node_name
	p.amount = maxi(amount, 1)
	p.lifetime = maxf(life, 0.05)
	p.local_coords = true
	p.visibility_aabb = AABB(Vector3(-6, -3, -6), Vector3(12, 9, 12))
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var q := QuadMesh.new()
	q.size = mesh_size
	p.draw_pass_1 = q
	p.material_override = mat
	var pm := ParticleProcessMaterial.new()
	pm.color = color
	p.process_material = pm
	return p


## Traits aspirés : nés sur une sphère autour du milieu de la fente, accélérés vers elle, alignés sur leur vitesse.
func _suction_emitter(cy: float) -> GPUParticles3D:
	var r := float(cfg.get("suction_radius", 3.2))
	var acc := float(cfg.get("suction_accel", 8.0))
	var life := sqrt(2.0 * r / maxf(acc, 0.1)) * 0.95
	var p := _emitter("Suction", int(cfg.get("suction_count", 28)), life, Vector2(0.05, 0.55),
		_mote_mat(TRACE_TEX, true, float(cfg.get("suction_glow", 2.5))))
	var pm := p.process_material as ParticleProcessMaterial
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_SPHERE_SURFACE
	pm.emission_sphere_radius = r
	pm.gravity = Vector3.ZERO
	pm.radial_accel_min = -acc * 1.15
	pm.radial_accel_max = -acc * 0.85
	pm.particle_flag_align_y = true
	pm.scale_min = 0.7
	pm.scale_max = 1.3
	pm.color_ramp = _ramp([[0.0, 0.0], [0.35, 0.9], [0.85, 1.0], [1.0, 0.0]])
	p.position.y = cy
	add_child(p)
	p.emitting = false
	FxFreeze.mark(p)
	return p


## Braises : s'échappent des lèvres de la fente, montent et dérivent.
func _ember_emitter(cy: float) -> GPUParticles3D:
	var p := _emitter("Embers", int(cfg.get("embers_count", 20)), float(cfg.get("embers_life", 1.4)), Vector2(0.09, 0.09),
		_mote_mat(FLARE_TEX, false, float(cfg.get("embers_glow", 4.0))))
	var pm := p.process_material as ParticleProcessMaterial
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
	var w := half_width() * (0.6 if shape == SHAPE_TEAR else 1.0)
	pm.emission_box_extents = Vector3(w, length_m() * 0.42, w)
	pm.direction = Vector3.UP
	pm.spread = 70.0
	pm.initial_velocity_min = 0.4
	pm.initial_velocity_max = 1.6
	pm.gravity = Vector3(0.0, float(cfg.get("embers_rise", 1.0)), 0.0)
	pm.damping_min = 0.3
	pm.damping_max = 0.8
	pm.scale_min = 0.5
	pm.scale_max = 1.6
	pm.color_ramp = _ramp([[0.0, 0.0], [0.1, 1.0], [0.6, 0.8], [1.0, 0.0]])
	p.position.y = cy
	add_child(p)
	p.emitting = false
	FxFreeze.mark(p)
	return p


## Gerbe d'une apparition : éclats étirés éjectés de la fente (vers −Z local, le centre de l'arène), qui retombent.
func _burst_emitter(cy: float) -> GPUParticles3D:
	var p := _emitter("Burst", int(cfg.get("burst_count", 40)), float(cfg.get("burst_life", 0.7)), Vector2(0.06, 0.5),
		_mote_mat(TRACE_TEX, true, float(cfg.get("burst_glow", 5.0))))
	p.one_shot = true
	p.explosiveness = 0.95
	var pm := p.process_material as ParticleProcessMaterial
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
	pm.emission_box_extents = Vector3(0.2, length_m() * 0.3, 0.2)
	pm.direction = Vector3.FORWARD if shape == SHAPE_TEAR else Vector3.UP
	pm.spread = float(cfg.get("burst_spread", 65.0))
	var sp: Array = cfg.get("burst_speed", [4.0, 9.0])
	pm.initial_velocity_min = float(sp[0])
	pm.initial_velocity_max = float(sp[1])
	pm.gravity = Vector3(0.0, -9.0, 0.0)
	pm.damping_min = 2.0
	pm.damping_max = 4.0
	pm.particle_flag_align_y = true
	pm.color_ramp = _ramp([[0.0, 1.0], [0.5, 0.8], [1.0, 0.0]])
	p.position.y = cy * 0.8
	add_child(p)
	p.emitting = false
	return p


func _quality() -> int:
	var fb := get_node_or_null(^"/root/Feedback") if is_inside_tree() else null
	if fb != null and fb.has_method("fx_quality"):
		return int(fb.call("fx_quality"))
	return 2


func _photosensitive() -> bool:
	var fb := get_node_or_null(^"/root/Feedback") if is_inside_tree() else null
	return fb != null and bool(fb.get("photosensitive"))
