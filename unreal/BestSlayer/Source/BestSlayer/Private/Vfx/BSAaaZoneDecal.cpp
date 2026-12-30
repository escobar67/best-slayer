#include "Vfx/BSAaaZoneDecal.h"

#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxDanger.h"

namespace BSAaaZoneDecalDetail
{
	/** Un monde fermé s'oublie de lui-même : l'arène suivante repart de la Fonderie, de nuit. */
	struct FPlaced
	{
		TWeakObjectPtr<const UWorld> World;
		FString Place;
		bool bDay = false;
	};
	TArray<FPlaced> Known;

	const FPlaced* Of(const UWorld* World)
	{
		for (const FPlaced& P : Known)
		{
			if (World && P.World.Get() == World) { return &P; }
		}
		return nullptr;
	}
}

void BSAaaZoneDecal::SetPlace(const UWorld* World, const FString& Place, bool bDay)
{
	using namespace BSAaaZoneDecalDetail;
	for (int32 i = Known.Num() - 1; i >= 0; --i)
	{
		if (!Known[i].World.IsValid() || Known[i].World.Get() == World) { Known.RemoveAt(i); }
	}
	if (World)
	{
		FPlaced& P = Known.AddDefaulted_GetRef();
		P.World = World;
		P.Place = Place;
		P.bDay = bDay;
	}
}

FString BSAaaZoneDecal::PlaceOf(const UWorld* World)
{
	const BSAaaZoneDecalDetail::FPlaced* P = BSAaaZoneDecalDetail::Of(World);
	return P ? P->Place : FString(TEXT("fonderie"));
}

bool BSAaaZoneDecal::IsDay(const UWorld* World)
{
	const BSAaaZoneDecalDetail::FPlaced* P = BSAaaZoneDecalDetail::Of(World);
	return P && P->bDay;
}

void BSAaaZoneDecal::Apply(UDecalComponent& Decal, UMaterialInstanceDynamic* Material, const FBSAaaZoneMark& Mark, float HalfDepthCm, float TimeS)
{
	// Repère du décalque : X projette vers le bas, Z suit la direction de la zone, Y la traverse
	const FVector Size(HalfDepthCm, Mark.HalfAcross + BSAaaZone::PadCm, Mark.HalfAlong + BSAaaZone::PadCm);
	if (!Decal.DecalSize.Equals(Size, 0.5))
	{
		Decal.DecalSize = Size;
		Decal.MarkRenderStateDirty();
	}
	const FVector Dir = Mark.Dir.GetSafeNormal2D();
	Decal.SetWorldLocationAndRotation(Mark.Center, FRotator(-90.f, Dir.IsNearlyZero() ? 0.f : Dir.Rotation().Yaw, 0.f));
	if (!Material)
	{
		return;
	}
	const bool bCalm = ABSAaaWorld::IsPhotosensitive(&Decal);
	constexpr float MeterPerCm = 0.01f;
	Material->SetVectorParameterValue(TEXT("Color"), BSVfxDanger::SeenZone(Mark.Color));
	Material->SetVectorParameterValue(TEXT("Size"), FLinearColor(Mark.HalfAlong * MeterPerCm, Mark.HalfAcross * MeterPerCm, Mark.InnerCm * MeterPerCm, 0.f));
	Material->SetScalarParameterValue(TEXT("Pad"), BSAaaZone::PadCm * MeterPerCm);
	Material->SetScalarParameterValue(TEXT("Shape"), static_cast<float>(Mark.Shape == 3 ? 1 : Mark.Shape)); // la suie d'un corps balayé est celle d'un couloir
	Material->SetScalarParameterValue(TEXT("Pattern"), static_cast<float>(BSAaaZone::PatternOf(Mark.Color)));
	Material->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(FMath::Abs(Mark.Seed) % 1000) / 1000.f);
	Material->SetScalarParameterValue(TEXT("Progress"), FMath::Clamp(Mark.Progress, 0.f, 1.f));
	Material->SetScalarParameterValue(TEXT("Pulse"), Mark.Release > 0.f || Mark.bPersistent ? 0.f : BSAaaZone::Pulse(Mark.Progress, TimeS, bCalm));
	Material->SetScalarParameterValue(TEXT("Release"), Mark.Release);
	Material->SetScalarParameterValue(TEXT("Flash"), bCalm ? FMath::Min(Mark.Flash, 0.4f) : Mark.Flash);
	Material->SetScalarParameterValue(TEXT("Breath"), bCalm ? 0.25f : 1.f); // souffle retenu puis embrasement : à peine sensibles
	Material->SetScalarParameterValue(TEXT("Day"), IsDay(Decal.GetWorld()) ? 1.f : 0.f);
}
