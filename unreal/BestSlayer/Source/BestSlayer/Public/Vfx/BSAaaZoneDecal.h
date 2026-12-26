#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSAaaZone.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UWorld;

/** Suie et chaleur au sol sous les dalles brisées d'une zone : décalque M_DangerZone (unreal/tools/setup_play_materials.py). La zone elle-même se lit dans la pierre (BSAaaZone::Break). */
namespace BSAaaZoneDecal
{
	/** Place, taille et réglages de cette image. HalfDepthCm : demi-profondeur de projection ; TimeS : horloge du battement. */
	BESTSLAYER_API void Apply(UDecalComponent& Decal, UMaterialInstanceDynamic* Material, const FBSAaaZoneMark& Mark, float HalfDepthCm, float TimeS);

	/** Lieu de ce monde (vfx.json > broken_ground : la pierre des dalles) et plein soleil (profil « day » d'arena_grade.json). Posé par l'arène quand elle se bâtit. */
	BESTSLAYER_API void SetPlace(const UWorld* World, const FString& Place, bool bDay);
	/** « fonderie » tant qu'aucune arène ne s'est annoncée. */
	BESTSLAYER_API FString PlaceOf(const UWorld* World);
	BESTSLAYER_API bool IsDay(const UWorld* World);
}
