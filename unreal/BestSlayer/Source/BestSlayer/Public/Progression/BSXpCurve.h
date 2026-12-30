#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Niveau et XP d'un héros après un gain. */
struct BESTSLAYER_API FBSXpGain
{
	int32 Level = 1;
	int32 Xp = 0;
	int32 LevelsGained = 0;
};

/** Un héros qui peut recevoir une part d'XP. */
struct BESTSLAYER_API FBSXpReceiver
{
	/** Position en centimètres Unreal (la hauteur est ignorée). */
	FVector At = FVector::ZeroVector;
	bool bAlive = true;
};

/**
 * Courbe d'XP, valeur des gemmes et partage en coop (GDD XP & niveaux F1 à F4), portés de `xp_math.gd` et
 * `xp_distributor.gd`. Réglages : `progression.json`.
 */
struct BESTSLAYER_API FBSXpCurve
{
	int32 XpBase = 4;
	int32 XpGrowth = 2;
	int32 XpLateGrowth = 0;
	int32 XpKnee = 5;
	int32 MaxLevel = 30;
	/** Paliers de valeur des gemmes : minutes → multiplicateur. */
	TArray<float> TierMinutes;
	TArray<float> TierValues;
	/** F3 : bonus fixe d'un niveau. */
	float LevelBonusHealth = 3.f;
	float LevelBonusDamageAdd = 0.015f;
	/** F4 : partage aux coéquipiers proches (m, part reçue). */
	float ShareDistanceM = 15.f;
	float ShareFraction = 1.f;
	/** Part d'une gemme ramassée par un allié que garde un joueur à terre, où qu'il soit tombé (`xp_downed_share`) ; 0 : rien, comme dans Godot. */
	float DownedShare = 0.f;
	/** Rayon d'attraction des gemmes (m), avant les objets. */
	float PickupRadiusM = 3.f;
	float GemMagnetAccel = 45.f;
	float GemMagnetMaxSpeed = 32.f;

	bool Load(const FBSFlatJson& Progression, TArray<FString>& OutErrors);

	/** XP pour passer du niveau Level au suivant. */
	int32 Cost(int32 Level) const;
	/** XP totale pour avoir fini le niveau Level. */
	int32 Cumulative(int32 Level) const;
	/** F1 : multiplicateur des gemmes à cette minute de la partie. */
	float ValueTier(float Minutes) const;
	/** Le surplus est gardé ; un niveau à chaque seuil. Au niveau maximal, l'XP reste à 0. */
	FBSXpGain Add(int32 Level, int32 Xp, int32 Amount) const;
	/**
	 * F4 : part de chaque héros pour une gemme ramassée par Picker. Un
	 * coéquipier mort ou trop loin ne reçoit rien ; le ramasseur reçoit toujours tout.
	 */
	TArray<int32> Shares(int32 Picker, const TArray<FBSXpReceiver>& Heroes, int32 Value) const;
};
