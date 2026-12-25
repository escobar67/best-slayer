#include "BSHudPaint.h"
#include "Core/BSLangue.h"

#include "Data/BSGamePaths.h"
#include "Menus/BSMenuSlateCanvas.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuTexts.h"
#include "UI/BSHudModels.h"

#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Textures/SlateShaderResource.h"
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

float BSHudPaint::KeyWidth(FSlateWindowElementList& Out, const FGeometry& Geo, const FString& Name, float H)
{
	const FBSMenuSlateCanvas Canvas(Out, 0, Geo, nullptr);
	const float Px = Scale1080(Geo);
	return Name.IsEmpty() ? 0.f : BSKeyGlyph::Width(Canvas, Name, H / Px) * Px;
}

int32 BSHudPaint::Key(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float X, float MidY, const FString& Name, float H, float Alpha)
{
	if (Name.IsEmpty()) { return Layer; }
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, nullptr);
	const float Px = Scale1080(Geo);
	BSKeyGlyph::Draw(Canvas, X / Px, MidY / Px, Name, H / Px, Alpha);
	return Canvas.LastLayer();
}

int32 BSHudPaint::KeyLine(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float Cx, float Y, const TArray<FKeyWord>& Row,
	const FSlateFontInfo& Font, float S, float Alpha)
{
	const float High = Font.Size / 0.75f;
	const float KeyH = High * 1.5f;
	const float Near = 10.f * S;
	const float Apart = 40.f * S;
	float Wide = 0.f;
	for (const FKeyWord& One : Row) { Wide += KeyWidth(Out, Geo, One.KeyName, KeyH) + Near + Measure(FText::FromString(One.Words), Font).X + (Wide > 0.f ? Apart : 0.f); }
	float X = Cx - Wide * 0.5f;
	int32 Last = Layer;
	for (const FKeyWord& One : Row)
	{
		const FText Said = FText::FromString(One.Words);
		const FVector2f Size = Measure(Said, Font);
		Last = FMath::Max(Last, Key(Out, Layer, Geo, X, Y + KeyH * 0.5f, One.KeyName, KeyH, Alpha));
		X += KeyWidth(Out, Geo, One.KeyName, KeyH) + Near;
		Text(Out, Layer, Geo, FVector2f(X, Y + (KeyH - Size.Y) * 0.5f), Said, Font, WithAlpha(Palette::Ivory, Alpha));
		X += Size.X + Apart;
	}
	return Last;
}

int32 BSHudPaint::Prompt(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float Cx, float Y, const FString& KeyName, const FString& Words,
	const FSlateFontInfo& Font, float S, float Alpha)
{
	const float KeyH = Font.Size / 0.75f * 1.5f;
	const float Wide = KeyWidth(Out, Geo, KeyName, KeyH) + 10.f * S + Measure(FText::FromString(Words), Font).X;
	Gradient(Out, Layer, Geo, FVector2f(Cx - Wide * 0.5f - 90.f * S, Y - 10.f * S), FVector2f(Wide + 180.f * S, KeyH + 20.f * S), true,
		{{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.25f, WithAlpha(Palette::Ink, 0.75f * Alpha)}, {0.75f, WithAlpha(Palette::Ink, 0.75f * Alpha)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
	return KeyLine(Out, Layer + 1, Geo, Cx, Y, {FKeyWord{KeyName, Words}}, Font, S, Alpha);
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
	// Trois cadres de sommets (bord, 35 % de l'étalement, bord extérieur) reliés en quadrilatères : opacité continue
	// 1 → 0,4 → 0 sans paliers visibles, coins compris
	if (Spread <= 0.f || Color.A <= 0.001f)
	{
		return;
	}
	const float Offs[3] = {0.f, Spread * 0.35f, Spread};
	const float Alphas[3] = {1.f, 0.4f, 0.f};
	TArray<FVector2f> P;
	TArray<FLinearColor> C;
	for (int32 R = 0; R < 3; ++R)
	{
		const float O = Offs[R];
		const FLinearColor Col = WithAlpha(Color, Alphas[R]);
		P.Add(Pos + FVector2f(-O, -O));
		P.Add(Pos + FVector2f(Size.X + O, -O));
		P.Add(Pos + FVector2f(Size.X + O, Size.Y + O));
		P.Add(Pos + FVector2f(-O, Size.Y + O));
		for (int32 K = 0; K < 4; ++K)
		{
			C.Add(Col);
		}
	}
	TArray<uint32> I;
	for (uint32 R = 0; R < 2; ++R)
	{
		for (uint32 K = 0; K < 4; ++K)
		{
			const uint32 A0 = R * 4 + K;
			const uint32 A1 = R * 4 + (K + 1) % 4;
			const uint32 B0 = A0 + 4;
			const uint32 B1 = A1 + 4;
			I.Append({A0, A1, B1, A0, B1, B0});
		}
	}
	Mesh(Out, Layer, Geo, P, C, I);
}

void BSHudPaint::Mesh(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points,
	const TArray<FLinearColor>& Colors, const TArray<uint32>& Indices)
{
	if (!FSlateApplication::IsInitialized() || Points.Num() < 3 || Indices.Num() < 3 || Colors.Num() != Points.Num())
	{
		return;
	}
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White());
	// Le blanc peut être dans un atlas : on vise le centre de sa zone
	FVector2f Uv(0.5f, 0.5f);
	if (const FSlateShaderResourceProxy* Proxy = Handle.GetResourceProxy())
	{
		Uv = Proxy->StartUV + Proxy->SizeUV * 0.5f;
	}
	const FSlateRenderTransform& T = Geo.GetAccumulatedRenderTransform();
	TArray<FSlateVertex> Verts;
	Verts.Reserve(Points.Num());
	for (int32 K = 0; K < Points.Num(); ++K)
	{
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Points[K], Uv, Colors[K].ToFColor(true)));
	}
	TArray<SlateIndex> Idx;
	Idx.Reserve(Indices.Num());
	for (const uint32 V : Indices)
	{
		Idx.Add(static_cast<SlateIndex>(V));
	}
	FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Verts, Idx, nullptr, 0, 0);
}

void BSHudPaint::ConvexFill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points,
	const TArray<FLinearColor>& Colors)
{
	TArray<uint32> I;
	for (uint32 K = 1; K + 1 < static_cast<uint32>(Points.Num()); ++K)
	{
		I.Append({0u, K, K + 1});
	}
	Mesh(Out, Layer, Geo, Points, Colors, I);
}

TArray<FVector2f> BSHudPaint::ClipX(const TArray<FVector2f>& Poly, float MinX, float MaxX)
{
	auto ClipSide = [](const TArray<FVector2f>& In, float X, bool bKeepGreater)
	{
		TArray<FVector2f> Res;
		const int32 N = In.Num();
		for (int32 K = 0; K < N; ++K)
		{
			const FVector2f& P = In[K];
			const FVector2f& Q = In[(K + 1) % N];
			const bool bPIn = bKeepGreater ? P.X >= X : P.X <= X;
			const bool bQIn = bKeepGreater ? Q.X >= X : Q.X <= X;
			if (bPIn)
			{
				Res.Add(P);
			}
			if (bPIn != bQIn && !FMath::IsNearlyEqual(P.X, Q.X))
			{
				const float U = (X - P.X) / (Q.X - P.X);
				Res.Add(FVector2f(X, P.Y + (Q.Y - P.Y) * U));
			}
		}
		return Res;
	};
	if (MaxX <= MinX)
	{
		return TArray<FVector2f>();
	}
	return ClipSide(ClipSide(Poly, MinX, true), MaxX, false);
}

TArray<FVector2f> BSHudPaint::BossShape(float X0, float Y0, float W, float H, float Inset)
{
	const float Cap = H * 0.5f;
	const float T = Y0 + Inset;
	const float B = Y0 + H - Inset;
	const float M = Y0 + H * 0.5f;
	return {FVector2f(X0 + Inset, M), FVector2f(X0 + Cap + Inset * 0.4f, T), FVector2f(X0 + W - Cap - Inset * 0.4f, T),
		FVector2f(X0 + W - Inset, M), FVector2f(X0 + W - Cap - Inset * 0.4f, B), FVector2f(X0 + Cap + Inset * 0.4f, B)};
}

namespace BSHudPaintType
{
	/** Apostrophe typographique, comme dans les menus (BSMenuFormat::Curly). */
	FText Curled(const FText& Raw)
	{
		const FString& Line = Raw.ToString();
		return Line.Contains(TEXT("'")) ? FText::FromString(BSMenuFormat::Curly(Line)) : Raw;
	}
}

FVector2f BSHudPaint::Measure(const FText& Text, const FSlateFontInfo& Font)
{
	if (!FSlateApplication::IsInitialized())
	{
		return FVector2f::ZeroVector;
	}
	const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	return FVector2f(M->Measure(BSHudPaintType::Curled(Text), Font));
}

void BSHudPaint::Text(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FText& Raw,
	const FSlateFontInfo& Font, const FLinearColor& Color, float ShadowPx)
{
	if (Color.A <= 0.001f || Raw.IsEmpty())
	{
		return;
	}
	const FText InText = BSHudPaintType::Curled(Raw);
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

void BSHudPaint::TextCenteredScaled(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, const FText& Raw,
	const FSlateFontInfo& Font, const FLinearColor& Color, float Scale, float ShadowPx)
{
	if (Color.A <= 0.001f || Raw.IsEmpty())
	{
		return;
	}
	const FText InText = BSHudPaintType::Curled(Raw);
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
	const TArray<FString> Words = BSLangue::Chunks(InText);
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
	const FString Path = BSGamePaths::Project(FString(TEXT("Fonts/")) + File);
	if (FPaths::FileExists(Path))
	{
		// Police composite autonome (le constructeur FSlateFontInfo(chemin, taille) est obsolète en 5.9), une par
		// fichier : le cache de glyphes de Slate est indexé par la police, pas par appel
		static TMap<FString, TSharedPtr<const FCompositeFont>> Cache;
		TSharedPtr<const FCompositeFont>& Font = Cache.FindOrAdd(Path);
		if (!Font.IsValid())
		{
			Font = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		return FSlateFontInfo(Font, static_cast<float>(FMath::RoundToInt(SizePx * 0.75f)));
	}
	return FCoreStyle::GetDefaultFontStyle(EngineFallback, FMath::RoundToInt(SizePx * 0.75f));
}

void BSHudPaint::BossGuard(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float X0, float Y0, float W, float H, float Inset,
	float S, const FBSBossBarModel& Bar, float HatchPx, float Alpha)
{
	const float Shut = Bar.Guard();
	const float Open = Bar.OpenFlash();
	const float Left = X0 + Inset;
	const float Right = Left + (W - 2.f * Inset) * Bar.Shown();
	if ((Shut <= 0.f && Open <= 0.f) || Right - Left < 0.5f)
	{
		return;
	}
	const TArray<FVector2f> Life = ClipX(BossShape(X0, Y0, W, H, Inset), Left, Right);
	TArray<FLinearColor> Tint;
	if (Shut > 0.f)
	{
		Tint.Init(WithAlpha(Palette::BossGuardVeil, 0.8f * Shut * Alpha), Life.Num());
		ConvexFill(Out, Layer, Geo, Life, Tint);
		// Hachures obliques : la protection se lit aussi sans distinguer les couleurs
		const FLinearColor Hatch = WithAlpha(FMath::Lerp(Palette::BossGuard, FLinearColor::White, 0.35f), 0.55f * Shut * Alpha);
		const float Lean = H - 2.f * Inset;
		for (float X = Left + H * 0.5f; X < Right - 1.f; X += FMath::Max(HatchPx, 3.f) * S)
		{
			const float Run = FMath::Min(Lean, Right - 1.f - X);
			const float Bottom = Y0 + H - Inset - 1.f;
			Lines(Out, Layer + 1, Geo, {FVector2f(X, Bottom), FVector2f(X + Run, Bottom - (Lean - 2.f) * Run / Lean)}, FMath::Max(2.f * S, 1.f), Hatch);
		}
		TArray<FVector2f> Rim = BossShape(X0, Y0, W, H, 0.f);
		const FVector2f First = Rim[0];
		Rim.Add(First);
		Lines(Out, Layer + 1, Geo, Rim, FMath::Max(2.5f * S, 1.f), WithAlpha(Palette::BossGuard, Shut * Alpha));
	}
	if (Open > 0.f)
	{
		Tint.Init(FLinearColor(1.f, 0.92f, 1.f, 0.45f * Open * Open * Alpha), Life.Num());
		ConvexFill(Out, Layer + 1, Geo, Life, Tint);
	}
}

void BSHudPaint::BossGuardLabel(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float X0, float Y0, float W, float H,
	float S, const FBSBossBarModel& Bar, const FSlateFontInfo& Font, float Alpha)
{
	const FString Said = Bar.GuardLabel();
	if (Said.IsEmpty())
	{
		return;
	}
	const float Open = Bar.OpenFlash();
	const FLinearColor Color = Open > 0.f ? FLinearColor(1.f, 0.94f, 1.f, FMath::Min(Open * 2.7f, 1.f) * Alpha)
		: WithAlpha(FMath::Lerp(Palette::BossGuard, FLinearColor::White, 0.45f), Bar.Guard() * Alpha);
	const FText Shown = FText::FromString(Said);
	const FVector2f Size = Measure(Shown, Font);
	// Pastille sombre : lisible par-dessus les hachures et la marque de phase du milieu
	const FVector2f Pill(Size.X + 22.f * S, FMath::Max(H - 4.f * S, Size.Y));
	const FVector2f At(X0 + (W - Pill.X) * 0.5f, Y0 + (H - Pill.Y) * 0.5f);
	Box(Out, Layer, Geo, At, Pill, FLinearColor(0.04f, 0.02f, 0.07f, 0.95f * Color.A));
	Frame(Out, Layer, Geo, At, Pill, FMath::Max(1.f, S), WithAlpha(Color, 0.6f));
	TextCentered(Out, Layer + 1, Geo, X0 + W * 0.5f, Y0 + (H - Size.Y) * 0.5f, Shown, Font, Color, S);
}

FSlateFontInfo BSHudPaint::Sized(const FSlateFontInfo& Font, float SizePx)
{
	FSlateFontInfo F = Font;
	F.Size = FMath::Max(SizePx * 0.75f, 1.f);
	return F;
}

FLinearColor BSHudPaint::AdaptDanger(const FLinearColor& C, const FBSDangerPalette& Danger, EBSColorblindMode Mode)
{
	if (Mode == EBSColorblindMode::None)
	{
		return C;
	}
	const FColor S = C.ToFColor(true);
	const FBSRgb R = Danger.Adapt(FBSRgb{S.R / 255.f, S.G / 255.f, S.B / 255.f}, Mode);
	FLinearColor Out(FColor(FMath::RoundToInt(R.R * 255.f), FMath::RoundToInt(R.G * 255.f), FMath::RoundToInt(R.B * 255.f)));
	Out.A = C.A;
	return Out;
}

