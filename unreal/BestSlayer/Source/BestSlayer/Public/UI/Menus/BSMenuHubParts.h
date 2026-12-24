// Écrit par unreal/tools/hub_decor.py : ne pas modifier à la main.
#pragma once

#include "CoreMinimal.h"

/** Décor du hub en maillages importés (props/hub_decor) : pièces, et empreinte du plan dont elles sortent. */
namespace BSMenuHubParts
{
	inline constexpr int32 Faces = 25358;
	inline constexpr uint32 Stamp = 4124075925u;
	inline constexpr const TCHAR* Names[] = {TEXT("hub_allee"), TEXT("hub_est_nord"), TEXT("hub_est_sud"), TEXT("hub_lointain"), TEXT("hub_ouest_nord"), TEXT("hub_ouest_sud"), TEXT("hub_porte"), TEXT("hub_sol")};
}
