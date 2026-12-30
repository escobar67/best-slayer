#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;
struct FBSVfxMesh;

/** Réglages de la Nuit Néon (`mutators.json > neon_night`) ; portées en cm. */
struct BESTSLAYER_API FBSMatchNightTuning
{
	float AmbientMult = 0.75f;
	float SunMult = 0.4f;
	float SkyMult = 0.25f;
	float ExposureMult = 0.9f;
	float FogDensityMult = 1.2f;
	float FogDarken = 0.45f;
	/** Part de lumière ambiante sous laquelle la nuit ne descend jamais : l'arène reste lisible. */
	float VisibilityFloor = 0.15f;
	float HeroGlowEnergy = 1.4f;
	float HeroGlowRangeCm = 900.f;
	float EnemyGlowEnergy = 1.6f;
	/** Part de la lueur d'un ennemi au repos ; pleine quand il prépare son coup. */
	float EnemyGlowIdle = 0.35f;
	float EnemyGlowRangeCm = 500.f;

	void Load(const FBSFlatJson& MutatorsJson);
	/** Valeur d'un multiplicateur à la part K (0 à 1) de la tombée de la nuit. */
	static float At(float Mult, float K);
	/**
	 * Multiplicateur de la lumière du ciel. Captured : ce que sa capture perd déjà, parce que le ciel ou le soleil
	 * qu'elle regarde s'assombrit ; compensé pour que l'ambiante baisse de AmbientMult, pas du produit des deux.
	 */
	float SkyLightMult(float K, float Captured) const;
	/** Décalage d'exposition (EV) à la part K. */
	float ExposureShift(float K) const;
	/** Énergie de la lueur d'un ennemi, selon l'avancement de sa préparation (0 à 1). */
	float EnemyGlow(float Telegraph) const;
};

/**
 * Qui éclaire quel ennemi : un nombre fixe de lampes suit les plus proches du héros. Une lampe attribuée le reste tant que
 * son ennemi compte parmi eux ; un départ s'éteint en fondu avant que la lampe serve ailleurs, jamais de saut de lumière.
 */
class BESTSLAYER_API FBSMatchLampPool
{
public:
	struct FLamp
	{
		/** Identifiant de l'ennemi suivi ; 0 : libre. */
		uint32 Id = 0;
		/** Part allumée (0 à 1). */
		float Level = 0.f;
		bool bLeaving = false;
	};
	explicit FBSMatchLampPool(int32 Count = 20) { for (int32 i = 0; i < Count; ++i) { Lamps.Add(FLamp()); } }
	/** Nearest : identifiants à éclairer, du plus proche au plus lointain. */
	void Tick(const TArray<uint32>& Nearest, float Dt);
	const TArray<FLamp>& Get() const { return Lamps; }

private:
	TArray<FLamp> Lamps;
};

/**
 * Aura des transformations (`transformation_aura.gd`) : pour chacune, des braises de sa couleur montent autour du corps en
 * tournant, et restent où elles sont nées quand le héros se déplace. Présentation pure, sans hasard de la partie.
 */
class BESTSLAYER_API FBSMatchAura
{
public:
	/** Braises par transformation, et vie de chacune (s). */
	static constexpr int32 Motes = 18;
	static constexpr float LifeS = 1.8f;
	static constexpr float LightRangeCm = 320.f;
	static constexpr float LightHeightCm = 100.f;

	void Add(const FLinearColor& Color);
	/** Lueur choisie au Foyer : remplace la précédente, plus discrète qu'une transformation ; vide l'enlève. */
	void Wear(const TArray<FLinearColor>& Tints);
	int32 Num() const { return Colors.Num(); }
	/** Feet : pieds du héros (cm). bOn faux (héros à terre) : plus de nouvelles braises, la lueur s'éteint. */
	void Tick(float Dt, const FVector& Feet, bool bOn);
	/** Braises face à la caméra, dans la couche lumineuse des effets. */
	void Draw(FBSVfxMesh& Glow, const FVector& Eye, float EnergyRef) const;
	/** Couleur moyenne et énergie de la lueur, à peine pulsée. */
	FLinearColor LightColor() const;
	float LightEnergy() const;

private:
	struct FMote
	{
		FVector At = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		float Age = 0.f;
		float SizeCm = 0.f;
		int32 Births = 0;
		bool bLit = false;
	};
	void Birth(int32 Index, const FVector& Feet);

	TArray<FLinearColor> Colors;
	/** Premières couleurs : celles de la lueur portée. */
	int32 Worn = 0;
	TArray<FMote> Pool;
	float Clock = 0.f;
	float Power = 0.f;
};
