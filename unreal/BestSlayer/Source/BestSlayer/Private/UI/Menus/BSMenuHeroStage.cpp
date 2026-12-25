#include "UI/Menus/BSMenuHeroStage.h"
#include "Core/BSLangue.h"

#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuHeroStageDetail
{
	/** Emblème peint de la pièce : emblem_<héros>.png pour l'attaque, puis _skill, _passive, _ultimate. */
	FString Emblem(const FString& Hero, const FString& Piece)
	{
		return FString(TEXT("cards/emblem_")) + Hero + FString(TEXT("_")) + Piece + FString(TEXT(".png"));
	}
}

void BSMenuHeroStage::BuildTiles(TArray<FBSMenuItem>& Out, const FBSMenuCatalog& Catalog, const FString& Chosen, float Width)
{
	const float H = IsNarrow(Width) ? 148.f : 104.f;
	float Y = 540.f - (H + 10.f) * 0.5f * static_cast<float>(Catalog.Heroes.Num());
	for (const FBSMenuHero& Hero : Catalog.Heroes)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("hero:")) + Hero.Id;
		It.Label = Hero.Name;
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = {72.f, Y, ListRight(Width) - 72.f, H};
		It.Note = Hero.bLocked ? Hero.LockText : Hero.Role;
		It.bOn = Hero.Id == Chosen;
		Out.Add(It);
		Y += H + 10.f;
	}
}

void BSMenuHeroStage::PaintArt(IBSMenuCanvas& C, const FBSMenuHeroStage& Stage)
{
	using namespace BSMenuTint;
	const float W = C.Width();
	const float SlideK = BSMenuDraw::Ease(Stage.Slide, 0.f, 1.f);
	auto Backdrop = [&](const FBSMenuHero& H, float Alpha)
	{
		const FBSMenuLayer Layer(C, Alpha);
		// Le fond de studio du tableau s'étend à tout l'écran : aucun bord d'image visible
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, H.Ground);
		// Lumière du héros derrière lui, très basse : elle dit sa couleur sans repeindre l'écran
		const FBSMenuPoint Size = C.ImageSize(H.Art);
		if (Size.X <= 0.f || H.ArtUv.H <= 0.f)
		{
			return;
		}
		const float Aspect = (H.ArtUv.W * Size.X) / (H.ArtUv.H * Size.Y);
		// Entre la liste et la fiche, bords fondus compris : le portrait rapetisse plutôt que de passer sous un texte
		constexpr float FeatherShare = 0.09f;
		const float SheetLeft = SheetRect(W).X;
		const float Room = SheetLeft + 24.f - ListRight(W);
		const float FullW = IBSMenuCanvas::Height * Aspect;
		const float Fit = FMath::Min(Room / (FullW * (1.f - 2.f * FeatherShare)), IsNarrow(W) ? 0.86f : 1.f); // étroit : la tête reste sous le titre
		const float Scale = Fit + (1.f - Fit) * SlideK;
		const float ArtH = IBSMenuCanvas::Height * Scale;
		const float ArtW = ArtH * Aspect;
		const float Center = ListRight(W) + Room * 0.5f;
		// Près du bord en 16:9 ; écran très large : au milieu de la place libre, sinon un grand vide le sépare de la colonne
		const float Middle = (W - 72.f - SetupWidth(W)) * 0.5f;
		const float Near = FMath::Min(FullW * 0.5f + 24.f, Middle);
		const float SetupCenter = Near + (Middle - Near) * FMath::Clamp((W - 1920.f) / 400.f, 0.f, 1.f);
		const float X = Center + (SetupCenter - Center) * SlideK - ArtW * 0.5f + 24.f * (1.f - Alpha) - 40.f * SlideK * FMath::Clamp((1800.f - W) / 200.f, 0.f, 1.f);
		// Posé sur le même sol : c'est le haut qui descend
		const FBSMenuRect R{X, IBSMenuCanvas::Height - ArtH, ArtW, ArtH};
		C.Image(H.Art, R, H.ArtUv, FBSMenuColor{});
		for (const FBSMenuRect& Part : H.HideUv)
		{
			const float Kx = R.W / H.ArtUv.W;
			const float Ky = R.H / H.ArtUv.H;
			const FBSMenuRect Hide{R.X + (Part.X - H.ArtUv.X) * Kx, R.Y + (Part.Y - H.ArtUv.Y) * Ky, Part.W * Kx, Part.H * Ky};
			const float Ramp = FMath::Min(22.f * R.H / 965.f / Hide.W, 0.4f);
			C.Gradient(Hide, true, {{0.f, H.Ground.WithA(0.f)}, {Ramp, H.Ground}, {1.f - Ramp, H.Ground}, {1.f, H.Ground.WithA(0.f)}});
		}
		const float Feather = ArtW * FeatherShare;
		if (Scale < 1.f) { C.Gradient({R.X - 1.f, R.Y - 1.f, ArtW + 2.f, ArtH * 0.05f}, false, {{0.f, H.Ground}, {1.f, H.Ground.WithA(0.f)}}); }
		C.Gradient({R.X - 1.f, R.Y, Feather, ArtH}, true, {{0.f, H.Ground}, {1.f, H.Ground.WithA(0.f)}});
		C.Gradient({R.Right() - Feather + 1.f, R.Y, Feather, ArtH}, true, {{0.f, H.Ground.WithA(0.f)}, {1.f, H.Ground}});
	};
	if (Stage.Last != nullptr && Stage.HeroT < 1.f)
	{
		Backdrop(*Stage.Last, 1.f);
	}
	Backdrop(*Stage.Hero, BSMenuDraw::Ease(Stage.HeroT, 0.f, 1.f));
	// Vignette : les bords portent le texte, le héros reste en pleine lumière
	C.Gradient({0.f, 0.f, W * 0.34f, IBSMenuCanvas::Height}, true, {{0.f, InkGround.WithA(0.72f * (1.f - 0.5f * SlideK))}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({W * 0.52f, 0.f, W * 0.48f, IBSMenuCanvas::Height}, true, {{0.f, InkGround.WithA(0.f)}, {0.5f, InkGround.WithA(0.72f)}, {1.f, InkGround.WithA(0.86f)}});
	C.Gradient({0.f, 800.f, W, 280.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.78f)}});
	// Réglages : le nom du héros se pose sur ses bottes, il lui faut un sol sombre
	// (sur toute la largeur : arrêté en chemin, il laisserait une couture sous la colonne de droite)
	C.Gradient({0.f, 800.f, W, 120.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.6f * SlideK)}});
	C.Box({0.f, 920.f, W, 160.f}, InkGround.WithA(0.6f * SlideK));
}

void BSMenuHeroStage::PaintTile(IBSMenuCanvas& C, const FBSMenuItem& It, const FBSMenuHero& H)
{
	using namespace BSMenuTint;
	const FBSMenuRect& R = It.Rect;
	const float On = It.bOn ? 1.f : 0.f;
	const float G = FMath::Max(It.Glow, On);
	C.Box(R, InkGround.WithA(0.42f + 0.2f * G));
	C.Gradient(R, true, {{0.f, H.Color.WithA(0.16f * G)}, {1.f, H.Color.WithA(0.f)}});
	C.Frame(R, 1.f, Steel.WithA(0.12f + 0.3f * G));
	C.Box({R.X, R.Y, 3.f, R.H}, H.Color.WithA(0.3f + 0.65f * G));
	if (IsNarrow(C.Width()))
	{
		// Vignette : le visage plein cadre, le nom posé en bas, sur trois lignes au plus
		C.Image(H.Art, {R.X + 3.f, R.Y + 1.f, R.W - 4.f, R.H - 2.f}, H.FaceUv, FBSMenuColor{1.f, 1.f, 1.f, H.bLocked ? 0.4f : 0.62f + 0.38f * G});
		C.Gradient({R.X + 3.f, R.Y + R.H * 0.4f, R.W - 4.f, R.H * 0.6f - 1.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.95f)}});
		const FBSMenuTextStyle Name = BSMenuDraw::Strong(20.f, Ink.WithA(0.75f + 0.25f * G));
		const int32 Rows = FMath::Min(C.Wrap(H.Name, Name, R.W - 24.f).Num(), 3);
		C.Paragraph(R.X + 14.f, R.Bottom() - 14.f - 23.f * static_cast<float>(Rows - 1), R.W - 24.f, H.Name, Name, 23.f, 3);
		if (It.bOn) { C.Frame(R, 2.f, SteelLight.WithA(0.9f)); }
		return;
	}
	C.Image(H.Art, {R.X + 3.f, R.Y + 1.f, R.H - 2.f, R.H - 2.f}, H.FaceUv, FBSMenuColor{1.f, 1.f, 1.f, H.bLocked ? 0.35f : 0.62f + 0.38f * G});
	C.TextFit(R.X + R.H + 20.f, R.Y + 50.f, R.W - R.H - 32.f, H.Name, BSMenuDraw::Title(35.f, Ink.WithA(0.72f + 0.28f * G)), 24.f);
	C.TextFit(R.X + R.H + 20.f, R.Y + 78.f, R.W - R.H - 32.f, It.Note, BSMenuDraw::Body(18.f, H.bLocked ? Steel : Dim));
}

void BSMenuHeroStage::PaintSheet(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuHero& H, float Swap, bool bCombos, const FBSMenuTexts& Texts)
{
	using namespace BSMenuTint;
	const float X = R.X + 32.f;
	const float W = R.W - 64.f;
	const FBSMenuLayer Layer(C, 0.25f + 0.75f * Swap, 14.f * (1.f - Swap));
	C.TextFit(X, 128.f, W, H.Name, BSMenuDraw::Title(88.f), 48.f);
	C.TextFit(X, 178.f, W, H.Style, BSMenuDraw::Body(21.f, Soft));
	BSMenuDraw::Pips(C, X, 214.f, H.Difficulty, 3, H.Color);
	C.Text(X + 72.f, 214.f, H.DifficultyText, BSMenuDraw::Strong(20.f, Soft));
	// Trois jauges : la part du meilleur héros du roster
	const float CellW = (W - 40.f) / 3.f;
	for (int32 I = 0; I < H.Stats.Num(); ++I)
	{
		const float SX = X + (CellW + 20.f) * static_cast<float>(I);
		C.Text(SX, 258.f, H.Stats[I].Label, BSMenuDraw::Body(18.f, Dim));
		C.Text(SX + CellW, 258.f, H.Stats[I].Value, BSMenuDraw::Number(20.f).Aligned(EBSMenuAlign::Right));
		BSMenuDraw::Bar(C, {SX, 270.f, CellW, 6.f}, H.Stats[I].Ratio * Swap, H.Color.WithA(0.9f));
	}
	float Y = 322.f;
	if (bCombos)
	{
		BSMenuDraw::Section(C, X, Y, W, Texts.Get(TEXT("pause.combos")));
		Y += 44.f;
		for (const FBSMenuCombo& Combo : H.Combos)
		{
			if (Y > 890.f)
			{
				break;
			}
			C.TextFit(X, Y, W, Combo.Name, BSMenuDraw::Title(28.f), 22.f);
			C.TextFit(X, Y + 27.f, W, Combo.Input, BSMenuDraw::Strong(19.f, Steel));
			Y = C.Paragraph(X, Y + 53.f, W, Combo.Effect, BSMenuDraw::Body(19.f, Soft), 25.f, 2) + 18.f;
		}
		return;
	}
	BSMenuDraw::Section(C, X, Y, W, BS_TR("Kit"));
	Y += 18.f;
	for (const FBSMenuKitPiece& Piece : H.Kit)
	{
		C.Box({X, Y, 64.f, 64.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.4f});
		C.Image(BSMenuHeroStageDetail::Emblem(H.Id, Piece.Piece), {X + 2.f, Y + 2.f, 60.f, 60.f}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
		C.Frame({X, Y, 64.f, 64.f}, 1.f, H.Color.WithA(0.45f));
		const float TX = X + 84.f;
		C.TextFit(TX, Y + 25.f, W - 84.f - 118.f, Piece.Name, BSMenuDraw::Title(29.f), 22.f);
		C.Text(X + W, Y + 24.f, Piece.Label, BSMenuDraw::Body(18.f, Dim).Aligned(EBSMenuAlign::Right));
		const float End = C.Paragraph(TX, Y + 52.f, W - 84.f, Piece.Text, BSMenuDraw::Body(19.f, Soft), 25.f, 4);
		Y = FMath::Max(End + 6.f, Y + 92.f);
	}
}

void BSMenuHeroStage::PaintName(IBSMenuCanvas& C, const FBSMenuHero& H)
{
	const float W = C.Width();
	C.TextFit(72.f, 958.f, W - 72.f - SetupWidth(W) - 112.f, H.Name, BSMenuDraw::Title(76.f), 40.f);
	C.Text(74.f, 996.f, H.Style, BSMenuDraw::Body(21.f));
}
