extends GdUnitTestSuite
## Règle de Juan David (2026-12-10) : « je ne veux plus voir ces cercles […] nulle part dans le jeu », ni « les
## éclairs au sol en forme de racine d'arbre ». Les anneaux plats (TorusMesh posés au sol, shader d'anneau de balise)
## et les fentes lumineuses peintes au sol (fx_ground_gash, fx_rift_scar) ne reviennent pas par un nouvel appel.

## Fichiers où un tore reste permis : pièces de décor ou de modèle en volume (cerclages de cuves, grille d'évacuation,
## anneaux d'armure des ennemis) et la reconstruction réseau des décors.
const TORUS_ALLOWED := [
	"res://src/levels/radome/radome_terrain.gd",
	"res://src/levels/fonderie/fonderie_decor.gd",
	"res://src/levels/fonderie/fonderie_islands.gd",
	"res://src/gameplay/enemies/enemy_shapes.gd",
	"res://src/net/world_props.gd",
]
const BANNED_SHADERS := ["fx_beacon_ring.gdshader", "fx_ground_gash.gdshader", "fx_rift_scar.gdshader"]


func _scripts(dir: String, out: Array[String]) -> void:
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir.path_join(f))
	for d in DirAccess.get_directories_at(dir):
		_scripts(dir.path_join(d), out)


func test_no_gameplay_or_ui_script_builds_a_torus_outside_decor() -> void:
	# Arrange
	var files: Array[String] = []
	_scripts("res://src", files)
	# Act
	var offenders: Array[String] = []
	for path in files:
		if path in TORUS_ALLOWED:
			continue
		if FileAccess.get_file_as_string(path).contains("TorusMesh.new()"):
			offenders.append(path)
	# Assert
	assert_array(offenders).is_empty()


func test_no_script_loads_the_banned_ring_and_ground_crack_shaders() -> void:
	# Arrange
	var files: Array[String] = []
	_scripts("res://src", files)
	# Act
	var offenders: Array[String] = []
	for path in files:
		var src := FileAccess.get_file_as_string(path)
		for shader: String in BANNED_SHADERS:
			if src.contains(shader):
				offenders.append(path + " → " + shader)
	# Assert
	assert_array(offenders).is_empty()
