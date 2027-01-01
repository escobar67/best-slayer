#include "Core/BSSaveNoticeWidget.h"
#include "Core/BSLangue.h"

#include "Core/BSProfileSubsystem.h"
#include "Core/BSSettingsSubsystem.h"
#include "HAL/PlatformTime.h"
#include "UI/BSHudPaint.h"

namespace BSSaveNoticeDraw
{
	// Pixels de la base 1080p, comme save_indicator.gd
	constexpr float Margin = 28.f;
	constexpr float PlateWidth = 400.f;
	/** Bas de la plaque : au-dessus de la barre de compétences, qui occupe ce coin. */
	constexpr float PlateBottom = 216.f;
	constexpr float PadX = 22.f;
	constexpr float PadY = 14.f;
	constexpr float TextPx = 18.f;
	constexpr float IconRadius = 12.f;
	constexpr float TurnsPerSecond = 1.2f;
	/** Compteur d'images : part de la largeur, et haut de sa plaque. */
	constexpr float FpsAcross = 0.72f;
	constexpr float FpsTop = 6.f;

	void Ring(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Center, float R, float From, float Sweep, float Thick, const FLinearColor& Color)
	{
		constexpr int32 Steps = 28;
		TArray<FVector2f> Points;
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float A = From + Sweep * static_cast<float>(i) / Steps;
			Points.Add(Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R);
		}
		BSHudPaint::Lines(Out, Layer, Geo, Points, Thick, Color);
	}
}

void UBSSaveNoticeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Font = BSHudPaint::GameFont(TEXT("SourceSans3-Body.ttf"), BSSaveNoticeDraw::TextPx);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSSaveNoticeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Une image de chargement ne doit pas avaler un message entier
	const float Dt = FMath::Min(InDeltaTime, 0.25f);
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get())
	{
		Profile->GetNotice().Tick(Dt);
	}
	// Temps réel : au ralenti ou en pause, l'image continue de sortir à sa cadence
	const double Now = FPlatformTime::Seconds();
	if (LastFrameAt > 0.0) { Rate.Add(static_cast<float>(Now - LastFrameAt)); }
	LastFrameAt = Now;
	Spin = FMath::Fmod(Spin + Dt * UE_TWO_PI * BSSaveNoticeDraw::TurnsPerSecond, UE_TWO_PI);
}

int32 UBSSaveNoticeWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace BSHudPaint;
	using namespace BSSaveNoticeDraw;
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FVector2f Screen(AllottedGeometry.GetLocalSize());
	const float S = Scale1080(AllottedGeometry);
	const FSlateFontInfo Body = Readable(Font, TextPx, S, S);
	if (UBSSettingsSubsystem::Current().bShowFps && Rate.GetFps() > 0)
	{
		const FText Label = FText::FromString(BS_SAY("%d images/s", Rate.GetFps()));
		const FVector2f Size = Measure(Label, Body);
		const FVector2f Plate(Size.X + 20.f * S, Size.Y + 6.f * S);
		const FVector2f Pos(Screen.X * FpsAcross - Plate.X * 0.5f, FpsTop * S);
		Box(OutDrawElements, Layer, AllottedGeometry, Pos, Plate, WithAlpha(Palette::Ink, 0.6f));
		Text(OutDrawElements, Layer + 1, AllottedGeometry, Pos + FVector2f(10.f * S, 3.f * S), Label, Body, Palette::Ivory, 1.f * S);
	}
	const UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	if (Profile == nullptr)
	{
		return Layer + 2;
	}
	const FBSSaveNotice& Notice = Profile->GetNotice();
	const float Right = Screen.X - Margin * S;
	if (const float A = Notice.GetIconAlpha(); A > 0.f)
	{
		const FVector2f Center(Right - IconRadius * S, Screen.Y - (Margin + 18.f) * S);
		const float Turn = UBSSettingsSubsystem::Current().bReduceMotion ? -UE_HALF_PI : Spin;
		Ring(OutDrawElements, Layer, AllottedGeometry, Center, IconRadius * S, 0.f, UE_TWO_PI, 2.f * S, WithAlpha(Palette::TextDim, 0.35f * A));
		Ring(OutDrawElements, Layer + 1, AllottedGeometry, Center, IconRadius * S, Turn, UE_PI * 0.9f, 3.f * S, WithAlpha(Palette::Steel, A));
		Diamond(OutDrawElements, Layer + 1, AllottedGeometry, Center, 3.f * S, 0.f, WithAlpha(Palette::Steel, A));
		const FText Label = FText::FromString(BS_TR("Sauvegarde"));
		const FVector2f Size = Measure(Label, Body);
		Text(OutDrawElements, Layer + 1, AllottedGeometry, FVector2f(Center.X - (IconRadius + 10.f) * S - Size.X, Center.Y - Size.Y * 0.5f),
			Label, Body, WithAlpha(Palette::TextDim, A), 2.f * S);
	}
	const FString Message = Notice.GetMessage();
	if (!Message.IsEmpty())
	{
		const float A = Notice.GetMessageAlpha();
		const TArray<FString> Lines = WrapLines(Message, Body, (PlateWidth - 2.f * PadX) * S);
		const float Row = LineHeight(Body, 1.25f);
		const FVector2f Size(PlateWidth * S, Row * Lines.Num() + 2.f * PadY * S);
		const FVector2f Pos(Right - Size.X, Screen.Y - PlateBottom * S - Size.Y);
		Box(OutDrawElements, Layer, AllottedGeometry, Pos, Size, WithAlpha(Palette::Ink, 0.88f * A));
		Box(OutDrawElements, Layer + 1, AllottedGeometry, Pos, FVector2f(FMath::Max(3.f * S, 2.f), Size.Y), WithAlpha(Palette::Steel, A));
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			Text(OutDrawElements, Layer + 1, AllottedGeometry, Pos + FVector2f(PadX * S, PadY * S + Row * i), FText::FromString(Lines[i]), Body,
				WithAlpha(Palette::Ivory, A), 1.f * S);
		}
	}
	return Layer + 2;
}
