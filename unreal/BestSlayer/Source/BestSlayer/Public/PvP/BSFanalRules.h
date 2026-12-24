#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpMatchConfig.h"

/**
 * Aspect du Fanal en fonctions pures (portage des règles d'aspect de `fanal_look.gd`) : la flamme DESCEND quand les PV
 * baissent, la Faille MONTE par crans avec la pression de la moitié. Hauteurs en mètres depuis le sol.
 */
namespace BSFanalRules
{
	/** Hauteur de la Faille au cran Notch. Exemple (0,5 → 7,2 m, 10 crans) : cran 5 → 3,85 m. */
	BESTSLAYER_API float NotchHeight(int32 Notch, const FBSFanalLookConfig& Cfg);
	/** Cran visé depuis Current : monte dès qu'il est franchi, redescend avec un retard de NotchHysteresis cran. */
	BESTSLAYER_API int32 NotchFor(float Pressure, int32 Current, const FBSFanalLookConfig& Cfg);
	/** Exemple (1,25 → 7,75 m) : 100 % → 7,75 ; 50 % → 4,5. */
	BESTSLAYER_API float FlameHeight(float HealthRatio, const FBSFanalLookConfig& Cfg);
	BESTSLAYER_API float FlameSize(float HealthRatio, const FBSFanalLookConfig& Cfg);
	/** Vacillement : nul au-dessus de GutterBelow, plein à 0. */
	BESTSLAYER_API float Gutter(float HealthRatio, const FBSFanalLookConfig& Cfg);
	/** Usure : 0 intacte, 1 ruine. */
	BESTSLAYER_API float Wear(float HealthRatio, const FBSFanalLookConfig& Cfg);
	/** Vitraux tombés sur Count. Exemple (16) : 40 % → 11. */
	BESTSLAYER_API int32 TornPanes(float HealthRatio, int32 Count, const FBSFanalLookConfig& Cfg);
	BESTSLAYER_API int32 SmokeLevel(float HealthRatio, const FBSFanalLookConfig& Cfg);
	/** Tablettes de runes allumées pour une Faille à RiftM mètres. */
	BESTSLAYER_API int32 GaugeLit(float RiftM, const FBSFanalLookConfig& Cfg);
	BESTSLAYER_API bool IsOverflowing(float Pressure);
	/** 0 intacte, 1 un pinacle brisé, 2 deux, 3 la flèche penche. */
	BESTSLAYER_API int32 SilhouetteStage(float HealthRatio, const FBSFanalLookConfig& Cfg);
	BESTSLAYER_API float FailleEnergy(float Pressure, const FBSFanalLookConfig& Cfg);
}

/** Pose animée du Fanal à un instant ; l'acteur ne fait que l'appliquer. */
struct BESTSLAYER_API FBSFanalPose
{
	float FlameY = 0.f;
	/** 0 : flamme éteinte. */
	float FlameScale = 1.f;
	float FlameLight = 0.f;
	/** Flamme couchée par un coup (0 à 1). */
	float FlameBend = 0.f;
	float RiftY = 0.f;
	float RiftEnergy = 0.f;
	float RiftLight = 0.f;
	int32 GaugeLit = 0;
	int32 Stage = 0;
	int32 SmokeLevel = 0;
	float Wear = 0.f;
	bool bOverflowing = false;
	/** Chute de la tour (0 à 1) : tête penchée et abaissée. */
	float Collapse = 0.f;
	float SpireLeanDeg = 0.f;
	/** Chute de chaque pinacle (0 debout, 1 à terre). */
	float Pinnacle[3] = {0.f, 0.f, 0.f};
};

/** Animateur du Fanal : la flamme glisse, la Faille monte par à-coups, la tour s'effondre. Pur, sans moteur. */
class BESTSLAYER_API FBSFanalAnimator
{
public:
	FBSFanalAnimator() = default;
	explicit FBSFanalAnimator(const FBSFanalLookConfig& InCfg);
	void SetPressure(float InPressure) { Pressure = FMath::Max(InPressure, 0.f); }
	void SetHealthRatio(float InRatio) { HealthRatio = FMath::Clamp(InRatio, 0.f, 1.f); }
	/** Coup d'un héros adverse. */
	void Hit() { Jolt = 1.f; }
	void Collapse() { bCollapsed = true; }
	/** Écran de fin : flamme à pleine hauteur, ou soufflée, quels que soient ses PV ; la tour garde son usure. */
	void SetVigil(bool bLit) { Vigil = bLit ? 1 : 0; }
	const FBSFanalPose& Tick(float Dt);
	const FBSFanalPose& GetPose() const { return Pose; }

private:
	FBSFanalLookConfig Cfg;
	FBSFanalPose Pose;
	float Pressure = 0.f;
	float HealthRatio = 1.f;
	float Jolt = 0.f;
	float Time = 0.f;
	float CollapseT = 0.f;
	int32 Notch = 0;
	bool bCollapsed = false;
	/** −1 : selon les PV. */
	int32 Vigil = -1;
	/** Flamme soufflée (0 à 1). */
	float DouseT = 0.f;
};
