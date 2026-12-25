#include "UI/Hud/BSLockMarkWidget.h"

#include "../BSHudGuides.h"
#include "../BSHudPaint.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/BSSettingsSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "UI/Hud/BSLockMark.h"

namespace
{
	void PaintLockJaw(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Mid, const FBSLockMark::FJaw& Jaw, const FLinearColor& Color)
	{
		TArray<FVector2f> Points;
		TArray<FLinearColor> Colors;
		TArray<uint32> Indices;
		for (int32 I = 0; I < Jaw.Inner.Num(); ++I)
		{
			Points.Add(Mid + FVector2f(Jaw.Inner[I]));
			Points.Add(Mid + FVector2f(Jaw.Outer[I]));
			Colors.Add(Color);
			Colors.Add(Color);
			if (I > 0)
			{
				const uint32 N = static_cast<uint32>(I) * 2;
				for (const uint32 Corner : {N - 2, N - 1, N, N, N - 1, N + 1}) { Indices.Add(Corner); }
			}
		}
		BSHudPaint::Mesh(Out, Layer, Geo, Points, Colors, Indices);
	}
}

int32 UBSLockMarkWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const UBSHeroLockComponent* Held = Source.Get();
	const APlayerController* PC = GetOwningPlayer();
	FVector At;
	float HalfCm = 0.f;
	float AgeS = 0.f;
	float Grip = 0.f;
	if (!Held || !PC || !PC->PlayerCameraManager || !Held->GetMark(At, HalfCm, AgeS, Grip)) { return Layer; }
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Aspect = Size.X / FMath::Max(Size.Y, 1.f);
	FVector2D Way;
	FVector2f Spot(0.5f, 0.5f);
	if (BSHudGuides::AimAt(PC, At, Aspect, 1.f, Way, &Spot)) { return Layer; } // hors de l'image : le regard y va déjà
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const float Scale = BSHudPaint::Scale1080(AllottedGeometry);
	const float Away = static_cast<float>(FMath::Max(FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), At), 50.0));
	const float HalfPx = HalfCm / Away * 960.f / FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
	const float R = FBSLockMark::Radius(HalfPx) * Scale * static_cast<float>(Mine.HudScale);
	const float Open = FBSLockMark::Opening(AgeS, Grip, Mine.bReduceMotion);
	const float A = FBSLockMark::Alpha(AgeS, Grip) * static_cast<float>(Mine.HudOpacity);
	const FVector2f Mid(Spot.X * Size.X, Spot.Y * Size.Y);
	for (const bool bLong : {false, true})
	{
		PaintLockJaw(OutDrawElements, Layer, AllottedGeometry, Mid, FBSLockMark::Jaw(bLong, R, Open, 2.f * Scale), BSHudPaint::WithAlpha(BSHudPaint::Palette::Ink, A * 0.85f));
		PaintLockJaw(OutDrawElements, Layer + 1, AllottedGeometry, Mid, FBSLockMark::Jaw(bLong, R, Open, 0.f), BSHudPaint::WithAlpha(BSHudPaint::Palette::Ivory, A));
	}
	return Layer + 2;
}
