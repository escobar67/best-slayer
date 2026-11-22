extends GdUnitTestSuite
## Couvre : ADR-0015 point 13 (corrections de prédiction exposées en debug, F3) ; plan multijoueur E17 et E19.

const NetDebugOverlay := preload("res://src/ui/net_debug_overlay.gd")


func test_predicted_guest_sees_prediction_line() -> void:
	# Arrange
	var stats := {"role": "guest", "pred": {"err_mean_cm": 0.31, "smooth": 23, "snaps": 0, "dilation": 1.02}}
	# Act
	var text := NetDebugOverlay.text_for(stats)
	# Assert
	assert_str(text).contains("Prédiction · écart 0.3 cm · corrigé 23 · visible 0 · horloge ×1.020")


func test_host_without_prediction_has_no_prediction_line() -> void:
	# Arrange / Act
	var text := NetDebugOverlay.text_for({"role": "host"})
	# Assert
	assert_str(text).not_contains("Prédiction")
