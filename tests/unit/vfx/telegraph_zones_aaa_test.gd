extends GdUnitTestSuite
## Refonte AAA des zones de dégâts des boss (2026-12-08) : matière d'énergie choisie d'après la couleur de l'attaque,
## rideau de lumière sur le pourtour, zone qui se consume après le coup (et seulement si le coup est tombé), jamais
## répliquée. Le rendu se juge en capture (production/qa/evidence/zones-boss-2026-12-08) ; ici, la logique.

const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const WorldProps := preload("res://src/net/world_props.gd")
const GameData := preload("res://src/core/game_data.gd")

## Couleurs des boss (bosses.json > model > telegraph) et des flaques
const MELEE_RED := Color("#E0331F")
const FIRE_ORANGE := Color("#FF7A1E")
const ACID_GREEN := Color("#9BFF3C")
const RIFT_VIOLET := Color("#A45CFF")
const RED := Color(1.0, 0.15, 0.1, 0.3)


func before() -> void:
	GameData.load_all()


func test_pattern_follows_the_color_code_of_the_art_bible() -> void:
	# Arrange
	var cfg := TelegraphDecal.config()
	# Act / Assert : rouge et orange → sol qui se fend, vert acide → bulles, violet → cercles de la Faille
	assert_int(TelegraphDecal.pattern_for(MELEE_RED, cfg)).is_equal(TelegraphDecal.PATTERN_CRACKS)
	assert_int(TelegraphDecal.pattern_for(FIRE_ORANGE, cfg)).is_equal(TelegraphDecal.PATTERN_CRACKS)
	assert_int(TelegraphDecal.pattern_for(ACID_GREEN, cfg)).is_equal(TelegraphDecal.PATTERN_ACID)
	assert_int(TelegraphDecal.pattern_for(RIFT_VIOLET, cfg)).is_equal(TelegraphDecal.PATTERN_RIFT)
	assert_int(TelegraphDecal.pattern_for(Color(0.5, 0.5, 0.5), cfg)).is_equal(TelegraphDecal.PATTERN_CRACKS)


func test_material_carries_its_pattern() -> void:
	# Act
	var mat := TelegraphDecal.sector(Color(ACID_GREEN, 0.3), 0.0, 2.2)
	# Assert
	assert_int(int(mat.get_shader_parameter("pattern"))).is_equal(TelegraphDecal.PATTERN_ACID)
	assert_float(float(mat.get_shader_parameter("release"))).is_equal(0.0)


func test_outlines_cover_every_side_of_the_zone() -> void:
	# Disque plein : seulement l'arc extérieur (au moins 8 segments, 2 points chacun)
	var disc := TelegraphDecal.sector_outline(0.0, 3.0, 0.0, TAU)
	assert_int(disc.size() % 2).is_equal(0)
	assert_int(disc.size()).is_greater_equal(16)
	for p in disc:
		assert_float(Vector2(p.x, p.z).length()).is_equal_approx(3.0, 0.001)
	# Couronne en cône : arc extérieur + arc intérieur + 2 côtés
	var cone := TelegraphDecal.sector_outline(2.0, 6.0, 0.3, PI * 0.5)
	var steps := maxi(8, int(48.0 * 0.25))
	assert_int(cone.size()).is_equal(steps * 2 * 2 + 4)
	# Couloir : 4 côtés
	assert_int(TelegraphDecal.corridor_outline(0.7, 12.0).size()).is_equal(8)


func test_curtain_quads_mark_their_top_with_uv2() -> void:
	# Arrange
	var segs := TelegraphDecal.corridor_outline(0.7, 12.0)
	# Act
	var verts := TelegraphDecal.curtain_vertices(segs)
	var uv2 := TelegraphDecal.curtain_uv2(segs.size())
	# Assert : 2 triangles par segment, tous marqués « rideau », la moitié des sommets en haut
	assert_int(verts.size()).is_equal(4 * 6)
	assert_int(uv2.size()).is_equal(verts.size())
	var tops := 0
	for uv in uv2:
		assert_float(uv.x).is_equal(1.0)
		tops += int(uv.y > 0.5)
	assert_int(tops).is_equal(verts.size() / 2)


func test_boss_mark_gets_one_curtain_sharing_its_material() -> void:
	# Arrange
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	# Act
	var mark := BossZones.mark_sector(parent, Vector3.ZERO, 0.0, TAU, 0.0, 3.5, RED)
	TelegraphDecal.attach_curtain(mark)   # deuxième appel : sans effet
	# Assert : même matière (la jauge du rideau suit celle de la marque), marquée locale
	var curtains := mark.get_children().filter(func(c: Node) -> bool: return c.name == &"Curtain")
	assert_int(curtains.size()).is_equal(1)
	var curtain := curtains[0] as MeshInstance3D
	assert_object(curtain.material_override).is_same(mark.material_override)
	assert_bool(curtain.has_meta(TelegraphDecal.LOCAL_META)).is_true()
	BossZones.set_progress(mark, 0.4)
	assert_float(TelegraphDecal.progress_of(curtain.material_override)).is_equal_approx(0.4, 0.0001)


func test_curtain_is_never_sent_to_the_guest_but_the_guest_rebuilds_it() -> void:
	# Arrange
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	var mark := BossZones.mark_corridor(parent, Vector3.ZERO, Vector3.FORWARD, 12.0, 1.4, RED)
	# Act
	var desc := WorldProps.describe(mark)
	var rebuilt: Node3D = auto_free(WorldProps.build(desc))
	# Assert : la description ne porte pas le rideau, la marque reconstruite a le sien
	assert_bool(desc.has("k")).is_false()
	assert_bool(rebuilt.has_node(^"Curtain")).is_true()


func test_struck_mark_burns_out_as_a_local_copy() -> void:
	# Arrange
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	var mark := BossZones.mark_sector(parent, Vector3(2.0, 0.0, 1.0), 0.0, TAU, 0.0, 3.5, RED)
	BossZones.set_progress(mark, 0.97)
	var marks := [mark]
	# Act : le coup tombe, l'attaque libère ses marques
	BossZones.free_marks(marks)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : la marque est partie tout de suite, une copie locale se consume à sa place
	assert_bool(is_instance_valid(mark)).is_false()
	var ghosts := parent.get_children().filter(func(c: Node) -> bool:
		return c is MeshInstance3D and TelegraphDecal.is_decal((c as MeshInstance3D).material_override))
	assert_int(ghosts.size()).is_equal(1)
	var ghost := ghosts[0] as MeshInstance3D
	assert_bool(ghost.has_meta(TelegraphDecal.LOCAL_META)).is_true()
	assert_bool(WorldProps.describe(ghost).is_empty()).is_true()
	assert_float(ghost.global_position.x).is_equal_approx(2.0, 0.001)
	await get_tree().create_timer(0.15).timeout
	assert_float(float((ghost.material_override as ShaderMaterial).get_shader_parameter("release"))).is_greater(0.0)
	await get_tree().create_timer(float(TelegraphDecal.config().get("release_s", 0.4)) + 0.1).timeout
	assert_bool(is_instance_valid(ghost)).is_false()


func test_interrupted_mark_vanishes_without_burning() -> void:
	# Arrange : préparation interrompue à 40 %
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	var mark := BossZones.mark_corridor(parent, Vector3.ZERO, Vector3.FORWARD, 12.0, 1.4, RED)
	BossZones.set_progress(mark, 0.4)
	# Act
	BossZones.free_marks([mark])
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : aucune zone qui flambe (ce serait mentir sur un coup qui n'a pas eu lieu)
	assert_bool(is_instance_valid(mark)).is_false()
	assert_int(parent.get_child_count()).is_equal(0)
