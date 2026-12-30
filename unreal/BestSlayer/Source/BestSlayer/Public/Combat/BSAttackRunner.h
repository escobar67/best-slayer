#pragma once

#include "CoreMinimal.h"

/**
 * Déroulé d'une attaque en ticks de 60 Hz (GDD Combat F3, F4), porté de `src/gameplay/combat/attack_runner.gd`.
 * Phases préparation → active → récupération ; la fenêtre de combo s'ouvre au début de la récupération.
 * Logique pure : le propriétaire interroge la zone de coup pendant les ticks actifs.
 *
 * | État         | Sortie                                                     |
 * |--------------|------------------------------------------------------------|
 * | Idle         | → Windup (`Start`)                                         |
 * | Windup       | → Active après Phases[0] ticks                             |
 * | Active       | un événement Active par tick ; → Recovery après Phases[1]  |
 * | Recovery     | ouvre la fenêtre de combo ; → Idle (« Done ») après Phases[2] |
 */
class BESTSLAYER_API FBSAttackRunner
{
public:
	enum class EPhase : uint8 { Idle, Windup, Active, Recovery };
	enum class EEvent : uint8 { None, Active, Recovery, Done };

	EPhase Phase = EPhase::Idle;
	TArray<int32> Phases = {0, 0, 0};
	/** Index du tick actif en cours (1..n), 0 hors phase active. */
	int32 ActiveIndex = 0;
	int32 ComboWindowLeft = 0;
	int32 ComboWindowTicks = 24;

	/**
	 * F4 : secteur (degrés) couvert au tick actif K sur N. Angle positif = à droite du coup (lacet Unreal).
	 * Le coup 1 balaie de gauche à droite ; bReverse (coup 2) de droite à gauche.
	 * Renvoie (début, fin) en degrés.
	 */
	static FVector2D Sector(int32 K, int32 N, float HalfArcDeg, bool bReverse);

	bool IsBusy() const { return Phase != EPhase::Idle; }
	int32 TotalTicks() const;
	/** Ticks restants avant la fin du coup en cours (0 au repos) : borne la mémoire de clic. */
	int32 TicksLeft() const;

	void Start(const TArray<int32>& InPhases);
	/** Annule l'attaque (dash) ; bKeepCombo laisse la fenêtre de combo ouverte. */
	void Cancel(bool bKeepCombo);
	void CloseCombo() { ComboWindowLeft = 0; }
	/** Avance d'un tick. */
	EEvent Step();

private:
	int32 Left = 0;
};
