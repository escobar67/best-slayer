#include "BSPvpSlateCanvas.h"

#include "../UI/BSHudPaint.h"
#include "../UI/Menus/BSMenuSlateCanvas.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Textures/SlateShaderResource.h"
#include "UI/Menus/BSMenuTexts.h"
#include "UI/Menus/BSMenuWidget.h"

namespace BSPvpSlateImpl
{
	/** Ombre des textes (px à 1080p), celle des menus et du HUD de combat. */
	constexpr float TextShadow = 2.f;

	FLinearColor Tint(const FBSMenuColor& C)
	{
		auto Byte = [](float V) { return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(V, 0.f, 1.f) * 255.f)); };
		FLinearColor L = FLinearColor(FColor(Byte(C.R), Byte(C.G), Byte(C.B)));
		L.A = FMath::Clamp(C.A, 0.f, 1.f);
		return L;
	}

	FSlateFontInfo Font(EBSMenuFont Family, float Px, float Gap)
	{
		FBSMenuTextStyle Style;
		Style.Font = Family;
		Style.Px = Px;
		Style.Tracking = Px > 0.f ? Gap / Px * 1000.f : 0.f;
		return FBSMenuSlateCanvas::FontFor(Style, Px);
	}

	/** Largeur d'une ligne en px de la base, à l'échelle S de l'écran. */
	float Wide(const FString& Text, EBSMenuFont Family, float Px, float S)
	{
		return Text.IsEmpty() ? 0.f : static_cast<float>(BSHudPaint::Measure(FText::FromString(Text), Font(Family, Px * S, 0.f)).X) / S;
	}
}

FBSPvpSlateCanvas::FBSPvpSlateCanvas(FSlateWindowElementList& InOut, int32 InLayer, const FGeometry& InGeo, UBSMenuTextures* InTextures)
	: Out(InOut), Geo(InGeo), Textures(InTextures), Layer(InLayer)
{
	S = FMath::Max(static_cast<float>(InGeo.GetLocalSize().Y) / Height, 0.1f);
	ScreenW = static_cast<float>(InGeo.GetLocalSize().X) / S;
}

void FBSPvpSlateCanvas::Enter(EKind Kind)
{
	// Un texte occupe deux couches (ombre, lettres) ; deux images peuvent se couvrir sans partager leur ressource
	if (Last != Kind || Kind == EKind::Image)
	{
		Layer += Last == EKind::Text ? 2 : 1;
		Last = Kind;
	}
}

float FBSPvpSlateCanvas::TextWidth(const FString& Text, EBSMenuFont Font, float Px) const
{
	return BSPvpSlateImpl::Wide(BSMenuFormat::Curly(Text), Font, Px, S);
}

FBSPvpMeasureCanvas::FBSPvpMeasureCanvas(const FGeometry& InGeo)
{
	S = FMath::Max(static_cast<float>(InGeo.GetLocalSize().Y) / Height, 0.1f);
	ScreenW = static_cast<float>(InGeo.GetLocalSize().X) / S;
}

float FBSPvpMeasureCanvas::TextWidth(const FString& Text, EBSMenuFont Font, float Px) const
{
	return BSPvpSlateImpl::Wide(BSMenuFormat::Curly(Text), Font, Px, S);
}

void FBSPvpSlateCanvas::EmitMesh(const FBSPvpMesh& Mesh)
{
	if (Mesh.IsEmpty())
	{
		return;
	}
	Enter(EKind::Mesh);
	TArray<FVector2f> Points;
	TArray<FLinearColor> Colors;
	Points.Reserve(Mesh.Points.Num());
	Colors.Reserve(Mesh.Colors.Num());
	for (int32 i = 0; i < Mesh.Points.Num(); ++i)
	{
		Points.Add(Pos(Mesh.Points[i].X, Mesh.Points[i].Y));
		Colors.Add(BSPvpSlateImpl::Tint(Mesh.Colors[i]));
	}
	BSHudPaint::Mesh(Out, Layer, Geo, Points, Colors, Mesh.Indices);
}

void FBSPvpSlateCanvas::EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap)
{
	if (Text.IsEmpty() || C.A <= 0.f || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Enter(EKind::Text);
	const FText Line = FText::FromString(BSMenuFormat::Curly(Text));
	const FSlateFontInfo Info = BSPvpSlateImpl::Font(Font, Px * S, Gap * S);
	const TSharedRef<FSlateFontMeasure> Meter = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f Size = BSHudPaint::Measure(Line, Info) + FVector2f(4.f, 4.f);
	const float Rise = static_cast<float>(Meter->GetMaxCharacterHeight(Info)) + static_cast<float>(Meter->GetBaseline(Info));
	const FVector2f P(X * S, BaselineY * S - Rise);
	const FLinearColor Color = BSPvpSlateImpl::Tint(C);
	auto Draw = [&](int32 At, const FVector2f& Shift, const FLinearColor& Ink)
	{
		FSlateDrawElement::MakeText(Out, At, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(1.f, P + Shift)), Line, Info, ESlateDrawEffect::None, Ink);
	};
	const float D = BSPvpSlateImpl::TextShadow * S;
	Draw(Layer, FVector2f(0.f, D * 0.5f), FLinearColor(0.f, 0.f, 0.f, 0.5f * Color.A));
	Draw(Layer, FVector2f(D * 0.5f, D), FLinearColor(0.f, 0.f, 0.f, 0.25f * Color.A));
	Draw(Layer + 1, FVector2f(0.f, 0.f), Color);
}

void FBSPvpSlateCanvas::EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint)
{
	const FSlateBrush* Brush = Textures != nullptr ? Textures->Drawn(Path, Uv.W >= 1.f ? FMath::Max(R.W, R.H) * S * Geo.GetAccumulatedLayoutTransform().GetScale() : 1e9f) : nullptr;
	if (Brush == nullptr || Tint.A <= 0.f || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Enter(EKind::Image);
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);
	FVector2f Start(0.f, 0.f);
	FVector2f Span(1.f, 1.f);
	if (const FSlateShaderResourceProxy* Proxy = Handle.GetResourceProxy())
	{
		Start = Proxy->StartUV;
		Span = Proxy->SizeUV;
	}
	const FSlateRenderTransform& T = Geo.GetAccumulatedRenderTransform();
	const auto Byte = [](float V) { return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(V, 0.f, 1.f) * 255.f)); };
	const FColor Color(Byte(Tint.R), Byte(Tint.G), Byte(Tint.B), Byte(Tint.A));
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
