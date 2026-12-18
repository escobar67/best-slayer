extends Node3D
## Présentation du Fanal du Débordement : une tour-lanterne gothique (choix de Juan David du 2026-12-17, à la place du
## carottier du Fanal). Modèle Blender `prp_fanal.glb` (tools/blender/pvp/build_fanal.py). Deux lumières vont
## l'une vers l'autre, la partie se lit de loin et sans texte :
## - la FLAMME (PV) : sa nacelle glisse dans la tour. À 100 % elle brûle dans la lanterne au sommet, puis elle DESCEND
##   dans la cage de piliers à mesure que les PV baissent, plus petite et plus pâle ; aux derniers PV elle vacille ;
##   à 0 elle s'éteint au pied. Les vitraux se fendent puis tombent, les pinacles cassent, la flèche penche ;
## - la FAILLE (pression de la moitié) : des veines violettes montent dans la pierre, du socle vers la lanterne, par
##   crans ; les tablettes de runes des contreforts s'allument à 25, 50, 75 et 100 % ; au débordement tout pulse.
## Aucune règle ici : la structure (`fanal.gd`) pousse `set_pressure` et `set_health_ratio`, c'est tout.
## Réglages : `pvp.json > modes > debordement > fanal_look`. Matières : textures CC0 de `assets/textures/pbr/`.
##
## Exemple :
##   var look := FanalLook.new()
##   add_child(look)
##   look.build(cfg)
##   look.set_pressure(0.5)        # la Faille monte à mi-tour
##   look.set_health_ratio(0.4)    # la flamme descend sous le deuxième bandeau, vitraux brisés

const DangerPalette := preload("res://src/core/danger_palette.gd")
const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")
const MATTER_SHADER := preload("res://assets/shaders/fanal_matiere.gdshader")
const GLASS_SHADER := preload("res://assets/shaders/fanal_verre.gdshader")
const PAINTED_FLAME_SHADER := preload("res://assets/shaders/fanal_flamme_peinte.gdshader")
const FLAME_SHADER := preload("res://assets/shaders/fanal_flamme.gdshader")
const LIGHT_POOL_SHADER := preload("res://assets/shaders/fx_light_pool.gdshader")
const DEFAULT_MODEL := "res://assets/models/pvp/prp_fanal.glb"
const PBR := "res://assets/textures/pbr/"
## Textures CC0 de chaque matière du modèle (dossier de `assets/textures/pbr/`).
## Par défaut ; `fanal_look > materials > <matière> > tex` l'emporte (matières scannées du 2026-12-18).
const MATERIAL_TEXTURES := {"pierre": "pierre_blocs_medievaux", "fonte": "porte_fer_forge", "cuivre": "cuivre_patine",
	"acier": "metal_plaques_rouille", "deblais": "debris_briques", "jauge": "pierre_blocs_medievaux"}

## Réglages (`fanal_look`).
var cfg: Dictionary = {}
## Pression demandée (monstres vivants / seuil de débordement).
var pressure := 0.0
## PV restants (0 à 1).
var health_ratio := 1.0
## Cran courant de la Faille (0 à `rift_notches`).
var notch := 0
## Nombre de vitraux tombés ou pendants.
var torn := 0
## Vrai une fois le Fanal tombé (flamme éteinte).
var collapsed := false
## Vitraux, dans l'ordre où ils cèdent.
var panes: Array[Node3D] = []

var _static: Node3D
var _cradle: Node3D
var _spire: Node3D
## Tête de la tour (lanterne, vitraux, flèche) : pivot au plancher de la lanterne, elle penche quand le Fanal tombe.
var _head: Node3D
var _flame_root: Node3D
var _flame_core: MeshInstance3D
var _flame_halo: MeshInstance3D
var _flame_glow: MeshInstance3D
var _flame_light: OmniLight3D
var _rift_light: OmniLight3D
## Flaque de lumière violette au pied de la tour (fx_light_pool : jamais un anneau) et sa lumière rasante.
var _rift_pool: MeshInstance3D
var _rift_ground: OmniLight3D
var _mats := {}
var _pane_rest: Array[Transform3D] = []
var _pane_t: Array[float] = []
var _pinnacles: Array[Node3D] = []
var _pin_rest: Array[Transform3D] = []
var _pin_t: Array[float] = []
var _spire_rest := Transform3D.IDENTITY
var _lean_t := 0.0
var _gauge_glow: Array[float] = []
var _rift_h := 0.0
var _flame_y := 0.0
var _jolt := 0.0
var _flash := 0.0
var _time := 0.0
var _collapse_t := 0.0
var _ruin_mats: Array[ShaderMaterial] = []
var _soot_mats: Array[ShaderMaterial] = []
var _extras: Array[OmniLight3D] = []
var _flame_tongues: MeshInstance3D
var _sparks: CPUParticles3D
var _plume: CPUParticles3D
var _smokes: Array[CPUParticles3D] = []
var _column: CPUParticles3D
var _burst: CPUParticles3D
## Éboulis au pied de la tour tombée (`collapse_rubble`) et leur taille finale.
var _rubble: Array[MeshInstance3D] = []
var _rubble_size: Array[Vector3] = []


# --- Règles d'aspect (pures, testées) -------------------------------------------------------------

## Pose finale de la flèche tombée, dans le repère de la tour (`collapse_spire_rest`) : base à `dist_m` du centre
## dans la direction `dir_deg` (0 = +X, sens trigonométrique vu de dessus), couchée sur un flanc (axe relevé de
## `rise_deg`, le demi-angle du cône), enfoncée de `sink_m`, roulée de `roll_deg`.
## Exemple : dist 4,2, rise 34°, base_r 1,8 → centre de la base à 1,8 × cos 34° − sink au-dessus du sol.
static func fallen_spire_xf(c: Dictionary) -> Transform3D:
	var r: Dictionary = c.get("collapse_spire_rest", {})
	var a := deg_to_rad(float(r.get("dir_deg", 40.0)))
	var out := Vector3(cos(a), 0.0, -sin(a))
	var rise := deg_to_rad(float(r.get("rise_deg", 34.0)))
	var axis := (out * cos(rise) + Vector3.UP * sin(rise)).normalized()
	# base du cône : le flanc inférieur touche le sol, centre de la base à rayon × cos(rise)
	var h := float(r.get("base_r_m", 1.8)) * cos(rise) - float(r.get("sink_m", 0.2))
	var side := axis.cross(Vector3.UP).normalized()
	var b := Basis(side, axis, side.cross(axis)).orthonormalized()
	b = Basis(axis, deg_to_rad(float(r.get("roll_deg", 20.0)))) * b
	return Transform3D(b, out * float(r.get("dist_m", 4.2)) + Vector3.UP * h)


## Hauteur (m) atteinte par la Faille au cran `p_notch`. Exemple (0,5 → 7,2 m, 10 crans) : cran 5 → 3,85 m.
static func notch_height(p_notch: int, c: Dictionary) -> float:
	var n := maxi(1, int(c.get("rift_notches", 10)))
	return lerpf(float(c.get("rift_min_m", 0.5)), float(c.get("rift_max_m", 7.2)), clampf(float(p_notch) / float(n), 0.0, 1.0))


## Cran visé pour `p_pressure`, depuis le cran `current` : monte dès qu'un cran est franchi, ne redescend que
## `notch_hysteresis` cran plus bas (pas de va-et-vient quand un monstre meurt et qu'un autre arrive). Pure.
## Exemple (10 crans, hystérésis 0,35) : pression 0,52 depuis 4 → 5 ; pression 0,48 depuis 5 → 5 ; 0,44 depuis 5 → 4.
static func notch_for(p_pressure: float, current: int, c: Dictionary) -> int:
	var n := maxi(1, int(c.get("rift_notches", 10)))
	var x := clampf(p_pressure, 0.0, 1.0) * float(n)
	var up := floori(x + 0.0001)
	if up > current:
		return mini(up, n)
	var down := ceili(x + float(c.get("notch_hysteresis", 0.35)) - 0.0001) - 1
	return clampi(down, 0, current) if down < current else current


## Hauteur visée (m) de la Faille pour une pression, sans hystérésis. Exemple : 0 → 0,5 m, ≥ 1 → 7,2 m (la lanterne).
static func rift_height(p_pressure: float, c: Dictionary) -> float:
	return notch_height(notch_for(p_pressure, 0, c), c)


## Hauteur (m) où brûle la flamme pour ce niveau de PV : `flame_max_m` (dans la lanterne) à 100 %, `flame_min_m` (au
## pied de la cage) juste avant 0. Exemple (1,25 → 7,75 m) : 100 % → 7,75 ; 50 % → 4,5 ; 20 % → 2,55.
static func flame_height(p_health_ratio: float, c: Dictionary) -> float:
	return lerpf(float(c.get("flame_min_m", 1.25)), float(c.get("flame_max_m", 7.75)), clampf(p_health_ratio, 0.0, 1.0))


## Taille de la flamme (facteur) : de `flame_size[0]` aux derniers PV à `flame_size[1]` à 100 %.
static func flame_size(p_health_ratio: float, c: Dictionary) -> float:
	var s: Array = c.get("flame_size", [0.55, 1.0])
	return lerpf(float(s[0]), float(s[1]), clampf(p_health_ratio, 0.0, 1.0))


## Vacillement de la flamme (0 à 1) : nul au-dessus de `gutter_below` de PV, plein à 0.
## Exemple (0,25) : 50 % → 0 ; 12,5 % → 0,5 ; 0 % → 1.
static func gutter(p_health_ratio: float, c: Dictionary) -> float:
	var g := maxf(float(c.get("gutter_below", 0.25)), 0.001)
	return clampf((g - p_health_ratio) / g, 0.0, 1.0)


## Usure (0 = intacte, 1 = ruine) : 0 au-dessus de `wear_start` de PV, 1 sous `wear_full`.
## Exemple (0,9 → 0,15) : 100 % → 0 ; 40 % → 0,67 ; 0 % → 1.
static func wear(p_health_ratio: float, c: Dictionary) -> float:
	var a := float(c.get("wear_start", 0.9))
	var b := float(c.get("wear_full", 0.15))
	return clampf((a - p_health_ratio) / maxf(a - b, 0.001), 0.0, 1.0)


## Nombre de vitraux tombés sur `count` pour ce niveau de PV. Exemple (16 vitraux) : 100 % → 0, 40 % → 11, 0 % → 16.
static func torn_panes(p_health_ratio: float, count: int, c: Dictionary) -> int:
	return clampi(roundi(wear(p_health_ratio, c) * float(count)), 0, count)


## Nombre de foyers de fumée allumés (seuils de PV `smoke_at`). Exemple ([0,75 ; 0,5 ; 0,25]) : 40 % → 2.
static func smoke_level(p_health_ratio: float, c: Dictionary) -> int:
	var n := 0
	for at: Variant in c.get("smoke_at", [0.75, 0.5, 0.25]):
		if p_health_ratio <= float(at):
			n += 1
	return n


## Nombre de tablettes de runes allumées pour une Faille à `rift_m` m : une par fraction `gauge_at` de sa course.
## Exemple (0,5 → 7,2 m ; 25, 50, 75, 100 %) : 3,85 m → 2 ; 7,2 m → 4.
static func gauge_lit(rift_m: float, c: Dictionary) -> int:
	var lo := float(c.get("rift_min_m", 0.5))
	var hi := float(c.get("rift_max_m", 7.2))
	var n := 0
	for f: Variant in c.get("gauge_at", [0.25, 0.5, 0.75, 1.0]):
		if rift_m >= lerpf(lo, hi, float(f)) - 0.01:
			n += 1
	return n


## Vrai quand la moitié déborde (pression ≥ 1) : état distinct du simple « 100 % » (pulsation, panache).
static func is_overflowing(p_pressure: float) -> bool:
	return p_pressure >= 1.0


## Palier de silhouette pour ce niveau de PV (seuils `silhouette_at`) : 0 intacte, 1 un pinacle brisé, 2 deux, 3 la
## flèche penche en plus. Exemple ([0,75 ; 0,5 ; 0,25]) : 60 % → 1 ; 20 % → 3.
static func silhouette_stage(p_health_ratio: float, c: Dictionary) -> int:
	var n := 0
	for at: Variant in c.get("silhouette_at", [0.75, 0.5, 0.25]):
		if p_health_ratio <= float(at):
			n += 1
	return n


## Énergie des veines de la Faille : de `faille_energy[0]` (pression 0) à `[1]` (débordement).
static func faille_energy(p_pressure: float, c: Dictionary) -> float:
	var e: Array = c.get("faille_energy", [0.4, 2.6])
	return lerpf(float(e[0]), float(e[1]), clampf(p_pressure, 0.0, 1.0))


# --- Construction ----------------------------------------------------------------------------------

## Charge le modèle et pose matières, flamme, lumières et particules. Faux si le modèle manque (rien n'est construit).
func build(p_cfg: Dictionary) -> bool:
	cfg = p_cfg
	name = "Fanal"
	# Tour plus haute que les remparts (juge extérieur du 2026-12-18) : échelle du modèle, la collision suit `layout`
	var ls: Array = cfg.get("look_scale", [1.0, 1.0, 1.0])
	scale = Vector3(float(ls[0]), float(ls[1]), float(ls[2]))
	var path := str(cfg.get("model", DEFAULT_MODEL))
	if not ResourceLoader.exists(path):
		push_warning("Fanal : modèle absent (%s)" % path)
		return false
	var scene := (load(path) as PackedScene).instantiate() as Node3D
	_static = Node3D.new()
	_static.name = "Fixe"
	add_child(_static)
	var pane_nodes := {}
	for child: Node in scene.get_children():
		var mi := child as MeshInstance3D
		if mi == null:
			continue
		var n := str(child.name)
		scene.remove_child(mi)
		mi.owner = null
		_dress(mi)
		if n.begins_with("vitre_"):
			mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			pane_nodes[n] = mi
		_static.add_child(mi)
	scene.free()
	_cradle = _static.get_node_or_null("nacelle") as Node3D
	_tower_ruin()
	# Tête : lanterne, vitraux et flèche sous un pivot posé au plancher de la lanterne
	_head = Node3D.new()
	_head.name = "Tete"
	_head.position = Vector3(0.0, float(cfg.get("lantern_floor_m", 7.0)), 0.0)
	_static.add_child(_head)
	for hn: Node in _static.get_children():
		var hs := str(hn.name)
		if hs == "lanterne" or hs == "fleche" or hs.begins_with("vitre_"):
			_reparent(hn as Node3D, _head)
	_spire = _head.get_node_or_null("fleche") as Node3D
	if _spire != null:
		_spire_rest = _spire.transform
		_spire_shell()
	_head_soot()
	for i in 8:
		var cb := _static.get_node_or_null("contrefort_%d" % i) as Node3D
		if cb == null:
			break
		var pin := _static.get_node_or_null("pinacle_%d" % i) as Node3D
		if pin != null:
			_pinnacles.append(pin)
			_pin_rest.append(pin.transform)
			_pin_t.append(0.0)
		for level in 4:
			var g := _static.get_node_or_null("jauge_%d_%d" % [i, level]) as Node3D
			if g != null:
				_reparent(g, cb)
	_gauge_glow.resize(4)
	_gauge_glow.fill(0.0)
	# Ordre où les vitraux cèdent : fixe, bien réparti (un sur trois autour de la lanterne, rang haut d'abord)
	var names := pane_nodes.keys()
	names.sort()
	var step := 3
	for i in names.size():
		var n: String = names[(i * step) % names.size()] if names.size() % step != 0 else names[i]
		panes.append(pane_nodes[n])
		_pane_rest.append((pane_nodes[n] as Node3D).transform)
		_pane_t.append(0.0)
	_rift_h = notch_height(0, cfg)
	_flame_y = flame_height(health_ratio, cfg)
	_build_flame()
	_build_lights()
	_build_particles()
	_build_rubble()
	_apply()
	return true


## Pans pleins de la flèche (`spire_shell` : rayon de base, hauteur, côtés), sous les arêtiers du modèle : les faces du
## cône du GLB ne se voyaient que de l'intérieur, la flèche se lisait en squelette (et en éventail de tiges, tombée).
func _spire_shell() -> void:
	var sh: Dictionary = cfg.get("spire_shell", {})
	if sh.is_empty():
		return
	var mi := MeshInstance3D.new()
	mi.name = "Pans"
	mi.mesh = shell_mesh(float(sh.get("base_r_m", 1.75)), float(sh.get("top_r_m", 0.05)),
		float(sh.get("height_m", 2.67)), int(sh.get("sides", 8)), deg_to_rad(float(sh.get("turn_deg", 22.5))))
	# pierre de la tour, veines rares (`rift_mask`) : tombée, la flèche ne fait pas une seconde tache violette
	var m := (_material("pierre") as ShaderMaterial).duplicate() as ShaderMaterial
	m.set_shader_parameter("rift_mask", float(sh.get("rift_mask", 0.2)))
	_mats["pierre_fleche"] = m
	# pans en ardoise (`spire_shell.material`, juge v11 : tombée, la flèche se lisait en dalle de pierre) ; les
	# arêtiers du modèle gardent la pierre
	var pm := m
	if sh.has("material"):
		pm = (_material(str(sh["material"])) as ShaderMaterial).duplicate() as ShaderMaterial
		pm.set_shader_parameter("rift_mask", float(sh.get("rift_mask", 0.2)))
		_mats["%s_fleche" % str(sh["material"])] = pm
	mi.material_override = pm
	_spire.add_child(mi)
	# toute la pierre de la flèche prend ces veines rares (juge v7 : tombée, elle faisait une 2e tache violette)
	var sm := _spire as MeshInstance3D
	if sm != null:
		for i in sm.mesh.get_surface_count():
			if sm.get_surface_override_material(i) == _mats.get("pierre"):
				sm.set_surface_override_material(i, m)


## Matières propres au fût (`tour` du modèle) : seules elles portent la cassure de la ruine (`ruin_cut`), la lanterne
## et la flèche gardent les matières communes.
func _tower_ruin() -> void:
	var tower := _static.get_node_or_null("tour") as MeshInstance3D
	if tower == null or not cfg.has("collapse_ruin_m"):
		return
	for i in tower.mesh.get_surface_count():
		var src := tower.get_surface_override_material(i) as ShaderMaterial
		if src == null or src.shader != MATTER_SHADER:
			continue
		var key := ""
		for k: String in _mats:
			if _mats[k] == src:
				key = k
		var m := src.duplicate() as ShaderMaterial
		_mats["%s_fut" % key] = m
		_ruin_mats.append(m)
		tower.set_surface_override_material(i, m)


## Matières propres à la tête (lanterne, flèche) pour la suie de la tour tombée (`collapse_soot`) : le reste de la
## tour garde sa pierre claire.
func _head_soot() -> void:
	if _head == null or not cfg.has("collapse_soot"):
		return
	var copies := {}
	for mi: MeshInstance3D in _head.find_children("*", "MeshInstance3D", true, false):
		if mi.mesh == null or mi.name.begins_with("vitre"):
			continue
		for i in mi.mesh.get_surface_count():
			var src := mi.get_surface_override_material(i) as ShaderMaterial
			if src == null or src.shader != MATTER_SHADER:
				continue
			if not copies.has(src):
				var key := ""
				for k: String in _mats:
					if _mats[k] == src:
						key = k
				var m := src.duplicate() as ShaderMaterial
				copies[src] = m
				if key != "":
					_mats["%s_tete" % key] = m
				_soot_mats.append(m)
			mi.set_surface_override_material(i, copies[src])


## Cône à facettes (pans plats, base fermée) dont les UV sont en mètres le long de chaque pan, comme la pierre du
## modèle : la texture garde son grain (un CylinderMesh étalait 1 UV sur tout le tour, pan lisse « en voile »).
static func shell_mesh(r0: float, r1: float, h: float, sides: int, turn: float) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var n := maxi(sides, 3)
	var edge := 2.0 * r0 * sin(PI / float(n))
	var slant := sqrt(h * h + (r0 - r1) * (r0 - r1))
	for k in n:
		var a0 := turn + TAU * float(k) / float(n)
		var a1 := turn + TAU * float(k + 1) / float(n)
		var b0 := Vector3(cos(a0) * r0, 0.0, sin(a0) * r0)
		var b1 := Vector3(cos(a1) * r0, 0.0, sin(a1) * r0)
		var t0 := Vector3(cos(a0) * r1, h, sin(a0) * r1)
		var t1 := Vector3(cos(a1) * r1, h, sin(a1) * r1)
		var nrm := (t0 - b0).cross(b1 - b0).normalized()
		if nrm.dot(b0 + b1) < 0.0:
			nrm = -nrm
		var u0 := float(k) * edge
		var inset := (edge - 2.0 * r1 * sin(PI / float(n))) * 0.5
		var quad := [[b0, Vector2(u0, slant)], [b1, Vector2(u0 + edge, slant)], [t1, Vector2(u0 + edge - inset, 0.0)],
			[b0, Vector2(u0, slant)], [t1, Vector2(u0 + edge - inset, 0.0)], [t0, Vector2(u0 + inset, 0.0)]]
		# sens des triangles : face vers l'extérieur (le culling arrière garde le côté vu)
		var tri_n := (quad[1][0] as Vector3 - quad[0][0] as Vector3).cross(quad[2][0] as Vector3 - quad[0][0] as Vector3)
		if tri_n.dot(nrm) > 0.0:
			quad = [quad[0], quad[2], quad[1], quad[3], quad[5], quad[4]]
		for v: Array in quad:
			st.set_normal(nrm)
			st.set_color(Color(0.0, 1.0, 0.0))
			st.set_uv(v[1])
			st.add_vertex(v[0])
		# base fermée (vue à la chute)
		var tb := [Vector3.ZERO, b0, b1]
		if (b0 - Vector3.ZERO).cross(b1 - Vector3.ZERO).dot(Vector3.DOWN) > 0.0:
			tb = [Vector3.ZERO, b1, b0]
		for v: Vector3 in tb:
			st.set_normal(Vector3.DOWN)
			st.set_color(Color(0.0, 1.0, 0.0))
			st.set_uv(Vector2(v.x, v.z))
			st.add_vertex(v)
	st.index()
	return st.commit()


## Éboulis de la chute (`collapse_rubble` : [x, z, taille m] dans le repère de la tour), cachés tant qu'elle tient.
## Blocs de pierre de la tour, orientés par leur rang (sans hasard).
func _build_rubble() -> void:
	var list: Array = cfg.get("collapse_rubble", [])
	for i in list.size():
		var e: Array = list[i]
		var mi := MeshInstance3D.new()
		mi.name = "Eboulis_%d" % i
		var bm := BoxMesh.new()
		bm.size = Vector3(1.0, 0.62, 0.8)
		mi.mesh = bm
		mi.material_override = _material("pierre")
		var sz := float(e[2])
		mi.position = Vector3(float(e[0]), sz * 0.22, float(e[1]))
		mi.rotation = Vector3(0.35 * sin(i * 2.1), i * 1.37, 0.4 * cos(i * 1.7))
		mi.visible = false
		add_child(mi)
		_rubble.append(mi)
		_rubble_size.append(Vector3.ONE * sz)


static func _reparent(node: Node3D, to: Node3D) -> void:
	var world := node.transform
	node.get_parent().remove_child(node)
	to.add_child(node)
	node.transform = to.transform.affine_inverse() * world


## Pression de la moitié (monstres vivants / seuil) : la Faille suit par crans.
func set_pressure(p_ratio: float) -> void:
	pressure = maxf(p_ratio, 0.0)


## PV restants (0 à 1) : la flamme descend, les vitraux cèdent. `snap` : état posé d'un coup (captures et tests).
func set_health_ratio(p_ratio: float, snap := false) -> void:
	health_ratio = clampf(p_ratio, 0.0, 1.0)
	torn = torn_panes(health_ratio, panes.size(), cfg)
	if snap:
		for i in panes.size():
			_pane_t[i] = 1.0 if i < torn else 0.0
		var stage := silhouette_stage(health_ratio, cfg)
		for i in _pin_t.size():
			_pin_t[i] = 1.0 if _pinnacle_broken(i, stage) else 0.0
		_lean_t = 1.0 if stage >= 3 else 0.0
		_flame_y = flame_height(health_ratio, cfg)


## Vrai si le pinacle du contrefort `index` est brisé au palier `stage` (ordre `silhouette_pinnacles`).
func _pinnacle_broken(index: int, stage: int) -> bool:
	var order: Array = cfg.get("silhouette_pinnacles", [1, 2])
	for k in mini(stage, order.size()):
		if int(order[k]) == index:
			return true
	return false


## Coup d'un héros adverse : la flamme se couche et crache des escarbilles pâles (jamais un éclat blanc plein).
func hit() -> void:
	_flash = 1.0
	if _burst != null:
		_burst.position = Vector3(0.0, _flame_y + 0.3, 0.0)
		_burst.restart()
		_burst.emitting = true


## Le Fanal tombe : la flamme s'éteint, la nacelle chute au pied, la flèche bascule. `snap` : pose finale d'un coup.
func collapse(snap := false) -> void:
	if collapsed:
		return
	collapsed = true
	_collapse_t = 1.0 if snap else 0.0
	if snap:
		_pin_t.fill(1.0)


## Hauteur actuelle (m) de la flamme (de sa nacelle) au-dessus du sol.
func flame_y() -> float:
	return _flame_y


## Hauteur actuelle (m) atteinte par la Faille sur la tour.
func rift_y() -> float:
	return _rift_h


## Vrai si le vitrail `index` (ordre où ils cèdent) est tombé ou pend.
func is_pane_torn(index: int) -> bool:
	return index < torn


## Vrai si la flamme brûle encore.
func is_lit() -> bool:
	return _flame_root != null and _flame_root.visible


func _process(delta: float) -> void:
	tick(delta)


## Avance l'animation de `delta` s (appelé par `_process` ; direct dans les tests et les captures).
func tick(delta: float) -> void:
	if _static == null:
		return
	_time += delta
	_flash = maxf(0.0, _flash - delta * 2.5)
	_jolt = maxf(0.0, _jolt - delta / maxf(float(cfg.get("jolt_s", 0.45)), 0.01))
	if collapsed:
		_collapse_t = minf(1.0, _collapse_t + delta / maxf(float(cfg.get("collapse_s", 1.6)), 0.01))
	else:
		var next := notch_for(pressure, notch, cfg)
		if next > notch:
			_jolt = 1.0
		notch = next
		var rate := (float(cfg.get("rift_max_m", 7.2)) - float(cfg.get("rift_min_m", 0.5))) / maxf(
			float(cfg.get("notch_rise_s", 0.4)) * float(cfg.get("rift_notches", 10)), 0.01)
		_rift_h = move_toward(_rift_h, notch_height(notch, cfg), delta * rate)
		_flame_y = move_toward(_flame_y, flame_height(health_ratio, cfg), delta * float(cfg.get("flame_speed_mps", 1.6)))
	for i in panes.size():
		_pane_t[i] = move_toward(_pane_t[i], 1.0 if i < torn else 0.0, delta / maxf(float(cfg.get("pane_fall_s", 0.7)), 0.01))
	var stage := silhouette_stage(health_ratio, cfg)
	var break_s := maxf(float(cfg.get("silhouette_break_s", 0.8)), 0.01)
	for i in _pin_t.size():
		_pin_t[i] = move_toward(_pin_t[i], 1.0 if (collapsed or _pinnacle_broken(i, stage)) else 0.0, delta / break_s)
	_lean_t = move_toward(_lean_t, 1.0 if stage >= 3 else 0.0, delta / break_s)
	var lit := gauge_lit(_rift_h, cfg)
	for level in _gauge_glow.size():
		_gauge_glow[level] = move_toward(_gauge_glow[level], 1.0 if (level < lit and not collapsed) else 0.0, delta * 4.0)
	_apply()


# --- Interne ---------------------------------------------------------------------------------------

func _apply() -> void:
	var k := clampf(pressure, 0.0, 1.0)
	var w := wear(health_ratio, cfg)
	var dead := _ease(_collapse_t)
	var over := is_overflowing(pressure) and not collapsed
	var pulse := 1.0 + (float(cfg.get("overflow_pulse", 0.4)) * sin(_time * TAU * float(cfg.get("overflow_pulse_hz", 1.6))) if over else 0.0)
	# Flamme : position (nacelle), taille, vacillement ; à l'effondrement la nacelle chute et la flamme s'éteint
	var fy := lerpf(_flame_y, float(cfg.get("collapse_cradle_m", 0.95)), dead)
	if _cradle != null:
		_cradle.position = Vector3(0.0, fy, 0.0)
	var g := gutter(health_ratio, cfg)
	var size := flame_size(health_ratio, cfg) * (1.0 - dead)
	var flick := 1.0 - g * (0.35 + 0.35 * sin(_time * 13.0) * sin(_time * 7.3))
	if _flame_root != null:
		_flame_root.position = Vector3(0.0, fy + 0.05, 0.0)
		_flame_root.scale = Vector3.ONE * maxf(size * (1.0 - 0.25 * _flash), 0.001)
		_flame_root.visible = size > 0.02
		for mi: MeshInstance3D in ([_flame_core, _flame_halo, _flame_tongues] if _flame_tongues != null else [_flame_core, _flame_halo]):
			var fm := mi.material_override as ShaderMaterial
			fm.set_shader_parameter("strength", clampf(flick, 0.0, 1.0))
			fm.set_shader_parameter("gutter", maxf(g, 0.6 * _flash))
		if _flame_glow != null:
			var gmat := (_flame_glow.mesh as QuadMesh).material as StandardMaterial3D
			gmat.albedo_color.a = float((cfg.get("flame", {}) as Dictionary).get("glow_alpha", 0.35)) * clampf(flick, 0.0, 1.0)
	if _flame_light != null:
		var le: Array = cfg.get("flame_light_energy", [1.4, 4.2])
		_flame_light.light_energy = lerpf(float(le[0]), float(le[1]), health_ratio) * flick * (1.0 - dead) * (1.0 - 0.3 * _flash)
		_flame_light.omni_range = float(cfg.get("flame_light_range_m", 13.0)) * lerpf(0.7, 1.0, health_ratio)
		_flame_light.position = Vector3(0.0, fy + 0.45, 0.0)
		_flame_light.visible = _flame_light.light_energy > 0.01
	# Vitraux : la flamme les allume quand elle est dans la lanterne ; fêlés, puis ils pendent ou tombent
	var in_lantern := clampf((fy - float(cfg.get("lantern_floor_m", 7.0)) + 0.6) / 0.9, 0.0, 1.0) * (1.0 - dead)
	if _mats.has("verre"):
		var vm := _mats["verre"] as ShaderMaterial
		vm.set_shader_parameter("glow", in_lantern * flick * 0.9 + 0.1 * (1.0 - dead) * (1.0 - in_lantern))
		vm.set_shader_parameter("cracks", clampf(w * 1.3, 0.0, 1.0))
		# flamme sortie de la lanterne : verre terni, plus de reflets en X qui la font croire allumée (juge v7)
		vm.set_shader_parameter("dull", maxf(1.0 - in_lantern / 0.6, dead))
		vm.set_shader_parameter("flame_pos", to_global(Vector3(0.0, fy + 0.5, 0.0)) if is_inside_tree() else Vector3(0.0, fy + 0.5, 0.0))
	var hang_every := maxi(2, int(cfg.get("pane_hang_every", 3)))
	for i in panes.size():
		var t := _pane_t[i]
		var p := panes[i]
		if t <= 0.0:
			p.transform = _pane_rest[i]
			p.visible = true
			continue
		var hangs := i % hang_every == 0
		var open := deg_to_rad(float(cfg.get("pane_hang_deg", 50.0)) if hangs else 80.0) * _ease(minf(t * 1.6, 1.0))
		var xf := _pane_rest[i] * Transform3D(Basis(Vector3(0, 0, 1), open) * Basis(Vector3(0, 1, 0), (0.3 if i % 2 == 0 else -0.25) * _ease(t)), Vector3.ZERO)
		if not hangs:
			var fall := maxf(0.0, t - 0.4) / 0.6
			xf.origin += Vector3(0.0, -7.0 * fall * fall, 0.0) + _pane_rest[i].basis.x * 0.9 * fall
		p.transform = xf
		p.visible = hangs or t < 1.0
	# Silhouette : pinacles brisés (ils basculent vers l'extérieur et tombent), flèche qui penche puis s'abat
	for i in _pinnacles.size():
		var t := _ease(_pin_t[i])
		var tip := deg_to_rad(float(cfg.get("silhouette_pinnacle_deg", 95.0))) * _ease(minf(_pin_t[i] * 2.0, 1.0))
		# le pinacle finit posé au sol (`silhouette_pinnacle_rest_m` au-dessus des dalles), jamais en l'air
		var drop := maxf(_pin_rest[i].origin.y - float(cfg.get("silhouette_pinnacle_rest_m", 0.3)), 0.0) * t * t \
			if cfg.has("silhouette_pinnacle_rest_m") else float(cfg.get("silhouette_pinnacle_drop_m", 4.6)) * t * t
		_pinnacles[i].transform = _pin_rest[i] * Transform3D(Basis(Vector3(0, 0, 1), -tip) * Basis(Vector3(1, 0, 0), 0.4 * t),
			Vector3(0.9 * t, -drop, 0.2 * t))
	if _head != null:
		# Lanterne qui penche et s'affaisse sur la cage rompue quand le Fanal tombe (`collapse_head_drop_m`)
		var tilt := deg_to_rad(float(cfg.get("collapse_head_tilt_deg", 0.0))) * dead
		_head.basis = Basis(Vector3(0.35, 0, 1).normalized(), tilt)
		_head.position.y = float(cfg.get("lantern_floor_m", 7.0)) - float(cfg.get("collapse_head_drop_m", 0.0)) * dead
	for ml: OmniLight3D in _extras:
		ml.light_energy = float(ml.get_meta(&"base_energy")) * lerpf(1.0, float(ml.get_meta(&"dead_keep")), dead)
	# Ruine : la cassure du fût descend pendant la chute (`collapse_ruin_m` : de, à, en m au-dessus du sol)
	if not _ruin_mats.is_empty():
		var rr: Array = cfg.get("collapse_ruin_m", [12.0, 5.5])
		var cut := lerpf(float(rr[0]), float(rr[1]), dead) if dead > 0.001 else 1000.0
		for m: ShaderMaterial in _ruin_mats:
			m.set_shader_parameter("ruin_cut", cut)
	for m: ShaderMaterial in _soot_mats:
		m.set_shader_parameter("soot", float(cfg.get("collapse_soot", 0.0)) * dead)
	if _spire != null:
		var lean := deg_to_rad(float(cfg.get("silhouette_spire_lean_deg", 9.0))) * _ease(_lean_t)
		lean = maxf(lean, deg_to_rad(float(cfg.get("collapse_spire_tilt_deg", 38.0))) * dead)
		var sink := float(cfg.get("collapse_spire_drop_m", 1.2)) * dead
		# Toit arraché à la chute : la flèche glisse hors de la lanterne et finit à terre, couchée
		var throw: Array = cfg.get("collapse_spire_throw_m", [0.0, 0.0])
		var off := Vector3(float(throw[0]), 0.0, float(throw[1])) * dead
		_spire.transform = _spire_rest * Transform3D(Basis(Vector3(1, 0, 0.35).normalized(), lean), Vector3(0.0, -sink, 0.0))
		_spire.position += off
		# Fin de chute (juge v2) : la flèche finit d'UN bloc, couchée sur son flanc au sol, un peu enfoncée — jamais
		# plantée à moitié dans les dalles (ses arêtiers en éventail)
		if dead > 0.0 and _head != null and cfg.has("collapse_spire_rest"):
			var land := fallen_spire_xf(cfg)
			# repère réel de la tête (penchée et affaissée juste au-dessus) : la flèche finit au sol quoi qu'il arrive
			var to := _head.transform.affine_inverse() * land
			_spire.transform = _spire.transform.interpolate_with(to, _ease(clampf(dead * 1.4 - 0.4, 0.0, 1.0)))
	for i in _rubble.size():
		_rubble[i].visible = dead > 0.05
		_rubble[i].scale = _rubble_size[i] * _ease(clampf(dead * 1.6 - 0.6, 0.0, 1.0))
	# Faille : hauteur atteinte, énergie, pulsation au débordement ; tablettes de runes
	# Les veines restent sur le Fanal tombé (atténuées par `collapse_rift_keep`) : la pression ne s'efface pas à la mort
	var fe := faille_energy(pressure, cfg) * (1.0 - dead * (1.0 - float(cfg.get("collapse_rift_keep", 0.6)))) * (1.0 + 0.35 * _jolt) * pulse
	var ground := global_position.y if is_inside_tree() else 0.0
	for key: String in _mats:
		var m := _mats[key] as ShaderMaterial
		if m.shader != MATTER_SHADER:
			continue
		m.set_shader_parameter("rift_height", _rift_h)
		m.set_shader_parameter("ground_y", ground)
		m.set_shader_parameter("rift_energy", fe)
		m.set_shader_parameter("rift_pressure", k)
	for level in _gauge_glow.size():
		var gm := _mats.get("jauge%d" % level) as ShaderMaterial
		if gm != null:
			gm.set_shader_parameter("glow", _gauge_glow[level] * float(cfg.get("gauge_glow", 2.2)) * (pulse if over else 1.0))
	if _rift_light != null:
		var re: Array = cfg.get("rift_light_energy", [0.3, 2.4])
		_rift_light.light_energy = lerpf(float(re[0]), float(re[1]), k) * (1.0 - dead) * pulse
		_rift_light.position = Vector3(0.0, maxf(_rift_h - 0.8, 0.6), 0.0)
		_rift_light.visible = _rift_light.light_energy > 0.01
	var keep := 1.0 - dead * (1.0 - float(cfg.get("collapse_rift_keep", 0.6)))
	if _rift_pool != null:
		var pe: Array = cfg.get("rift_pool_energy", [0.0, 1.2])
		var pool_e := lerpf(float(pe[0]), float(pe[1]), k) * keep * pulse
		(_rift_pool.material_override as ShaderMaterial).set_shader_parameter("energy", pool_e)
		_rift_pool.visible = pool_e > 0.01
		# la flaque s'étend avec la pression (`rift_pool_grow` : part du rayon à pression 0 → 1)
		var grow: Array = cfg.get("rift_pool_grow", [1.0, 1.0])
		var gs := lerpf(float(grow[0]), float(grow[1]), k)
		_rift_pool.scale = Vector3(gs, 1.0, gs)
		if _rift_ground != null:
			_rift_ground.omni_range = (float(cfg.get("rift_pool_radius_m", 4.0)) + 1.0) * gs
	if _rift_ground != null:
		var ge: Array = cfg.get("rift_ground_light", [0.0, 3.0])
		_rift_ground.light_energy = lerpf(float(ge[0]), float(ge[1]), k) * keep * pulse
		_rift_ground.visible = _rift_ground.light_energy > 0.01
	if _plume != null:
		_plume.emitting = over
		_plume.position.y = _rift_h
	# Fumée : foyers aux seuils de PV, colonne dès le premier ; escarbilles de la flamme
	var lvl := maxi(smoke_level(health_ratio, cfg), _smokes.size() if collapsed else 0)
	for i in _smokes.size():
		_smokes[i].emitting = i < lvl
	if _column != null:
		_column.emitting = lvl > 0
	if _sparks != null:
		_sparks.emitting = not collapsed
		_sparks.position = Vector3(0.0, fy + 0.6 * size, 0.0)
		_sparks.speed_scale = 0.6 + 0.8 * health_ratio


static func _ease(t: float) -> float:
	return t * t * (3.0 - 2.0 * t)


## Pose la matière de chaque surface (nom du matériau Blender → `fanal_look.materials.<nom>`).
func _dress(mi: MeshInstance3D) -> void:
	for s in mi.mesh.get_surface_count():
		var src := mi.mesh.surface_get_material(s)
		var key := str(src.resource_name) if src != null else "pierre"
		if key == "jauge":
			key = "jauge%s" % str(mi.name).get_slice("_", 2)   # un matériau par niveau de tablette
		mi.set_surface_override_material(s, _material(key))


func _material(key: String) -> Material:
	if _mats.has(key):
		return _mats[key]
	var m := ShaderMaterial.new()
	var base := "jauge" if key.begins_with("jauge") else key
	var p: Dictionary = (cfg.get("materials", {}) as Dictionary).get(base, {})
	if key == "verre":
		m.shader = GLASS_SHADER
		m.set_shader_parameter("glow_color", Color(str(cfg.get("flame_core", "#FFF2DC"))))
	else:
		m.shader = MATTER_SHADER
		var dir := PBR + str(p.get("tex", MATERIAL_TEXTURES.get(base, "pierre_blocs_medievaux"))) + "/"
		for tex: String in ["albedo", "normal", "rough", "ao"]:
			if ResourceLoader.exists(dir + tex + ".jpg"):
				m.set_shader_parameter(tex + "_tex", load(dir + tex + ".jpg"))
		m.set_shader_parameter("rift_color", DangerPalette.role_color("rift"))
		if cfg.has("rim_color"):
			m.set_shader_parameter("rim_color", Color(str(cfg["rim_color"])))
			m.set_shader_parameter("rim_amount", float(cfg.get("rim_amount", 0.0)))
			m.set_shader_parameter("edge_glow", float(cfg.get("edge_glow", 0.0)))
		if base == "jauge":
			m.set_shader_parameter("glow_color", DangerPalette.role_color("rift"))
	for param: String in p:
		if param.begins_with("_") or param == "tex":
			continue
		var v: Variant = p[param]
		m.set_shader_parameter(param, Color(str(v)) if v is String else v)
	_mats[key] = m
	return m


func _flame_layer(radius: float, height: float, alpha: float, energy: float) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = 0.5
	sm.height = 1.0
	sm.radial_segments = 18
	sm.rings = 12
	mi.mesh = sm
	mi.scale = Vector3(radius * 2.0, height, radius * 2.0)
	mi.position.y = height * 0.5
	var fm := ShaderMaterial.new()
	fm.shader = FLAME_SHADER
	fm.set_shader_parameter("core_color", Color(str(cfg.get("flame_core", "#FFF2DC"))))
	fm.set_shader_parameter("edge_color", Color(str(cfg.get("flame_edge", "#BFD6EE"))))
	fm.set_shader_parameter("alpha_scale", alpha)
	fm.set_shader_parameter("energy", energy)
	mi.material_override = fm
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_flame_root.add_child(mi)
	return mi


func _build_flame() -> void:
	_flame_root = Node3D.new()
	_flame_root.name = "Flamme"
	add_child(_flame_root)
	var f: Dictionary = cfg.get("flame", {})
	_flame_halo = _flame_layer(float(f.get("halo_radius_m", 0.42)), float(f.get("halo_height_m", 1.35)),
		float(f.get("halo_alpha", 0.35)), float(f.get("halo_energy", 1.4)))
	_flame_halo.name = "Halo"
	_flame_core = _flame_layer(float(f.get("core_radius_m", 0.2)), float(f.get("core_height_m", 0.85)),
		float(f.get("core_alpha", 0.9)), float(f.get("core_energy", 3.0)))
	_flame_core.name = "Coeur"
	# Auréole : panneau additif doux autour de la flamme, pour qu'elle se lise de loin même à moitié cachée par les piliers
	_flame_glow = MeshInstance3D.new()
	_flame_glow.name = "Aureole"
	var q := QuadMesh.new()
	var gs := float(f.get("glow_size_m", 2.6))
	q.size = Vector2(gs, gs)
	var gm := StandardMaterial3D.new()
	gm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	gm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	gm.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	gm.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	gm.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	gm.disable_fog = true
	gm.albedo_texture = _spark_material().albedo_texture
	var edge := Color(str(cfg.get("flame_edge", "#BFD6EE")))
	gm.albedo_color = Color(edge, float(f.get("glow_alpha", 0.35)))
	q.material = gm
	_flame_glow.mesh = q
	_flame_glow.position.y = float(f.get("core_height_m", 0.85)) * 0.45
	_flame_glow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_flame_root.add_child(_flame_glow)
	# Langues peintes (juge v9 : la flamme se lisait en tube de néon) : panneau face caméra, `flame.painted`
	var pt: Dictionary = f.get("painted", {})
	if not pt.is_empty():
		_flame_tongues = MeshInstance3D.new()
		_flame_tongues.name = "Langues"
		var pq := QuadMesh.new()
		pq.size = Vector2.ONE
		_flame_tongues.mesh = pq
		var pw := float(pt.get("width_m", 0.9))
		var ph := float(pt.get("height_m", 1.7))
		_flame_tongues.scale = Vector3(pw, ph, pw)
		_flame_tongues.position.y = ph * 0.5 - float(pt.get("sink_m", 0.1))
		var pm := ShaderMaterial.new()
		pm.shader = PAINTED_FLAME_SHADER
		pm.set_shader_parameter("core_color", Color(str(cfg.get("flame_core", "#FFF2DC"))))
		pm.set_shader_parameter("edge_color", Color(str(cfg.get("flame_edge", "#BFD6EE"))))
		pm.set_shader_parameter("tip_color", Color(str(pt.get("tip_color", "#737A8C"))))
		pm.set_shader_parameter("energy", float(pt.get("energy", 1.6)))
		_flame_tongues.material_override = pm
		_flame_tongues.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_flame_root.add_child(_flame_tongues)


func _build_lights() -> void:
	_flame_light = OmniLight3D.new()
	_flame_light.name = "LueurFlamme"
	_flame_light.light_color = Color(str(cfg.get("flame_light_color", "#EEF0F2")))
	_flame_light.omni_attenuation = 1.2
	# ombres de la flamme : les piliers de la cage rayent le sol autour du Fanal (le geste du phare)
	_flame_light.shadow_enabled = bool(cfg.get("flame_shadows", true))
	_flame_light.light_specular = 0.25
	add_child(_flame_light)
	_rift_light = OmniLight3D.new()
	_rift_light.name = "LueurFaille"
	_rift_light.light_color = DangerPalette.role_color("rift")
	_rift_light.omni_range = float(cfg.get("rift_light_range_m", 7.0))
	_rift_light.omni_attenuation = 1.4
	_rift_light.shadow_enabled = false
	_rift_light.light_specular = 0.0
	add_child(_rift_light)
	# Pied de la tour : la pression se lit aussi au sol, en flaque de lumière diffuse (jamais un cercle)
	var rift := DangerPalette.role_color("rift")
	_rift_pool = MeshInstance3D.new()
	_rift_pool.name = "FlaqueFaille"
	var pq := QuadMesh.new()
	var pr := float(cfg.get("rift_pool_radius_m", 4.0))
	pq.size = Vector2(pr * 2.0, pr * 2.0)
	pq.orientation = PlaneMesh.FACE_Y
	_rift_pool.mesh = pq
	var pm := ShaderMaterial.new()
	pm.shader = LIGHT_POOL_SHADER
	pm.set_shader_parameter("color", rift)
	pm.set_shader_parameter("falloff", 2.4)
	_rift_pool.material_override = pm
	_rift_pool.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_rift_pool.position = Vector3(0.0, 0.06, 0.0)
	add_child(_rift_pool)
	_rift_ground = OmniLight3D.new()
	_rift_ground.name = "LueurFailleSol"
	_rift_ground.light_color = rift
	_rift_ground.omni_range = pr + 1.0
	_rift_ground.omni_attenuation = 1.6
	_rift_ground.shadow_enabled = false
	_rift_ground.light_specular = 0.0
	_rift_ground.position = Vector3(0.0, 0.7, 0.0)
	add_child(_rift_ground)
	# Contre-jour lunaire (juge extérieur du 2026-12-18 : la tour doit se détacher des remparts) : lumière froide,
	# sans ombre, haute et derrière la tour (côté opposé au centre), qui dessine son liseré vu de la cour.
	for pair: Array in [["fill_light", "Appoint"], ["moon_rim", "ContreJour"]]:
		_extra_light(cfg.get(pair[0], {}), pair[1])


## Lumière sans ombre de `fanal_look` (`moon_rim`, `fill_light`) : couleur, énergie, portée, reflets, position.
func _extra_light(moon: Dictionary, label: String) -> void:
	if not moon.is_empty():
		var ml := OmniLight3D.new()
		ml.name = label
		ml.light_color = Color(str(moon.get("color", "#9FB4D8")))
		ml.light_energy = float(moon.get("energy", 2.0))
		ml.omni_range = float(moon.get("range_m", 14.0))
		ml.omni_attenuation = 0.8
		ml.shadow_enabled = false
		ml.light_specular = float(moon.get("specular", 0.6))
		var at: Array = moon.get("at", [0.0, 12.0, -5.0])
		ml.position = Vector3(float(at[0]), float(at[1]), float(at[2]))
		# pas de halo dans le brouillard (juge v9 : un pan de brume bleu glacé derrière la lanterne éteinte)
		ml.light_volumetric_fog_energy = float(moon.get("fog_energy", 0.0))
		# part gardée sur la tour tombée (`dead_keep`) : la lune ne rallume plus le verre et la fumée d'une ruine
		ml.set_meta(&"base_energy", ml.light_energy)
		ml.set_meta(&"dead_keep", float(moon.get("dead_keep", 1.0)))
		_extras.append(ml)
		add_child(ml)


static var _smoke_mat: StandardMaterial3D
static var _spark_mat: StandardMaterial3D


## Fumée réaliste : panneaux ÉCLAIRÉS (la flamme et la lune la modèlent), relief de volutes en chou-fleur (carte de
## normales tirée de la même hauteur), lumière qui la traverse (backlight), fondu doux contre la pierre et le sol.
## Le brouillard de l'arène s'y applique comme au décor (perspective aérienne) : elle reste grise, jamais noire.
static func _wisp_material() -> StandardMaterial3D:
	if _smoke_mat == null:
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_PER_PIXEL
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.vertex_color_use_as_albedo = true
		m.vertex_color_is_srgb = true
		m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
		m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
		m.proximity_fade_enabled = true
		m.proximity_fade_distance = 1.2
		m.roughness = 1.0
		m.metallic_specular = 0.0
		m.specular_mode = BaseMaterial3D.SPECULAR_DISABLED
		var height := billow_image(128)
		m.albedo_texture = ImageTexture.create_from_image(height)
		m.normal_enabled = true
		m.normal_scale = 0.9
		m.normal_texture = ImageTexture.create_from_image(_normal_from_alpha(height, 3.0))
		m.backlight_enabled = true
		m.backlight = Color(0.6, 0.58, 0.55)
		_smoke_mat = m
	return _smoke_mat


## Volute de fumée en chou-fleur (128 px conseillé) : grosses boules douces qui se chevauchent, creusées par un bruit
## fractal fin ; alpha = densité, blanc (la teinte vient des particules). Pure et déterministe (graines fixes).
static func billow_image(res: int) -> Image:
	var noise := FastNoiseLite.new()
	noise.seed = 23
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.fractal_type = FastNoiseLite.FRACTAL_FBM
	noise.fractal_octaves = 5
	noise.frequency = 3.2 / float(res)
	# Boules réparties par un hachage fixe (pas de hasard global : rng_lint)
	var blobs: Array[Vector3] = []
	for i in 9:
		var h1 := fposmod(sin(float(i) * 12.9898 + 4.1) * 43758.5453, 1.0)
		var h2 := fposmod(sin(float(i) * 78.233 + 1.7) * 43758.5453, 1.0)
		var h3 := fposmod(sin(float(i) * 39.425 + 9.3) * 43758.5453, 1.0)
		var ang := h1 * TAU
		var dist := h2 * 0.42
		blobs.append(Vector3(0.5 + cos(ang) * dist, 0.5 + sin(ang) * dist, lerpf(0.16, 0.3, h3)))
	var img := Image.create(res, res, false, Image.FORMAT_RGBA8)
	for y in res:
		for x in res:
			var u := Vector2((x + 0.5) / res, (y + 0.5) / res)
			var dens := 0.0
			for b: Vector3 in blobs:
				var d := u.distance_to(Vector2(b.x, b.y)) / b.z
				dens = maxf(dens, sqrt(maxf(1.0 - d * d, 0.0)))
			var n := noise.get_noise_2d(x, y) * 0.5 + 0.5
			var edge := 1.0 - smoothstep(0.32, 0.5, u.distance_to(Vector2(0.5, 0.5)))
			var a := clampf(dens * (0.45 + 0.75 * n) * edge, 0.0, 1.0)
			img.set_pixel(x, y, Color(1, 1, 1, smoothstep(0.08, 0.85, a)))
	return img


## Carte de normales (format OpenGL) tirée de l'alpha de `src`, vu comme une hauteur.
static func _normal_from_alpha(src: Image, strength: float) -> Image:
	var w := src.get_width()
	var h := src.get_height()
	var out := Image.create(w, h, false, Image.FORMAT_RGBA8)
	for y in h:
		for x in w:
			var dx := src.get_pixel(mini(x + 1, w - 1), y).a - src.get_pixel(maxi(x - 1, 0), y).a
			var dy := src.get_pixel(x, mini(y + 1, h - 1)).a - src.get_pixel(x, maxi(y - 1, 0)).a
			var n := Vector3(-dx * strength, dy * strength, 1.0).normalized()
			out.set_pixel(x, y, Color(n.x * 0.5 + 0.5, n.y * 0.5 + 0.5, n.z * 0.5 + 0.5, 1.0))
	return out


static func _spark_material() -> StandardMaterial3D:
	if _spark_mat == null:
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		m.vertex_color_use_as_albedo = true
		m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
		var img := Image.create(32, 32, false, Image.FORMAT_RGBA8)
		for y in 32:
			for x in 32:
				var d := Vector2(x - 15.5, y - 15.5).length() / 15.5
				img.set_pixel(x, y, Color(1, 1, 1, exp(-d * d * 5.0) * clampf(1.0 - d, 0.0, 1.0)))
		m.albedo_texture = ImageTexture.create_from_image(img)
		_spark_mat = m
	return _spark_mat


func _wisps(amount: int, life: float, size: float, tint: Color, speed: Vector2, spread: float, tint_end := Color(0, 0, 0, -1.0)) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.amount = amount
	ps.lifetime = life
	ps.preprocess = life
	ps.direction = Vector3.UP
	ps.spread = spread
	ps.initial_velocity_min = speed.x
	ps.initial_velocity_max = speed.y
	ps.gravity = Vector3(0, 0.25, 0)
	ps.damping_min = 0.05
	ps.damping_max = 0.2
	ps.angle_max = 360.0
	ps.angular_velocity_min = -16.0
	ps.angular_velocity_max = 16.0
	ps.scale_amount_min = 0.7
	ps.scale_amount_max = 1.3
	var curve := Curve.new()
	curve.add_point(Vector2(0, 0.3))
	curve.add_point(Vector2(0.5, 1.0))
	curve.add_point(Vector2(1, 1.7))
	ps.scale_amount_curve = curve
	# Couleur selon l'âge : `tint` dense près du foyer, qui s'éclaircit vers `tint_end` en se diluant
	var end := tint if tint_end.a < 0.0 else tint_end
	var grad := Gradient.new()
	grad.set_color(0, Color(tint, 0.0))
	grad.add_point(0.12, tint)
	grad.add_point(0.55, Color(tint.lerp(end, 0.6), lerpf(tint.a, end.a, 0.5)))
	grad.set_color(grad.get_point_count() - 1, Color(end, 0.0))
	ps.color_ramp = grad
	if tint_end.a >= 0.0:
		# Chaque volute un peu plus claire ou plus sombre : la fumée n'est pas un aplat
		var vary := Gradient.new()
		vary.set_color(0, Color(0.8, 0.8, 0.8))
		vary.set_color(1, Color(1.15, 1.13, 1.1))
		ps.color_initial_ramp = vary
		var wind: Array = cfg.get("smoke_wind", [0.35, 0.0, 0.12])
		ps.gravity = Vector3(float(wind[0]), 0.18, float(wind[2]))
	var q := QuadMesh.new()
	q.size = Vector2(size, size)
	q.material = _wisp_material()
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ps)
	return ps


func _spark_cloud(amount: int, life: float, speed: Vector2, spread: float, one_shot: bool) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.amount = amount
	ps.lifetime = life
	ps.one_shot = one_shot
	ps.explosiveness = 0.9 if one_shot else 0.0
	ps.emitting = not one_shot
	ps.direction = Vector3.UP
	ps.spread = spread
	ps.initial_velocity_min = speed.x
	ps.initial_velocity_max = speed.y
	ps.gravity = Vector3(0, -2.0 if one_shot else 0.6, 0)
	ps.damping_min = 0.4
	ps.damping_max = 1.0
	ps.scale_amount_min = 0.4
	ps.scale_amount_max = 1.0
	var core := Color(str(cfg.get("flame_core", "#FFF2DC")))
	var edge := Color(str(cfg.get("flame_edge", "#BFD6EE")))
	var grad := Gradient.new()
	grad.set_color(0, Color(core.r * 1.4, core.g * 1.4, core.b * 1.4, 0.9))
	grad.set_color(1, Color(edge, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(0.09, 0.09)
	q.material = _spark_material()
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ps)
	return ps


func _build_particles() -> void:
	# Escarbilles pâles qui montent de la flamme
	_sparks = _spark_cloud(int(cfg.get("sparks_amount", 10)), 1.8, Vector2(0.4, 1.1), 18.0, false)
	_sparks.name = "Escarbilles"
	_burst = _spark_cloud(16, 0.8, Vector2(1.8, 3.6), 70.0, true)
	_burst.name = "GerbeCoup"
	# Fumée de la tour blessée : foyers sur la lanterne et la cage, colonne haute au-dessus de la flèche
	var smoke := Color(str(cfg.get("smoke_color", "#2E2B28")), float(cfg.get("smoke_alpha", 0.7)))
	var smoke_end := Color(str(cfg.get("smoke_color_end", "#77736D")), float(cfg.get("smoke_alpha_end", 0.3)))
	var spots: Array = cfg.get("smoke_spots", [[1.2, 8.6, 0.4], [-0.9, 6.2, -0.9], [0.4, 3.6, 1.3]])
	for i in (cfg.get("smoke_at", [0.75, 0.5, 0.25]) as Array).size():
		var s := _wisps(int(cfg.get("smoke_amount", 12)), 3.6, 2.4, smoke, Vector2(0.9, 1.6), 12.0, smoke_end)
		s.name = "Fumee%d" % i
		var sp: Array = spots[i % spots.size()]
		s.position = Vector3(float(sp[0]), float(sp[1]), float(sp[2]))
		s.emitting = false
		_smokes.append(s)
	_column = _wisps(int(cfg.get("column_amount", 30)), float(cfg.get("column_life_s", 5.5)), 3.2,
		Color(smoke, smoke.a * 1.1), Vector2(1.3, 1.7), 5.0, smoke_end)
	_column.name = "ColonneFumee"
	_column.position = Vector3(0.4, 10.0, -0.3)
	_column.emitting = false
	# Débordement : brume violette qui monte du front de la Faille
	var rift := DangerPalette.role_color("rift")
	_plume = _wisps(int(cfg.get("plume_amount", 26)), 1.8, 1.1, Color(rift.r, rift.g, rift.b, 0.22), Vector2(1.2, 2.4), 22.0)
	_plume.name = "PanacheFaille"
	_plume.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
	_plume.emission_ring_axis = Vector3.UP
	_plume.emission_ring_radius = 1.7
	_plume.emission_ring_inner_radius = 1.2
	_plume.emission_ring_height = 0.3
	var pm := _wisp_material().duplicate() as StandardMaterial3D
	pm.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	(_plume.mesh as QuadMesh).material = pm
	_plume.emitting = false
