#include "UI/Menus/BSMenuHearth.h"

#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuHearthDetail
{
	using namespace BSMenuTint;

	constexpr float Edge = 72.f;
	constexpr float SheetW = 440.f;
	constexpr float ColGap = 14.f;
	constexpr int32 Rows = 12;
	constexpr float Pitch = 48.f;
	constexpr float BrickH = 42.f;
	constexpr float Hearthstone = 852.f;
	constexpr float FootH = 84.f;
	/** Conduit du Banc d'épreuve : ses paliers en bas, les pièces des boss au-dessus. */
	constexpr int32 BenchColumn = 6;
	constexpr int32 TrophyRow = 8;

	/** Trait en pixels, points donnés en fractions de Size autour de Center. */
	void Line(IBSMenuCanvas& C, const FBSMenuPoint& Center, float Size, const TArray<FBSMenuPoint>& Shape, float T, const FBSMenuColor& Tint)
	{
		TArray<FBSMenuPoint> Out;
		for (const FBSMenuPoint& P : Shape) { Out.Add(FBSMenuPoint{Center.X + P.X * Size, Center.Y + P.Y * Size}); }
		C.Stroke(Out, T, Tint);
	}

	FString Count(int32 N, const TCHAR* One, const TCHAR* Many) { return FString::FromInt(N) + FString(N > 1 ? Many : One); }

	/** Losange plein : une braise. */
	void Ember(IBSMenuCanvas& C, const FBSMenuPoint& At, float R, const FBSMenuColor& Tint, bool bLit)
	{
		const TArray<FBSMenuPoint> Shape = {{At.X, At.Y - R * 1.25f}, {At.X + R, At.Y}, {At.X, At.Y + R * 1.25f}, {At.X - R, At.Y}};
		if (bLit)
		{
			C.Glow({At.X - R * 0.5f, At.Y - R * 0.5f, R, R}, R * 1.8f, Tint.WithA(0.32f));
			C.Poly(Shape, Tint);
			C.Poly({{At.X, At.Y - R * 0.6f}, {At.X + R * 0.45f, At.Y}, {At.X, At.Y + R * 0.6f}, {At.X - R * 0.45f, At.Y}}, FBSMenuColor{1.f, 0.95f, 0.82f, 0.75f * Tint.A});
			return;
		}
		TArray<FBSMenuPoint> Closed = Shape;
		Closed.Add(FBSMenuPoint{At.X, At.Y - R * 1.25f});
		C.Stroke(Closed, 1.5f, Dim.WithA(0.6f * Tint.A));
	}
}

FString FBSMenuHearth::DarkBy(const FString& Map) const
{
	for (const FBSMenuDarkArena& D : DarkArenas)
	{
		if (D.Map == Map) { return D.Work; }
	}
	return FString();
}

FString BSMenuHearth::KindName(const FString& Kind)
{
	if (Kind == FString(TEXT("carte"))) { return TEXT("Carte"); }
	if (Kind == FString(TEXT("mutateur"))) { return TEXT("Mutateur"); }
	if (Kind == FString(TEXT("arene"))) { return TEXT("Arène"); }
	if (Kind == FString(TEXT("lueur"))) { return TEXT("Lueur"); }
	if (Kind == FString(TEXT("voile"))) { return TEXT("Voile de la Porte"); }
	if (Kind == FString(TEXT("titre"))) { return TEXT("Titre"); }
	return TEXT("Page");
}

FString BSMenuHearth::KindUse(const FString& Kind)
{
	if (Kind == FString(TEXT("carte"))) { return TEXT("Elle sort maintenant dans tes choix de cartes."); }
	if (Kind == FString(TEXT("mutateur"))) { return TEXT("Il peut maintenant tomber sur une partie."); }
	if (Kind == FString(TEXT("arene"))) { return TEXT("Elle t'attend à la Porte."); }
	if (Kind == FString(TEXT("lueur"))) { return TEXT("Elle suit ton arme en partie. Elle ne change rien à tes coups."); }
	if (Kind == FString(TEXT("voile"))) { return TEXT("Il teinte la Porte de l'Arène."); }
	if (Kind == FString(TEXT("titre"))) { return TEXT("Il se porte au tableau des Records."); }
	return FString();
}

void BSMenuHearth::PaintSign(IBSMenuCanvas& C, const FString& Kind, const FBSMenuPoint& Center, float Size, const FBSMenuColor& Tint)
{
	using BSMenuHearthDetail::Line;
	const float T = FMath::Max(Size * 0.09f, 1.5f);
	if (Kind == FString(TEXT("carte")))
	{
		Line(C, Center, Size, {{-0.3f, -0.42f}, {0.3f, -0.42f}, {0.3f, 0.42f}, {-0.3f, 0.42f}, {-0.3f, -0.42f}}, T, Tint);
		Line(C, Center, Size, {{0.f, -0.18f}, {0.14f, 0.f}, {0.f, 0.18f}, {-0.14f, 0.f}, {0.f, -0.18f}}, T, Tint);
	}
	else if (Kind == FString(TEXT("mutateur")))
	{
		// Deux pointes qui se croisent : la règle change de sens
		Line(C, Center, Size, {{-0.42f, -0.16f}, {0.34f, -0.16f}, {0.16f, -0.36f}}, T, Tint);
		Line(C, Center, Size, {{0.42f, 0.16f}, {-0.34f, 0.16f}, {-0.16f, 0.36f}}, T, Tint);
	}
	else if (Kind == FString(TEXT("arene")))
	{
		Line(C, Center, Size, {{-0.4f, 0.4f}, {-0.4f, -0.08f}, {-0.24f, -0.34f}, {0.f, -0.42f}, {0.24f, -0.34f}, {0.4f, -0.08f}, {0.4f, 0.4f}}, T, Tint);
		Line(C, Center, Size, {{0.f, -0.14f}, {0.f, 0.4f}}, T, Tint);
	}
	else if (Kind == FString(TEXT("lueur")))
	{
		Line(C, Center, Size, {{0.02f, -0.44f}, {0.26f, -0.04f}, {0.24f, 0.24f}, {0.f, 0.42f}, {-0.24f, 0.24f}, {-0.24f, 0.f}, {-0.1f, -0.1f}, {0.02f, -0.44f}}, T, Tint);
	}
	else if (Kind == FString(TEXT("voile")))
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const float X = -0.26f + 0.26f * static_cast<float>(I);
			Line(C, Center, Size, {{X - 0.06f, -0.42f}, {X + 0.07f, -0.14f}, {X - 0.07f, 0.14f}, {X + 0.06f, 0.42f}}, T, Tint);
		}
	}
	else if (Kind == FString(TEXT("titre")))
	{
		Line(C, Center, Size, {{-0.44f, -0.2f}, {0.44f, -0.2f}, {0.3f, 0.f}, {0.44f, 0.2f}, {-0.44f, 0.2f}, {-0.3f, 0.f}, {-0.44f, -0.2f}}, T, Tint);
	}
	else if (Kind == FString(TEXT("boss")))
	{
		Line(C, Center, Size, {{-0.4f, 0.3f}, {-0.4f, -0.28f}, {-0.16f, 0.f}, {0.f, -0.4f}, {0.16f, 0.f}, {0.4f, -0.28f}, {0.4f, 0.3f}, {-0.4f, 0.3f}}, T, Tint);
	}
	else
	{
		for (int32 I = 0; I < 4; ++I)
		{
			const float Y = -0.33f + 0.22f * static_cast<float>(I);
			Line(C, Center, Size, {{-0.36f, Y}, {I == 3 ? 0.08f : 0.36f, Y}}, T, Tint);
		}
	}
}

void BSMenuHearth::PaintFlame(IBSMenuCanvas& C, const FBSMenuPoint& Base, float Height, const FBSMenuColor& Tint, float Time)
{
	// Trois langues emboîtées ; plus on monte, plus la flamme penche, chacune à son rythme
	const auto Tongue = [&](float K, float Late, const FBSMenuColor& Col)
	{
		constexpr int32 Steps = 7;
		const float H = Height * K * (1.f + 0.07f * FMath::Sin(Time * 6.7f + Late));
		const float Sway = (FMath::Sin(Time * 4.3f + Late) * 0.11f + FMath::Sin(Time * 9.1f + 2.f * Late) * 0.04f + 0.05f) * H;
		TArray<FBSMenuPoint> Shape;
		const auto Side = [&](int32 I, float Sign)
		{
			const float U = static_cast<float>(I) / static_cast<float>(Steps);
			const float Half = 0.31f * H * FMath::Pow(1.f - U, 0.8f) * FMath::Min(0.62f + 1.9f * U, 1.f);
			Shape.Add(FBSMenuPoint{Base.X + Sway * U * U + Sign * Half, Base.Y - H * U});
		};
		for (int32 I = 0; I <= Steps; ++I) { Side(I, -1.f); }
		for (int32 I = Steps - 1; I >= 0; --I) { Side(I, 1.f); }
		C.Poly(Shape, Col);
	};
	C.Glow({Base.X - Height * 0.14f, Base.Y - Height * 0.6f, Height * 0.28f, Height * 0.5f}, Height * 0.75f, Tint.WithA(0.3f * Tint.A));
	Tongue(1.f, 0.f, Tint.WithA(0.8f * Tint.A));
	Tongue(0.64f, 1.3f, FBSMenuColor{0.45f + 0.55f * Tint.R, 0.45f + 0.5f * Tint.G, 0.42f + 0.45f * Tint.B, 0.9f * Tint.A});
	Tongue(0.33f, 2.1f, FBSMenuColor{1.f, 0.96f, 0.86f, 0.95f * Tint.A});
}

float BSMenuHearth::PaintEmbers(IBSMenuCanvas& C, float X, float CenterY, int32 Have, int32 Cost, const FBSMenuColor& Tint)
{
	constexpr float Step = 21.f;
	for (int32 I = 0; I < Cost; ++I)
	{
		BSMenuHearthDetail::Ember(C, {X + 7.f + Step * static_cast<float>(I), CenterY}, 7.f, Tint, I < Have);
	}
	return Step * static_cast<float>(Cost);
}

void BSMenuHearth::PaintGain(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuHearthGain& Gain, float K, float Time)
{
	using namespace BSMenuTint;
	if (!Gain.bKnown || K <= 0.f) { return; }
	const FBSMenuColor Main = Gain.Embers.Num() > 0 ? Gain.Embers[0].Color : Steel;
	BSMenuDraw::Panel(C, R, Main, 0.82f);
	C.Gradient({R.X + 3.f, R.Y, R.W * 0.5f, R.H}, true, {{0.f, Main.WithA(0.13f)}, {1.f, Main.WithA(0.f)}});
	// La flamme prend, puis dit pourquoi
	const float FlameX = R.X + 56.f;
	PaintFlame(C, {FlameX, R.Y + 104.f}, 20.f + 58.f * K, Main, Time);
	const float X = R.X + 112.f;
	const float W = R.Right() - 22.f - X;
	const FBSMenuTextStyle Small = BSMenuDraw::Body(19.f, Soft);
	FString Why;
	for (const FBSMenuHearthEmber& E : Gain.Embers) { if (!E.Why.IsEmpty()) { Why = Why.IsEmpty() ? E.Why : Why + FString(TEXT(", ")) + E.Why; } }
	const FString Title = Gain.Embers.Num() == 0 ? FString(TEXT("Foyer")) : BSMenuHearthDetail::Count(Gain.Embers.Num(), TEXT(" braise"), TEXT(" braises"));
	if (Gain.Embers.Num() == 0) { Why = FString(TEXT("Trop court pour une braise. Passe la première vague.")); }
	const FBSMenuTextStyle Head = BSMenuDraw::Strong(20.f, Ink);
	C.Text(X, R.Y + 34.f, Title, Head);
	const float Used = C.TextWidth(Title, Head) + 14.f;
	C.TextFit(X + Used, R.Y + 34.f, W - Used, Why, Small, 18.f);
	if (Gain.Lit.Num() > 0)
	{
		FString Names;
		for (const FBSMenuHearthPiece& P : Gain.Lit) { Names = Names.IsEmpty() ? P.Name : Names + FString(TEXT(", ")) + P.Name; }
		const FBSMenuColor Tint = Gain.LitColors.Num() > 0 ? Gain.LitColors[0] : Gold;
		PaintSign(C, Gain.Lit[0].Kind, {X + 13.f, R.Y + 71.f}, 28.f, Tint);
		C.TextFit(X + 38.f, R.Y + 81.f, W - 38.f, Names, BSMenuDraw::Title(31.f, GoldLight), 21.f);
	}
	else if (!Gain.Next.Name.IsEmpty())
	{
		C.TextFit(X, R.Y + 78.f, W, Gain.Embers.Num() > 0 ? Gain.Embers[0].Work + FString(TEXT(" chauffe")) : FString(TEXT("Rien n'a pris")), BSMenuDraw::Title(29.f), 21.f);
	}
	if (Gain.Next.Name.IsEmpty())
	{
		C.TextFit(X, R.Y + 122.f, W, FString(TEXT("Tout est rallumé.")), Small);
		return;
	}
	const float Pips = PaintEmbers(C, X, R.Y + 115.f, Gain.NextHave, Gain.NextCost, Gain.NextColor);
	C.TextFit(X + Pips + 10.f, R.Y + 122.f, W - Pips - 10.f, FString(TEXT("Bientôt : ")) + Gain.Next.Name, Small, 18.f);
}

// ---------------------------------------------------------------------------------------------- Écran du Foyer

FBSMenuHearthScreen::FBSMenuHearthScreen(const FBSMenuCatalog& InCatalog, const FBSMenuHearth& InState)
	: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), State(InState)
{
}

FBSMenuRect FBSMenuHearthScreen::SheetRect() const
{
	using namespace BSMenuHearthDetail;
	return {Width - Edge - SheetW, 258.f, SheetW, Hearthstone + FootH - 258.f};
}

FBSMenuRect FBSMenuHearthScreen::ColumnRect(int32 Column) const
{
	using namespace BSMenuHearthDetail;
	const float Room = Width - Edge * 2.f - SheetW - 36.f;
	const float W = (Room - ColGap * 6.f) / 7.f;
	return {Edge + (W + ColGap) * static_cast<float>(Column), Hearthstone - Pitch * static_cast<float>(Rows), W, Pitch * static_cast<float>(Rows)};
}

FBSMenuRect FBSMenuHearthScreen::BrickRect(int32 Column, int32 Row) const
{
	using namespace BSMenuHearthDetail;
	const FBSMenuRect Col = ColumnRect(Column);
	return {Col.X, Hearthstone - Pitch * static_cast<float>(Row + 1), Col.W, BrickH};
}

FBSMenuHearthScreen::FSpot FBSMenuHearthScreen::SpotOf(const FString& Id) const
{
	FSpot Out;
	if (Id.StartsWith(TEXT("work:")) || Id.StartsWith(TEXT("brick:")))
	{
		const bool bFoot = Id.StartsWith(TEXT("work:"));
		const FString Rest = Id.Mid(bFoot ? 5 : 6, 8);
		Out.Column = static_cast<int32>((*Rest)[0] - '0');
		if (!bFoot)
		{
			Out.Row = 0;
			for (int32 I = 2; I < Rest.Len(); ++I) { Out.Row = Out.Row * 10 + static_cast<int32>((*Rest)[I] - '0'); }
		}
	}
	return Out;
}

const FBSMenuHearthPiece* FBSMenuHearthScreen::PieceAt(const FSpot& Spot) const
{
	using namespace BSMenuHearthDetail;
	if (Spot.Row < 0) { return nullptr; }
	if (Spot.Column == BenchColumn) { return State.Bench.IsValidIndex(Spot.Row) ? &State.Bench[Spot.Row] : nullptr; }
	return State.Works.IsValidIndex(Spot.Column) && State.Works[Spot.Column].Pieces.IsValidIndex(Spot.Row) ? &State.Works[Spot.Column].Pieces[Spot.Row] : nullptr;
}

void FBSMenuHearthScreen::Rebuild()
{
	using namespace BSMenuHearthDetail;
	TArray<FBSMenuItem> All;
	const auto Add = [&All](const FString& Id, const FBSMenuRect& R)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = R;
		All.Add(It);
	};
	FString Hot = TEXT("work:0");
	for (int32 Col = 0; Col <= BenchColumn; ++Col)
	{
		const int32 Bricks = Col < BenchColumn ? (State.Works.IsValidIndex(Col) ? FMath::Min(State.Works[Col].Pieces.Num(), Rows) : 0) : FMath::Min(State.Bench.Num(), TrophyRow);
		const FString Head = FString(TEXT("brick:")) + FString::FromInt(Col) + FString(TEXT(":"));
		for (int32 Row = 0; Row < Bricks; ++Row) { Add(Head + FString::FromInt(Row), BrickRect(Col, Row)); }
		if (Col == BenchColumn)
		{
			for (int32 I = 0; I < FMath::Min(State.Trophies.Num(), Rows - TrophyRow); ++I) { Add(Head + FString::FromInt(TrophyRow + I), BrickRect(Col, TrophyRow + I)); }
		}
		const FBSMenuRect R = ColumnRect(Col);
		Add(FString(TEXT("work:")) + FString::FromInt(Col), {R.X, Hearthstone + 4.f, R.W, FootH});
		if (State.Works.IsValidIndex(Col) && State.Works[Col].bStoked) { Hot = FString(TEXT("work:")) + FString::FromInt(Col); }
	}
	FBSMenuItem Close;
	Close.Id = TEXT("close");
	Close.Label = T(TEXT("meta.close"));
	Close.Kind = EBSMenuItemKind::Button;
	Close.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
	Close.Rect = {Width - Edge - 220.f, 966.f, 220.f, 56.f};
	All.Add(Close);
	Page.Set(All, Hot);
}

void FBSMenuHearthScreen::OnAccept(const FBSMenuItem& Item)
{
	using namespace BSMenuHearthDetail;
	if (Item.Id == FString(TEXT("close"))) { OnBack(); return; }
	const FSpot Spot = SpotOf(Item.Id);
	if (Spot.Row < 0 && State.Works.IsValidIndex(Spot.Column) && State.Works[Spot.Column].Cost > 0)
	{
		Sound(EBSMenuSound::Mode);
		Emit(TEXT("stoke"), State.Works[Spot.Column].Genre);
		return;
	}
	const FBSMenuHearthPiece* P = PieceAt(Spot);
	if (P != nullptr && P->bOwned && (P->Kind == FString(TEXT("lueur")) || P->Kind == FString(TEXT("voile"))))
	{
		Sound(EBSMenuSound::HeroLock);
		Emit(TEXT("wear"), P->Kind + FString(TEXT(":")) + P->Target);
		return;
	}
	Sound(P == nullptr || P->bOwned ? EBSMenuSound::Focus : EBSMenuSound::Refuse);
}

void FBSMenuHearthScreen::PaintBrick(IBSMenuCanvas& C, const FBSMenuItem& It, const FSpot& Spot) const
{
	using namespace BSMenuHearthDetail;
	const FBSMenuRect& R = It.Rect;
	const bool bBench = Spot.Column == BenchColumn;
	const bool bTrophy = bBench && Spot.Row >= TrophyRow;
	const FBSMenuHearthPiece* P = bTrophy ? nullptr : PieceAt(Spot);
	const bool bOwned = bTrophy ? State.Trophies[Spot.Row - TrophyRow].bOwned : (P != nullptr && P->bOwned);
	const FBSMenuColor Tint = bTrophy ? Gold : (bBench ? SteelLight : State.Works[Spot.Column].Color);
	const FString Kind = bTrophy ? FString(TEXT("boss")) : P->Kind;
	const TArray<FBSMenuHearthPiece>& Row = bBench ? State.Bench : State.Works[Spot.Column].Pieces;
	int32 Next = 0;
	while (Next < Row.Num() && Row[Next].bOwned) { ++Next; }
	const bool bNext = !bTrophy && Next == Spot.Row;
	const FBSMenuPoint Mid{R.X + R.W * 0.5f, R.Y + R.H * 0.5f};
	C.Box(R, FBSMenuColor{0.022f, 0.024f, 0.03f, bOwned ? 0.92f : 0.62f});
	if (bOwned)
	{
		// La brique sous la flamme rougeoie ; les plus anciennes, tout en bas, ont refroidi
		const float Heat = bTrophy ? 0.5f : FMath::Clamp(1.f - 0.17f * static_cast<float>(Next - 1 - Spot.Row), 0.12f, 1.f);
		C.Gradient(R, false, {{0.f, Tint.WithA(0.05f + 0.33f * Heat)}, {1.f, Tint.WithA(0.08f + 0.12f * Heat)}});
		C.Box({R.X, R.Y, R.W, 2.f}, Tint.WithA(0.18f + 0.75f * Heat));
	}
	C.Frame(R, 1.f, (bNext ? Tint : Steel).WithA(bNext ? 0.55f : (bOwned ? 0.2f : 0.1f)));
	const bool bEmbers = bNext && !bBench && State.Works[Spot.Column].Cost > 0;
	const bool bNarrow = R.W < 130.f; // écran 4:3 : le compte et la flamme prennent toute la brique
	const float SignX = bEmbers ? R.X + 24.f : Mid.X;
	const FBSMenuColor Mark = bOwned ? FBSMenuColor{0.5f + 0.5f * Tint.R, 0.5f + 0.5f * Tint.G, 0.5f + 0.5f * Tint.B, 1.f} : (bNext ? Soft : Dim.WithA(0.34f));
	if (bBench && !bTrophy)
	{
		C.Text(SignX - 18.f, R.Y + 28.f, FString::FromInt(P->Stamps), BSMenuDraw::Number(20.f, Mark).Aligned(EBSMenuAlign::Center));
		BSMenuHearth::PaintSign(C, Kind, {SignX + 14.f, Mid.Y}, 22.f, Mark);
	}
	else if (!bEmbers || !bNarrow)
	{
		BSMenuHearth::PaintSign(C, Kind, {SignX, Mid.Y}, 23.f, Mark);
	}
	if (bEmbers)
	{
		const FBSMenuHearthWork& W = State.Works[Spot.Column];
		// Sept braises ne tiennent pas dans un conduit étroit : au-delà de la place, un compte
		if (static_cast<float>(W.Cost) * 21.f < R.W - 84.f) { BSMenuHearth::PaintEmbers(C, R.X + 46.f, Mid.Y, W.Have, W.Cost, Tint); }
		else { C.Text(R.X + (bNarrow ? 12.f : 46.f), R.Y + 28.f, FString::FromInt(W.Have) + FString(TEXT(" / ")) + FString::FromInt(W.Cost), BSMenuDraw::Number(19.f, Soft)); }
	}
	if (P != nullptr && P->bWorn) { C.Circle({R.Right() - 14.f, Mid.Y}, 4.f, 0.f, Tint); }
	if (It.Glow > 0.01f)
	{
		C.Box(R, Steel.WithA(0.10f * It.Glow + 0.14f * It.Press));
		C.Frame(R.Grow(2.f), 2.f, SteelLight.WithA(0.95f * It.Glow));
	}
}

void FBSMenuHearthScreen::PaintSheet(IBSMenuCanvas& C) const
{
	using namespace BSMenuHearthDetail;
	const FSpot Spot = SpotOf(Page.FocusId());
	const FBSMenuRect R = SheetRect();
	const FBSMenuHearthWork* W = State.Works.IsValidIndex(Spot.Column) ? &State.Works[Spot.Column] : nullptr;
	const FBSMenuColor Tint = W != nullptr ? W->Color : (Spot.Row >= TrophyRow ? Gold : SteelLight);
	BSMenuDraw::Panel(C, R, Spot.Column >= 0 ? Tint : Steel, 0.86f);
	const float X = R.X + 34.f;
	const float In = R.W - 64.f;
	float Y = R.Y + 52.f;
	const FBSMenuTextStyle Text = BSMenuDraw::Body(21.f);
	FString Action;
	const auto Head = [&](const FString& Over, const FString& Name)
	{
		C.Text(X, Y, Over, BSMenuDraw::Strong(19.f, Tint));
		Y += 46.f;
		const FBSMenuTextStyle Big = BSMenuDraw::Title(38.f);
		Y = C.Paragraph(X, Y, In, Name, Big, 42.f, 2) + 2.f;
	};
	const auto Say = [&](const FString& Line, const FBSMenuColor& Col)
	{
		if (!Line.IsEmpty()) { Y = C.Paragraph(X, Y, In, Line, Text.Tint(Col), 30.f, 12) + 14.f; }
	};
	if (Spot.Column < 0)
	{
		Y += 6.f;
		Say(TEXT("Ce qui met fin à ta partie chauffe un ouvrage. Trois braises au plus par partie, zéro si tu abandonnes."), Soft);
	}
	else if (Spot.Row < 0 && W != nullptr)
	{
		Head(W->Label, W->Name);
		Say(W->How, Soft);
		if (W->Cost > 0)
		{
			C.Text(X, Y + 14.f, FString(TEXT("Prochain palier")), BSMenuDraw::Body(19.f, Dim));
			Y += 46.f;
			const FBSMenuHearthPiece* Up = nullptr;
			for (const FBSMenuHearthPiece& P : W->Pieces) { if (!P.bOwned && Up == nullptr) { Up = &P; } }
			if (Up != nullptr) { C.TextFit(X, Y, In, Up->Name, BSMenuDraw::Title(28.f), 20.f); }
			BSMenuHearth::PaintEmbers(C, X, Y + 28.f, W->Have, W->Cost, W->Color);
			Y += 78.f;
			Say(W->bChosen ? TEXT("Attisé : les braises de boss et de record viennent ici, et celles des morts qui se répètent.")
				: (W->bStoked ? TEXT("C'est le plus froid : les braises de boss et de record y vont d'elles-mêmes.") : TEXT("Attise-le et les braises de boss et de record viendront ici, au lieu d'aller au plus froid.")), Dim);
			Action = W->bChosen ? TEXT("Laisser faire") : TEXT("Attiser");
		}
		else { Say(TEXT("Il ne lui manque plus rien. Il se débrouille."), Dim); }
	}
	else if (Spot.Row < 0)
	{
		Head(FString(TEXT("À la Porte")), FString(TEXT("Le Banc d'épreuve")));
		Say(State.bWon ? TEXT("À la Porte, choisis ce qui te rendra la partie plus dure. Gagne quand même, et la forge te frappe un poinçon ou deux par épreuve.") : TEXT("Il s'ouvre avec ta première victoire."), Soft);
		if (State.bWon) { Say(State.Stamps > 0 ? FString(TEXT("Le plus de poinçons en une partie : ")) + FString::FromInt(State.Stamps) + FString(TEXT(" sur 12.")) : FString(TEXT("Aucun poinçon pour l'instant.")), Dim); }
	}
	else if (Spot.Column == BenchColumn && Spot.Row >= TrophyRow)
	{
		const FBSMenuTrophy& Won = State.Trophies[Spot.Row - TrophyRow];
		Head(Won.bOwned ? Won.Name : FString(TEXT("Socle vide")), Won.bOwned ? Won.Object : Won.Name);
		Say(Won.bOwned ? Won.Text : FString(TEXT("Fais-le tomber et sa pièce viendra se poser au Parvis.")), Soft);
	}
	else if (const FBSMenuHearthPiece* P = PieceAt(Spot))
	{
		int32 Before = 0;
		const TArray<FBSMenuHearthPiece>& Row = W != nullptr ? W->Pieces : State.Bench;
		for (int32 I = 0; I < Spot.Row; ++I) { Before += Row[I].bOwned ? 0 : 1; }
		const bool bNamed = P->bOwned || Before == 0;
		Head(BSMenuHearth::KindName(P->Kind), bNamed ? P->Name : FString(TEXT("Encore froid")));
		if (P->bOwned)
		{
			Say(P->Text.IsEmpty() ? Catalog.HearthNote(P->Kind, P->Target) : P->Text, Soft);
			Say(BSMenuHearth::KindUse(P->Kind), Dim);
			if (P->Kind == FString(TEXT("lueur")) || P->Kind == FString(TEXT("voile"))) { Action = P->bWorn ? TEXT("Retirer") : TEXT("Porter"); }
		}
		else if (P->Stamps > 0) { Say(FString(TEXT("Gagne une partie avec ")) + Count(P->Stamps, TEXT(" poinçon"), TEXT(" poinçons")) + FString(TEXT(" en jeu, ou plus.")), Soft); }
		else if (bNamed && W != nullptr)
		{
			if (P->Kind != FString(TEXT("page"))) { Say(Catalog.HearthNote(P->Kind, P->Target), Soft); }
			Say(FString(TEXT("Il manque ")) + Count(W->Cost - W->Have, TEXT(" braise."), TEXT(" braises.")), Dim);
		}
		else { Say(Before > 1 ? FString::FromInt(Before) + FString(TEXT(" paliers à rallumer avant lui.")) : FString(TEXT("Un palier à rallumer avant lui.")), Dim); }
	}
	if (!Action.IsEmpty())
	{
		const FString Name = Env.bPad ? TEXT("A") : TEXT("Entrée");
		BSMenuDraw::Key(C, X, R.Bottom() - 32.f, Name);
		C.Text(X + BSMenuDraw::KeyWidth(C, Name) + 12.f, R.Bottom() - 32.f, Action, BSMenuDraw::Strong(20.f));
	}
}

void FBSMenuHearthScreen::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHearthDetail;
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.22f);
	const float Wd = C.Width();
	C.Box({0.f, 0.f, Wd, IBSMenuCanvas::Height}, InkGround.WithA(0.72f * K));
	C.Gradient({0.f, 520.f, Wd, 560.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.85f * K)}});
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	C.Text(Edge - 2.f, 122.f, FString(TEXT("Le Foyer")), BSMenuDraw::Title(66.f));
	int32 Lit = 0;
	int32 Total = 0;
	for (const FBSMenuHearthWork& W : State.Works) { Lit += W.Lit; Total += W.Pieces.Num(); }
	C.Text(Wd - Edge, 122.f, FString::FromInt(Lit) + FString(TEXT(" / ")) + FString::FromInt(Total), BSMenuDraw::Number(40.f).Aligned(EBSMenuAlign::Right));
	C.Text(Wd - Edge, 150.f, FString(TEXT("paliers rallumés")), BSMenuDraw::Body(19.f, Dim).Aligned(EBSMenuAlign::Right));
	if (!State.Line.IsEmpty())
	{
		// La Veilleuse parle : sa flamme, de la couleur de la dernière partie, ouvre la phrase
		BSMenuHearth::PaintFlame(C, {Edge + 12.f, 190.f}, 36.f, State.Flame, MotionTime());
		C.Paragraph(Edge + 40.f, 182.f, Wd - Edge * 2.f - 300.f, State.Line, BSMenuDraw::Body(23.f), 30.f, 2);
	}
	// Écran étroit : tous les conduits prennent leur nom court, jamais un mélange
	bool bShort = false;
	for (const FBSMenuHearthWork& W : State.Works) { bShort = bShort || C.TextWidth(W.Name, BSMenuDraw::Title(24.f)) >= ColumnRect(0).W - 8.f; }
	for (const FBSMenuItem& It : Page.Items)
	{
		const FSpot Spot = SpotOf(It.Id);
		if (Spot.Column < 0) { continue; }
		if (Spot.Row >= 0) { PaintBrick(C, It, Spot); continue; }
		const FBSMenuRect& R = It.Rect;
		const FBSMenuHearthWork* W = State.Works.IsValidIndex(Spot.Column) ? &State.Works[Spot.Column] : nullptr;
		const FBSMenuColor Tint = W != nullptr ? W->Color : SteelLight;
		C.Box(R, FBSMenuColor{0.022f, 0.024f, 0.03f, 0.9f});
		if (W != nullptr && W->bStoked) { C.Gradient(R, false, {{0.f, Tint.WithA(0.34f)}, {1.f, Tint.WithA(0.04f)}}); }
		C.Box({R.X, R.Y, R.W, 3.f}, Tint.WithA(W == nullptr || W->Lit > 0 || W->Have > 0 ? 0.95f : 0.3f));
		const FString Full = W != nullptr ? W->Name : FString(TEXT("Le Banc d'épreuve"));
		const FBSMenuTextStyle Name = BSMenuDraw::Title(24.f, It.Glow > 0.5f ? Ink : Soft).Aligned(EBSMenuAlign::Center);
		C.Text(R.X + R.W * 0.5f, R.Y + 38.f, !bShort ? Full : (W != nullptr ? W->Label : FString(TEXT("Banc"))), Name);
		const FString Under = W == nullptr ? (State.bWon ? Count(State.Stamps, TEXT(" poinçon"), TEXT(" poinçons")) : FString(TEXT("fermé")))
			: FString::FromInt(W->Lit) + FString(TEXT(" / ")) + FString::FromInt(W->Pieces.Num());
		C.Text(R.X + R.W * 0.5f, R.Y + 67.f, Under, BSMenuDraw::Number(19.f, Dim).Aligned(EBSMenuAlign::Center));
		if (It.Glow > 0.01f) { C.Frame(R.Grow(2.f), 2.f, SteelLight.WithA(0.95f * It.Glow)); }
	}
	// Les flammes par-dessus les briques : chacune se tient sur la dernière ouverte
	for (int32 Col = 0; Col < State.Works.Num() && Col < BenchColumn; ++Col)
	{
		const FBSMenuHearthWork& W = State.Works[Col];
		if (W.Lit <= 0 && W.Have <= 0) { continue; }
		int32 Next = 0;
		while (Next < W.Pieces.Num() && W.Pieces[Next].bOwned) { ++Next; }
		const FBSMenuRect R = BrickRect(Col, FMath::Min(Next, Rows - 1));
		const bool bDone = Next >= W.Pieces.Num();
		const float Phase = Env.bReduceMotion ? 0.f : Time + 1.7f * static_cast<float>(Col);
		BSMenuHearth::PaintFlame(C, {R.Right() - 20.f, bDone ? R.Y : R.Bottom() - 2.f}, bDone ? 46.f : 34.f, W.Color, Phase);
	}
	PaintSheet(C);
	DrawItems(C);
}
