extends RefCounted
## Arrêt sur image des particules (audit AAA 2026-12-09, constat 16, suite du constat 2 / PR 273) : pendant le gel,
## les émetteurs GPU des effets (planches animées `FxFlipbooks`, gerbes `FxBursts`, orbes ennemies) passent à
## `speed_scale = hitstop_freeze > particle_speed` (0 = figés net) : l'âge des particules, donc l'image de leur
## planche, s'arrête avec les animations et les traînées. Les effets lancés par le coup qui déclenche le gel (même
## image, à `spare_frames` près) jouent quand même : l'éclat du coup reste visible pendant le gel.
## Présentation seule (ADR-0005) : rien de la simulation ne lit `speed_scale`.
##
## Exemple : `FxFreeze.mark(emitter)` juste après `emitter.restart()` ; `FeedbackService._process` appelle
## `FxFreeze.update(get_tree(), is_frozen(), cfg["hitstop_freeze"])` à chaque image.

const GROUP := &"fx_freeze"
const META_FRAME := &"fx_started_frame"

static var _frozen := false
static var _freeze_frame := -1


## Vitesse d'un émetteur lancé à l'image `started_frame` quand le gel (commencé à `freeze_frame`) est `frozen`.
## `cfg` = feedback.json > hitstop_freeze ({particles, particle_speed, spare_frames}). Pure.
##   speed_for(true, 10, 20, {"particle_speed": 0.0}) == 0.0   # effet déjà là : figé
##   speed_for(true, 20, 20, {"spare_frames": 1}) == 1.0       # éclat du coup qui gèle : joue
static func speed_for(frozen: bool, started_frame: int, freeze_frame: int, cfg: Dictionary) -> float:
	if not frozen or not bool(cfg.get("particles", true)):
		return 1.0
	if started_frame >= freeze_frame - int(cfg.get("spare_frames", 1)):
		return 1.0
	return clampf(float(cfg.get("particle_speed", 0.0)), 0.0, 1.0)


## Inscrit un émetteur (à appeler à chaque relance) : il suivra les gels à venir et joue normalement maintenant.
static func mark(p: GPUParticles3D) -> void:
	if p == null:
		return
	if not p.is_in_group(GROUP):
		p.add_to_group(GROUP)
	p.set_meta(META_FRAME, Engine.get_process_frames())
	p.speed_scale = 1.0


## Applique le gel à tous les émetteurs inscrits quand l'état change (rien à faire sinon : aucun parcours par image).
static func update(tree: SceneTree, frozen: bool, cfg: Dictionary) -> void:
	if tree == null or frozen == _frozen:
		return
	_frozen = frozen
	_freeze_frame = Engine.get_process_frames() if frozen else -1
	for n: Node in tree.get_nodes_in_group(GROUP):
		var p := n as GPUParticles3D
		if p != null:
			p.speed_scale = speed_for(frozen, int(p.get_meta(META_FRAME, -1000)), _freeze_frame, cfg)


## Vrai pendant un gel appliqué aux particules (tests, diagnostic).
static func is_frozen() -> bool:
	return _frozen


## Remet l'état à zéro (tests).
static func reset() -> void:
	_frozen = false
	_freeze_frame = -1
