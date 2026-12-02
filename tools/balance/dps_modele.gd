extends SceneTree
## Affiche le DPS sur cible unique que prévoit le modèle d'équilibrage (`tests/balance/balance_model.gd`), par héros et
## par minute, pour le comparer aux parties mesurées (`partie_mesuree.gd`). Observation seulement.
## Linux : <godot> --headless --path . -s res://tools/balance/dps_modele.gd

const BalanceModel := preload("res://tests/balance/balance_model.gd")
const GameData := preload("res://src/core/game_data.gd")


func _initialize() -> void:
	GameData.load_all()
	for policy: String in [BalanceModel.MOYEN_TEST, BalanceModel.MOYEN_REEL]:
		for hero: String in BalanceModel.HEROES:
			var list := BalanceModel.runs(hero, policy, 40)
			var parts: Array[String] = []
			for minute: float in [5.0, 10.5, 15.0, 20.5, 26.0]:
				parts.append("%.1f min : DPS %.0f, niv. %.0f" % [minute, BalanceModel.mean(list, minute, "dps"),
						BalanceModel.mean(list, minute, "level")])
			print("MODELE %s %s | %s" % [policy, hero, " | ".join(parts)])
	quit(0)
