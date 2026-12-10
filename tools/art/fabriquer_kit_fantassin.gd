extends SceneTree
## Fabrique les clips dédiés du Fantassin (audit AAA 2026-12-09, constat 9 : « plus aucun clip joué à une autre vitesse
## que 1 pour simuler un autre geste »), sur l'ancien squelette Mixamo, avant leur cuisson sur le modèle Tripo.
##
## Chaque pièce du kit reçoit son propre geste, tranché dans les clips de la Universal Animation Library 1 et 2 de
## Quaternius (CC0) reciblés par `recibler_ual_fantassin.gd` (bibliothèque intermédiaire hors dépôt), et joué à
## vitesse 1 : la tranche est choisie pour que le geste dure ce que dure le coup en jeu. Démarrage et arrêt de course
## sont composés (repos → course avec appui vers l'avant ; course → garde avec freinage et flexion des genoux).
## Le moment de l'impact (pointe de l'épée la plus rapide) est mesuré et rangé dans la méta `impact` du clip (s) :
## `HeroAnimator` cale ce moment sur le premier tick actif du coup.
##
## Chaîne complète (téléchargement CC0 sur opengameart.org, hors dépôt) :
##   godot --headless --path . -s res://tools/art/recibler_ual_fantassin.gd -- <UAL2_Standard.glb> <brut.res> \
##     Sword_Regular_A Sword_Regular_B Sword_Regular_C Sword_Dash_RM Shield_Dash_RM OverhandThrow Melee_Hook \
##     Idle_Shield_Break
##   godot --headless --path . -s res://tools/art/recibler_ual_fantassin.gd -- <AnimationLibrary_Godot_Standard.glb> \
##     <brut.res> Sword_Attack Jump_Start Jump_Land Hit_Chest
##   godot --headless --path . -s res://tools/art/fabriquer_kit_fantassin.gd -- <brut.res>
##   godot --headless --path . -s res://tools/art/cuire_animations_tripo.gd -- kit
## Sortie : assets/animations/fantassin_kit.res (puis fantassin_tripo_kit.res par la cuisson).

const OLD := "res://assets/models/characters/chr_fantassin_anim.glb"
const UAL := "res://assets/animations/fantassin_ual.res"
const OUT := "res://assets/animations/fantassin_kit.res"
const FPS := 30.0
## Tranches : pièce → [clip source, début (s), fin (s)]. Vitesse 1 : la durée du clip est celle de la tranche.
const SLICES := {
	"combo_1": ["src/Sword_Regular_A", 0.0, 0.43],      # coup 1 : remontée en diagonale
	"combo_2": ["src/Sword_Regular_B", 0.0, 0.53],      # coup 2 : redescente de haut en bas
	"combo_3": ["src/Sword_Attack", 0.0, 0.95],         # finisher : lame levée à deux temps, frappe au sol
	"rising": ["src/Sword_Regular_C", 0.22, 0.75],      # Lame montante : bond, lame qui monte
	"charge_release": ["src/Sword_Regular_C", 0.64, 1.30],  # Estoc chargé : fente, lame tendue devant
	"spin": ["src/Melee_Hook", 0.0, 0.47],              # Moulinet : grand revers (le modèle tourne aussi)
	"dash_attack": ["src/Sword_Dash_RM", 0.0, 0.55],    # attaque en dash : ruée basse, lame en avant
	"dash": ["src/Shield_Dash_RM", 0.0, 0.40],          # dash : buste plongé vers l'avant
	"skill_throw": ["src/OverhandThrow", 0.18, 0.95],   # Lame boomerang : lancer par-dessus l'épaule
	"jump_start": ["src/Jump_Start", 0.12, 0.55],       # impulsion (l'accroupi d'avant le saut est retiré)
	"land": ["src/Jump_Land", 0.12, 0.75],              # réception : genoux qui amortissent
	"hit_front": ["src/Hit_Chest", 0.0, 0.33],          # coup reçu de face
	"hit_heavy": ["src/Idle_Shield_Break", 0.0, 0.70],  # gros coup : bras rejetés, garde brisée
}
## Pose tenue de l'Estoc chargé (boucle d'une seconde entre deux instants de la fente armée : la lame tremble).
const CHARGE_HOLD := ["src/Sword_Regular_C", 0.64, 0.60, 1.0]
## Pièces dont l'impact est mesuré (pointe d'épée la plus rapide).
const STRIKES := ["combo_1", "combo_2", "combo_3", "rising", "charge_release", "spin", "dash_attack", "skill_throw"]
## Démarrage : repos → course en RUN_START_S (fin = même instant du cycle de course), penché de START_LEAN_DEG.
const RUN_START_S := 0.27
const START_LEAN_DEG := 14.0
## Arrêt : course → garde en RUN_STOP_S, buste rejeté de STOP_LEAN_DEG, hanches baissées de STOP_DIP_M au milieu.
const RUN_STOP_S := 0.36
const STOP_LEAN_DEG := -10.0
const STOP_DIP_M := 0.07
const IDLE := "ual/Sword_Idle"
const RUN := "run"

var _sk: Skeleton3D
var _ap: AnimationPlayer
var _sk_path := ""
var _fwd := Vector3.FORWARD
## Haut du monde dans le repère du squelette (le squelette Mixamo du GLB est couché : -Z en haut).
var _up := Vector3.UP
var _hips := -1


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.is_empty():
		push_error("usage : -- <bibliothèque brute reciblée.res>")
		quit(1)
		return
	var old := (load(OLD) as PackedScene).instantiate() as Node3D
	root.add_child(old)
	await process_frame
	_sk = old.find_child("Skeleton3D", true, false) as Skeleton3D
	_ap = old.find_child("AnimationPlayer", true, false) as AnimationPlayer
	_ap.add_animation_library("ual", load(UAL) as AnimationLibrary)
	_ap.add_animation_library("src", load(args[0]) as AnimationLibrary)
	_sk_path = str(_ap.get_node(_ap.root_node).get_path_to(_sk))
	_hips = _sk.find_bone("mixamorig_Hips")
	var foot := _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftFoot")).origin
	var toe := _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftToeBase")).origin
	_up = (_sk.global_basis.orthonormalized().inverse() * Vector3.UP).normalized()
	var ft := toe - foot
	_fwd = (ft - _up * ft.dot(_up)).normalized()
	var sword := old.find_child("Epee", true, false) as MeshInstance3D
	var lib := AnimationLibrary.new()
	for piece: String in SLICES:
		var s: Array = SLICES[piece]
		var anim := _slice(str(s[0]), float(s[1]), float(s[2]))
		if piece in STRIKES and sword != null:
			anim.set_meta("impact", _impact(anim, sword))
		lib.add_animation(piece, anim)
		print("pièce ", piece, " ", anim.length, " s", " impact %.3f" % float(anim.get_meta("impact", -1.0)))
	lib.add_animation("charge_hold", _hold(str(CHARGE_HOLD[0]), float(CHARGE_HOLD[1]), float(CHARGE_HOLD[2]),
		float(CHARGE_HOLD[3])))
	lib.add_animation("run_start", _run_start())
	lib.add_animation("run_stop", _run_stop())
	var err := ResourceSaver.save(lib, OUT)
	print("écrit ", OUT, " err=", err)
	quit(err)


## Pose du clip `clip` à `t` : rotations locales de tous les os et position de la hanche.
func _sample(clip: String, t: float) -> Array:
	_ap.play(clip)
	_ap.seek(clampf(t, 0.0, _ap.get_animation(clip).length), true)
	_ap.pause()
	var rots: Array[Quaternion] = []
	for b in _sk.get_bone_count():
		rots.append(_sk.get_bone_pose_rotation(b))
	return [rots, _sk.get_bone_pose_position(_hips)]


func _new_anim(length: float) -> Array:
	var anim := Animation.new()
	anim.length = length
	anim.step = 1.0 / FPS
	var tracks := PackedInt32Array()
	for b in _sk.get_bone_count():
		var t := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(t, "%s:%s" % [_sk_path, _sk.get_bone_name(b)])
		tracks.append(t)
	var hp := anim.add_track(Animation.TYPE_POSITION_3D)
	anim.track_set_path(hp, "%s:mixamorig_Hips" % _sk_path)
	return [anim, tracks, hp]


func _key(made: Array, time: float, pose: Array) -> void:
	var anim := made[0] as Animation
	var tracks := made[1] as PackedInt32Array
	var rots: Array = pose[0]
	for b in tracks.size():
		anim.rotation_track_insert_key(tracks[b], time, rots[b])
	anim.position_track_insert_key(int(made[2]), time, pose[1])


## Tranche [from, to] de `clip`, à vitesse 1.
func _slice(clip: String, from: float, to: float) -> Animation:
	var made := _new_anim(to - from)
	var frames := maxi(1, roundi((to - from) * FPS))
	for f in frames + 1:
		var time := (to - from) * f / frames
		_key(made, time, _sample(clip, from + time))
	return made[0]


## Boucle tenue : pose `a` → pose `b` → pose `a` sur `length` s.
func _hold(clip: String, a: float, b: float, length: float) -> Animation:
	var made := _new_anim(length)
	var pa := _sample(clip, a)
	var pb := _sample(clip, b)
	for f in 3:
		_key(made, length * f / 2.0, pb if f == 1 else pa)
	(made[0] as Animation).loop_mode = Animation.LOOP_LINEAR
	return made[0]


## Mélange de deux poses (`w` = part de `b`), buste penché de `lean` rad, hanche baissée de `dip` m.
func _mix(a: Array, b: Array, w: float, lean: float, dip: float) -> Array:
	var rots: Array[Quaternion] = []
	for i in (a[0] as Array).size():
		rots.append(((a[0] as Array)[i] as Quaternion).slerp((b[0] as Array)[i], w))
	var hips: Vector3 = (a[1] as Vector3).lerp(b[1], w)
	var axis := _up.cross(_fwd).normalized()   # tourner autour de cet axe penche vers l'avant
	var tilt := Quaternion(axis, lean)
	rots[_hips] = tilt * rots[_hips]
	# Le bassin est la racine du squelette : la hauteur se règle dans son repère (échelle du squelette comprise)
	hips -= _up * dip / maxf(_sk.global_basis.get_scale().y, 0.0001)
	return [rots, hips]


func _run_start() -> Animation:
	var made := _new_anim(RUN_START_S)
	var idle := _sample(IDLE, 0.0)
	var frames := roundi(RUN_START_S * FPS)
	for f in frames + 1:
		var time := RUN_START_S * f / frames
		var k := float(f) / frames
		var w := k * k * (3.0 - 2.0 * k)
		var lean := deg_to_rad(START_LEAN_DEG) * sin(PI * k) + deg_to_rad(START_LEAN_DEG) * 0.3 * k
		_key(made, time, _mix(idle, _sample(RUN, time), w, lean, 0.0))
	return made[0]


func _run_stop() -> Animation:
	var made := _new_anim(RUN_STOP_S)
	var frames := roundi(RUN_STOP_S * FPS)
	for f in frames + 1:
		var time := RUN_STOP_S * f / frames
		var k := float(f) / frames
		var w := 1.0 - pow(1.0 - k, 2.0)
		_key(made, time, _mix(_sample(RUN, time), _sample(IDLE, time), w, deg_to_rad(STOP_LEAN_DEG) * sin(PI * k),
			STOP_DIP_M * sin(PI * k)))
	return made[0]


## Instant (s) où la pointe de l'épée va le plus vite dans `anim` (la frappe).
func _impact(anim: Animation, sword: MeshInstance3D) -> float:
	var lib := AnimationLibrary.new()
	lib.add_animation("x", anim)
	if _ap.has_animation_library("mesure"):
		_ap.remove_animation_library("mesure")
	_ap.add_animation_library("mesure", lib)
	var hand := _sk.find_bone("mixamorig_RightHand")
	var tip_local := sword.transform * Vector3(0.0, sword.get_aabb().end.y, 0.0)
	var best := 0.0
	var best_t := 0.0
	var prev := Vector3.INF
	var frames := roundi(anim.length * FPS)
	for f in frames + 1:
		var t := anim.length * f / frames
		_ap.play("mesure/x")
		_ap.seek(t, true)
		_ap.pause()
		var tip := _sk.global_transform * _sk.get_bone_global_pose(hand) * tip_local
		if prev != Vector3.INF and prev.distance_to(tip) > best:
			best = prev.distance_to(tip)
			best_t = t
		prev = tip
	return best_t
