extends RefCounted
## Événements de combat (GDD Combat R11, ADR-0002) : émis par Combat.apply et par les attaquants, une fois par coup.
## Écouteurs prévus : XP, Objets, Feedback, Sons, HUD, Comeback, Boss adaptatifs. Jamais de référence à l'interface ici.

signal attack_started(attacker: Object, combo_step: int)
signal hit_landed(packet: RefCounted, target: Object)
signal damage_taken(packet: RefCounted, target: Object)
signal crit(packet: RefCounted, target: Object)
signal killed(victim: Object, killer: Object)
signal interrupted(target: Object)
signal projectile_reflected(projectile: Object, by: Object)
