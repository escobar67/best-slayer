#include "BSMenuSlateCanvas.h"

#include "../BSHudPaint.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Textures/SlateShaderResource.h"
#include "UI/Menus/BSMenuTexts.h"
#include "UI/Menus/BSMenuWidget.h"

namespace BSMenuSlateDetail
{
	FLinearColor Linear(const FBSMenuColor& C)
	{
		auto Byte = [](float V) { return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(V, 0.f, 1.f) * 255.f)); };
		FLinearColor L = FLinearColor(FColor(Byte(C.R), Byte(C.G), Byte(C.B)));
		L.A = FMath::Clamp(C.A, 0.f, 1.f);
		return L;
	}

	FPaintGeometry At(const FGeometry& Geo, const FVector2f& P, const FVector2f& Size)
	{
		return Geo.ToPaintGeometry(Size, FSlateLayoutTransform(1.f, P));
	}

	/** Les quatre polices des menus, lues une fois : ensuite, seulement copiées (l'écran de chargement a son propre fil). */
	const FSlateFontInfo& Face(EBSMenuFont Font)
	{
		static const FSlateFontInfo Body = BSHudPaint::GameFont(TEXT("SourceSans3-Body.ttf"), 24.f);
		static const FSlateFontInfo Title = BSHudPaint::GameFont(TEXT("Cormorant-SemiBold.ttf"), 24.f);
		static const FSlateFontInfo Label = BSHudPaint::GameFont(TEXT("SourceSans3-SemiBold.ttf"), 24.f);
		static const FSlateFontInfo Number = BSHudPaint::GameFont(TEXT("SourceSans3-Bold.ttf"), 24.f);
		switch (Font)
		{
		case EBSMenuFont::Title: return Title;
		case EBSMenuFont::Label: return Label;
		case EBSMenuFont::Number: return Number;
		default: return Body;
		}
	}
}

FBSMenuSlateCanvas::FBSMenuSlateCanvas(FSlateWindowElementList& InOut, int32 InLayer, const FGeometry& InGeo, UBSMenuTextures* InTextures)
	: Out(InOut), Geo(InGeo), Textures(InTextures), Layer(InLayer)
{
	S = FMath::Max(static_cast<float>(InGeo.GetLocalSize().Y) / Height, 0.1f);
	ScreenW = static_cast<float>(InGeo.GetLocalSize().X) / S;
}

void FBSMenuSlateCanvas::Enter(const FString& Kind)
{
	if (LastKind != Kind)
	{
		// Un texte occupe deux couches : l'ombre, puis les lettres
		Layer += LastKind == TEXT("texte") ? 2 : 1;
		LastKind = Kind;
	}
}

void FBSMenuSlateCanvas::WarmFonts()
{
	BSMenuSlateDetail::Face(EBSMenuFont::Body);
}

FSlateFontInfo FBSMenuSlateCanvas::FontFor(const FBSMenuTextStyle& Style, float Px)
{
	FSlateFontInfo Font = BSHudPaint::Sized(BSMenuSlateDetail::Face(Style.Font), Px);
	Font.LetterSpacing = FMath::RoundToInt(Style.Tracking);
	return Font;
}

float FBSMenuSlateCanvas::TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const
{
	return Text.IsEmpty() ? 0.f : BSHudPaint::Measure(FText::FromString(BSMenuFormat::Curly(Text)), FontFor(Style, Style.Px * S)).X / S;
}

FBSMenuPoint FBSMenuSlateCanvas::ImageSize(const FString& Path) const
{
	const FSlateBrush* Brush = Textures != nullptr ? Textures->Find(Path) : nullptr;
	return Brush != nullptr ? FBSMenuPoint{static_cast<float>(Brush->ImageSize.X), static_cast<float>(Brush->ImageSize.Y)} : FBSMenuPoint{};
}

void FBSMenuSlateCanvas::DrawBox(const FBSMenuRect& R, const FBSMenuColor& C)
{
	Enter(TEXT("boite"));
	// Un filet garde au moins un pixel d'écran : à 720p, 1 px de la base disparaîtrait une fois sur deux
	FBSMenuRect Q = R;
	Q.W = FMath::Max(R.W, 1.f / S);
	Q.H = FMath::Max(R.H, 1.f / S);
	BSHudPaint::Box(Out, Layer, Geo, Pos(Q.X, Q.Y), Pos(Q.W, Q.H), BSMenuSlateDetail::Linear(C));
}

void FBSMenuSlateCanvas::DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops)
{
	if (Stops.Num() < 2 || R.W <= 0.f || R.H <= 0.f)
	{
		return;
	}
	Enter(TEXT("degrade"));
	const FVector2f Size = Pos(R.W, FMath::Max(R.H, 1.f / S));
	TArray<FSlateGradientStop> SlateStops;
	for (const FBSMenuStop& Stop : Stops)
	{
		const float T = FMath::Clamp(Stop.At, 0.f, 1.f);
		SlateStops.Add(FSlateGradientStop(bAlongX ? FVector2f(T * Size.X, 0.f) : FVector2f(0.f, T * Size.Y), BSMenuSlateDetail::Linear(Stop.Color)));
	}
	// Slate : Orient_Vertical = lignes de couleur verticales, donc une couleur qui change le long de X
	FSlateDrawElement::MakeGradient(Out, Layer, BSMenuSlateDetail::At(Geo, Pos(R.X, R.Y), Size), MoveTemp(SlateStops),
		bAlongX ? Orient_Vertical : Orient_Horizontal, ESlateDrawEffect::None);
}

void FBSMenuSlateCanvas::DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint)
{
	const FSlateBrush* Brush = Textures != nullptr ? Textures->Find(Path) : nullptr;
	if (Brush == nullptr || !FSlateApplication::IsInitialized())
	{
		return;
	}
	// Image entière dessinée bien plus petite que sa source : on prend sa version réduite, au grain propre
	const float OnScreen = FMath::Max(R.W, R.H) * S * Geo.GetAccumulatedLayoutTransform().GetScale();
	const bool bSmall = Uv.W >= 1.f && OnScreen <= static_cast<float>(UBSMenuTextures::SmallPx) && static_cast<float>(Brush->ImageSize.X) > OnScreen * 2.5f;
	if (bSmall)
	{
		Brush = Textures->FindSmall(Path);
		if (Brush == nullptr) { return; }
	}
	Enter(bSmall ? Path + TEXT("@petit") : Path);
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);
	FVector2f Start(0.f, 0.f);
	FVector2f Span(1.f, 1.f);
	if (const FSlateShaderResourceProxy* Proxy = Handle.GetResourceProxy())
	{
		Start = Proxy->StartUV;
		Span = Proxy->SizeUV;
	}
	const FSlateRenderTransform& T = Geo.GetAccumulatedRenderTransform();
	const FColor Color = BSMenuSlateDetail::Linear(Tint).ToFColor(true);
	TArray<FSlateVertex> Verts;
	for (int32 K = 0; K < 4; ++K)
	{
		const float Fx = (K == 1 || K == 2) ? 1.f : 0.f;
		const float Fy = K >= 2 ? 1.f : 0.f;
		const FVector2f TexUv(Start.X + Span.X * (Uv.X + Uv.W * Fx), Start.Y + Span.Y * (Uv.Y + Uv.H * Fy));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, Pos(R.X + R.W * Fx, R.Y + R.H * Fy), TexUv, Color));
	}
	TArray<SlateIndex> Idx;
	for (const uint32 V : {0u, 1u, 2u, 0u, 2u, 3u})
	{
		Idx.Add(static_cast<SlateIndex>(V));
	}
	FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Verts, Idx, nullptr, 0, 0);
}

void FBSMenuSlateCanvas::DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale)
{
	if (Text.IsEmpty() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Enter(TEXT("texte"));
	const FText Line = FText::FromString(BSMenuFormat::Curly(Text));
	const FSlateFontInfo Font = FontFor(Style, Style.Px * S);
	const TSharedRef<FSlateFontMeasure> Meter = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f Size = BSHudPaint::Measure(Line, Font) + FVector2f(4.f, 4.f);
	const float Share = Style.Align == EBSMenuAlign::Center ? 0.5f : (Style.Align == EBSMenuAlign::Right ? 1.f : 0.f);
	// GetBaseline est négatif : distance du bas de la ligne à la ligne de base
	const float Ascent = static_cast<float>(Meter->GetMaxCharacterHeight(Font)) + static_cast<float>(Meter->GetBaseline(Font));
	const FVector2f P(X * S - (Size.X - 4.f) * Share, BaselineY * S - Ascent);
	const FVector2f Pivot((X * S - P.X) / Size.X, Ascent / Size.Y);
	const FSlateRenderTransform Grow(Scale);
	auto Place = [&](const FVector2f& Q)
	{
		return FMath::IsNearlyEqual(Scale, 1.f) ? BSMenuSlateDetail::At(Geo, Q, Size) : Geo.ToPaintGeometry(Size, FSlateLayoutTransform(1.f, Q), Grow, Pivot);
	};
	const FLinearColor Color = BSMenuSlateDetail::Linear(Style.Color);
	if (Style.Shadow > 0.f)
	{
		const float D = Style.Shadow * S;
		FSlateDrawElement::MakeText(Out, Layer, Place(P + FVector2f(0.f, D * 0.5f)), Line, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.5f * Color.A));
		FSlateDrawElement::MakeText(Out, Layer, Place(P + FVector2f(D * 0.5f, D)), Line, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.25f * Color.A));
	}
	FSlateDrawElement::MakeText(Out, Layer + 1, Place(P), Line, Font, ESlateDrawEffect::None, Color);
}

void FBSMenuSlateCanvas::DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C)
{
	Enter(TEXT("lueur"));
	BSHudPaint::Glow(Out, Layer, Geo, Pos(R.X, R.Y), Pos(R.W, R.H), Spread * S, BSMenuSlateDetail::Linear(C));
}

void FBSMenuSlateCanvas::DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C)
{
	Enter(TEXT("forme"));
	const int32 N = Points.Num();
	FVector2f Middle(0.f, 0.f);
	for (const FBSMenuPoint& P : Points) { Middle += Pos(P.X, P.Y) / static_cast<float>(N); }
	// Slate ne lisse pas un maillage : un liseré d'un pixel s'éteint autour de la forme
	const FLinearColor Full = BSMenuSlateDetail::Linear(C);
	FLinearColor Clear = Full;
	Clear.A = 0.f;
	TArray<FVector2f> Verts;
	TArray<FLinearColor> Colors;
	TArray<uint32> Idx;
	for (int32 I = 0; I < N; ++I)
	{
		const FVector2f P = Pos(Points[I].X, Points[I].Y);
		const FVector2f Away = (P - Middle).GetSafeNormal();
		Verts.Add(P - Away * 0.5f);
		Verts.Add(P + Away * 0.7f);
		Colors.Add(Full);
		Colors.Add(Clear);
	}
	for (int32 I = 0; I < N; ++I)
	{
		const uint32 A = static_cast<uint32>(2 * I);
		const uint32 B = static_cast<uint32>(2 * ((I + 1) % N));
		if (I > 0 && I + 1 < N) { Idx.Append({0u, A, B}); }
		Idx.Append({A, A + 1u, B, B, A + 1u, B + 1u});
	}
	BSHudPaint::Mesh(Out, Layer, Geo, Verts, Colors, Idx);
}

void FBSMenuSlateCanvas::DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C)
{
	Enter(TEXT("trait"));
	TArray<FVector2f> Line;
	for (const FBSMenuPoint& P : Points) { Line.Add(Pos(P.X, P.Y)); }
	BSHudPaint::Lines(Out, Layer, Geo, Line, FMath::Max(T * S, 1.f), BSMenuSlateDetail::Linear(C));
}

void FBSMenuSlateCanvas::DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha)
{
	Enter(TEXT("forme"));
	TArray<FVector2f> Verts;
	TArray<FLinearColor> Colors;
	Verts.Reserve(M->Points.Num());
	Colors.Reserve(M->Points.Num());
	for (int32 I = 0; I < M->Points.Num(); ++I)
	{
		Verts.Add(Pos(At.X + M->Points[I].X * At.K, At.Y + M->Points[I].Y * At.K));
		Colors.Add(BSMenuSlateDetail::Linear(M->Colors[I].Fade(Alpha)));
	}
	BSHudPaint::Mesh(Out, Layer, Geo, Verts, Colors, M->Tris);
}
