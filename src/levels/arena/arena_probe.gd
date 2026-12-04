extends RefCounted
## Sonde de reflets des arènes (audit du 2026-12-04, point 45 : « éclairage ambiant plat, aucune sonde de reflets »).
## Une ReflectionProbe par arène, dimensionnée sur l'arène, capturée une seule fois (UPDATE_ONCE) : elle donne au sol,
## aux murs et aux personnages des reflets du décor réel (et non plus du seul ciel), et sa lumière ambiante, tirée de
## la capture (mode « environment »), varie selon l'orientation des surfaces au lieu d'une couleur unique partout.
## Réglages par carte : `arena_maps.json > maps.<carte>.reflection_probe` ; coupée sous `min_quality` (qualité des effets
## des options vidéo : 0 bas, 1 moyen, 2 haut). Le décor statique n'a pas de LightmapGI (bake à faire dans l'éditeur).
##
## Exemple :
##   var cfg := ArenaProbe.config_for(arena)                 # bloc de la carte déclarée par `map_id`
##   probe = ArenaProbe.sync(look_node, probe, cfg, quality)  # crée, règle ou retire la sonde « SondeReflets »

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")

## Nom du nœud de la sonde (enfant du nœud d'habillage de l'arène)
const NODE_NAME := "SondeReflets"
const AMBIENT_MODES := {"disabled": ReflectionProbe.AMBIENT_DISABLED, "environment": ReflectionProbe.AMBIENT_ENVIRONMENT,
	"color": ReflectionProbe.AMBIENT_COLOR}


## Bloc `reflection_probe` d'une carte (vide si la carte n'en a pas). Pure.
## Exemple : `ArenaProbe.config(maps, "fonderie")["size"]` → [52.0, 16.0, 52.0].
static func config(maps: Dictionary, map_id: String) -> Dictionary:
	var c: Variant = MapCatalog.entry(maps, map_id).get("reflection_probe", {})
	return c if c is Dictionary else {}


## Bloc de la carte déclarée par la racine de l'arène (métadonnée `map_id`, `fallback_id` sinon) ; vide sans données.
## Exemple : `ArenaProbe.config_for(arena, "fonderie")` dans les scènes de test de la Fonderie, sans `map_id`.
static func config_for(arena: Node, fallback_id := "cour") -> Dictionary:
	if arena == null or GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return config(GameData.get_domain("arena_maps"), str(arena.get_meta(&"map_id", fallback_id)))


## Vrai si la sonde doit exister à cette qualité des effets. Pure.
## Exemple : `ArenaProbe.wanted({"enabled": true, "min_quality": 1}, 0)` → faux (coupée en qualité basse).
static func wanted(cfg: Dictionary, quality: int) -> bool:
	return not cfg.is_empty() and bool(cfg.get("enabled", true)) and quality >= int(cfg.get("min_quality", 1))


## Crée, met à jour ou retire la sonde sous `parent` selon les données et la qualité. Renvoie la sonde (null si coupée).
## `current` : sonde déjà posée par l'appelant (ou null), gardée telle quelle : sa capture unique (au premier rendu
## après la création) n'est pas refaite à chaque changement des réglages vidéo.
static func sync(parent: Node, current: ReflectionProbe, cfg: Dictionary, quality: int) -> ReflectionProbe:
	if not wanted(cfg, quality):
		if current != null and is_instance_valid(current):
			current.queue_free()
		return null
	var probe := current if current != null and is_instance_valid(current) else null
	if probe == null:
		probe = ReflectionProbe.new()
		probe.name = NODE_NAME
		configure(probe, cfg)
		parent.add_child(probe)
	return probe


## Applique les réglages des données à une sonde (taille, place, intensité, lumière ambiante…). Pure sur la sonde.
static func configure(probe: ReflectionProbe, cfg: Dictionary) -> void:
	probe.update_mode = ReflectionProbe.UPDATE_ONCE
	probe.size = _vec(cfg.get("size", null), Vector3(60.0, 20.0, 60.0))
	probe.position = _vec(cfg.get("center", null), Vector3(0.0, 8.0, 0.0))
	probe.origin_offset = _vec(cfg.get("origin_offset", null), Vector3.ZERO)
	probe.intensity = float(cfg.get("intensity", 1.0))
	probe.blend_distance = float(cfg.get("blend_distance", 2.0))
	probe.max_distance = float(cfg.get("max_distance", 0.0))
	probe.box_projection = bool(cfg.get("box_projection", false))
	probe.interior = bool(cfg.get("interior", false))
	probe.enable_shadows = bool(cfg.get("shadows", false))
	probe.ambient_mode = AMBIENT_MODES.get(str(cfg.get("ambient_mode", "environment")), ReflectionProbe.AMBIENT_ENVIRONMENT)
	probe.ambient_color = Color(str(cfg.get("ambient_color", "#000000")))
	probe.ambient_color_energy = float(cfg.get("ambient_energy", 1.0))


static func _vec(v: Variant, fallback: Vector3) -> Vector3:
	if v is Array and (v as Array).size() == 3:
		return Vector3(float(v[0]), float(v[1]), float(v[2]))
	return fallback
