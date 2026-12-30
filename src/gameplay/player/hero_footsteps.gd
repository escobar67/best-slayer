extends Node
## Bruit des pas du héros (2026-12-30, idée tirée des réels de Juan David) : chaque pied qui se pose (`HeroFeet.stepped`)
## joue une prise différente, calée sur l'image, sur la pierre ou sur le métal selon ce qu'il y a sous le pied. Une
## réception de saut sonne plus lourd. Chaque héros a ses pas (armure, plaques, semelles) ; Sévère lévite : aucun.
##
## Matière du sol : métadonnée `surface` du corps touché (« metal », « pierre »), sinon plaque encastrée du sol de
## l'arène (`FloorInlay`), sinon `default_surface`. Sons : `audio.json > events > pas_<héros>_<matière>` (priorité 4, sous
## les attaques). Réglages : `feedback.json > hero_motion > footsteps`. Présentation seulement (ADR-0005).
##   var steps := HeroFootsteps.new(); hero.add_child(steps); steps.setup(hero, feet, cfg)

const FloorInlay := preload("res://src/levels/arena/floor_inlay.gd")

## Pas joué : événement sonore et force (dB). Sert aux tests, le son lui-même est muet sans écran.
signal played(event_id: String, gain_db: float)

var soft_db := -9.0
var ally_db := -5.0
var land_min_mps := 3.0
var vary_db := 2.0
var default_surface := "pierre"

var _hero: CharacterBody3D
var _index := 0
var _fall := 0.0        # vitesse de chute au dernier tick en l'air (m/s)


## Écoute les appuis de `feet` (`HeroFeet`) et les réceptions de `hero`.
func setup(hero: CharacterBody3D, feet: Node, cfg: Dictionary) -> void:
	_hero = hero
	soft_db = float(cfg.get("soft_db", soft_db))
	ally_db = float(cfg.get("ally_db", ally_db))
	vary_db = float(cfg.get("vary_db", vary_db))
	land_min_mps = float(cfg.get("land_min_mps", land_min_mps))
	default_surface = str(cfg.get("default_surface", default_surface))
	feet.connect("stepped", _on_stepped)
	if hero.has_signal("landed"):
		hero.connect("landed", _on_landed)


func _physics_process(_delta: float) -> void:
	if _hero != null and is_instance_valid(_hero) and not _hero.is_on_floor():
		_fall = maxf(0.0, -_hero.velocity.y)


## Matière sous le point `at` : « metal » ou « pierre ».
##   steps.surface_at(Vector3(18, 0, 2))   # → "metal" sur une plaque de La Fonderie
func surface_at(at: Vector3) -> String:
	var query := PhysicsRayQueryParameters3D.create(at + Vector3.UP * 0.5, at + Vector3.DOWN * 0.6, 1, [_hero.get_rid()])
	var hit := _hero.get_world_3d().direct_space_state.intersect_ray(query)
	if not hit.is_empty() and (hit["collider"] as Object).has_meta(&"surface"):
		return str((hit["collider"] as Object).get_meta(&"surface"))
	if hit.is_empty() or absf((hit["position"] as Vector3).y) < 0.1:
		var ground := get_tree().get_first_node_in_group(FloorInlay.GROUP)
		if ground != null and FloorInlay.is_metal(Vector2(at.x, at.z), ground.get_meta(FloorInlay.META, {})):
			return "metal"
	return default_surface


## Force d'un pas en dB : 0 en pleine course, `soft_db` pour un pas posé doucement ; un allié s'entend moins.
func gain_for(strength: float) -> float:
	var ally := ally_db if _hero.get("is_local") == false else 0.0
	return lerpf(soft_db, 0.0, clampf(strength, 0.0, 1.0)) + ally


## Écart de force (dB) du pas numéro `index` posé par le pied `side` : un pied porte un peu plus que l'autre, et aucun pas
## ne vaut le précédent. Toujours la même suite, donc testable. Pure.
##   HeroFootsteps.lilt(0, 3, 2.0)   # → entre −2 et +2
static func lilt(side: int, index: int, vary_db: float) -> float:
	return vary_db * (0.35 * (1.0 if side == 0 else -1.0) + 0.65 * sin(float(index) * 2.4))


func _on_stepped(side: int, at: Vector3, strength: float) -> void:
	_index += 1
	_play("pas_%s_%s" % [_hero.get("hero_id"), surface_at(at)], at, gain_for(strength) + lilt(side, _index, vary_db))


func _on_landed() -> void:
	if _fall >= land_min_mps:
		_play("pas_%s_reception" % _hero.get("hero_id"), _hero.global_position, gain_for(clampf(_fall / 12.0, 0.4, 1.0)))
	_fall = 0.0


func _play(event_id: String, at: Vector3, gain_db: float) -> void:
	played.emit(event_id, gain_db)
	Audio.play(event_id, at, gain_db)
