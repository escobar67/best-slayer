extends RefCounted
## Blocs de roche procéduraux (2026-12-13) : dalles des fissures du Fissureur (FissureFx) et éclats des gerbes de
## débris (FxBursts.DEBRIS / ROCK), qui étaient des cubes gris lisses. Un bloc est un cube dont chaque coin est
## décalé par un hachage déterministe, aux faces planes (cassure franche, lecture « pierre » à distance).
## Exemple : `var m := RockMesh.box(0.2, 7.0, Vector3(1.0, 0.6, 0.85))`.


## Hachage déterministe [0, 1) de (`seed`, `i`) : aucune dépendance à un flux de hasard de jeu. Pur.
static func h01(seed: float, i: int) -> float:
	return fposmod(sin(seed * 12.9898 + float(i) * 78.233) * 43758.5453, 1.0)


## Bloc irrégulier centré, de côtés `stretch` (m) avant décalage : chaque coin bouge d'au plus `jitter` × côté
## (hachage de `seed`). Faces planes, normales par face, 12 triangles.
static func box(jitter: float, seed: float, stretch := Vector3.ONE) -> ArrayMesh:
	var c: Array[Vector3] = []
	for i in 8:
		var p := Vector3(-0.5 if i & 1 == 0 else 0.5, -0.5 if i & 2 == 0 else 0.5, -0.5 if i & 4 == 0 else 0.5)
		p += Vector3(h01(seed, i * 3) - 0.5, h01(seed, i * 3 + 1) - 0.5, h01(seed, i * 3 + 2) - 0.5) * jitter * 2.0
		c.append(p * stretch)
	# Faces (quads), coins dans l'ordre qui donne une normale vers l'extérieur
	var quads := [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for q: Array in quads:
		for tri: Array in [[q[0], q[1], q[2]], [q[0], q[2], q[3]]]:
			var a: Vector3 = c[tri[0]]
			var b: Vector3 = c[tri[1]]
			var d: Vector3 = c[tri[2]]
			var n := (b - a).cross(d - a).normalized()
			# Faces avant de Godot : sommets dans le sens horaire vus de dehors, soit (v1 - v0) × (v2 - v0) vers
			# l'intérieur. Le bloc est centré : le centre de la face donne le côté extérieur.
			var order: Array[Vector3] = [a, d, b]
			if n.dot(a + b + d) < 0.0:
				n = -n
				order = [a, b, d]
			for v: Vector3 in order:
				st.set_normal(n)
				st.add_vertex(v)
	return st.commit()
