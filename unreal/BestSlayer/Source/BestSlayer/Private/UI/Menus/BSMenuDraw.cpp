#include "UI/Menus/BSMenuDraw.h"
#include "Core/BSLangue.h"

#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"

namespace BSMenuDrawDetail
{
	using namespace BSMenuTint;

	struct FBoard
	{
		const TCHAR* File;
		float W;
		float H;
	};

	const FBoard& BoardOf(EBSMatter Kind)
	{
		static const FBoard All[] = {{TEXT("ardoise"), 1560.f, 1000.f}, {TEXT("fer"), 1200.f, 900.f}, {TEXT("bois"), 1400.f, 1000.f}, {TEXT("cuivre"), 1120.f, 84.f},
			{TEXT("trousse"), 1560.f, 1000.f}, {TEXT("laiton"), 1400.f, 1000.f}, {TEXT("brut"), 1100.f, 820.f}};
		return All[static_cast<int32>(Kind)];
	}

	/** Fondu entre les deux moitiés d'une plaque : assez large pour qu'aucune marche ne se voie, en bandes d'opacité décroissante. */
	constexpr float MeldPx = 40.f;
	constexpr int32 MeldSteps = 5;

	/** Une bande d'un axe de la plaque : où elle va (px), d'où elle vient dans la planche (0 à 1) selon qu'on la prend du début ou de la fin, part de la fin. */
	struct FSlab
	{
		float To = 0.f;
		float Size = 0.f;
		float FromStart = 0.f;
		float FromEnd = 0.f;
		float Span = 0.f;
		float End = 0.f;
	};

	/** Coupe un axe en deux moitiés parties chacune de leur bord, puis en bandes pour le fondu du milieu ; plus long que la planche, il s'étire sans couture. */
	TArray<FSlab> Slabs(float At, float Long, float Board)
	{
		TArray<FSlab> Out;
		const float K = FMath::Max(Long / Board, 1.f);
		const auto Add = [&Out, At, Long, Board, K](float From, float To, float End)
		{
			FSlab S;
			S.To = At + From;
			S.Size = To - From;
			S.FromStart = From / K / Board;
			S.FromEnd = 1.f - (Long - From) / K / Board;
			S.Span = S.Size / K / Board;
			S.End = End;
			Out.Add(S);
		};
		if (Long >= Board - 1.f)
		{
			Add(0.f, Long, 0.f);
			return Out;
		}
		const float Meld = FMath::Min(MeldPx, Long * 0.4f);
		const float Start = static_cast<float>(FMath::RoundToInt((Long - Meld) * 0.5f));
		Add(0.f, Start, 0.f);
		for (int32 I = 0; I < MeldSteps; ++I)
		{
			const float Wide = Meld / static_cast<float>(MeldSteps);
			Add(Start + Wide * static_cast<float>(I), Start + Wide * static_cast<float>(I + 1), static_cast<float>(I + 1) / static_cast<float>(MeldSteps + 1));
		}
		Add(Start + Meld, Long, 1.f);
		return Out;
	}

	FString BoardFile(const TCHAR* Name) { return FString(TEXT("../../unreal/BestSlayer/Data/matieres/")) + Name + TEXT(".png"); }

	/** Ligne désignée : une bande claire entre deux filets qui s'éteignent. */
	void DrawFocusBand(IBSMenuCanvas& C, const FBSMenuRect& R, float G, float P)
	{
		if (G <= 0.01f) { return; }
		C.Gradient(R, true, {{0.f, Steel.WithA((0.19f + 0.14f * P) * G)}, {0.55f, Steel.WithA((0.08f + 0.08f * P) * G)}, {1.f, Steel.WithA(0.f)}});
		for (const float Y : {R.Y, R.Bottom() - 1.f}) { C.Gradient({R.X, Y, R.W, 1.f}, true, {{0.f, SteelLight.WithA(0.7f * G)}, {0.8f, SteelLight.WithA(0.f)}}); }
	}

	void DrawEntry(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		const float G = It.Glow;
		const float P = It.Press;
		DrawFocusBand(C, R, G, P);
		const FBSMenuColor Tint = !It.bEnabled ? Off : (G > 0.5f ? FBSMenuColor{1.f, 0.99f, 0.965f, 1.f} : Ink.WithA(0.86f));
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
		DrawFocusBand(C, R, It.Glow, It.Press);
		const FBSMenuColor Tint = !It.bEnabled ? Off : (It.Glow > 0.5f ? Ink : Soft.WithA(0.9f));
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
		if (bPrimary && It.bEnabled)
		{
			BSMenuDraw::PrimaryFace(C, R, G, It.Press);
		}
		else
		{
			C.Box(R, InkGround.WithA(0.72f));
			C.Box(R, Steel.WithA((0.03f + 0.13f * G + 0.12f * It.Press) * On));
			C.Frame(R, 1.f, (G > 0.5f ? SteelLight : Steel).WithA((0.32f + 0.5f * G) * On));
		}
		if (G > 0.01f && !bPrimary)
		{
			C.Box({R.X, R.Bottom() - 2.f, R.W, 2.f}, SteelLight.WithA(0.9f * G * On));
		}
		if (It.Press > 0.f && !(bPrimary && It.bEnabled))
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
		const FBSMenuTextStyle Style = BSMenuDraw::Strong(22.f, It.bEnabled ? FBSMenuColor{1.f, 0.98f, 0.94f, 1.f} : Off);
		C.TextFit(Left + Room * 0.5f, R.Y + R.H * 0.5f + 7.5f, Room, It.Label, Style.Aligned(EBSMenuAlign::Center));
	}

	void DrawRow(IBSMenuCanvas& C, const FBSMenuItem& It)
	{
		const FBSMenuRect& R = It.Rect;
		const FBSMenuRect Track = BSMenuDraw::SliderTrack(R);
		const float G = It.Glow;
		const float On = It.bEnabled ? 1.f : 0.45f;
		C.Box({R.X, R.Bottom() - 1.f, R.W, 1.f}, Steel.WithA(0.12f));
		DrawFocusBand(C, R, G, 0.f);
		const float Base = R.Y + R.H * 0.5f + 7.f;
		C.TextFit(R.X + 24.f, Base, Track.X - R.X - 48.f, It.Label, BSMenuDraw::Body(21.f, !It.bEnabled ? Off : (G > 0.5f ? Ink : Soft)));
		const FBSMenuTextStyle Value = BSMenuDraw::Strong(21.f, It.bEnabled ? Ink : Off).Aligned(EBSMenuAlign::Center);
		if (It.Kind == EBSMenuItemKind::Slider)
		{
			const float Bar = Track.W;
			const float Y = R.Y + R.H * 0.5f;
			C.Box({Track.X, Y - 1.5f, Bar, 3.f}, Steel.WithA(0.22f * On));
			C.Box({Track.X, Y - 1.5f, Bar * It.Ratio, 3.f}, (G > 0.5f ? SteelLight : Steel).WithA(0.95f * On));
			C.Box({Track.X + Bar * It.Ratio - 3.f, Y - 11.f, 6.f, 22.f}, (G > 0.5f ? FBSMenuColor{1.f, 1.f, 1.f, 1.f} : Ink).WithA(On));
			C.Text(R.Right() - (R.W < 700.f ? 8.f : 24.f), Base, It.Value, BSMenuDraw::Number(21.f, It.bEnabled ? Ink : Off).Aligned(EBSMenuAlign::Right));
		}
		else
		{
			const FBSMenuRect Choice = BSMenuDraw::ChoiceTrack(R);
			const float Mid = Choice.X + Choice.W * 0.5f;
			C.TextFit(Mid, Base, Choice.W - 40.f, It.Value, Value);
			const FBSMenuTextStyle Arrow = BSMenuDraw::Strong(26.f, (G > 0.5f ? SteelLight : Soft).WithA((0.8f + 0.2f * G) * On)).Aligned(EBSMenuAlign::Center);
			C.Text(Choice.X + 10.f, Base + 1.f, FString(TEXT("‹")), Arrow);
			C.Text(Choice.Right() - 10.f, Base + 1.f, FString(TEXT("›")), Arrow);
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
		const FBSMenuTextStyle Main = BSMenuDraw::Strong(22.f, !It.bEnabled ? Off : (It.bOn || It.Glow > 0.5f ? Ink : Soft));
		C.TextFit(Mid, R.Y + R.H * 0.5f + (bTwo ? -3.f : 7.5f), R.W - 20.f, It.Label, Main.Aligned(EBSMenuAlign::Center));
		if (bTwo)
		{
			const FBSMenuTextStyle Sub = BSMenuDraw::Body(18.f, !It.bEnabled ? Off : (It.bOn ? Soft : Dim));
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

void BSMenuDraw::Matter(IBSMenuCanvas& C, const FBSMenuRect& R, EBSMatter Kind, float Shade, float Alpha)
{
	using namespace BSMenuDrawDetail;
	const FBoard& B = BoardOf(Kind);
	if (R.W <= 0.f || R.H <= 0.f) { return; }
	const FString File = BoardFile(B.File);
	// La teinte d'une image s'arrête à 1 dans le jeu : une plaque éclairée part de plus bas, elle ne dépasse pas
	const float Lit = FMath::Min(Shade, 1.f);
	const TArray<FSlab> Columns = Slabs(R.X, R.W, B.W);
	const TArray<FSlab> Rows = Slabs(R.Y, R.H, B.H);
	for (const FSlab& Row : Rows)
	{
		for (const FSlab& Col : Columns)
		{
			// Les coins de la planche qui se partagent ce morceau ; posés l'un sur l'autre, ils rendent ensemble l'opacité demandée
			float Weights[4] = {(1.f - Col.End) * (1.f - Row.End), Col.End * (1.f - Row.End), (1.f - Col.End) * Row.End, Col.End * Row.End};
			float Above[4];
			float Over = 0.f;
			for (int32 I = 3; I >= 0; --I)
			{
				Above[I] = Alpha * Weights[I] / FMath::Max(1.f - Over, 0.0001f);
				Over += Alpha * Weights[I];
			}
			for (int32 I = 0; I < 4; ++I)
			{
				if (Weights[I] <= 0.f) { continue; }
				C.Image(File, {Col.To, Row.To, Col.Size, Row.Size},
					FBSMenuRect{(I & 1) != 0 ? Col.FromEnd : Col.FromStart, (I & 2) != 0 ? Row.FromEnd : Row.FromStart, Col.Span, Row.Span},
					FBSMenuColor{Lit, Lit, Lit, FMath::Min(Above[I], 1.f)});
			}
		}
	}
}

void BSMenuDraw::ProofPlate(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Cut, float Shade, float Alpha)
{
	using namespace BSMenuDrawDetail;
	// Quatre plaques peintes l'une sous l'autre : deux voisines ne se ressemblent pas. Plus étroite, elle perd du milieu, jamais ses coins ni ses couleurs de chauffe
	const float Lit = FMath::Min(Shade, 1.f);
	const float K = R.H / 152.f;
	const FString File = BoardFile(TEXT("acier"));
	const float Top = static_cast<float>(FMath::Abs(Cut) % 4) * 0.25f;
	for (const FSlab& S : Slabs(R.X, R.W, 640.f * K))
	{
		const FBSMenuRect To{S.To, R.Y, S.Size, R.H};
		// D'abord la fin de la plaque, puis son début qui s'efface par-dessus : ensemble, l'opacité demandée
		const float Over = Alpha * (1.f - S.End);
		if (S.End > 0.f) { C.Image(File, To, {S.FromEnd, Top, S.Span, 0.2375f}, FBSMenuColor{Lit, Lit, Lit, FMath::Min(Alpha * S.End / FMath::Max(1.f - Over, 0.0001f), 1.f)}); }
		if (S.End < 1.f) { C.Image(File, To, {S.FromStart, Top, S.Span, 0.2375f}, FBSMenuColor{Lit, Lit, Lit, Over}); }
	}
}

FString BSMenuDraw::PlaceArt(const TCHAR* Name) { return FString(TEXT("../../unreal/BestSlayer/Data/lieux/")) + Name; }

void BSMenuDraw::Place(IBSMenuCanvas& C, const TCHAR* Name, float FocusX, float Shade, float Alpha)
{
	C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, Alpha});
	C.ImageCover(PlaceArt(Name), {0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, {FocusX, 0.5f}, FBSMenuColor{Shade, Shade, Shade, Alpha});
}

TArray<FString> BSMenuDraw::MatterFiles()
{
	TArray<FString> Out;
	for (const TCHAR* Name : {TEXT("fer"), TEXT("cuivre"), TEXT("ardoise"), TEXT("bois"), TEXT("trousse"), TEXT("laiton"), TEXT("brut"), TEXT("acier"), TEXT("etendard"), TEXT("etendard_2")}) { Out.Add(BSMenuDrawDetail::BoardFile(Name)); }
	for (const TCHAR* Name : {TEXT("banc.jpg"), TEXT("etal.jpg"), TEXT("vulcain.png"), TEXT("vulcain_lueur.png"), TEXT("vulcain_encre.png")}) { Out.Add(PlaceArt(Name)); }
	return Out;
}

void BSMenuDraw::Banner(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Dye, float Life, bool bOther)
{
	const float K = FMath::Clamp(Life, 0.02f, 1.f);
	// Déroulé depuis la hampe : la pointe descend avec le bas du tissu
	C.Image(BSMenuDrawDetail::BoardFile(bOther ? TEXT("etendard_2") : TEXT("etendard")), {R.X, R.Y, R.W, R.H * K}, FBSMenuRect{0.f, 1.f - K, 1.f, K}, Dye);
	C.Gradient({R.X + R.W * 0.05f, R.Y, R.W * 0.9f, FMath::Min(46.f, R.H * K)}, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.f}}});
	const FBSMenuRect Rod{R.X - 12.f, R.Y - 9.f, R.W + 24.f, 13.f};
	C.Gradient(Rod, false, {{0.f, FBSMenuColor{0.30f, 0.32f, 0.34f, 1.f}}, {0.35f, FBSMenuColor{0.17f, 0.18f, 0.2f, 1.f}}, {1.f, FBSMenuColor{0.05f, 0.055f, 0.065f, 1.f}}});
	for (const float X : {Rod.X - 5.f, Rod.Right() - 4.f}) { C.Gradient({X, Rod.Y - 3.f, 9.f, 19.f}, false, {{0.f, FBSMenuColor{0.42f, 0.44f, 0.46f, 1.f}}, {1.f, FBSMenuColor{0.09f, 0.095f, 0.11f, 1.f}}}); }
}

void BSMenuDraw::PlaceShade(IBSMenuCanvas& C, const FBSMenuRect& R, float NameW, const FBSMenuColor& Tint, bool bNear)
{
	const FBSMenuColor None = BSMenuTint::InkGround.WithA(0.f);
	const FBSMenuColor Dark = BSMenuTint::InkGround.WithA(bNear ? 0.9f : 0.78f);
	C.Gradient({R.X - 40.f, R.Y, R.W + 80.f, R.H}, true, {{0.f, None}, {0.24f, Dark}, {0.76f, Dark}, {1.f, None}});
	const float Rule = bNear ? NameW : 34.f;
	C.Box({R.X + (R.W - Rule) * 0.5f, R.Bottom() - 2.f, Rule, 2.f}, Tint.WithA(bNear ? 1.f : 0.75f));
}

void BSMenuDraw::Groove(IBSMenuCanvas& C, float X, float Y, float W, float Alpha)
{
	C.Box({X, Y, W, 2.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.55f * Alpha});
	C.Box({X, Y + 2.f, W, 1.f}, FBSMenuColor{0.75f, 0.85f, 0.95f, 0.13f * Alpha});
}

void BSMenuDraw::PrimaryFace(IBSMenuCanvas& C, const FBSMenuRect& R, float Glow, float Press)
{
	const float Lit = 0.80f + 0.20f * Glow - 0.18f * Press;
	if (Glow > 0.01f) { C.Glow(R, 16.f, BSMenuTint::Copper.WithA(0.34f * Glow)); }
	Matter(C, R, EBSMatter::Copper, Lit);
	if (Glow > 0.01f) { C.Frame({R.X + 1.f, R.Y + 1.f, R.W - 2.f, R.H - 2.f}, 2.f, FBSMenuColor{1.f, 0.87f, 0.7f, 0.85f * Glow}); }
}

void BSMenuDraw::Panel(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Accent, float Alpha, EBSMatter Kind)
{
	Matter(C, R, Kind, Kind == EBSMatter::Iron ? 0.72f : 0.86f, Alpha);
	if (Accent.A > 0.f)
	{
		const float Inset = FMath::Min(4.f, R.H * 0.1f);
		C.Gradient({R.X + Inset, R.Y + 1.f, R.W - 2.f * Inset, 2.f}, true, {{0.f, Accent.WithA(0.f)}, {0.18f, Accent.WithA(0.85f * Accent.A)}, {0.62f, Accent.WithA(0.3f * Accent.A)}, {1.f, Accent.WithA(0.f)}});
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

namespace BSMenuDrawDetail
{
	/** Un mot, ou une touche ; bSpace : une espace avant lui. */
	struct FAtom
	{
		FString Text;
		bool bKey = false;
		bool bSpace = false;
	};

	/** Nom de touche tel qu'il est gravé : « Croix » ou « Left click » redeviennent « A » et « Clic gauche ». */
	FString Engraved(const FString& Spoken)
	{
		for (const TCHAR* Raw : {TEXT("Clic gauche"), TEXT("Clic droit"), TEXT("Clic molette"), TEXT("Espace"), TEXT("Maj"), TEXT("Entrée"), TEXT("Échap"), TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y"),
			TEXT("LB"), TEXT("RB"), TEXT("LT"), TEXT("RT"), TEXT("Vue"), TEXT("Start")})
		{
			if (Spoken == BSKeyGlyph::Spoken(FString(Raw))) { return FString(Raw); }
		}
		return Spoken;
	}

	TArray<FAtom> Atoms(const FString& Text)
	{
		TArray<FAtom> Out;
		FAtom Now;
		const auto Flush = [&Out, &Now](bool bSpaceNext)
		{
			if (!Now.Text.IsEmpty()) { Out.Add(Now); }
			Now = FAtom();
			Now.bSpace = bSpaceNext;
		};
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			const FString Ch = Text.Mid(I, 1);
			if (Ch == TEXT(" ") && !BSLangue::IsGlue(Text, I))
			{
				Flush(true);
				continue;
			}
			int32 Close = I + 1;
			while (Ch == TEXT("[") && Close < Text.Len() && Text.Mid(Close, 1) != TEXT("]")) { ++Close; }
			if (Ch != TEXT("[") || Close >= Text.Len())
			{
				Now.Text += Ch;
				continue;
			}
			const bool bSpace = Now.bSpace && Now.Text.IsEmpty();
			Flush(false);
			FAtom Key;
			Key.Text = Engraved(Text.Mid(I + 1, Close - I - 1));
			Key.bKey = true;
			Key.bSpace = bSpace;
			Out.Add(Key);
			I = Close;
		}
		Flush(false);
		return Out;
	}

	/** Pose les morceaux [From, To[ à partir de X et rend leur largeur ; Draw nul : mesure seule. */
	float LayAtoms(const IBSMenuCanvas& C, IBSMenuCanvas* Draw, const TArray<FAtom>& All, int32 From, int32 To, float X, float BaselineY, const FBSMenuTextStyle& Style)
	{
		const float Tall = BSMenuDraw::KeyHeight(C, FMath::Max(Style.Px * 1.32f, 26.f));
		const float Space = C.TextWidth(FString(TEXT("n n")), Style) - C.TextWidth(FString(TEXT("nn")), Style);
		const float Start = X;
		int32 I = From;
		while (I < To)
		{
			X += All[I].bSpace && I > From ? Space : 0.f;
			if (All[I].bKey)
			{
				if (Draw != nullptr) { BSKeyGlyph::Draw(*Draw, X, BaselineY - Style.Px * 0.33f, All[I].Text, Tall); }
				X += BSKeyGlyph::Width(C, All[I].Text, Tall);
				++I;
				continue;
			}
			// Mots qui se suivent : écrits d'un seul tenant
			FString Run = All[I].Text;
			int32 Next = I + 1;
			while (Next < To && !All[Next].bKey)
			{
				Run += (All[Next].bSpace ? FString(TEXT(" ")) : FString()) + All[Next].Text;
				++Next;
			}
			if (Draw != nullptr) { Draw->Text(X, BaselineY, Run, Style); }
			X += C.TextWidth(Run, Style);
			I = Next;
		}
		return X - Start;
	}
}

float BSMenuDraw::KeyedWidth(const IBSMenuCanvas& C, const FString& Text, const FBSMenuTextStyle& Style)
{
	const TArray<BSMenuDrawDetail::FAtom> All = BSMenuDrawDetail::Atoms(Text);
	return BSMenuDrawDetail::LayAtoms(C, nullptr, All, 0, All.Num(), 0.f, 0.f, Style.Aligned(EBSMenuAlign::Left));
}

float BSMenuDraw::Keyed(IBSMenuCanvas& C, float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float Leading, int32 MaxLines)
{
	using namespace BSMenuDrawDetail;
	if (!Text.Contains(TEXT("["))) { return C.Paragraph(X, BaselineY, MaxWidth, Text, Style, Leading, MaxLines); }
	const FBSMenuTextStyle Left = Style.Aligned(EBSMenuAlign::Left);
	const TArray<FAtom> All = Atoms(Text);
	// Les touches sont plus hautes que les lettres : l'interligne leur laisse la place
	const float Step = FMath::Max(Leading * (1.f + (BSComfort::Get().TextScale - 1.f) * 0.8f), KeyHeight(C, FMath::Max(Style.Px * 1.32f, 26.f)) + 5.f);
	float Y = BaselineY;
	int32 Line = 0;
	for (int32 From = 0; From < All.Num() && Line < MaxLines; ++Line)
	{
		int32 To = From;
		for (int32 Next = From + 1; Next <= All.Num(); ++Next)
		{
			if (Next < All.Num() && !All[Next].bSpace) { continue; } // un mot et sa ponctuation ne se séparent pas
			if (To > From && LayAtoms(C, nullptr, All, From, Next, 0.f, 0.f, Left) > MaxWidth) { break; }
			To = Next;
		}
		const float Used = LayAtoms(C, nullptr, All, From, To, 0.f, 0.f, Left);
		const float Share = Style.Align == EBSMenuAlign::Center ? 0.5f : (Style.Align == EBSMenuAlign::Right ? 1.f : 0.f);
		(void)LayAtoms(C, &C, All, From, To, X - Used * Share, Y, Left);
		Y += Step;
		From = To;
	}
	return Y;
}

FString BSMenuDraw::WithKeys(const FString& Input, const FString& Attack, const FString& Jump)
{
	FString Out;
	FString Word;
	const auto Flush = [&]()
	{
		const bool bHit = Word == TEXT("clic") || Word == TEXT("Clic") || Word == TEXT("click") || Word == TEXT("Click");
		const bool bLeap = Word == TEXT("saut") || Word == TEXT("Saut") || Word == TEXT("jump") || Word == TEXT("Jump");
		const FString& Key = bHit ? Attack : Jump;
		Out += (bHit || bLeap) && !Key.IsEmpty() ? FString(TEXT("[")) + Key + FString(TEXT("]")) : Word;
		Word = FString();
	};
	for (int32 I = 0; I < Input.Len(); ++I)
	{
		const FString Ch = Input.Mid(I, 1);
		if (Ch == TEXT(" ") || Ch == TEXT(",") || Ch == TEXT("(") || Ch == TEXT(")") || Ch == TEXT("+") || Ch == TEXT("."))
		{
			Flush();
			Out += Ch;
		}
		else { Word += Ch; }
	}
	Flush();
	return Out;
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

FBSMenuRect BSMenuDraw::ChoiceTrack(const FBSMenuRect& Row)
{
	const float Left = SliderTrack(Row).X;
	return FBSMenuRect{Left, Row.Y, Row.Right() - (Row.W < 700.f ? 8.f : 24.f) - Left, Row.H};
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

void BSMenuDraw::ConfirmWindow(IBSMenuCanvas& C, const FBSMenuConfirm& Confirm, const FBSMenuTexts&, const FBSMenuEnv& Env, EBSMatter Kind)
{
	const float K = Env.bReduceMotion ? 1.f : Ease(Confirm.Time, 0.f, 0.16f);
	C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, 0.62f * K});
	const FBSMenuLayer Layer(C, K, 0.f, 12.f * (1.f - K));
	const FBSMenuRect B = ConfirmBox(C.Width());
	Panel(C, B, BSMenuTint::Copper, 0.98f, Kind);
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
