# PROTOTYPE - NOT FOR PRODUCTION
# Question: 2 instances ENet 127.0.0.1, poignée de main RPC, coût des instantanés/entrées (ADR-0015)
# Date: 2026-11-21
extends SceneTree

func _initialize() -> void:
	Engine.max_fps = 120
	var n: Node = load("res://net.gd").new()
	n.name = "Net"
	root.add_child(n)
