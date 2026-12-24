#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

/** Réglages du contour d'équipe (`unreal/BestSlayer/Data/vfx_aaa.json > team_outline`), sans moteur. */
struct BESTSLAYER_API FBSPvpOutlineLook
{
	/** Depuis le dossier du projet Unreal, pas depuis assets/data. */
	static constexpr const TCHAR* File = TEXT("Data/vfx_aaa.json");

	int32 AllyStencil = 202;
	int32 EnemyStencil = 203;
	float AllyAlpha = 0.6f;
	float EnemyAlpha = 0.9f;
	float BiasM = 0.12f;
	float Energy = 1.f;
	float RescanS = 0.5f;
	/** Part du contour gardée quand la Brume couvre la moitié du joueur : elle doit gêner aussi le regard. */
	float FogShare = 0.25f;
	/** Trait adverse « #RRGGBB » : plus brûlé que l'ambre du HUD, qui se lit comme de l'or en plein jeu. */
	FString EnemyTint = TEXT("#D9742B");
	/** Clés trouvées dans le fichier : 0 dit que la section manque ou que le fichier n'est pas le bon. */
	int32 Read = 0;

	static constexpr int32 Keys = 9;

	static FBSPvpOutlineLook Load(const IBSPvpNumbers& Data)
	{
		FBSPvpOutlineLook L;
		const auto F = [&](const TCHAR* Key, float& InOut)
		{
			double V = 0.0;
			if (Data.Number(FString(TEXT("team_outline.")) + Key, V)) { InOut = static_cast<float>(V); ++L.Read; }
		};
		float Ally = 202.f;
		float Enemy = 203.f;
		F(TEXT("ally_stencil"), Ally);
		F(TEXT("enemy_stencil"), Enemy);
		L.AllyStencil = FMath::RoundToInt(Ally);
		L.EnemyStencil = FMath::RoundToInt(Enemy);
		F(TEXT("ally_alpha"), L.AllyAlpha);
		F(TEXT("enemy_alpha"), L.EnemyAlpha);
		F(TEXT("bias_m"), L.BiasM);
		F(TEXT("energy"), L.Energy);
		F(TEXT("rescan_s"), L.RescanS);
		F(TEXT("fog_share"), L.FogShare);
		FString Tint;
		if (Data.Text(FString(TEXT("team_outline.enemy_tint")), Tint)) { L.EnemyTint = Tint; ++L.Read; }
		return L;
	}
};
