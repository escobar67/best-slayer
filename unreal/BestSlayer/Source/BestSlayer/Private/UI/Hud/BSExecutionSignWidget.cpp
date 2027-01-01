#include "UI/Hud/BSExecutionSignWidget.h"

#include "../BSHudGuides.h"
#include "../Menus/BSMenuSlateCanvas.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Match/BSMatchPlayerController.h"
#include "Presentation/BSBossExecutionStage.h"
#include "UI/Hud/BSExecutionSign.h"

int32 UBSExecutionSignWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const APlayerController* Player = GetOwningPlayer();
	const UBSBossExecutionStage* Stage = GetWorld() ? GetWorld()->GetSubsystem<UBSBossExecutionStage>() : nullptr;
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	FVector At;
	FBSExecutionSign Sign;
	if (!Player || !Stage || Size.Y < 1.f || !Stage->GetSign(*Player, At, Sign.AgeS, Sign.bInReach)) { return Layer; }
	FVector2D Way;
	FVector2f Share(0.5f, 0.5f);
	// Hors de l'image, la pointe de danger du boss y mène déjà
	if (BSHudGuides::AimAt(Player, At, Size.X / Size.Y, 1.f, Way, &Share)) { return Layer; }
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	Sign.X = Share.X * Size.X / Size.Y * IBSMenuCanvas::Height;
	Sign.Y = Share.Y * IBSMenuCanvas::Height;
	Sign.Zoom = static_cast<float>(Mine.HudScale);
	if (const ACharacter* Body = Cast<ACharacter>(Player->GetPawn()))
	{
		FVector2D HeadWay;
		FVector2f Head(0.5f, 0.5f);
		const FVector Crown = Body->GetActorLocation() + FVector(0.0, 0.0, static_cast<double>(Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) + 15.0);
		if (!BSHudGuides::AimAt(Player, Crown, Size.X / Size.Y, 1.f, HeadWay, &Head)) { Sign.ClearOf(Head.X * Size.X / Size.Y * IBSMenuCanvas::Height, Head.Y * IBSMenuCanvas::Height); }
	}
	Sign.Alpha = static_cast<float>(Mine.HudOpacity);
	Sign.bCalm = Mine.bReduceMotion || Mine.bPhotosensitive;
	const ABSMatchPlayerController* Pad = Cast<ABSMatchPlayerController>(Player);
	if (const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get()) { Sign.Key = Settings->KeyLabel(TEXT("attack"), Pad && Pad->IsOnGamepad()); }
	FBSMenuSlateCanvas Canvas(OutDrawElements, Layer, AllottedGeometry, nullptr);
	Sign.Paint(Canvas);
	return Canvas.LastLayer();
}
