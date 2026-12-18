extends RefCounted
## Objets au sol de la cour du Débordement (2026-12-18, fil « textures PBR du décor » : la cour de 80 m lisait vide) :
## voies de wagonnets encastrées qui sortent des alcôves vers les îlots (rails d'acier, traverses à demi enfouies,
## courbes douces) et tas d'éclats de pierre ou de laitier au pied des îlots. Tout est bas (≤ 0,25 m), sans collision
## (le jeu ne change pas) et fusionné : un maillage par matière pour toute la cour.
## Réglages : `arena_debordement.json > yard` (tracés en miroir x ↔ -x, tas, écartement, pas des traverses).
##
## Exemple :
##   DebordementYard.build(self, data.get("yard", {}), {"rail": fer, "sleeper": rust, "debris": stone})

const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")


## Construit la cour sous `parent` ; renvoie les MeshInstance3D créés (un par matière, rien si `cfg` est vide).
static func build(parent: Node3D, cfg: Dictionary, mats: Dictionary) -> Array[MeshInstance3D]:
	var out: Array[MeshInstance3D] = []
	if cfg.is_empty():
		return out
	var rails := SurfaceTool.new()
	rails.begin(Mesh.PRIMITIVE_TRIANGLES)
	var sleepers := SurfaceTool.new()
	sleepers.begin(Mesh.PRIMITIVE_TRIANGLES)
	var debris := SurfaceTool.new()
	debris.begin(Mesh.PRIMITIVE_TRIANGLES)
	var gauge := float(cfg.get("gauge_m", 1.0))
	var step := maxf(float(cfg.get("sleeper_step_m", 0.85)), 0.3)
	for track: Array in cfg.get("tracks", []):
		for mirror: float in [1.0, -1.0]:
			var pts := smooth_path(track, mirror, int(cfg.get("curve_steps", 6)))
			_track(rails, sleepers, pts, gauge, step)
	var n := 0
	for pile: Array in cfg.get("piles", []):
		for mirror: float in [1.0, -1.0]:
			n += 1
			_pile(debris, Vector3(float(pile[0]) * mirror, 0.0, float(pile[1])), float(pile[2]), n)
	for pair: Array in [[rails, "rail", "VoiesRails"], [sleepers, "sleeper", "VoiesTraverses"], [debris, "debris", "Eclats"]]:
		var st := pair[0] as SurfaceTool
		st.generate_normals()
		var mesh := st.commit()
		if mesh == null or mesh.get_surface_count() == 0:
			continue
		var mi := MeshInstance3D.new()
		mi.name = str(pair[2])
		mi.mesh = mesh
		mi.material_override = mats.get(str(pair[1])) as Material
		parent.add_child(mi)
		out.append(mi)
	return out


## Tracé lissé d'une voie : points de contrôle `track` ([[x, z], …], x multiplié par `mirror`), chaque angle remplacé
## par un arc de Bézier quadratique en `steps` segments (pas de cassure de rail). Pure.
static func smooth_path(track: Array, mirror: float, steps: int) -> PackedVector3Array:
	var ctrl: Array[Vector3] = []
	for p: Array in track:
		ctrl.append(Vector3(float(p[0]) * mirror, 0.0, float(p[1])))
	var out := PackedVector3Array()
	if ctrl.size() < 2:
		return out
	out.append(ctrl[0])
	for i in range(1, ctrl.size() - 1):
		var a := ctrl[i].lerp(ctrl[i - 1], 0.5)
		var b := ctrl[i].lerp(ctrl[i + 1], 0.5)
		for k in steps + 1:
			var t := float(k) / steps
			out.append(a.lerp(ctrl[i], t).lerp(ctrl[i].lerp(b, t), t))
	out.append(ctrl[ctrl.size() - 1])
	return out


## Deux rails (champignon : semelle + âme + tête) et des traverses le long de `pts`.
static func _track(rails: SurfaceTool, sleepers: SurfaceTool, pts: PackedVector3Array, gauge: float, step: float) -> void:
	var carry := 0.0
	for i in pts.size() - 1:
		var a := pts[i]
		var b := pts[i + 1]
		var d := b - a
		var len := d.length()
		if len < 0.01:
			continue
		var basis := Basis.looking_at(d / len, Vector3.UP)
		var mid := (a + b) * 0.5
		for s: float in [-0.5, 0.5]:
			var off := basis.x * gauge * s
			# un peu plus long que le segment : les joints des courbes se recouvrent
			_box(rails, basis, mid + off + Vector3.UP * 0.012, Vector3(0.16, 0.024, len + 0.04))
			_box(rails, basis, mid + off + Vector3.UP * 0.05, Vector3(0.04, 0.06, len + 0.04))
			_box(rails, basis, mid + off + Vector3.UP * 0.09, Vector3(0.075, 0.03, len + 0.04))
		var x := carry
		while x < len:
			var p := a + d / len * x
			var tilt := Basis(basis.z, 0.03 * sin(p.x * 3.1 + p.z * 1.7))   # traverses un peu de travers, usées
			_box(sleepers, basis * tilt, p + Vector3.UP * 0.01, Vector3(gauge + 0.55, 0.05, 0.22))
			x += step
		carry = x - len


## Tas d'éclats (pierre, laitier) de rayon `r` autour de `c`, graine `seed` (rendu reproductible).
static func _pile(st: SurfaceTool, c: Vector3, r: float, seed: int) -> void:
	var count := 4 + int(_h01(seed, 0) * 5.0)
	for k in count:
		var ang := _h01(seed, k * 3 + 1) * TAU
		var dist := r * sqrt(_h01(seed, k * 3 + 2))
		var sz := lerpf(0.1, 0.32, _h01(seed, k * 3 + 3))
		var shard := FxMeshes.rock_shard(sz * lerpf(0.4, 0.75, _h01(seed, k + 40)), sz, 5 + int(_h01(seed, k + 50) * 3.0),
			seed * 5 + k)
		var rot := Basis.from_euler(Vector3(lerpf(-0.35, 0.35, _h01(seed, k + 60)), _h01(seed, k + 70) * TAU,
			lerpf(-0.35, 0.35, _h01(seed, k + 80))))
		st.append_from(shard, 0, Transform3D(rot, c + Vector3(cos(ang) * dist, -0.02, sin(ang) * dist)))


static func _box(st: SurfaceTool, basis: Basis, pos: Vector3, size: Vector3) -> void:
	var b := BoxMesh.new()
	b.size = size
	st.append_from(b, 0, Transform3D(basis, pos))


static func _h01(a: int, b: int) -> float:
	var v := sin(float(a) * 12.9898 + float(b) * 78.233) * 43758.5453
	return v - floorf(v)
