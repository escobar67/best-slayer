#include "Vfx/BSAaaZoneDecal.h"

#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxDanger.h"

namespace
{
	/** Mondes dont l'arène est au soleil : un monde fermé s'oublie de lui-même, l'arène suivante repart de nuit. */
	TArray<TWeakObjectPtr<const UWorld>> SunlitWorlds;
}

void BSAaaZoneDecal::SetDay(const UWorld* World, bool bDay)
{
	for (int32 i = SunlitWorlds.Num() - 1; i >= 0; --i)
	{
		if (!SunlitWorlds[i].IsValid() || SunlitWorlds[i].Get() == World)
		{
			SunlitWorlds.RemoveAt(i);
		}
	}
	if (World && bDay)
	{
		SunlitWorlds.Add(World);
	}
}

bool BSAaaZoneDecal::IsDay(const UWorld* World)
{
	for (const TWeakObjectPtr<const UWorld>& Sunlit : SunlitWorlds)
	{
		if (World && Sunlit.Get() == World)
		{
			return true;
		}
	}
	return false;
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
	Material->SetScalarParameterValue(TEXT("Shape"), static_cast<float>(Mark.Shape));
	Material->SetScalarParameterValue(TEXT("Pattern"), static_cast<float>(BSAaaZone::PatternOf(Mark.Color)));
	Material->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(FMath::Abs(Mark.Seed) % 1000) / 1000.f);
	Material->SetScalarParameterValue(TEXT("Progress"), FMath::Clamp(Mark.Progress, 0.f, 1.f));
	Material->SetScalarParameterValue(TEXT("Pulse"), Mark.Release > 0.f || Mark.bPersistent ? 0.f : BSAaaZone::Pulse(Mark.Progress, TimeS, bCalm));
	Material->SetScalarParameterValue(TEXT("Release"), Mark.Release);
	Material->SetScalarParameterValue(TEXT("Flash"), bCalm ? FMath::Min(Mark.Flash, 0.4f) : Mark.Flash);
	Material->SetScalarParameterValue(TEXT("Breath"), bCalm ? 0.25f : 1.f); // souffle retenu puis embrasement : à peine sensibles
	Material->SetScalarParameterValue(TEXT("Day"), IsDay(Decal.GetWorld()) ? 1.f : 0.f);
}
