#pragma once

#include "CoreMinimal.h"
#include "Core/BSSettingsModel.h"
#include "Hero/Common/BSFlatJson.h"

/** Ce que l'on sait du PC du joueur. */
struct FBSMachineReading
{
	/** Indices du banc d'essai d'Unreal (une RTX 3070 : 475 à 595) ; négatif : pas mesuré. */
	float Gpu = -1.f;
	float Cpu = -1.f;
	/** Hauteur de l'écran (px) ; 0 : inconnue. */
	int32 ScreenLines = 0;
	/** La carte et son pilote savent lancer des rayons. */
	bool bRays = true;
};

/** Valeurs de FBSGameSettings::Profile. */
namespace EBSImageProfile { enum Type : int32 { Machine = 0, Sixty = 1, Beauty = 2, Custom = 3 }; }

/** Data/profils_machine.json : quelle image pour quel PC. Logique pure. */
struct BESTSLAYER_API FBSMachineRules
{
	struct FTier
	{
		FString Id;
		float MinGpu = 0.f;
		int32 Quality = 2;
		bool bRays = false;
		double Scale = 1.0;
		int32 Lines = 1080;
	};
	TArray<FTier> Tiers;
	int32 SixtyQuality = 2;
	int32 SixtyLines = 1080;
	float WeakCpu = 60.f;

	bool Load(const FBSFlatJson& Json, TArray<FString>& OutErrors);
	/** Palier de ce PC. Pas mesuré : le plus lourd sans rayons, la valeur sûre. */
	const FTier* TierOf(const FBSMachineReading& Machine) const;
	/** Pose dans S les réglages d'image du profil demandé ; « Personnalisé » n'y touche pas. Le reste (fenêtre, champ de vision…) est au joueur. */
	void Apply(FBSGameSettings& S, int32 Profile, const FBSMachineReading& Machine) const;
	/** Un cran de moins, quand la vraie partie dément le banc d'essai. Faux : déjà au plus bas. */
	bool StepDown(FBSGameSettings& S) const;
};

namespace BSMachine
{
	/** Ce que ces réglages demandent est-il celui d'un profil, ou le joueur y a-t-il touché ? Compare les seuls réglages d'image. */
	BESTSLAYER_API bool SameImage(const FBSGameSettings& A, const FBSGameSettings& B);
	/** Cadence que le gardien défend : 60, moins si le joueur l'a limitée ou si l'écran synchronisé ne peut pas en montrer autant. ScreenHz 0 : inconnue. */
	BESTSLAYER_API float TargetFps(int32 FpsCap, bool bVSync, int32 ScreenHz);
	/** Hauteurs de fenêtre proposées sur cet écran, 0 (« celle de l'écran ») d'abord. */
	BESTSLAYER_API TArray<int32> WindowLines(int32 ScreenLines);
	/** Largeur qui garde les proportions de l'écran, au multiple de 8. */
	BESTSLAYER_API int32 WidthFor(int32 Lines, int32 ScreenW, int32 ScreenH);
}
