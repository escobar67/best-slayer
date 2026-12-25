#include "UI/Hud/BSLockMarkWidget.h"

#include "../BSHudGuides.h"
#include "../BSHudPaint.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/BSSettingsSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "UI/BSHudReading.h"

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

FBSLockSpot UBSLockMarkWidget::Spot(const UBSHeroLockComponent& Held, const APlayerController& Player, const FVector2f& Size, float* OutAlpha, float* OutOpen)
{
	FBSLockSpot Out;
	FVector At;
	float HalfCm = 0.f;
	float AgeS = 0.f;
	float Grip = 0.f;
	if (!Player.PlayerCameraManager || Size.Y < 1.f || !Held.GetMark(At, HalfCm, AgeS, Grip)) { return Out; }
	FVector2D Way;
	FVector2f Share(0.5f, 0.5f);
	if (BSHudGuides::AimAt(&Player, At, Size.X / Size.Y, 1.f, Way, &Share)) { return Out; } // hors de l'image : le regard y va déjà
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const float Away = static_cast<float>(FMath::Max(FVector::Dist(Player.PlayerCameraManager->GetCameraLocation(), At), 50.0));
	const float HalfPx = HalfCm / Away * 960.f / FMath::Tan(FMath::DegreesToRadians(Player.PlayerCameraManager->GetFOVAngle() * 0.5f));
	Out.bOn = true;
	Out.X = Share.X * Size.X / Size.Y * IBSMenuCanvas::Height;
	Out.Y = Share.Y * IBSMenuCanvas::Height;
	Out.R = FBSLockMark::Radius(HalfPx) * static_cast<float>(Mine.HudScale);
	if (OutAlpha) { *OutAlpha = FBSLockMark::Alpha(AgeS, Grip) * static_cast<float>(Mine.HudOpacity); }
	if (OutOpen) { *OutOpen = FBSLockMark::Opening(AgeS, Grip, Mine.bReduceMotion); }
	return Out;
}

void UBSLockMarkWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const UBSHeroLockComponent* Held = Source.Get();
	const float Idle[FBSRunHudFocus::Skills] = {1.f, 1.f, 1.f};
	Pulse.Update(Held && Held->GetOwner() ? FBSHudReading::BeatOf(*Held->GetOwner()) : FBSRunHudBeat(), Idle, InDeltaTime);
}

int32 UBSLockMarkWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const UBSHeroLockComponent* Held = Source.Get();
	const APlayerController* PC = GetOwningPlayer();
	if (!Held || !PC) { return Layer; }
	float A = 0.f;
	float Open = 0.f;
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const FBSLockSpot At = Spot(*Held, *PC, Size, &A, &Open);
	if (!At.bOn) { return Layer; }
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const float Px = Size.Y / IBSMenuCanvas::Height;
	const float Won = Pulse.Gain();
	Open = FMath::Max(Open, FBSLockMark::BeatOpening(At.R, Pulse.JawAlpha(), Pulse.Gap(), Pulse.Loss(), Mine.bReduceMotion));
	// Mouvements réduits : la pince ne bouge pas, elle s'épaissit tant que la fenêtre est ouverte
	const float Bold = Mine.bReduceMotion && Pulse.Gap() < 1.f ? 1.5f * Pulse.JawAlpha() : 0.f;
	const FLinearColor Ivory = FMath::Lerp(BSHudPaint::Palette::Ivory, FLinearColor::White, Won);
	const FVector2f Mid(At.X * Px, At.Y * Px);
	const float R = At.R * Px;
	for (const bool bLong : {false, true})
	{
		if (Won > 0.f && !Mine.bPhotosensitive)
		{
			PaintLockJaw(OutDrawElements, Layer, AllottedGeometry, Mid, FBSLockMark::Jaw(bLong, R, Open, 6.f * Px), BSHudPaint::WithAlpha(FLinearColor::White, 0.35f * A * Won));
		}
		PaintLockJaw(OutDrawElements, Layer + 1, AllottedGeometry, Mid, FBSLockMark::Jaw(bLong, R, Open, (FBSLockMark::RimPx + Bold) * Px),
			BSHudPaint::WithAlpha(BSHudPaint::Palette::Ink, A * FBSLockMark::RimAlpha));
		PaintLockJaw(OutDrawElements, Layer + 2, AllottedGeometry, Mid, FBSLockMark::Jaw(bLong, R, Open, Bold * Px), BSHudPaint::WithAlpha(Ivory, A));
	}
	return Layer + 3;
}
