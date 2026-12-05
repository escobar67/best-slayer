extends Node3D
## Portail bâti d'une porte de vague (GDD Vagues & apparitions R9b ; suite du 2026-12-03 : « de vraies ouvertures dans
## le décor pour que les portes soient des passages bâtis »). Un portail de pierre PERMANENT est dressé à chaque point
## de porte de la carte (`gate_points`), tourné vers le centre : deux piliers solides (socle, imposte), une tête en
## plein cintre avec écoinçons pleins, clé de voûte et corniche, et un fond sombre dans l'ouverture. Éteint, il fait
## partie du décor (pierre désaturée, bible artistique §4) ; quand la vague est annoncée, l'arche rouge de
## `wave_gate_marker.gd` s'allume exactement dans son ouverture et les ennemis sortent de l'ombre.
##
## Présentation + collision des piliers (couche 1, comme le relief) : le test « sol libre » des apparitions refuse
## donc un point dans un pilier. Aucun hasard, aucun état de partie. Réglages : `arena_waves.json > gate_portals`
## (remplacés par carte via `arena_maps.json > arena_overrides`), ouverture calée sur `gates.look` (width, height,
## frame).
##
## Exemple :
##   var p := WaveGatePortal.new()
##   parent.add_child(p)
##   p.setup(Vector3(0, 0, -24), Vector3.ZERO, cfg["gates"]["look"], cfg["gate_portals"], stone_material)

## Réglages d'aspect (`gate_portals`) et ouverture (`gates.look`) retenus au montage (lus par les tests).
var portal := {}
var look := {}


## Mesures du portail, en mètres, dans son repère local, avant l'échelle `gates.look.scale` du nœud (arche dans le plan XY,
## -Z vers le centre de l'arène).
## half : demi-ouverture (l'arête rouge de la porte allumée est posée juste dedans) ; spring : naissance de l'arc ;
## top : sommet de l'intrados ; pillar_x : centre de chaque pilier ; outer : demi-largeur hors tout des piliers ;
## head_top : dessus de la tête (sous la corniche) ; depth : épaisseur du mur.
static func measures(look_cfg: Dictionary, portal_cfg: Dictionary) -> Dictionary:
	var width := float(look_cfg.get("width", 5.2))
	var height := float(look_cfg.get("height", 7.0))
	var frame := float(look_cfg.get("frame", 0.26))
	var half := width * 0.5 + frame * 0.5
	var pillar_w := float(portal_cfg.get("pillar_width", 1.0))
	var spring := height + frame * 0.5 - half
	var top := spring + half
	return {
		"half": half,
		"spring": spring,
		"top": top,
		"pillar_w": pillar_w,
		"pillar_x": half + pillar_w * 0.5,
		"outer": half + pillar_w,
		"head_top": top + float(portal_cfg.get("head_extra", 0.8)),
		"depth": float(portal_cfg.get("depth", 1.6)),
	}


## Monte le portail au point `pos` (au sol), tourné vers `face_to`. `stone` : matériau de pierre du décor (partagé
## entre portails : un seul lot) ; null = pierre unie teintée `gate_portals.tint`.
func setup(pos: Vector3, face_to: Vector3, look_cfg: Dictionary, portal_cfg: Dictionary, stone: Material = null) -> void:
	look = look_cfg
	portal = portal_cfg
	position = Vector3(pos.x, 0.0, pos.z)
	var inward := Vector3(face_to.x - pos.x, 0.0, face_to.z - pos.z)
	if inward.length() > 0.01:
		rotation.y = atan2(-inward.x, -inward.z)   # même convention que wave_gate_marker.gd
	# même échelle que la porte allumée (`gates.look.scale`) : l'arête rouge reste posée dans l'ouverture
	scale = Vector3.ONE * maxf(float(look_cfg.get("scale", 1.0)), 0.1)
	add_to_group(&"wave_gate_portal")
	_build(stone)


func _build(stone: Material) -> void:
	var m := measures(look, portal)
	if stone == null:
		var plain := StandardMaterial3D.new()
		plain.albedo_color = Color(str(portal.get("tint", "#8f8c88")))
		plain.roughness = 0.95
		stone = plain
	var body := MeshInstance3D.new()
	body.name = "Stone"
	body.mesh = _stone_mesh(m)
	body.material_override = stone
	add_child(body)
	# Fond de l'ouverture : ombre presque noire, derrière l'arête et le voile rouges de la porte allumée
	var back := MeshInstance3D.new()
	back.name = "Void"
	back.mesh = _void_mesh(m)
	var dark := StandardMaterial3D.new()
	dark.albedo_color = Color(str(portal.get("void_color", "#07080b")))
	dark.roughness = 1.0
	dark.cull_mode = BaseMaterial3D.CULL_DISABLED
	back.material_override = dark
	back.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	back.position.z = m["depth"] * float(portal.get("void_inset", 0.35))
	add_child(back)
	if bool(portal.get("collide", true)):
		_build_collision(m)


## Piliers solides (couche 1) : le héros ne les traverse pas, une apparition n'y tombe pas. La tête est hors d'atteinte.
func _build_collision(m: Dictionary) -> void:
	var sb := StaticBody3D.new()
	sb.name = "Pillars"
	sb.collision_layer = 1
	sb.collision_mask = 0
	var margin := float(portal.get("plinth_margin", 0.15))
	for side: float in [-1.0, 1.0]:
		var shape := CollisionShape3D.new()
		var box := BoxShape3D.new()
		box.size = Vector3(m["pillar_w"] + margin * 2.0, m["spring"], m["depth"] + margin * 2.0)
		shape.shape = box
		shape.position = Vector3(side * m["pillar_x"], m["spring"] * 0.5, 0.0)
		sb.add_child(shape)
	add_child(sb)


## Maçonnerie d'un seul tenant : socles, piliers, impostes, tête cintrée à écoinçons pleins, clé, corniche.
func _stone_mesh(m: Dictionary) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var half: float = m["half"]
	var pw: float = m["pillar_w"]
	var d: float = m["depth"]
	var spring: float = m["spring"]
	var plinth_h := float(portal.get("plinth_height", 0.5))
	var plinth_m := float(portal.get("plinth_margin", 0.15))
	var impost_h := float(portal.get("impost_height", 0.35))
	var impost_m := float(portal.get("impost_margin", 0.12))
	for side: float in [-1.0, 1.0]:
		var x: float = side * m["pillar_x"]
		_box(st, Vector3(x, plinth_h * 0.5, 0.0), Vector3(pw * 0.5 + plinth_m, plinth_h * 0.5, d * 0.5 + plinth_m))
		_box(st, Vector3(x, spring * 0.5, 0.0), Vector3(pw * 0.5, spring * 0.5, d * 0.5))
		_box(st, Vector3(x, spring - impost_h * 0.5, 0.0), Vector3(pw * 0.5 + impost_m, impost_h * 0.5, d * 0.5 + impost_m))
	_head(st, half, m["outer"], spring, m["head_top"], d)
	var key_w := float(portal.get("keystone_width", 0.7))
	var key_h := float(portal.get("keystone_height", 1.0))
	var key_out := float(portal.get("keystone_out", 0.12))
	_box(st, Vector3(0.0, m["top"] + key_h * 0.3, 0.0), Vector3(key_w * 0.5, key_h * 0.5, d * 0.5 + key_out))
	var corn_h := float(portal.get("cornice_height", 0.45))
	var corn_m := float(portal.get("cornice_margin", 0.2))
	_box(st, Vector3(0.0, m["head_top"] + corn_h * 0.5, 0.0), Vector3(m["outer"] + corn_m, corn_h * 0.5, d * 0.5 + corn_m))
	st.generate_normals()
	return st.commit()


## Tête du portail : de l'intrados en plein cintre (rayon `half`, centré à `spring`) jusqu'au rectangle extérieur
## (`outer` × `head_top`) ; faces avant et arrière, intrados, dessus et flancs.
func _head(st: SurfaceTool, half: float, outer: float, spring: float, head_top: float, d: float) -> void:
	var steps := int(portal.get("arch_steps", 16))
	var zf := -d * 0.5
	var zb := d * 0.5
	var inner: Array[Vector2] = []
	var rim: Array[Vector2] = []
	for k in steps + 1:
		var ang := PI - PI * float(k) / steps   # de la gauche (π) à la droite (0) en passant par le haut
		var dir := Vector2(cos(ang), sin(ang))
		inner.append(Vector2(dir.x * half, spring + dir.y * half))
		rim.append(_to_rect(dir, outer, head_top - spring) + Vector2(0.0, spring))
	for k in steps:
		var a := inner[k]
		var b := inner[k + 1]
		var ra := rim[k]
		var rb := rim[k + 1]
		# faces avant (-Z) et arrière (+Z)
		_quad(st, Vector3(a.x, a.y, zf), Vector3(b.x, b.y, zf), Vector3(rb.x, rb.y, zf), Vector3(ra.x, ra.y, zf), Vector3.FORWARD)
		_quad(st, Vector3(a.x, a.y, zb), Vector3(ra.x, ra.y, zb), Vector3(rb.x, rb.y, zb), Vector3(b.x, b.y, zb), Vector3.BACK)
		# intrados (tourné vers le centre de l'arc)
		var mid := (a + b) * 0.5
		var n_in := Vector3(-mid.x, spring - mid.y, 0.0).normalized()
		_quad(st, Vector3(a.x, a.y, zf), Vector3(a.x, a.y, zb), Vector3(b.x, b.y, zb), Vector3(b.x, b.y, zf), n_in)
	# dessus et flancs de la tête
	_quad(st, Vector3(-outer, head_top, zf), Vector3(outer, head_top, zf), Vector3(outer, head_top, zb), Vector3(-outer, head_top, zb), Vector3.UP)
	for side: float in [-1.0, 1.0]:
		var x := side * outer
		_quad(st, Vector3(x, spring, zf), Vector3(x, head_top, zf), Vector3(x, head_top, zb), Vector3(x, spring, zb), Vector3(side, 0.0, 0.0))


## Point du rectangle (demi-largeur `hx`, hauteur `hy` au-dessus de la naissance) atteint par le rayon `dir`.
static func _to_rect(dir: Vector2, hx: float, hy: float) -> Vector2:
	var tx := hx / absf(dir.x) if absf(dir.x) > 0.0001 else INF
	var ty := hy / dir.y if dir.y > 0.0001 else INF
	return dir * minf(tx, ty)


## Fond sombre : la forme de l'ouverture (rectangle + demi-disque), légèrement en retrait.
func _void_mesh(m: Dictionary) -> ArrayMesh:
	var half: float = m["half"]
	var spring: float = m["spring"]
	var steps := int(portal.get("arch_steps", 16))
	var outline: Array[Vector2] = [Vector2(-half, 0.0)]
	for k in steps + 1:
		var ang := PI - PI * float(k) / steps
		outline.append(Vector2(cos(ang) * half, spring + sin(ang) * half))
	outline.append(Vector2(half, 0.0))
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var c := Vector2(0.0, spring * 0.5)
	for i in outline.size():
		var a := outline[i]
		var b := outline[(i + 1) % outline.size()]
		for p: Vector2 in [c, a, b]:
			st.add_vertex(Vector3(p.x, p.y, 0.0))
	st.generate_normals()
	return st.commit()


## Pavé centré en `c`, demi-dimensions `h`.
static func _box(st: SurfaceTool, c: Vector3, h: Vector3) -> void:
	var p := func(x: float, y: float, z: float) -> Vector3: return c + Vector3(x * h.x, y * h.y, z * h.z)
	_quad(st, p.call(-1, -1, -1), p.call(1, -1, -1), p.call(1, 1, -1), p.call(-1, 1, -1), Vector3.FORWARD)
	_quad(st, p.call(1, -1, 1), p.call(-1, -1, 1), p.call(-1, 1, 1), p.call(1, 1, 1), Vector3.BACK)
	_quad(st, p.call(-1, -1, 1), p.call(-1, -1, -1), p.call(-1, 1, -1), p.call(-1, 1, 1), Vector3.LEFT)
	_quad(st, p.call(1, -1, -1), p.call(1, -1, 1), p.call(1, 1, 1), p.call(1, 1, -1), Vector3.RIGHT)
	_quad(st, p.call(-1, 1, -1), p.call(1, 1, -1), p.call(1, 1, 1), p.call(-1, 1, 1), Vector3.UP)


## Quadrilatère a-b-c-d tourné vers `n` : l'ordre des sommets est remis dans le sens des faces avant de Godot
## (horaire vu de devant), quel que soit l'ordre donné.
static func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3, n: Vector3) -> void:
	for tri: Array in [[a, b, c], [a, c, d]]:
		var p0: Vector3 = tri[0]
		var p1: Vector3 = tri[1]
		var p2: Vector3 = tri[2]
		if (p1 - p0).cross(p2 - p0).dot(n) > 0.0:
			var t := p1
			p1 = p2
			p2 = t
		st.add_vertex(p0)
		st.add_vertex(p1)
		st.add_vertex(p2)
