extends SceneTree
## Course du Fantassin sans accroc (2026-12-30) : dans le clip Mixamo cuit, la première image est tenue deux fois
## (clés 0,000 et 0,033 s identiques). La foulée se figeait donc 33 ms à chaque tour de boucle. Ce script retire
## l'image en double et décale la suite ; le décalage est gardé dans la méta `trim_s` (le démarrage de course finit sur
## un instant de l'ancien cycle : `hero_animator.gd` le retranche). Sans effet si le clip est déjà corrigé.
##   godot --headless --path . -s res://tools/art/boucler_course_fantassin.gd

const LIB := "res://assets/animations/fantassin_tripo.res"
const CLIP := "run"
const TRIM := 1.0 / 30.0


func _initialize() -> void:
	var lib := load(LIB) as AnimationLibrary
	var anim := lib.get_animation(CLIP)
	if anim.has_meta("trim_s"):
		print("déjà corrigé")
		quit()
		return
	for t in anim.get_track_count():
		var keys: Array = []
		for k in anim.track_get_key_count(t):
			keys.append([anim.track_get_key_time(t, k), anim.track_get_key_value(t, k)])
		for k in range(anim.track_get_key_count(t) - 1, -1, -1):
			anim.track_remove_key(t, k)
		var kept := keys.filter(func(e: Array) -> bool: return float(e[0]) >= TRIM - 0.002)
		if kept.is_empty():
			kept = [[TRIM, keys[0][1]]]
		for e: Array in kept:
			anim.track_insert_key(t, maxf(float(e[0]) - TRIM, 0.0), e[1])
	anim.length -= TRIM
	anim.set_meta("trim_s", TRIM)
	anim.loop_mode = Animation.LOOP_LINEAR
	print("course : %.3f s, err=%d" % [anim.length, ResourceSaver.save(lib, LIB)])
	quit()
