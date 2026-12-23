#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSAaaZone.h"

class UDecalComponent;
class UMaterialInstanceDynamic;

/** Pose une zone de danger dans un décalque M_DangerZone (unreal/tools/setup_play_materials.py), à la taille qui frappe. */
namespace BSAaaZoneDecal
{
	/** Place, taille et réglages de cette image. HalfDepthCm : demi-profondeur de projection ; TimeS : horloge du battement. */
	BESTSLAYER_API void Apply(UDecalComponent& Decal, UMaterialInstanceDynamic* Material, const FBSAaaZoneMark& Mark, float HalfDepthCm, float TimeS);
}
