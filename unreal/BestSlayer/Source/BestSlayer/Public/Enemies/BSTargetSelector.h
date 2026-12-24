#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

/** Un héros que le monstre peut viser ce pas-ci. */
struct FBSTargetCandidate
{
	/** Identité stable du héros (GetUniqueID). */
	int64 Key = -1;
	/** Rang dans l'équipe : départage deux scores égaux. */
	int32 Slot = 0;
	/** Distance au sol (m). */
	double DistanceM = 0.0;
	/** Tient sa garde (Brèche) : il provoque les monstres proches. */
	bool bGuarding = false;
};

/**
 * Choix de cible par menace (GDD IA ennemie F1, `target_selector.gd`), une instance par monstre ou boss.
 * Score = distance − bonus ; le plus petit gagne. Celui qui frappe attire (ThreatBonus pendant ThreatWindow), les Élites
 * et les boss préfèrent en plus celui qui leur a fait le plus de dégâts récemment, et une garde levée de près passe
 * devant tous. Hystérésis : SwitchMargin m d'avance et SwitchCooldown s depuis le dernier changement, sauf cible perdue
 * ou provocation. L'horloge (Now, s) vient de l'appelant.
 */
class BESTSLAYER_API FBSTargetSelector
{
public:
	FBSTargetingData Cfg;

	/** Le héros Key vient d'infliger Amount dégâts. */
	void RecordHit(int64 Key, double Now, double Amount);
	/** Dégâts récents du héros, moitié moins toutes les DamageHalfLife s. */
	double DamageThreat(int64 Key, double Now) const;
	/** Score d'un candidat ; Top : plus grande menace de dégâts parmi les candidats. */
	double Score(const FBSTargetCandidate& Hero, double Now, double Top) const;
	/** Clé du héros à viser, -1 sans candidat. */
	int64 Pick(const TArray<FBSTargetCandidate>& Heroes, double Now);
	int64 GetCurrent() const { return Current; }

private:
	struct FThreat
	{
		double LastHitAt = -1.e12;
		double Damage = 0.0;
		double DamageAt = 0.0;
	};
	bool Taunts(const FBSTargetCandidate& Hero) const;
	void SwitchTo(int64 Key, double Now);

	TMap<int64, FThreat> Threats;
	int64 Current = -1;
	double LastSwitch = -1.e12;
};
