extends Node3D
## Dalle gravée d'un point de porte (avis extérieur du 2026-12-05, retenu par Juan David) : remplace le portail de pierre
## permanent (`wave_gate_portal.gd`). Hors des vagues, l'arène reste dégagée ; chaque emplacement de porte garde un
## repère discret au sol : une dalle sombre à peine en relief (moins de 0,1 m, on marche dessus), gravée d'une rainure
## de bronze terni dans l'axe où la déchirure s'ouvrira, et de deux encoches. Tournée vers le centre de l'arène.
##
## Présentation seulement : pas de collision (trop basse pour gêner), aucun hasard, aucun état de partie.
## Réglages : `arena_waves.json > gate_slabs` (remplacés par carte via `arena_maps.json > arena_overrides`).
##
## Exemple :
##   var s := WaveGateSlab.new()
##   parent.add_child(s)
##   s.setup(Vector3(0, 0, -24), Vector3.ZERO, cfg["gate_slabs"], stone_material)

## Réglages retenus au montage (lus par les tests).
var slab := {}


## Monte la dalle au point `pos` (au sol), tournée vers `face_to`. `stone` : matériau de pierre du décor partagé
## (un seul lot) ; null = pierre unie teintée `gate_slabs.tint`.
func setup(pos: Vector3, face_to: Vector3, slab_cfg: Dictionary, stone: Material = null) -> void:
	slab = slab_cfg
	position = Vector3(pos.x, 0.0, pos.z)
	var inward := Vector3(face_to.x - pos.x, 0.0, face_to.z - pos.z)
	if inward.length() > 0.01:
		rotation.y = atan2(-inward.x, -inward.z)   # même convention que wave_gate_marker.gd
	add_to_group(&"wave_gate_slab")
	_build(stone)


## Épaisseur de la dalle (m), bornée sous 0,1 m : on marche dessus sans marche ni collision.
func thickness() -> float:
	return clampf(float(slab.get("height", 0.06)), 0.01, 0.09)


func _build(stone: Material) -> void:
	var w := float(slab.get("width", 3.2))
	var d := float(slab.get("depth", 1.6))
	var h := thickness()
	if stone == null:
		var plain := StandardMaterial3D.new()
		plain.albedo_color = Color(str(slab.get("tint", "#4a4d52")))
		plain.roughness = 0.95
		stone = plain
	var body := MeshInstance3D.new()
	body.name = "Slab"
	var box := BoxMesh.new()
	box.size = Vector3(w, h, d)
	body.mesh = box
	body.material_override = stone
	body.position.y = h * 0.5 - 0.01   # légèrement enfoncée : pas de fente visible sous le bord
	add_child(body)
	var inlay := StandardMaterial3D.new()
	inlay.albedo_color = Color(str(slab.get("inlay_color", "#6b5a3e")))
	inlay.metallic = 0.6
	inlay.roughness = 0.55
	# rainure dans l'axe de la déchirure (le long de x, là où elle s'ouvre)
	_inlay(Vector3(w * 0.72, 0.012, 0.07), Vector3(0.0, h, 0.0), inlay, "Groove")
	# deux encoches en losange aux bouts de la rainure
	for side: float in [-1.0, 1.0]:
		var notch := _inlay(Vector3(0.22, 0.012, 0.22), Vector3(side * w * 0.42, h, 0.0), inlay, "Notch")
		notch.rotation.y = PI * 0.25
	# liseré du bord, côté arène : l'avant de la dalle se lit dans le sens de la sortie
	_inlay(Vector3(w * 0.9, 0.012, 0.04), Vector3(0.0, h, -d * 0.38), inlay, "Edge")


func _inlay(size: Vector3, at: Vector3, mat: Material, label: String) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	m.name = label
	var box := BoxMesh.new()
	box.size = size
	m.mesh = box
	m.material_override = mat
	m.position = at
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(m)
	return m
