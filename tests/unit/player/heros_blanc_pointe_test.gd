extends GdUnitTestSuite
## Retour de Juan David (2026-12-10) sur Demain-9 : « elle apparaît en blanc » et « toujours sur la pointe des pieds ».
## 1) Blanc : le liseré (`rim`) de Godot 4.7 ajoute `rim × mix(1, albédo, rim_tint) × couleur de la lumière` sans
##    tenir compte de l'angle de la lumière, et sur une matière rugueuse (rugosité ≈ 1 : exposant ≈ 0) sur TOUT le
##    modèle. Avec rim 1 et rim_tint 0, chaque lampe et le contre-jour d'accent recouvraient le héros de blanc. La part
##    blanche du liseré, rim × (1 − rim_tint), reste sous `WHITE_RIM_MAX` pour les quatre héros.
## 2) Pointe des pieds : au repos (Idle_Loop), le pied du modèle Tripo de Demain-9 garde l'inclinaison de sa pose de
##    repos (pied à plat), à `FOOT_TOLERANCE_DEG` près (avant : 31° de trop, hérités de l'ancien modèle à la cuisson,
##    tools/art/cuire_heros_tripo.gd > flat_feet).

const GameData := preload("res://src/core/game_data.gd")
const HEROES := ["fantassin", "breche", "severe", "demain_9"]
const WHITE_RIM_MAX := 0.1
const FOOT_TOLERANCE_DEG := 5.0
const DEMAIN := "res://assets/models/characters/chr_demain_9_tripo.tscn"
const P := "mixamorig_"


func test_look_des_heros_liseret_blanc_borne() -> void:
	for id: String in HEROES:
		var look: Dictionary = GameData.get_domain("hero_%s" % id).get("look", {})
		var white := float(look.get("rim", 0.0)) * (1.0 - float(look.get("rim_tint", 0.0)))
		assert_float(white).override_failure_message("%s : part blanche du liseré %.2f (max %.2f)" % [id, white,
			WHITE_RIM_MAX]).is_less_equal(WHITE_RIM_MAX)


func test_demain_9_au_repos_pieds_a_plat() -> void:
	# Arrange
	var model := auto_free((load(DEMAIN) as PackedScene).instantiate()) as Node3D
	add_child(model)
	var player := model.get_node("Rig/RosterMotion") as AnimationPlayer
	var sk := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	player.stop()
	sk.reset_bone_poses()
	var rest := {"Left": _pitch(sk, "Left"), "Right": _pitch(sk, "Right")}
	# Act
	player.play("Idle_Loop")
	player.seek(0.5, true)
	player.pause()
	# Assert
	for side: String in rest:
		var gap := _pitch(sk, side) - float(rest[side])
		assert_float(absf(gap)).override_failure_message("pied %s pointé de %.1f° de plus qu'au repos" % [side, gap]) \
			.is_less_equal(FOOT_TOLERANCE_DEG)


## Angle (degrés) de l'axe cheville → base des orteils sous l'horizontale (positif = pointe vers le bas).
func _pitch(sk: Skeleton3D, side: String) -> float:
	var foot := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(P + side + "Foot"))).origin
	var toe := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(P + side + "ToeBase"))).origin
	var d := toe - foot
	return rad_to_deg(atan2(-d.y, Vector2(d.x, d.z).length()))
