#include "Vfx/BSAaaZoneDecal.h"

#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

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
	constexpr float MeterPerCm = 0.01f;
	Material->SetVectorParameterValue(TEXT("Color"), Mark.Color);
	Material->SetVectorParameterValue(TEXT("Size"), FLinearColor(Mark.HalfAlong * MeterPerCm, Mark.HalfAcross * MeterPerCm, Mark.InnerCm * MeterPerCm, 0.f));
	Material->SetScalarParameterValue(TEXT("Pad"), BSAaaZone::PadCm * MeterPerCm);
	Material->SetScalarParameterValue(TEXT("Shape"), static_cast<float>(Mark.Shape));
	Material->SetScalarParameterValue(TEXT("Pattern"), static_cast<float>(BSAaaZone::PatternOf(Mark.Color)));
	Material->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(FMath::Abs(Mark.Seed) % 1000) / 1000.f);
	Material->SetScalarParameterValue(TEXT("Progress"), FMath::Clamp(Mark.Progress, 0.f, 1.f));
	Material->SetScalarParameterValue(TEXT("Pulse"), Mark.Release > 0.f ? 0.f : BSAaaZone::Pulse(Mark.Progress, TimeS));
	Material->SetScalarParameterValue(TEXT("Release"), Mark.Release);
	Material->SetScalarParameterValue(TEXT("Flash"), Mark.Flash);
}
