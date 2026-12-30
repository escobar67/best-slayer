extends Node
## Animations du héros (présentation locale, ADR-0005) : choisit le clip du modèle animé selon l'état du héros.
## Aucune logique de jeu ici : il lit l'état et les signaux du héros, ne modifie rien.
## Clips attendus (Mixamo) : idle, run, attack_1..3, throw, dash, jump, hit, death.
## Modèle Tripo (en jeu) : chaque pièce du kit a son clip dédié (`KIT_CLIPS`), joué à vitesse 1 ; démarrage et arrêt
## de course, impulsion et réception de saut, coup reçu par direction (`HeroFlinch`, par-dessus le clip) et gros coup.
## Les accélérations et ralentis ci-dessous (`ACTION_TIME`, plongée sur `attack_3`) ne servent plus qu'à l'ancien
## modèle, quand l'essai Tripo est coupé (`tripo_swap.gd > ENABLED`).

const BLEND := 0.1
const PoseBuilder := preload("res://src/gameplay/player/pose_builder.gd")
## Bibliothèque des poses fabriquées au chargement (estoc plongeant : `proc/plunge_dive`, `proc/plunge_plant`)
const PROC := "proc"
const EXTRA_MOTION := preload("res://assets/animations/fantassin_quaternius.res")
## Posture de repos (2026-11-27, `tools/art/fabriquer_posture_fantassin.gd`) : idle ancré + variantes d'attente.
const POSTURE_PATH := "res://assets/animations/fantassin_posture.res"
## Mêmes clips cuits sur le squelette du modèle Tripo (2026-12-06, `tools/art/cuire_animations_tripo.gd`) : choisis
## quand la scène du modèle porte la méta `rig = "tripo"` (`chr_fantassin_tripo.tscn`).
const TRIPO_MOTION_PATH := "res://assets/animations/fantassin_tripo_quaternius.res"
const TRIPO_POSTURE_PATH := "res://assets/animations/fantassin_tripo_posture.res"
const POSTURE := "posture"
## Clips de la Universal Animation Library de Quaternius (CC0) cuits sur le squelette Tripo (2026-12-07, demande de
## Juan David : « nouvelle pose de base », « applique les nouvelles animations ») : `tools/art/recibler_ual_fantassin.gd`
## puis `tools/art/cuire_animations_tripo.gd`. Crédits : `assets/animations/CREDITS-fantassin-posture.md`.
const TRIPO_UAL_PATH := "res://assets/animations/fantassin_tripo_ual.res"
const UAL := "ual"
## Clips dédiés aux pièces du kit et à la locomotion (audit AAA 2026-12-09, constat 9) : UAL et UAL 2 de Quaternius
## (CC0) reciblées par `tools/art/recibler_ual_fantassin.gd`, recalées par `tools/art/fabriquer_kit_heros.gd`
## (durée de chaque geste = durée du coup en jeu : joués à vitesse 1), cuites par `tools/art/cuire_animations_tripo.gd`.
const TRIPO_KIT_PATH := "res://assets/animations/fantassin_tripo_kit.res"
const KIT := "kit"
## Modèle Tripo : clip joué à la place du clip demandé (présentation seulement). Idle = garde d'épée basse, jambes
## écartées ; saut = chute en garde (le « jump » Mixamo montait les pieds jusqu’à 1 m en plus du saut réel) ; coup reçu.
const TRIPO_CLIPS := {"idle": "ual/Sword_Idle", "jump": "ual/Jump_Loop", "hit": "ual/Hit_Chest"}
## Pièce du kit (ou moment de la locomotion) → clip dédié du modèle Tripo (audit AAA 2026-12-09, constat 9). Les
## gestes de coup portent la méta `impact` (s, pointe d'épée la plus rapide) mesurée par `fabriquer_kit_heros.gd`.
const KIT_CLIPS := {
	"attack_1": "kit/combo_1", "attack_2": "kit/combo_2", "attack_3": "kit/combo_3",
	"charge": "kit/charge_hold", "charge_release": "kit/charge_release", "rising": "kit/rising", "spin": "kit/spin",
	"dash_attack": "kit/dash_attack", "plunge": "proc/plunge_dive", "plunge_land": "proc/plunge_plant",
	"skill": "kit/skill_throw", "ultimate": "quaternius/ultimate", "dash": "kit/dash",
	"jump": "kit/jump_start", "air": "ual/Jump_Loop", "land": "kit/land",
	"hit": "kit/hit_front", "hit_heavy": "kit/hit_heavy", "run_start": "kit/run_start", "run_stop": "kit/run_stop",
}
## Vitesse de lecture des clips du kit : le geste dure ce que dure le coup, rien n'est accéléré pour « faire » un
## autre geste. Seule la course suit la vitesse au sol (cadence des pieds : `RUN_SPEED_REF`).
const KIT_SPEED := 1.0
## Vitesse au sol (m/s) à laquelle le cycle de course est joué à vitesse 1 (pas de glissement des pieds).
const RUN_SPEED_REF := 7.0
## Durée tenue (s) des actions sans impact sur le modèle Tripo : le reste du clip s'efface si le héros bouge.
const KIT_HOLD := {"skill": 0.45, "ultimate": 0.56, "dash": 0.22, "hit": 0.3, "hit_heavy": 0.5}
const HeroFlinch := preload("res://src/gameplay/player/hero_flinch.gd")
const HeroMotion := preload("res://src/gameplay/player/hero_motion.gd")
const Rng := preload("res://src/core/rng.gd")
## Durée visée à l'écran pour chaque action ponctuelle (s) : les clips Mixamo sont accélérés pour tenir dedans.
const ACTION_TIME := {"attack_1": 0.42, "attack_2": 0.42, "attack_3": 0.65, "throw": 0.45, "dash": 0.22, "hit": 0.3, "quaternius/ultimate": 0.56}
## Moment de l'impact dans chaque clip d'attaque (fraction de sa durée, mesuré dans Blender) :
## le clip démarre à un décalage tel que l'impact visuel tombe pile au premier tick actif du coup.
const IMPACT := {"attack_1": 0.406, "attack_2": 0.568, "attack_3": 0.62}

var hero: CharacterBody3D
var player: AnimationPlayer
var _lock_left := 0.0
var _current := ""
var _last_health := -1.0
var _model: Node3D
var _spin: Tween
## Vrai pendant une séquence d'arrivée, de mort ou de relève (`HeroEntrance`) : l'animateur ne choisit plus de clip,
## les coups reçus et la locomotion n'interrompent pas la séquence.
var suspended := false
## Repos : clip d'attente (« posture/idle » si la bibliothèque est là, sinon « idle » du GLB) et variantes jouées
## après quelques secondes d'immobilité (`heroes/fantassin.json > poses > rest`). Hasard cosmétique (ADR-0007) :
## n'influe sur rien d'autre que l'image.
var idle_clip := "idle"
## Remplacements de clips du modèle courant (`TRIPO_CLIPS` sur le modèle Tripo, vide sinon).
var _alias := {}
var _rest_cfg := {}
var _still := 0.0
var _wait := INF
var _variant := ""
var _last_variant := ""
var _cosmetic: RandomNumberGenerator = Rng.cosmetic()
## Vrai quand la bibliothèque `kit` est posée (modèle Tripo) : clips dédiés, vitesse 1.
var kit := false
## Réglages `heroes/fantassin.json > poses > kit`.
var _kit_cfg := {}
## Réaction au coup par-dessus le clip (enfant du squelette).
var flinch: Node
## Enchaînement par élan et pieds plantés (modèle Tripo, 2026-12-30) : posés sur le squelette par `HeroMotion`.
var inertia: Node
var feet: Node
## Fin du clip en cours au-delà de la durée du coup : effacée dès que le héros se déplace (`tail_cancel`).
var _tail_left := 0.0
var _running := false
var _min_vy := 0.0
var _hit_pending := false


## Installe la posture de repos du Fantassin sur `player` (jeu, menu, fiche du héros) et renvoie le clip d'attente
## à jouer : « posture/idle », ou « idle » du modèle si la bibliothèque manque.
static func install_posture(player: AnimationPlayer) -> String:
	if player == null:
		return "idle"
	var posture_path := TRIPO_POSTURE_PATH if is_tripo(player) else POSTURE_PATH
	if not player.has_animation_library(POSTURE) and ResourceLoader.exists(posture_path):
		player.add_animation_library(POSTURE, load(posture_path) as AnimationLibrary)
	if is_tripo(player) and not player.has_animation_library(UAL) and ResourceLoader.exists(TRIPO_UAL_PATH):
		player.add_animation_library(UAL, load(TRIPO_UAL_PATH) as AnimationLibrary)
	pin_sword(player)
	for loop_clip: String in [TRIPO_CLIPS["idle"], TRIPO_CLIPS["jump"]]:
		if player.has_animation(loop_clip):
			player.get_animation(loop_clip).loop_mode = Animation.LOOP_LINEAR
	if is_tripo(player) and player.has_animation(TRIPO_CLIPS["idle"]):
		return TRIPO_CLIPS["idle"]
	var clip := POSTURE + "/idle"
	if player.has_animation(clip):
		player.get_animation(clip).loop_mode = Animation.LOOP_LINEAR
		return clip
	return "idle"


## Installe la bibliothèque des clips dédiés du kit (`kit/…`, modèle Tripo seulement) sur `player`. Vrai si elle y est.
static func install_kit(player: AnimationPlayer) -> bool:
	if player == null or not is_tripo(player):
		return false
	if not player.has_animation_library(KIT) and ResourceLoader.exists(TRIPO_KIT_PATH):
		player.add_animation_library(KIT, load(TRIPO_KIT_PATH) as AnimationLibrary)
		pin_sword(player)
	return player.has_animation_library(KIT)


## Vrai si le lecteur anime le modèle Tripo du Fantassin (méta `rig` de la scène du modèle).
static func is_tripo(p: AnimationPlayer) -> bool:
	var holder := p.get_node_or_null(p.root_node) if p != null else null
	return holder != null and str(holder.get_meta("rig", "")) == "tripo"


## Lecteur d'animation du modèle (lu par `HeroEntrance` pour y jouer ses séquences).
func anim_player() -> AnimationPlayer:
	return player


## Laisse le lecteur à `HeroEntrance` jusqu'à `resume`.
func suspend() -> void:
	suspended = true
	_lock_left = INF
	_variant = ""
	var sword := _model.find_child("Epee", true, false) as Node3D if _model != null else null
	if sword != null and sword.has_meta("rest_transform"):
		sword.transform = sword.get_meta("rest_transform")   # épée remise en main (lancer interrompu)


## Reprend la main après une séquence : locomotion au prochain _process, avec le fondu habituel.
func resume() -> void:
	suspended = false
	_lock_left = 0.0
	_current = ""


func setup(p_hero: CharacterBody3D, model: Node) -> void:
	hero = p_hero
	_model = model as Node3D
	player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if player == null:
		return
	player.add_animation_library("quaternius",
		load(TRIPO_MOTION_PATH) as AnimationLibrary if is_tripo(player) else EXTRA_MOTION)
	idle_clip = install_posture(player)
	if is_tripo(player):
		_alias = TRIPO_CLIPS
		kit = install_kit(player)
	_rest_cfg = _rest_config()
	_kit_cfg = _kit_config()
	if kit:
		_install_flinch()
	_build_plunge_poses(model)
	pin_sword(player)
	for loop_name in ["idle", "run"]:
		if player.has_animation(loop_name):
			player.get_animation(loop_name).loop_mode = Animation.LOOP_LINEAR
	hero.connect("attacked", _on_attacked)
	hero.connect("special_attack", _on_special)
	hero.connect("plunge_landed", _on_plunge_landed)
	hero.connect("skill_used", func() -> void: _kit_action("skill") if kit else _action("throw"))
	hero.connect("ultimate_used", func() -> void: _kit_action("ultimate") if kit else _action("quaternius/ultimate"))
	hero.connect("dashed", func(_d: Vector3) -> void: _kit_action("dash") if kit else _action("dash"))
	hero.connect("jumped", _on_jumped)
	if hero.has_signal("landed"):
		hero.connect("landed", _on_landed)
	if hero.has_signal("hurt"):
		hero.connect("hurt", _on_hurt)
	hero.connect("died", func() -> void: _lock_left = INF; _play("death", 1.0))
	hero.connect("respawned", func() -> void: _lock_left = 0.0; _current = "")
	hero.connect("health_changed", _on_health)


func _on_health(current: float, _maximum: float) -> void:
	if _last_health >= 0.0 and current < _last_health and current > 0.0:
		if kit:
			_hit_pending = true   # `hurt` suit (direction, recul) ; sans lui (dégâts doux, réseau) : coup de face
		else:
			_action("hit")
	_last_health = current


func _on_attacked(step: int) -> void:
	if kit:
		_kit_synced("attack_%d" % clampi(step + 1, 1, 3))
		return
	_play_synced("attack_%d" % clampi(step + 1, 1, 3))


## Attaque en dash : coup d'estoc rapide (clip 1, calé sur l'impact) ; attaque plongeante : clip 3 ralenti
## pendant la chute, accéléré à l'atterrissage.
func _on_special(kind: String) -> void:
	if suspended:
		return
	if kit and _kit_special(kind):
		return
	match kind:
		"charge":
			_hold_pose("attack_1", 0.3)   # Estoc chargé : la lame reste armée tant que le clic est maintenu
			return
		"charge_cancel":
			_lock_left = 0.0
			return
		"charge_release":
			_play_synced("attack_1", 0.3)
			return
		"rising":
			_play_synced("attack_2", 0.32)   # Lame montante
			return
		"spin":
			_spin_model()                   # Moulinet : tour complet du modèle pendant le coup
			return
	if kind == "dash":
		_play_synced("attack_1", 0.32)
	elif kind == "plunge" and player != null and player.has_animation(PROC + "/plunge_dive"):
		# Estoc plongeant (2026-11-24) : lame pointée vers le sol, tenue à deux mains, jambes repliées
		_lock_left = INF
		_current = PROC + "/plunge_dive"
		_cut(_current, float(_pose_cfg().get("dive_blend_s", 0.07)))
		player.speed_scale = 1.0
	elif kind == "plunge" and player != null and player.has_animation("attack_3"):
		var length := player.get_animation("attack_3").length
		_lock_left = INF
		_current = "attack_3"
		_cut("attack_3", BLEND)
		player.seek(length * 0.42, true)
		player.speed_scale = 0.35


## Fige le clip `clip` à la fraction `at` de sa durée (pose de charge), jusqu'au prochain coup.
func _hold_pose(clip: String, at: float) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	_lock_left = INF
	_current = clip
	_cut(clip, BLEND)
	player.seek(player.get_animation(clip).length * at, true)
	player.speed_scale = 0.0


## Moulinet : le modèle fait un tour complet sur lui-même pendant le finisher (présentation seulement).
func _spin_model() -> void:
	if suspended:
		return
	if _model == null:
		return
	if _spin and _spin.is_valid():
		_spin.kill()
	var base := _model.rotation.y
	_spin = _model.create_tween()
	_spin.tween_property(_model, "rotation:y", base - TAU, 0.3).set_delay(0.12).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	_spin.tween_callback(func() -> void: _model.rotation.y = base)


func _on_plunge_landed(_hits: int) -> void:
	if suspended:
		return
	if player != null and _current == PROC + "/plunge_dive":
		# La lame se plante : un genou à terre, les deux mains sur la poignée, le temps de la récupération
		_current = PROC + "/plunge_plant"
		_cut(_current, float(_pose_cfg().get("plant_blend_s", 0.05)))
		player.speed_scale = 1.0
		_lock_left = float(_pose_cfg().get("plant_hold_s", 0.36))
		return
	if player == null or _current != "attack_3":
		return
	var length := player.get_animation("attack_3").length
	player.seek(length * float(IMPACT["attack_3"]), true)
	player.speed_scale = 2.4
	_lock_left = 0.35


## Enchaîne vers `clip` : par l'élan du corps (`HeroInertia`), ou par un fondu de `blend` s sur l'ancien modèle.
func _cut(clip: String, blend: float, lead := 0.0) -> void:
	if inertia != null:
		inertia.call("cut", clip, blend, lead)
	else:
		player.play(clip, blend)


func _play_synced(clip: String, visual_time := -1.0) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	var runner: RefCounted = hero.get("_attack_runner")
	var phases: Array = runner.get("phases") if runner else [3, 3, 8]
	var windup := float(phases[0]) / 60.0
	var total := float(int(phases[0]) + int(phases[1]) + int(phases[2])) / 60.0
	var length := player.get_animation(clip).length
	var speed := length / (visual_time if visual_time > 0.0 else float(ACTION_TIME.get(clip, 0.42)))
	var start := maxf(0.0, float(IMPACT.get(clip, 0.5)) * length - windup * speed)
	_lock_left = maxf(total, (length - start) / speed * 0.85)
	_current = clip
	_cut(clip, BLEND)
	player.seek(start, true)
	player.speed_scale = speed


func _action(clip: String) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	var t: float = ACTION_TIME.get(clip, 0.4)
	clip = str(_alias.get(clip, clip))
	if not player.has_animation(clip):
		return
	_lock_left = t
	_current = ""
	_play(clip, player.get_animation(clip).length / t)


func _play(clip: String, speed: float, blend := BLEND) -> void:
	if suspended:
		return
	clip = str(_alias.get(clip, clip))
	if player == null or not player.has_animation(clip):
		return
	if clip == _current and player.is_playing():
		player.speed_scale = speed
		return
	_current = clip
	_cut(clip, blend)
	player.speed_scale = speed


func _process(delta: float) -> void:
	if player == null or hero == null or suspended:
		return
	if kit:
		_kit_process(delta)
		return
	if _lock_left > 0.0:
		_lock_left -= delta
		return
	var v := Vector2(hero.velocity.x, hero.velocity.z).length()
	if not hero.is_on_floor():
		if _current != str(_alias.get("jump", "jump")):
			_play("jump", 1.0)
	elif v > 0.6:
		_play("run", clampf(v / 7.0, 0.6, 1.6))
	else:
		_rest(delta)


## Le moulinet et le lancer animent le nœud `Epee` (l'épée tourne autour de la poignée ou quitte la main). Le lecteur
## ne ramène pas une piste absente du clip suivant à sa valeur de départ : chaque clip qui n'anime pas l'épée reçoit
## donc une piste constante « épée en main » (position et rotation de repos), et les fondus la ramènent proprement.
## Idempotent ; à rappeler après l'ajout d'une bibliothèque (poses fabriquées).
static func pin_sword(player: AnimationPlayer) -> void:
	if player == null or player.get_node_or_null(player.root_node) == null:
		return
	var holder := player.get_node(player.root_node)
	var sword := holder.find_child("Epee", true, false) as Node3D
	if sword == null:
		return
	var path := NodePath(str(holder.get_path_to(sword)))
	if not sword.has_meta("rest_transform"):
		sword.set_meta("rest_transform", sword.transform)
	var rest: Transform3D = sword.get_meta("rest_transform")
	for clip: StringName in player.get_animation_list():
		var anim := player.get_animation(clip)
		if anim.find_track(path, Animation.TYPE_POSITION_3D) >= 0:
			continue
		var tp := anim.add_track(Animation.TYPE_POSITION_3D)
		anim.track_set_path(tp, path)
		anim.position_track_insert_key(tp, 0.0, rest.origin)
		var tr := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(tr, path)
		anim.rotation_track_insert_key(tr, 0.0, rest.basis.get_rotation_quaternion())


# --- Repos : idle ancré et variantes d'attente ----------------------------------------------------------------------

## Réglages du repos (`fantassin.json > poses > rest`) : délai [min, max] avant une variante, variantes et poids,
## fondus. Sans réglage : idle seul, jamais de variante.
func _rest_config() -> Dictionary:
	var data: Variant = hero.get("hero") if hero != null else null
	if not (data is Dictionary):
		return {}
	return ((data as Dictionary).get("poses", {}) as Dictionary).get("rest", {})


## Héros immobile au sol : l'idle tourne ; après `delay_s` secondes sans bouger, une variante au hasard (jamais deux
## fois la même de suite), puis retour à l'idle. Toute autre action (course, coup, saut, dégâts) l'interrompt.
func _rest(delta: float) -> void:
	if _variant != "":
		if player.current_animation == _variant and player.is_playing():
			return
		_variant = ""
		_play(idle_clip, 1.0, float(_rest_cfg.get("blend_out_s", 0.4)))
		_arm_variant()
		return
	if _current != idle_clip:
		_arm_variant()
	_play(idle_clip, 1.0, float(_rest_cfg.get("blend_in_s", 0.25)))
	_still += delta
	if _still >= _wait:
		_start_variant()


func _arm_variant() -> void:
	_still = 0.0
	var delay: Array = _rest_cfg.get("delay_s", [])
	_wait = _cosmetic.randf_range(float(delay[0]), float(delay[1])) if delay.size() == 2 else INF


## Joue tout de suite la variante d'attente `clip` (« idle_pointe »…), comme si le délai était écoulé : outils de
## capture et essais. Faux si le clip n'existe pas.
func play_rest_variant(clip: String) -> bool:
	var full := POSTURE + "/" + clip
	if player == null or not player.has_animation(full):
		return false
	_variant = full
	_last_variant = full
	_current = full
	_cut(full, float(_rest_cfg.get("blend_in_s", 0.25)))
	player.speed_scale = 1.0
	return true


func _start_variant() -> void:
	var names: Array = []
	var weights: Array = []
	var variants: Dictionary = _rest_cfg.get("variants", {})
	for clip: String in variants:
		var full := POSTURE + "/" + clip
		if player.has_animation(full) and (full != _last_variant or variants.size() == 1):
			names.append(full)
			weights.append(maxf(float(variants[clip]), 0.0))
	if names.is_empty():
		_wait = INF
		return
	var total := 0.0
	for w: float in weights:
		total += w
	var roll := _cosmetic.randf() * total
	var pick: String = names[names.size() - 1]
	for i in names.size():
		roll -= float(weights[i])
		if roll <= 0.0:
			pick = names[i]
			break
	_variant = pick
	_last_variant = pick
	_current = pick
	_cut(pick, float(_rest_cfg.get("blend_in_s", 0.25)))
	player.speed_scale = 1.0


# --- Estoc plongeant : poses fabriquées ------------------------------------------------------------------------------

## Réglages des poses (`assets/data/heroes/fantassin.json > poses > plunge`) ; distances en mètres, angles en radians.
func _pose_cfg() -> Dictionary:
	var data: Variant = hero.get("hero") if hero != null else null
	return ((data as Dictionary).get("poses", {}) as Dictionary).get("plunge", {}) if data is Dictionary else {}


## Fabrique les deux poses de l'estoc plongeant à partir de cibles (mains, pieds, sens de la lame) : le modèle n'a
## pas de clip pour ce coup. `dive` = pendant la chute, `plant` = lame plantée à l'atterrissage.
func _build_plunge_poses(model: Node) -> void:
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var sword := model.find_child("Epee*", true, false) as Node3D
	var cfg := _pose_cfg()
	if sk == null or sword == null or not (sword.get_parent() is BoneAttachment3D) or cfg.is_empty():
		return
	# Axe de la lame (+Y de l'épée) dans le repère de la main qui la tient
	var blade_axis := sword.transform.basis.y.normalized()
	var lib := AnimationLibrary.new()
	var path := str(player.get_node(player.root_node).get_path_to(sk))
	for pose: String in ["dive", "plant"]:
		var c: Dictionary = cfg.get(pose, {})
		var pb := PoseBuilder.new(sk, model as Node3D)
		var up := Vector3.UP
		var fwd := pb.forward()
		var right := pb.bone_position("mixamorig_RightArm") - pb.bone_position("mixamorig_LeftArm")
		right = (right - up * right.dot(up)).normalized()
		var pitch_axis := up.cross(fwd)    # tourner autour de cet axe penche vers l'avant
		var hips := pb.bone_position("mixamorig_Hips")
		pb.move_root("mixamorig_Hips", hips + up * float(c.get("hips_up", 0.0)) + fwd * float(c.get("hips_forward", 0.0)))
		pb.lean("mixamorig_Hips", pitch_axis, float(c.get("hips_pitch", 0.0)))
		pb.lean("mixamorig_Spine", pitch_axis, float(c.get("spine_pitch", 0.0)))
		pb.lean("mixamorig_Neck", pitch_axis, float(c.get("neck_pitch", 0.0)))
		# Jambes : [écart vers l'avant, hauteur sous la hanche] puis sens du genou [avant, haut]
		for leg: Array in [["Right", "back"], ["Left", "front"]]:
			var side := str(leg[0])
			var l: Dictionary = c.get(str(leg[1]) + "_leg", {})
			var hip := pb.bone_position("mixamorig_%sUpLeg" % side)
			var foot := hip + fwd * float(l.get("forward", 0.0)) + up * float(l.get("up", -0.7))
			pb.reach("mixamorig_%sUpLeg" % side, "mixamorig_%sLeg" % side, "mixamorig_%sFoot" % side, foot,
				fwd * float(l.get("knee_forward", 1.0)) + up * float(l.get("knee_up", 0.0)))
			pb.aim("mixamorig_%sFoot" % side, "mixamorig_%sToeBase" % side,
				fwd * float(l.get("toe_forward", 1.0)) + up * float(l.get("toe_up", 0.0)))
		# Mains : la droite tient la poignée devant la poitrine, la gauche se pose sur le pommeau, juste au-dessus
		var chest := pb.bone_position("mixamorig_Spine2")
		var grip := chest + fwd * float(c.get("grip_forward", 0.4)) + up * float(c.get("grip_up", 0.2))
		var elbow_out := float(c.get("elbow_out", 1.0))
		var elbow_up := float(c.get("elbow_up", -0.4))
		pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", grip + right * 0.03,
			right * elbow_out + up * elbow_up)
		pb.aim_axis("mixamorig_RightHand", blade_axis, -up + fwd * float(c.get("blade_forward", 0.0)))
		pb.reach("mixamorig_LeftArm", "mixamorig_LeftForeArm", "mixamorig_LeftHand",
			grip - right * 0.03 + up * float(c.get("pommel_up", 0.11)), -right * elbow_out + up * elbow_up)
		lib.add_animation("plunge_" + pose, pb.to_animation(path, 0.5))
	player.add_animation_library(PROC, lib)



# --- Modèle Tripo : clips dédiés du kit (audit AAA 2026-12-09, constat 9) -------------------------------------------

## Réglages `heroes/<id>.json > poses > kit` (vide sans données).
func _kit_config() -> Dictionary:
	var data: Variant = hero.get("hero") if hero != null else null
	return ((data as Dictionary).get("poses", {}) as Dictionary).get("kit", {}) if data is Dictionary else {}


## Pose la réaction au coup sur le squelette, avant les autres modificateurs (cape, bras sous la cape) : ils voient le
## buste penché.
func _install_flinch() -> void:
	var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D if _model != null else null
	if sk == null:
		return
	flinch = HeroFlinch.new()
	flinch.name = "HeroFlinch"
	sk.add_child(flinch)
	sk.move_child(flinch, 0)
	flinch.call("configure", _kit_cfg, player)
	inertia = HeroMotion.install_inertia(sk, player)
	feet = HeroMotion.install_feet(sk, hero, flinch)


## Clip dédié de la pièce `key` (`KIT_CLIPS`), vide s'il manque sur le modèle.
func kit_clip(key: String) -> String:
	var clip := str(KIT_CLIPS.get(key, ""))
	return clip if player != null and player.has_animation(clip) else ""


## Durée du clip dédié `key` (0 s'il manque).
func kit_clip_length(key: String) -> float:
	var clip := kit_clip(key)
	return player.get_animation(clip).length if clip != "" else 0.0


## Joue le clip dédié `key` à vitesse 1 depuis `from` (s). `hold` = durée tenue avant que la locomotion reprenne la
## main (INF = jusqu'au prochain geste) ; au-delà, la fin du clip s'efface si le héros se déplace.
func _kit_play(key: String, hold: float, from := 0.0, blend := BLEND, lead := 0.0) -> bool:
	if suspended:
		return false
	var clip := kit_clip(key)
	if clip == "":
		return false
	_variant = ""
	_current = clip
	_cut(clip, blend, lead)
	player.seek(from, true)
	player.speed_scale = KIT_SPEED
	_lock_left = hold
	_tail_left = maxf(0.0, player.get_animation(clip).length - from - hold) if hold != INF else 0.0
	return true


## Geste ponctuel sans impact (lancer, ultime, dash, coups reçus) : durée tenue `KIT_HOLD`.
func _kit_action(key: String) -> void:
	_kit_play(key, float(KIT_HOLD.get(key, 0.4)))


## Coup calé sur le jeu : le clip démarre de sorte que son impact (méta `impact`) tombe au premier tick actif du coup
## (fin de l'armement, `phases[0]`), et reste tenu le temps du coup (armement + actif + récupération).
func _kit_synced(key: String) -> void:
	var clip := kit_clip(key)
	if clip == "":
		return
	var runner: RefCounted = hero.get("_attack_runner")
	var phases: Array = runner.get("phases") if runner else [3, 3, 8]
	var windup := float(phases[0]) / 60.0
	var total := float(int(phases[0]) + int(phases[1]) + int(phases[2])) / 60.0
	var anim := player.get_animation(clip)
	var impact := float(anim.get_meta("impact", 0.0))
	_kit_play(key, total, clampf(impact - windup, 0.0, anim.length), BLEND, windup)


## Coups spéciaux du Fantassin sur le modèle Tripo. Faux si `kind` n'a pas de clip dédié (l'ancien chemin s'en charge :
## estoc plongeant, poses fabriquées `proc/plunge_*` déjà dédiées et jouées à vitesse 1).
func _kit_special(kind: String) -> bool:
	match kind:
		"charge":
			return _kit_play("charge", INF, 0.0, 0.15)   # Estoc chargé : lame armée, tenue tant que le clic l'est
		"charge_cancel":
			_lock_left = 0.0
			_tail_left = 0.0
			return true
		"charge_release":
			_kit_synced("charge_release")
			return true
		"rising":
			_kit_synced("rising")
			return true
		"spin":
			_kit_synced("spin")
			_spin_model()   # Moulinet : le geste de revers, plus le tour complet du modèle
			return true
		"dash":
			_kit_synced("dash_attack")
			return true
	return false


func _on_jumped() -> void:
	if not kit:
		_play("jump", 1.2)
		return
	if _lock_left <= 0.0:
		_kit_play("jump", 0.0, 0.0, 0.06)


## Réception de saut (modèle Tripo) : jouée si la chute était assez rapide et qu'aucun geste n'est en cours.
func _on_landed() -> void:
	var fall := -_min_vy
	_min_vy = 0.0
	if not kit or suspended or _lock_left > 0.0 or fall < float(_kit_cfg.get("land_min_fall_speed", 4.0)):
		return
	var moving := Vector2(hero.velocity.x, hero.velocity.z).length() > 0.6
	# En course, la réception est brève (la course reprend) ; à l'arrêt, les genoux amortissent jusqu'au bout
	var hold := float(_kit_cfg.get("land_lock_moving_s", 0.12)) if moving else kit_clip_length("land") * 0.6
	_kit_play("land", hold, 0.0, 0.05)
	_running = moving


## Coup reçu (modèle Tripo) : gros recul → garde brisée ; sinon coup de face, et le buste penche à l'opposé de
## l'attaquant (de côté, de dos ou de face).
func _on_hurt(origin: Vector3, knockback: float) -> void:
	if not kit or suspended:
		return
	_hit_pending = false
	var push := hero.global_position - origin
	push.y = 0.0
	if knockback >= float(_kit_cfg.get("heavy_knockback", 12.0)):
		_kit_action("hit_heavy")
		return
	_kit_action("hit")
	if flinch != null:
		flinch.call("push", push)


func _kit_process(delta: float) -> void:
	if feet != null:
		feet.set("running", _lock_left <= 0.0 and _current in ["run", kit_clip("run_start")])
		feet.set("braking", _current != "" and _current == kit_clip("run_stop"))
	if _hit_pending:
		_hit_pending = false
		_kit_action("hit")
		if flinch != null:
			flinch.call("push", Vector3.ZERO, 0.6)
	var v := Vector2(hero.velocity.x, hero.velocity.z).length()
	var on_floor := hero.is_on_floor()
	if not on_floor:
		_min_vy = minf(_min_vy, hero.velocity.y)
	if _lock_left > 0.0:
		_lock_left -= delta
		return
	if _tail_left > 0.0:
		_tail_left -= delta
		var moving := v > 0.6 or not on_floor
		if not (moving and bool(_kit_cfg.get("tail_cancel", true))) and player.is_playing():
			return
		_tail_left = 0.0
	if not on_floor:
		if _current == kit_clip("jump") and player.is_playing():
			return
		var air := kit_clip("air")
		if air != "" and _current != air:
			_current = air
			_cut(air, 0.15)
			player.speed_scale = KIT_SPEED
		return
	if v > 0.6:
		if not _running:
			_running = true
			if (_current == idle_clip or _current.begins_with(POSTURE + "/") or _current == kit_clip("run_stop")) \
					and _kit_play("run_start", kit_clip_length("run_start") * 0.9, 0.0, 0.08):
				return
		var run_speed := HeroMotion.run_pace(feet, _kit_cfg, v, RUN_SPEED_REF)   # cadence et foulée = vitesse au sol
		if _current != "" and _current == kit_clip("run_start"):
			# La course reprend au même instant de son cycle que la fin du démarrage (fabriqué ainsi)
			var at := player.current_animation_position
			_current = "run"
			_cut("run", 0.08)
			var run_clip := player.get_animation("run")
			player.seek(fposmod(at - float(run_clip.get_meta("trim_s", 0.0)), run_clip.length), true)
		_play("run", run_speed)
		return
	if _running:
		_running = false
		if _current == "run" and _kit_play("run_stop", kit_clip_length("run_stop") * 0.8, 0.0, 0.08):
			return
	_rest(delta)
