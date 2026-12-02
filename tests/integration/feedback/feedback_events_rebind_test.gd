extends GdUnitTestSuite
## Régression CI du 2026-12-02 : l'émetteur d'événements de Combat (`Combat._events`, variable statique) avait été recréé
## pendant la suite ; Feedback restait branché sur l'ancien et n'affichait plus aucun retour de coup (chiffres, étincelles,
## recul). Feedback doit se rebrancher tout seul sur l'émetteur courant.

const Combat := preload("res://src/gameplay/combat/combat.gd")

var _saved: RefCounted


func before_test() -> void:
	_saved = Combat._events


func after_test() -> void:
	# Remet l'émetteur d'origine : les autres tests et Feedback le retrouvent
	Combat._events = _saved
	await get_tree().process_frame


func test_feedback_rebinds_to_a_recreated_combat_events_emitter() -> void:
	# Arrange : l'émetteur est recréé (comme après le déchargement du script de Combat)
	Combat._events = null
	var fresh: RefCounted = Combat.events()
	# Act : une image passe
	await get_tree().process_frame
	# Assert : Feedback écoute le nouvel émetteur
	assert_bool(fresh.damage_taken.is_connected(Feedback._on_damage_taken)).is_true()
	assert_bool(fresh.killed.is_connected(Feedback._on_killed)).is_true()


func test_feedback_stays_bound_once_to_the_same_emitter() -> void:
	# Act : plusieurs images sans changement
	for i in 3:
		await get_tree().process_frame
	# Assert : un seul branchement (pas de doublon qui afficherait deux chiffres par coup)
	var n := 0
	for conn in Combat.events().damage_taken.get_connections():
		if (conn["callable"] as Callable).get_object() == Feedback:
			n += 1
	assert_int(n).is_equal(1)
