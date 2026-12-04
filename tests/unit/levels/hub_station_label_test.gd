extends GdUnitTestSuite
## Audit point 61 : le nom d'une station du hub reste entièrement à l'écran quand la station est près du bord
## (marge `hud.json > hub_station_label > margin_px`), sans changer la taille du texte.

const Station := preload("res://src/levels/hub/hub_station.gd")
const VIEW_SIZE := Vector2i(1280, 720)
## Hauteur d'ancrage du nom (hub_station.gd > LABEL_HEIGHT).
const LABEL_HEIGHT := 2.2


## Scène : station au bord droit de l'image, son nom entier reste dans la zone visible et garde sa taille.
func test_station_near_edge_keeps_label_on_screen() -> void:
	var sv: SubViewport = auto_free(SubViewport.new())
	sv.size = VIEW_SIZE
	sv.own_world_3d = true
	add_child(sv)
	var cam := Camera3D.new()
	sv.add_child(cam)
	cam.make_current()
	var st: Area3D = Station.new()
	st.set("title", "TABLEAU DES RECORDS")
	st.set("show_post", false)
	st.position = Vector3(13.0, -LABEL_HEIGHT, -10.0)
	sv.add_child(st)
	for i in 3:
		await await_idle_frame()
	var label: Label3D = null
	for c: Node in st.get_children():
		if c is Label3D:
			label = c
	assert_object(label).is_not_null()
	assert_int(label.font_size).is_equal(56)
	var box := label.get_aabb()
	assert_float(box.size.x).is_greater(0.0)
	var center := cam.unproject_position(label.global_position)
	var half_w := absf(cam.unproject_position(label.global_position + cam.global_basis.x * box.size.x * 0.5).x - center.x)
	var half_h := absf(cam.unproject_position(label.global_position + cam.global_basis.y * box.size.y * 0.5).y - center.y)
	var visible := sv.get_visible_rect()
	assert_float(center.x + half_w).is_less_equal(visible.end.x)
	assert_float(center.x - half_w).is_greater_equal(visible.position.x)
	assert_float(center.y - half_h).is_greater_equal(visible.position.y)
	assert_float(center.y + half_h).is_less_equal(visible.end.y)
