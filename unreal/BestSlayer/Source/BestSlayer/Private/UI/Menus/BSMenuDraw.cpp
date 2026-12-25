#include "UI/Menus/BSMenuDraw.h"
#include "Core/BSLangue.h"

#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"

namespace BSMenuDrawDetail
{
	using namespace BSMenuTint;

	void DrawEntry(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		const float G = It.Glow;
		const float P = It.Press;
		if (G > 0.01f)
		{
			C.Gradient(R, true, {{0.f, Steel.WithA((0.16f + 0.14f * P) * G)}, {0.55f, Steel.WithA((0.07f + 0.08f * P) * G)}, {1.f, Steel.WithA(0.f)}});
			C.Box({R.X, R.Y, 2.f + P, R.H}, SteelLight.WithA(0.75f * G));
		}
		const FBSMenuColor Tint = !It.bEnabled ? Dim.WithA(0.55f) : (G > 0.5f ? FBSMenuColor{1.f, 0.99f, 0.965f, 1.f} : Ink.WithA(0.86f));
		const float X = R.X + 24.f + 6.f * G;
		const float Px = FMath::Min(R.H * 0.62f, 34.f);
		const float Base = R.Y + R.H * 0.5f + Px * (It.Note.IsEmpty() ? 0.31f : 0.f) - (It.More.IsEmpty() ? 0.f : 12.f);
		const FBSMenuTextStyle Style = BSMenuDraw::Title(Px, Tint);
		C.TextFit(X, Base, R.W - 48.f, It.Label, Style, 22.f);
		if (!It.Note.IsEmpty())
		{
			// Entrée haute (porte de la coop) : la note se lit de loin, comme le reste de l'écran
			const bool bTall = R.H >= 84.f && It.More.IsEmpty();
			C.TextFit(X, Base + (bTall ? 29.f : 26.f), R.W - 48.f, It.Note, BSMenuDraw::Body(bTall ? 22.f : 18.f, Dim), bTall ? 22.f : 18.f);
			if (!It.More.IsEmpty()) { C.TextFit(X, Base + 50.f, R.W - 48.f, It.More, BSMenuDraw::Body(18.f, Dim), 18.f); }
		}
		if (!It.Tag.IsEmpty())
		{
			BSMenuDraw::Tag(C, X + C.TextWidth(It.Label, Style) + 16.f, R.Y + R.H * 0.5f, It.Tag, Soft);
		}
	}

	void DrawMinor(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		if (It.Glow > 0.01f)
		{
			C.Gradient(R, true, {{0.f, Steel.WithA((0.15f + 0.14f * It.Press) * It.Glow)}, {1.f, Steel.WithA(0.02f * It.Glow)}});
			C.Box({R.X, R.Y, 2.f, R.H}, SteelLight.WithA(0.7f * It.Glow));
		}
		const FBSMenuColor Tint = !It.bEnabled ? Dim.WithA(0.55f) : (It.Glow > 0.5f ? Ink : Soft.WithA(0.9f));
		const FBSMenuTextStyle Style = BSMenuDraw::Strong(20.f, Tint);
		const float Base = R.Y + R.H * 0.5f + 7.f;
		C.TextFit(R.X + 24.f, Base, R.W - 34.f - (It.Tag.IsEmpty() ? 0.f : 60.f), It.Label, Style);
		if (!It.Tag.IsEmpty())
		{
			BSMenuDraw::Tag(C, R.X + 24.f + C.TextWidth(It.Label, Style) + 12.f, R.Y + R.H * 0.5f, It.Tag, Dim);
		}
	}

	void DrawButton(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		const bool bPrimary = It.Kind == EBSMenuItemKind::Primary;
		const float G = It.Glow;
		const float On = It.bEnabled ? 1.f : 0.4f;
		C.Box(R, InkGround.WithA(0.72f));
		if (bPrimary && It.bEnabled)
		{
			C.Gradient(R, false, {{0.f, Copper.WithA(0.52f + 0.3f * G)}, {1.f, CopperDeep.WithA(0.8f + 0.15f * G)}});
			C.Box({R.X, R.Y, R.W, 1.f}, FBSMenuColor{1.f, 0.87f, 0.7f, 0.5f + 0.4f * G});
			C.Frame(R, 1.f, Copper.WithA(0.75f + 0.25f * G));
		}
		else
		{
			C.Box(R, Steel.WithA((0.03f + 0.13f * G + 0.12f * It.Press) * On));
			C.Frame(R, 1.f, (G > 0.5f ? SteelLight : Steel).WithA((0.32f + 0.5f * G) * On));
		}
		if (G > 0.01f)
		{
			C.Box({R.X, R.Bottom() - 2.f, R.W, 2.f}, (bPrimary ? FBSMenuColor{1.f, 0.87f, 0.7f, 1.f} : SteelLight).WithA(0.9f * G * On));
		}
		if (It.Press > 0.f)
		{
			C.Box(R, FBSMenuColor{1.f, 1.f, 1.f, 0.14f * It.Press});
		}
		// Touche à gauche, libellé centré dans ce qui reste
		float Left = R.X + 16.f;
		if (!It.Tag.IsEmpty())
		{
			// Grands textes : la touche rend la place qu'il faut pour que le mot tienne entier
			const float Need = FMath::Max(C.TextWidth(It.Label, BSMenuDraw::Strong(22.f)), 1.f);
			const float Free = R.W - 42.f - FMath::Min(Need, R.W * 0.62f);
			const float Kw = BSMenuDraw::KeyWidth(C, It.Tag);
			const float High = FMath::Clamp(BSMenuDraw::KeyHeight(C) * FMath::Min(Free / FMath::Max(Kw, 1.f), 1.f), FMath::Min(33.f, BSMenuDraw::KeyHeight(C)), BSMenuDraw::KeyHeight(C));
			BSKeyGlyph::Draw(C, Left, R.Y + R.H * 0.5f, It.Tag, High);
			Left += BSKeyGlyph::Width(C, It.Tag, High) + 10.f;
		}
		const float Room = R.Right() - 16.f - Left;
		const FBSMenuTextStyle Style = BSMenuDraw::Strong(22.f, It.bEnabled ? FBSMenuColor{1.f, 0.98f, 0.94f, 1.f} : Dim);
		C.TextFit(Left + Room * 0.5f, R.Y + R.H * 0.5f + 7.5f, Room, It.Label, Style.Aligned(EBSMenuAlign::Center));
	}

	void DrawRow(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		const FBSMenuRect Track = BSMenuDraw::SliderTrack(R);
		const float G = It.Glow;
		const float On = It.bEnabled ? 1.f : 0.45f;
		C.Box({R.X, R.Bottom() - 1.f, R.W, 1.f}, Steel.WithA(0.12f));
		if (G > 0.01f)
		{
			C.Gradient(R, true, {{0.f, Steel.WithA(0.15f * G)}, {1.f, Steel.WithA(0.03f * G)}});
			C.Box({R.X, R.Y, 2.f, R.H}, SteelLight.WithA(0.75f * G));
		}
		const float Base = R.Y + R.H * 0.5f + 7.f;
		C.TextFit(R.X + 24.f, Base, Track.X - R.X - 48.f, It.Label, BSMenuDraw::Body(21.f, (G > 0.5f ? Ink : Soft).WithA(On)));
		const FBSMenuTextStyle Value = BSMenuDraw::Strong(21.f, Ink.WithA(On)).Aligned(EBSMenuAlign::Center);
		if (It.Kind == EBSMenuItemKind::Slider)
		{
			const float Bar = Track.W;
			const float Y = R.Y + R.H * 0.5f;
			C.Box({Track.X, Y - 1.5f, Bar, 3.f}, Steel.WithA(0.22f * On));
			C.Box({Track.X, Y - 1.5f, Bar * It.Ratio, 3.f}, (G > 0.5f ? SteelLight : Steel).WithA(0.95f * On));
			C.Box({Track.X + Bar * It.Ratio - 3.f, Y - 11.f, 6.f, 22.f}, (G > 0.5f ? FBSMenuColor{1.f, 1.f, 1.f, 1.f} : Ink).WithA(On));
			C.Text(R.Right() - (R.W < 700.f ? 8.f : 24.f), Base, It.Value, BSMenuDraw::Number(21.f, Ink.WithA(On)).Aligned(EBSMenuAlign::Right));
		}
		else
		{
			const float Mid = Track.X + Track.W * 0.5f;
			C.TextFit(Mid, Base, Track.W - 36.f, It.Value, Value);
			const FBSMenuTextStyle Arrow = BSMenuDraw::Strong(26.f, (G > 0.5f ? SteelLight : Soft).WithA((0.8f + 0.2f * G) * On)).Aligned(EBSMenuAlign::Center);
			C.Text(Track.X + 10.f, Base + 1.f, FString(TEXT("‹")), Arrow);
			C.Text(Track.Right() - 10.f, Base + 1.f, FString(TEXT("›")), Arrow);
		}
	}

	void DrawSegment(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		const float On = It.bEnabled ? 1.f : 0.42f;
		C.Box(R, InkGround.WithA(0.66f));
		if (It.bOn)
		{
			C.Gradient(R, false, {{0.f, Steel.WithA(0.12f)}, {1.f, Steel.WithA(0.26f)}});
			C.Box({R.X, R.Bottom() - 3.f, R.W, 3.f}, SteelLight.WithA(0.95f));
		}
		if (It.Glow > 0.01f)
		{
			C.Box(R, Steel.WithA(0.1f * It.Glow + 0.12f * It.Press));
		}
		C.Frame(R, 1.f, (It.Glow > 0.5f ? SteelLight : Steel).WithA((It.bOn ? 0.5f : 0.22f) * On + 0.4f * It.Glow));
		const bool bTwo = !It.Note.IsEmpty();
		const float Mid = R.X + R.W * 0.5f;
		const FBSMenuTextStyle Main = BSMenuDraw::Strong(22.f, (It.bOn || It.Glow > 0.5f ? Ink : Soft).WithA(On));
		C.TextFit(Mid, R.Y + R.H * 0.5f + (bTwo ? -3.f : 7.5f), R.W - 20.f, It.Label, Main.Aligned(EBSMenuAlign::Center));
		if (bTwo)
		{
			const FBSMenuTextStyle Sub = BSMenuDraw::Body(18.f, (It.bOn ? Soft : Dim).WithA(It.bEnabled ? 1.f : 0.8f));
			C.TextFit(Mid, R.Y + R.H * 0.5f + 21.f, R.W - 20.f, It.Note, Sub.Aligned(EBSMenuAlign::Center));
		}
	}

	void DrawField(IBSMenuCanvas& C, const FBSMenuItem& It, float Time)
	{
		const FBSMenuRect& R = It.Rect;
		C.Box(R, FBSMenuColor{0.f, 0.f, 0.f, 0.5f});
		C.Frame(R, 1.f, (It.bOn ? SteelLight : Steel).WithA(It.bOn ? 1.f : 0.28f + 0.5f * It.Glow));
		const float Base = R.Y + R.H * 0.5f + 7.f;
		const bool bEmpty = It.Value.IsEmpty();
		if (bEmpty && !It.bOn)
		{
			C.TextFit(R.X + 16.f, Base, R.W - 32.f, It.Note, BSMenuDraw::Body(20.f, Dim));
		}
		else
		{
			const FBSMenuTextStyle Style = BSMenuDraw::Strong(21.f, Ink);
			C.TextFit(R.X + 16.f, Base, R.W - 36.f, It.Value, Style);
			const float Phase = Time - static_cast<float>(FMath::FloorToInt(Time));
			if (It.bOn && Phase < 0.55f)
			{
				C.Box({R.X + 18.f + FMath::Min(C.TextWidth(It.Value, Style), R.W - 36.f), R.Y + 12.f, 2.f, R.H - 24.f}, SteelLight);
			}
		}
	}
}

FBSMenuTextStyle BSMenuDraw::Title(float Px, const FBSMenuColor& C)
{
	return FBSMenuTextStyle{EBSMenuFont::Title, Px, C, EBSMenuAlign::Left, 0.f, Px >= 60.f ? 3.f : 2.f};
}

FBSMenuTextStyle BSMenuDraw::Body(float Px, const FBSMenuColor& C)
{
	return FBSMenuTextStyle{EBSMenuFont::Body, Px, C, EBSMenuAlign::Left, 0.f, 1.f};
}

FBSMenuTextStyle BSMenuDraw::Label(float Px, const FBSMenuColor& C)
{
	return FBSMenuTextStyle{EBSMenuFont::Label, Px, C, EBSMenuAlign::Left, 60.f, 1.f};
}

FBSMenuTextStyle BSMenuDraw::Strong(float Px, const FBSMenuColor& C)
{
	return FBSMenuTextStyle{EBSMenuFont::Label, Px, C, EBSMenuAlign::Left, 0.f, 1.f};
}

FBSMenuTextStyle BSMenuDraw::Number(float Px, const FBSMenuColor& C)
{
	return FBSMenuTextStyle{EBSMenuFont::Number, Px, C, EBSMenuAlign::Left, 0.f, 2.f};
}

void BSMenuDraw::Panel(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Accent, float Alpha)
{
	C.Box(R, BSMenuTint::InkGround.WithA(Alpha));
	C.Gradient(R, false, {{0.f, FBSMenuColor{1.f, 1.f, 1.f, 0.035f}}, {0.4f, FBSMenuColor{1.f, 1.f, 1.f, 0.f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.14f}}});
	C.Frame(R, 1.f, BSMenuTint::Steel.WithA(0.17f));
	if (Accent.A > 0.f)
	{
		C.Box({R.X, R.Y, 3.f, R.H}, Accent);
	}
}

void BSMenuDraw::Rule(IBSMenuCanvas& C, float X, float Y, float W, const FBSMenuColor& Tint)
{
	C.Gradient({X, Y, W, 1.f}, true, {{0.f, Tint}, {0.6f, Tint.Fade(0.55f)}, {1.f, Tint.WithA(0.f)}});
}

void BSMenuDraw::Section(IBSMenuCanvas& C, float X, float BaselineY, float W, const FString& Text)
{
	const FBSMenuTextStyle S = Label(18.f, BSMenuTint::Steel);
	const FString Up = BSMenuFormat::Upper(Text);
	C.Text(X, BaselineY, Up, S);
	const float Used = C.TextWidth(Up, S) + 16.f;
	if (W > Used + 20.f)
	{
		Rule(C, X + Used, BaselineY - 6.f, W - Used, BSMenuTint::Steel.WithA(0.4f));
	}
}

void BSMenuDraw::Bar(IBSMenuCanvas& C, const FBSMenuRect& R, float Ratio, const FBSMenuColor& Fill)
{
	const float K = FMath::Clamp(Ratio, 0.f, 1.f);
	C.Box(R, FBSMenuColor{0.f, 0.f, 0.f, 0.55f});
	C.Frame(R, 1.f, BSMenuTint::Steel.WithA(0.14f));
	if (K > 0.f)
	{
		const float W = FMath::Max(R.W * K, 2.f);
		C.Gradient({R.X, R.Y, W, R.H}, true, {{0.f, Fill.Fade(0.6f)}, {1.f, Fill}});
		C.Box({R.X + W - 2.f, R.Y, 2.f, R.H}, FBSMenuColor{1.f, 1.f, 1.f, 0.6f * Fill.A});
	}
}

float BSMenuDraw::KeyWidth(const IBSMenuCanvas& C, const FString& Name)
{
	return BSKeyGlyph::Width(C, Name, KeyHeight(C));
}

float BSMenuDraw::KeyHeight(const IBSMenuCanvas& C)
{
	// Elle suit la taille des textes, un peu moins vite : une touche se reconnaît à sa forme
	return KeyHeight(C, 33.f * (1.f + (BSComfort::Get().TextScale - 1.f) * 0.7f));
}

float BSMenuDraw::KeyHeight(const IBSMenuCanvas& C, float H)
{
	return FMath::Max(H, 32.5f / FMath::Max(C.Reduction(), 0.1f));
}

void BSMenuDraw::Tag(IBSMenuCanvas& C, float X, float MidY, const FString& Text, const FBSMenuColor& Tint)
{
	if (Text == FString(TEXT("Entrée")) || Text == FString(TEXT("Échap")) || Text.Len() <= 3)
	{
		BSKeyGlyph::Draw(C, X, MidY, Text, KeyHeight(C));
		return;
	}
	const FBSMenuTextStyle Style = Label(18.f, Tint);
	C.Frame({X, MidY - 13.f, C.TextWidth(Text, Style) + 18.f, 27.f}, 1.f, Tint.WithA(0.6f));
	C.Text(X + 9.f, MidY + 6.5f, Text, Style);
}

void BSMenuDraw::Key(IBSMenuCanvas& C, float X, float BaselineY, const FString& Name)
{
	BSKeyGlyph::Draw(C, X, BaselineY - 6.5f, Name, KeyHeight(C));
}

float BSMenuDraw::KeyHintRight(IBSMenuCanvas& C, float RightX, float BaselineY, const FString& Name, const FString& Action)
{
	const FBSMenuTextStyle S = Body(19.f, BSMenuTint::Soft);
	const float W = C.TextWidth(Action, S);
	const float K = KeyWidth(C, Name);
	C.Text(RightX - W, BaselineY, Action, S);
	Key(C, RightX - W - 10.f - K, BaselineY, Name);
	return RightX - W - 10.f - K;
}

void BSMenuDraw::Pips(IBSMenuCanvas& C, float X, float BaselineY, int32 Filled, int32 Total, const FBSMenuColor& Tint)
{
	for (int32 I = 0; I < Total; ++I)
	{
		C.Text(X + 20.f * static_cast<float>(I), BaselineY, FString(TEXT("◆")), Strong(19.f, I < Filled ? Tint : BSMenuTint::Dim.WithA(0.28f)));
	}
}

FBSMenuRect BSMenuDraw::SliderTrack(const FBSMenuRect& Row)
{
	// Demi-colonne : moins de marge, sinon le choix ne tiendrait plus entre ses flèches
	const bool bNarrow = Row.W < 700.f;
	const float Left = Row.X + Row.W * (bNarrow ? 0.46f : 0.52f);
	return FBSMenuRect{Left, Row.Y, Row.Right() - (bNarrow ? 92.f : 110.f) - Left, Row.H};
}

void BSMenuDraw::Item(IBSMenuCanvas& C, const FBSMenuItem& It, bool, float Time)
{
	switch (It.Kind)
	{
	case EBSMenuItemKind::Entry:
		BSMenuDrawDetail::DrawEntry(C, It);
		break;
	case EBSMenuItemKind::Minor:
		BSMenuDrawDetail::DrawMinor(C, It);
		break;
	case EBSMenuItemKind::Button:
	case EBSMenuItemKind::Primary:
		BSMenuDrawDetail::DrawButton(C, It);
		break;
	case EBSMenuItemKind::Option:
	case EBSMenuItemKind::Slider:
		BSMenuDrawDetail::DrawRow(C, It);
		break;
	case EBSMenuItemKind::Segment:
		BSMenuDrawDetail::DrawSegment(C, It);
		break;
	case EBSMenuItemKind::Field:
		BSMenuDrawDetail::DrawField(C, It, Time);
		break;
	case EBSMenuItemKind::Custom:
		break;
	}
}

FBSMenuRect BSMenuDraw::ConfirmBox(float Width)
{
	return FBSMenuRect{Width * 0.5f - 390.f, 370.f, 780.f, 330.f};
}

void BSMenuDraw::ConfirmWindow(IBSMenuCanvas& C, const FBSMenuConfirm& Confirm, const FBSMenuTexts&, const FBSMenuEnv& Env)
{
	const float K = Env.bReduceMotion ? 1.f : Ease(Confirm.Time, 0.f, 0.16f);
	C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, 0.62f * K});
	const FBSMenuLayer Layer(C, K, 0.f, 12.f * (1.f - K));
	const FBSMenuRect B = ConfirmBox(C.Width());
	Panel(C, B, BSMenuTint::Copper, 0.97f);
	C.TextFit(B.X + 48.f, B.Y + 82.f, B.W - 96.f, Confirm.Title, Title(44.f), 30.f);
	C.Paragraph(B.X + 48.f, B.Y + 130.f, B.W - 96.f, Confirm.Text, Body(22.f), 31.f, 3);
	for (int32 I = 0; I < Confirm.Page.Items.Num(); ++I)
	{
		Item(C, Confirm.Page.Items[I], I == Confirm.Page.Focus, Confirm.Time);
	}
}

float BSMenuDraw::Ease(float T, float Start, float Duration)
{
	if (Duration <= 0.f)
	{
		return T >= Start ? 1.f : 0.f;
	}
	const float X = 1.f - FMath::Clamp((T - Start) / Duration, 0.f, 1.f);
	return 1.f - X * X * X;
}

void BSMenuDraw::Stone(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Cut, const FBSMenuColor& Shade, const FBSMenuColor& Fire)
{
	// À l'échelle 1 sur une planche de 512 px ; une face plus grande étire le grain au lieu de le répéter
	const float Tile = FMath::Max(512.f, FMath::Max(R.W, R.H) * 1.02f);
	const float W = R.W / Tile;
	const float H = R.H / Tile;
	const FBSMenuRect Uv{FMath::Fmod(0.37f * static_cast<float>(Cut), 1.f) * (1.f - W), FMath::Fmod(0.61f * static_cast<float>(Cut) + 0.13f, 1.f) * (1.f - H), W, H};
	C.Image(FString(TEXT("../../unreal/BestSlayer/Data/forge/pierre.png")), R, Uv, Shade);
	if (Fire.A > 0.f) { C.Image(FString(TEXT("../../unreal/BestSlayer/Data/forge/fissures.png")), R, Uv, Fire); }
}

void BSMenuDraw::Punch(IBSMenuCanvas& C, const FBSMenuPoint& Center, float Size, float Lit)
{
	// Un losange entaillé : la marque du Banc. Bord haut dans l'ombre et bord bas éclairé quand il est en creux
	const auto At = [&Center, Size](float X, float Y) { return FBSMenuPoint{Center.X + X * Size, Center.Y + Y * Size}; };
	const TArray<FBSMenuPoint> Shape = {At(0.f, -0.5f), At(0.36f, 0.f), At(0.f, 0.5f), At(-0.36f, 0.f)};
	const FBSMenuColor Dark{0.f, 0.f, 0.f, 1.f};
	C.Poly(Shape, Dark.WithA(0.7f * (1.f - Lit)));
	if (Lit > 0.f) { C.Poly(Shape, BSMenuTint::SteelLight.WithA(0.92f * Lit)); }
	C.Stroke({At(-0.36f, 0.f), At(0.f, -0.5f), At(0.36f, 0.f)}, 2.f, Lit > 0.5f ? BSMenuTint::Ink : BSMenuTint::Steel.WithA(0.42f));
	C.Stroke({At(-0.36f, 0.f), At(0.f, 0.5f), At(0.36f, 0.f)}, 2.f, Lit > 0.5f ? BSMenuTint::Dim : BSMenuTint::Steel.WithA(0.85f));
	C.Stroke({At(0.f, -0.18f), At(0.f, 0.2f)}, FMath::Max(Size * 0.09f, 2.f), Lit > 0.5f ? Dark.WithA(0.8f) : BSMenuTint::Steel.WithA(0.45f));
}

void BSMenuDraw::NewTag(IBSMenuCanvas& C, float RightX, float BaselineY)
{
	const FString Word = BS_TR("Nouveau");
	const FBSMenuTextStyle Style = BSMenuDraw::Strong(19.f, BSMenuTint::GoldLight);
	const float W = C.TextWidth(Word, Style);
	const FBSMenuRect R{RightX - W - 40.f, BaselineY - 23.f, W + 40.f, 32.f};
	BSMenuDraw::Stone(C, R, 3, FBSMenuColor{0.75f, 0.75f, 0.75f, 1.f}, FBSMenuColor::Hex(0xFF8A3C, 0.55f));
	const FBSMenuPoint Mid{R.X + 16.f, R.Y + 16.f};
	C.Glow({Mid.X - 3.f, Mid.Y - 3.f, 6.f, 6.f}, 12.f, FBSMenuColor::Hex(0xFF8A3C, 0.5f));
	C.Poly({{Mid.X, Mid.Y - 8.f}, {Mid.X + 6.f, Mid.Y}, {Mid.X, Mid.Y + 8.f}, {Mid.X - 6.f, Mid.Y}}, BSMenuTint::GoldLight);
	C.Text(R.X + 30.f, BaselineY, Word, Style);
}
