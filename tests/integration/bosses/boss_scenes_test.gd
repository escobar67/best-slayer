extends GdUnitTestSuite
## Story boss-001 — Régression : les scènes de boss se chargent avec un script valide.
## Avant la story, `boss_base.gd` redéclarait `xp_scale` (déjà dans EnemyBase) : erreur d'analyse sous Godot 4.7,
## aucun boss ne pouvait apparaître en jeu.

const SCENES := [
	"res://src/gameplay/bosses/contremaitre.tscn",
	"res://src/gameplay/bosses/mere_crachat.tscn",
	"res://src/gameplay/bosses/grand_recycleur.tscn",
]


func test_boss_scripts_compile_and_scenes_instantiate_with_script() -> void:
	for path: String in SCENES:
		# Arrange
		var scene := load(path) as PackedScene
		assert_object(scene).is_not_null()
		# Act
		var boss: Node = auto_free(scene.instantiate())
		# Assert
		var script := boss.get_script() as Script
		assert_object(script).is_not_null()
		assert_bool(script.can_instantiate()).is_true()
		assert_bool(boss.has_signal("stagger_changed")).is_true()
