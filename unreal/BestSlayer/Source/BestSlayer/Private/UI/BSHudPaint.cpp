#include "BSHudPaint.h"

#include "UI/BSHudModels.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FSlateBrush* White()
	{
		return FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));
	}

	FPaintGeometry Paint(const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size)
	{
		return Geo.ToPaintGeometry(Size, FSlateLayoutTransform(1.f, Pos));
	}
}

void BSHudPaint::Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Color)
{
	if (Size.X <= 0.f || Size.Y <= 0.f || Color.A <= 0.001f)
	{
		return;
	}
	FSlateDrawElement::MakeBox(Out, Layer, Paint(Geo, Pos, Size), White(), ESlateDrawEffect::None, Color);
}

void BSHudPaint::Frame(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size, float T, const FLinearColor& Color)
{
	Box(Out, Layer, Geo, Pos, FVector2f(Size.X, T), Color);
	Box(Out, Layer, Geo, FVector2f(Pos.X, Pos.Y + Size.Y - T), FVector2f(Size.X, T), Color);
	Box(Out, Layer, Geo, FVector2f(Pos.X, Pos.Y + T), FVector2f(T, Size.Y - 2.f * T), Color);
	Box(Out, Layer, Geo, FVector2f(Pos.X + Size.X - T, Pos.Y + T), FVector2f(T, Size.Y - 2.f * T), Color);
}

void BSHudPaint::Gradient(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size,
	bool bAlongX, std::initializer_list<FStop> Stops)
{
	if (Size.X <= 0.f || Size.Y <= 0.f || Stops.size() < 2)
	{
		return;
	}
	TArray<FSlateGradientStop> SlateStops;
	for (const FStop& S : Stops)
	{
		const float T = FMath::Clamp(S.At, 0.f, 1.f);
		SlateStops.Add(FSlateGradientStop(bAlongX ? FVector2f(T * Size.X, 0.f) : FVector2f(0.f, T * Size.Y), S.Color));
	}
	// Slate : Orient_Vertical = lignes de couleur verticales, donc une couleur qui change le long de X
	FSlateDrawElement::MakeGradient(Out, Layer, Paint(Geo, Pos, Size), MoveTemp(SlateStops),
		bAlongX ? Orient_Vertical : Orient_Horizontal, ESlateDrawEffect::None);
}

void BSHudPaint::FadedRule(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Center, float Width, float Thickness, const FLinearColor& Color)
{
	FLinearColor Clear = Color;
	Clear.A = 0.f;
	Gradient(Out, Layer, Geo, FVector2f(Center.X - Width * 0.5f, Center.Y - Thickness * 0.5f), FVector2f(Width, Thickness), true,
		{{0.f, Clear}, {0.3f, Color}, {0.7f, Color}, {1.f, Clear}});
}

void BSHudPaint::Lines(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points, float Thickness, const FLinearColor& Color)
{
	if (Points.Num() < 2 || Color.A <= 0.001f)
	{
		return;
	}
	FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
}

void BSHudPaint::Diamond(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& C, float R, float Thickness, const FLinearColor& Color)
{
	if (Thickness > 0.f)
	{
		Lines(Out, Layer, Geo, {C + FVector2f(0.f, -R), C + FVector2f(R, 0.f), C + FVector2f(0.f, R), C + FVector2f(-R, 0.f), C + FVector2f(0.f, -R)}, Thickness, Color);
		return;
	}
	// Plein : bandes horizontales d'un pixel (Slate n'a pas de polygone plein simple hors MakeCustomVerts)
	for (float Y = -R; Y <= R; Y += 1.f)
	{
		const float Half = R - FMath::Abs(Y);
		Box(Out, Layer, Geo, FVector2f(C.X - Half, C.Y + Y), FVector2f(2.f * Half, 1.f), Color);
	}
}

void BSHudPaint::Glow(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size, float Spread, const FLinearColor& Color)
{
	// Anneaux de 1/8 de l'étalement, opacité en (1 − k)² : un halo continu tout autour, coins pleins (pas d'encoche)
	constexpr int32 Rings = 8;
	const float Step = Spread / Rings;
	for (int32 K = 0; K < Rings; ++K)
	{
		const float U = 1.f - (K + 0.5f) / Rings;
		const float Off = Step * (K + 1);
		Frame(Out, Layer, Geo, Pos - FVector2f(Off, Off), Size + FVector2f(2.f * Off, 2.f * Off), Step, WithAlpha(Color, U * U));
	}
}

FVector2f BSHudPaint::Measure(const FText& Text, const FSlateFontInfo& Font)
{
	if (!FSlateApplication::IsInitialized())
	{
		return FVector2f::ZeroVector;
	}
	const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	return FVector2f(M->Measure(Text, Font));
}

void BSHudPaint::Text(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FText& InText,
	const FSlateFontInfo& Font, const FLinearColor& Color, float ShadowPx)
{
	if (Color.A <= 0.001f || InText.IsEmpty())
	{
		return;
	}
	const FVector2f Size = Measure(InText, Font) + FVector2f(4.f, 4.f);
	if (ShadowPx > 0.f)
	{
		// Ombre en deux passes (dure + diffuse) : lisible sur les braises de la Fonderie comme sur le sol sombre
		const FLinearColor Shadow(0.f, 0.f, 0.f, 0.55f * Color.A);
		FSlateDrawElement::MakeText(Out, Layer, Paint(Geo, Pos + FVector2f(0.f, ShadowPx), Size), InText, Font, ESlateDrawEffect::None, Shadow);
		FSlateDrawElement::MakeText(Out, Layer, Paint(Geo, Pos + FVector2f(ShadowPx, ShadowPx * 1.5f), Size), InText, Font, ESlateDrawEffect::None,
			FLinearColor(0.f, 0.f, 0.f, 0.25f * Color.A));
	}
	FSlateDrawElement::MakeText(Out, Layer + 1, Paint(Geo, Pos, Size), InText, Font, ESlateDrawEffect::None, Color);
}

FVector2f BSHudPaint::TextCentered(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, const FText& InText,
	const FSlateFontInfo& Font, const FLinearColor& Color, float ShadowPx)
{
	const FVector2f Size = Measure(InText, Font);
	Text(Out, Layer, Geo, FVector2f(CenterX - Size.X * 0.5f, Top), InText, Font, Color, ShadowPx);
	return Size;
}

void BSHudPaint::TextCenteredScaled(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, const FText& InText,
	const FSlateFontInfo& Font, const FLinearColor& Color, float Scale, float ShadowPx)
{
	if (Color.A <= 0.001f || InText.IsEmpty())
	{
		return;
	}
	const FVector2f Size = Measure(InText, Font) + FVector2f(4.f, 4.f);
	const FVector2f Pos(CenterX - Size.X * 0.5f, Top);
	const FSlateRenderTransform Grow(Scale);
	auto At = [&](const FVector2f& P) { return Geo.ToPaintGeometry(Size, FSlateLayoutTransform(1.f, P), Grow, FVector2f(0.5f, 0.5f)); };
	if (ShadowPx > 0.f)
	{
		FSlateDrawElement::MakeText(Out, Layer, At(Pos + FVector2f(0.f, ShadowPx)), InText, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.55f * Color.A));
		FSlateDrawElement::MakeText(Out, Layer, At(Pos + FVector2f(ShadowPx, ShadowPx * 1.5f)), InText, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.25f * Color.A));
	}
	FSlateDrawElement::MakeText(Out, Layer + 1, At(Pos), InText, Font, ESlateDrawEffect::None, Color);
}

TArray<FString> BSHudPaint::WrapLines(const FString& InText, const FSlateFontInfo& Font, float Width)
{
	TArray<FString> Words;
	InText.ParseIntoArrayWS(Words);
	TArray<FString> Lines;
	FString Line;
	for (const FString& W : Words)
	{
		const FString Try = Line.IsEmpty() ? W : Line + TEXT(" ") + W;
		if (!Line.IsEmpty() && Measure(FText::FromString(Try), Font).X > Width)
		{
			Lines.Add(Line);
			Line = W;
		}
		else
		{
			Line = Try;
		}
	}
	if (!Line.IsEmpty())
	{
		Lines.Add(Line);
	}
	return Lines;
}

float BSHudPaint::WrappedCentered(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, float Width,
	const FString& InText, const FSlateFontInfo& Font, const FLinearColor& Color, float LineGap, int32 MaxLines)
{
	const TArray<FString> Lines = WrapLines(InText, Font, Width);
	const float LineH = LineHeight(Font, LineGap);
	float Y = Top;
	for (int32 I = 0; I < Lines.Num() && I < MaxLines; ++I)
	{
		FString L = Lines[I];
		if (I == MaxLines - 1 && Lines.Num() > MaxLines)
		{
			L += TEXT("…");
		}
		TextCentered(Out, Layer, Geo, CenterX, Y, FText::FromString(L), Font, Color, 1.f);
		Y += LineH;
	}
	return Y - Top;
}

FSlateFontInfo BSHudPaint::GameFont(const TCHAR* File, float SizePx, FName EngineFallback)
{
	// Polices du jeu figées aux graisses de src/core/ui_fonts.gd (unreal/tools/make_hud_fonts.py, licences OFL à côté)
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Fonts"), File));
	if (FPaths::FileExists(Path))
	{
		return FSlateFontInfo(Path, FMath::RoundToInt(SizePx * 0.75f));
	}
	return FCoreStyle::GetDefaultFontStyle(EngineFallback, FMath::RoundToInt(SizePx * 0.75f));
}

FSlateFontInfo BSHudPaint::Sized(const FSlateFontInfo& Font, float SizePx)
{
	FSlateFontInfo F = Font;
	F.Size = FMath::Max(SizePx * 0.75f, 1.f);
	return F;
}

FLinearColor BSHudPaint::AdaptDanger(const FLinearColor& C, const FBSDangerPalette& Palette, EBSColorblindMode Mode)
{
	if (Mode == EBSColorblindMode::None)
	{
		return C;
	}
	const FColor S = C.ToFColor(true);
	const FBSRgb R = Palette.Adapt(FBSRgb{S.R / 255.f, S.G / 255.f, S.B / 255.f}, Mode);
	FLinearColor Out(FColor(FMath::RoundToInt(R.R * 255.f), FMath::RoundToInt(R.G * 255.f), FMath::RoundToInt(R.B * 255.f)));
	Out.A = C.A;
	return Out;
}

