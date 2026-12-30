#include "UI/Menus/BSMenuHearth.h"
#include "Core/BSLangue.h"

#include "UI/Menus/BSMenuCatalog.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuHearthDetail
{
	using namespace BSMenuTint;

	constexpr float Edge = 72.f;
	constexpr float SheetW = 440.f;
	constexpr float ColGap = 14.f;
	constexpr int32 Rows = 12;
	constexpr float Pitch = 44.f;
	constexpr float BrickH = 38.f;
	/** La brique suivante porte son nom : elle est plus haute que les autres. */
	constexpr float NextH = 86.f;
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

	FString Stamps(int32 N) { return BS_COUNT(N, "%d poinçon", "%d poinçons"); }

	/** Palier payé que la dernière partie n'a pas pu ouvrir : elle en ouvrait déjà d'autres. */
	const FString& PaidText() { return BS_TR("Payé. Il s'ouvre à la fin de ta prochaine partie."); }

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

bool FBSMenuHearth::IsNew(const FString& Kind, const FString& Target) const
{
	for (const FBSMenuHearthWork& W : Works)
	{
		for (const FBSMenuHearthPiece& P : W.Pieces) { if (P.bNew && P.Kind == Kind && P.Target == Target) { return true; } }
	}
	return false;
}

FString BSMenuHearth::KindName(const FString& Kind)
{
	if (Kind == FString(TEXT("carte"))) { return BS_TR("Carte"); }
	if (Kind == FString(TEXT("mutateur"))) { return BS_TR("Mutateur"); }
	if (Kind == FString(TEXT("arene"))) { return BS_TR("Arène"); }
	if (Kind == FString(TEXT("lueur"))) { return BS_TR("Lueur"); }
	if (Kind == FString(TEXT("voile"))) { return BS_TR("Voile de la Porte"); }
	if (Kind == FString(TEXT("titre"))) { return BS_TR("Titre"); }
	return BS_TR("Page");
}

FString BSMenuHearth::KindUse(const FString& Kind)
{
	if (Kind == FString(TEXT("carte"))) { return BS_TR("Elle sort maintenant dans tes choix de cartes."); }
	if (Kind == FString(TEXT("mutateur"))) { return BS_TR("Il peut maintenant tomber sur une partie."); }
	if (Kind == FString(TEXT("arene"))) { return BS_TR("Elle t'attend à la Porte."); }
	if (Kind == FString(TEXT("lueur"))) { return BS_TR("Elle suit ton arme en partie. Elle ne change rien à tes coups."); }
	if (Kind == FString(TEXT("voile"))) { return BS_TR("Il teinte la Porte de l'Arène."); }
	if (Kind == FString(TEXT("titre"))) { return BS_TR("Il se porte au tableau des Records."); }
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

void BSMenuHearth::PaintKindled(IBSMenuCanvas& C, const FBSMenuRect& R, const FString& Kind, const FBSMenuColor& Tint, float T, float Time)
{
	constexpr float DropS = 0.26f;
	if (T <= 0.f) { return; }
	const float K = FMath::Clamp(T / DropS, 0.f, 1.f);
	const float After = FMath::Max(T - DropS, 0.f);
	const float Hot = T < DropS ? 1.f : FMath::Exp(-1.5f * After);
	const FBSMenuColor Pale{0.55f + 0.45f * Tint.R, 0.5f + 0.42f * Tint.G, 0.42f + 0.4f * Tint.B, 1.f};
	const FBSMenuPoint Mid{R.X + R.W * 0.5f, R.Y + R.H * 0.5f};
	{
		const FBSMenuLayer Layer(C, K, 0.f, -58.f * (1.f - K) * (1.f - K));
		C.Glow(R, 16.f + 44.f * Hot, Tint.WithA(0.22f + 0.5f * Hot));
		BSMenuDraw::Stone(C, R, 5, FBSMenuColor{1.f, 1.f, 1.f, 1.f}, Tint.WithA(0.5f + 0.5f * Hot));
		C.Gradient(R, false, {{0.f, Tint.WithA(0.16f + 0.4f * Hot)}, {1.f, Tint.WithA(0.05f + 0.25f * Hot)}});
		PaintSign(C, Kind, Mid, R.H * 0.62f, Pale);
	}
	if (T < DropS) { return; }
	// Le choc fait sauter des braises ; elles retombent et s'éteignent
	const float Spark = FMath::Clamp(1.f - After / 0.9f, 0.f, 1.f);
	for (int32 I = 0; I < 9 && Spark > 0.f; ++I)
	{
		const float Side = -1.f + 0.25f * static_cast<float>(I);
		const float Lift = 90.f + 34.f * static_cast<float>((I * 5) % 4);
		const FBSMenuPoint At{Mid.X + Side * (R.W * 0.4f + 120.f * After), R.Bottom() - Lift * After + 150.f * After * After};
		BSMenuHearthDetail::Ember(C, At, 2.f + 2.6f * Spark, Tint.WithA(Spark), true);
	}
	PaintFlame(C, {Mid.X, R.Y + 1.f}, FMath::Min(After * 3.2f, 1.f) * R.H * (0.8f + 0.5f * Hot), Tint, Time);
}

int32 BSMenuHearth::Finest(const TArray<FBSMenuHearthPiece>& Lit)
{
	const TArray<FString> Order = {FString(TEXT("carte")), FString(TEXT("arene")), FString(TEXT("mutateur")), FString(TEXT("lueur")), FString(TEXT("voile")), FString(TEXT("titre"))};
	for (const FString& Kind : Order)
	{
		for (int32 I = 0; I < Lit.Num(); ++I) { if (Lit[I].Kind == Kind) { return I; } }
	}
	return Lit.Num() > 0 ? 0 : -1;
}

void BSMenuHearth::PaintBreak(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuBreak& B, float T, float Time)
{
	using namespace BSMenuTint;
	constexpr float DropS = 0.24f;
	if (T <= 0.f) { return; }
	const float K = FMath::Clamp(T / DropS, 0.f, 1.f);
	const float After = FMath::Max(T - DropS, 0.f);
	const float Hot = FMath::Exp(-1.35f * After);
	const FBSMenuColor White{1.f, 1.f, 1.f, 1.f};
	const FBSMenuColor Pale{0.55f + 0.45f * B.Tint.R, 0.5f + 0.42f * B.Tint.G, 0.42f + 0.4f * B.Tint.B, 1.f};
	// Elle tombe, tape, et tremble un instant
	const FBSMenuLayer Layer(C, K, 0.f, -90.f * (1.f - K * K) + (After > 0.f ? 7.f * FMath::Exp(-11.f * After) * FMath::Sin(After * 62.f) : 0.f));
	C.Glow({R.X + 26.f, R.Y + 26.f, R.W - 52.f, R.H - 40.f}, 40.f, FBSMenuColor{0.f, 0.f, 0.f, 0.7f});
	// L'image est derrière la face : elle sort du feu à mesure qu'il baisse
	const FBSMenuRect Pit{R.X + R.W * 0.045f, R.Y + R.H * 0.055f, R.W * 0.39f, R.H * 0.89f};
	C.Box(Pit.Grow(-8.f), FBSMenuColor{0.03f, 0.026f, 0.024f, 1.f});
	const bool bArt = !B.Art.IsEmpty() && C.ImageSize(B.Art).X > 0.f;
	if (bArt) { C.ImageCover(B.Art, Pit.Grow(-2.f), {0.5f, 0.5f}, White); }
	else
	{
		C.Gradient(Pit.Grow(-8.f), false, {{0.f, B.Tint.WithA(0.06f)}, {1.f, B.Tint.WithA(0.5f)}});
		PaintSign(C, B.Kind, {Pit.X + Pit.W * 0.5f, Pit.Y + Pit.H * 0.5f}, Pit.H * 0.46f, Pale);
	}
	C.Gradient(Pit.Grow(-8.f), false, {{0.f, B.Tint.WithA(0.55f * Hot)}, {0.55f, Pale.WithA(0.95f * Hot)}, {1.f, White.WithA(Hot)}});
	C.Image(FString(TEXT("../../unreal/BestSlayer/Data/forge/brique.png")), R, {0.f, 0.f, 1.f, 1.f}, White);
	// Les fissures : blanches au choc, puis la couleur de l'ouvrage, qui respire
	const float Breath = 0.62f + 0.1f * FMath::Sin(Time * 2.3f) + 0.05f * FMath::Sin(Time * 5.9f);
	C.Image(FString(TEXT("../../unreal/BestSlayer/Data/forge/brique_feu.png")), R, {0.f, 0.f, 1.f, 1.f}, B.Tint.WithA(FMath::Max(Breath, Hot)));
	if (Hot > 0.03f) { C.Image(FString(TEXT("../../unreal/BestSlayer/Data/forge/brique_feu.png")), R, {0.f, 0.f, 1.f, 1.f}, Pale.WithA(Hot)); }
	// Le cœur des fissures reste presque blanc : c'est lui qui les fait paraître brûlantes, et pas peintes
	C.Image(FString(TEXT("../../unreal/BestSlayer/Data/forge/brique_coeur.png")), R, {0.f, 0.f, 1.f, 1.f}, Pale.WithA(FMath::Min(Breath + 0.3f, 1.f)));
	if (T < DropS) { return; }
	// Les éclats de la face, puis la cendre qu'ils soulèvent
	const FBSMenuPoint Mid{Pit.X + Pit.W * 0.5f, Pit.Y + Pit.H * 0.5f};
	const float Fly = FMath::Clamp(1.f - After / 0.85f, 0.f, 1.f);
	for (int32 I = 0; I < 9 && Fly > 0.f; ++I)
	{
		const float Turn = static_cast<float>(I) * 0.698f + 0.4f;
		const float Far = 90.f + (250.f + 45.f * static_cast<float>((I * 4) % 5)) * After;
		const FBSMenuPoint P{Mid.X + FMath::Cos(Turn) * Far, Mid.Y + FMath::Sin(Turn) * Far * 0.8f + 520.f * After * After};
		const float S = 13.f + 5.f * static_cast<float>((I * 7) % 4);
		const float Spin = Turn + 5.f * After;
		const TArray<FBSMenuPoint> Shard = {{P.X + S * FMath::Cos(Spin), P.Y + S * FMath::Sin(Spin)}, {P.X + 0.7f * S * FMath::Cos(Spin + 1.9f), P.Y + 0.7f * S * FMath::Sin(Spin + 1.9f)}, {P.X + 0.9f * S * FMath::Cos(Spin + 3.7f), P.Y + 0.9f * S * FMath::Sin(Spin + 3.7f)}};
		C.Poly(Shard, FBSMenuColor{0.2f, 0.185f, 0.17f, Fly});
		C.Stroke({Shard[0], Shard[1]}, 2.f, Pale.WithA(Fly * Hot));
	}
	const float Dust = FMath::Clamp(1.f - After / 3.6f, 0.f, 1.f);
	for (int32 I = 0; I < 22 && Dust > 0.f; ++I)
	{
		const float Seed = FMath::Fmod(static_cast<float>(I) * 0.618f, 1.f);
		const float Late = FMath::Fmod(FMath::Abs(FMath::Sin(static_cast<float>(I) * 12.9898f)) * 437.58f, 1.f);
		const float Fall = (22.f + 34.f * Late) * After;
		const FBSMenuPoint P{R.X + 30.f + (R.W - 60.f) * Seed + 14.f * FMath::Sin(After * (1.1f + Late) + 6.f * Seed), R.Bottom() - 14.f + Fall};
		const bool bEmber = I % 5 == 0;
		C.Circle(P, bEmber ? 2.f : 1.4f + Late, 0.f, bEmber ? B.Tint.WithA(0.9f * Dust * Dust) : FBSMenuColor{0.62f, 0.6f, 0.57f, 0.55f * Dust});
	}
	// Frappé dans la pierre : l'ombre au-dessus de la lettre, la lumière dessous
	const FBSMenuLayer Words(C, BSMenuDraw::Ease(After, 0.18f, 0.3f));
	const float X = R.X + R.W * 0.49f;
	const float W = R.Right() - 58.f - X;
	const FBSMenuColor Shade{0.f, 0.f, 0.f, 0.75f};
	// Suie sous les mots : une fissure qui passe dessous ne les coupe plus
	C.Glow({X + 14.f, R.Y + 92.f, W - 40.f, R.H - 150.f}, 44.f, FBSMenuColor{0.03f, 0.026f, 0.022f, 0.82f});
	C.Text(X, R.Y + 98.f, KindName(B.Kind), BSMenuDraw::Strong(21.f, Pale));
	FBSMenuTextStyle Big = BSMenuDraw::Title(50.f, Ink);
	TArray<FString> Lines = C.Wrap(B.Name, Big, W);
	bool bWide = Lines.Num() > 2;
	for (const FString& L : Lines) { bWide |= C.TextWidth(L, Big) > W; }
	if (bWide)
	{
		Big = Big.At(38.f);
		Lines = C.Wrap(B.Name, Big, W);
	}
	Big.Shadow = 0.f;
	float Y = R.Y + 148.f;
	for (int32 I = 0; I < Lines.Num() && I < 3; ++I)
	{
		C.TextFit(X - 1.f, Y - 2.5f, W, Lines[I], Big.Tint(Shade), 24.f);
		C.TextFit(X, Y, W, Lines[I], Big, 24.f);
		Y += Big.Px * 0.94f;
	}
	// L'effet entier, toujours : un texte long se resserre au lieu d'être coupé
	const float Floor = R.Bottom() - (B.Others.IsEmpty() ? 26.f : 88.f);
	float Px = 21.f;
	while (Px > 18.f && Y + 4.f + static_cast<float>(C.Wrap(B.Use, BSMenuDraw::Body(Px, Soft), W).Num() - 1) * Px * 1.32f > Floor) { Px -= 1.f; }
	Y = C.Paragraph(X, Y + 4.f, W, B.Use, BSMenuDraw::Body(Px, Soft), Px * 1.32f, 6);
	if (!B.Others.IsEmpty()) { C.Paragraph(X, FMath::Max(Y + 12.f, R.Bottom() - 66.f), W, B.Others, BSMenuDraw::Body(19.f, BSMenuTint::Steel), 25.f, 2); }
}

void BSMenuHearth::PaintGain(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuHearthGain& Gain, float K, float Time)
{
	using namespace BSMenuTint;
	if (!Gain.bKnown || K <= 0.f) { return; }
	const bool bLit = Gain.Lit.Num() > 0;
	const FBSMenuColor Main = bLit && Gain.LitColors.Num() > 0 ? Gain.LitColors[0] : (Gain.Embers.Num() > 0 ? Gain.Embers[0].Color : Steel);
	BSMenuDraw::Panel(C, R, Main, 0.96f, EBSMatter::Slate); // l'ardoise du Foyer
	C.Gradient({R.X + 3.f, R.Y, R.W * 0.5f, R.H}, true, {{0.f, Main.WithA(0.13f)}, {1.f, Main.WithA(0.f)}});
	// À gauche la flamme prend ; un palier ouvert y laisse tomber sa brique (K : 0 à 1, sur une seconde environ)
	const bool bThin = R.W < 500.f;
	const float Low = bThin ? 26.f : 0.f;
	const float FlameX = R.X + (bThin ? 44.f : 60.f);
	if (bLit) { PaintKindled(C, {FlameX - 34.f, R.Y + 84.f, 68.f, 68.f}, Gain.Lit[0].Kind, Main, K >= 1.f ? 1.4f + Time * 0.2f : K * 1.4f, Time); }
	else { PaintFlame(C, {FlameX, R.Y + 122.f}, 20.f + 58.f * K, Gain.Embers.Num() > 0 ? Main : Dim, Time); }
	const float X = R.X + (bThin ? 88.f : 124.f);
	const float W = R.Right() - 22.f - X;
	const FBSMenuTextStyle Small = BSMenuDraw::Body(19.f, Soft);
	const FBSMenuTextStyle Head = BSMenuDraw::Strong(21.f, Ink);
	const FString Title = Gain.Total == 0 ? (bLit ? BS_TR("Une braise d'avant a pris") : BS_TR("Trop court pour une braise")) : BS_COUNT(Gain.Total, "%d braise", "%d braises");
	// Rien à compter dessous : le titre descend vers la phrase
	C.Text(X, R.Y + (Gain.Embers.Num() > 0 ? 34.f : 66.f), Title, Head);
	const float Used = C.TextWidth(Title, Head) + 14.f;
	const FString Why = Gain.bReplayed ? BS_TR("Graine déjà jouée : moitié moins.") : Gain.Why;
	if (Gain.Total > 0) { C.TextFit(bThin ? X : X + Used, R.Y + 34.f + Low, bThin ? W : W - Used, Why, Small, 18.f); }
	// Où elles sont allées : une couleur, un nom et un nombre par ouvrage
	const FBSMenuTextStyle Chip = BSMenuDraw::Strong(18.f, Soft);
	const auto Named = [](const FBSMenuHearthEmber& E) { return E.Work + FString(TEXT(" ")) + FString::FromInt(E.Count); };
	float Sum = 0.f;
	for (const FBSMenuHearthEmber& E : Gain.Embers) { Sum += C.TextWidth(Named(E), Chip) + 40.f; }
	float At = X;
	for (const FBSMenuHearthEmber& E : Gain.Embers)
	{
		const FString Text = Sum <= W + 18.f ? Named(E) : FString::FromInt(E.Count);
		BSMenuHearthDetail::Ember(C, {At + 7.f, R.Y + Low + 60.f}, 7.f, E.Color, true);
		C.Text(At + 22.f, R.Y + Low + 66.f, Text, Chip);
		At += C.TextWidth(Text, Chip) + 40.f;
	}
	const bool bPaid = Gain.NextHave >= Gain.NextCost;
	FString Big;
	FString Under;
	float Pips = 0.f;
	if (bLit)
	{
		// Autant de noms entiers que la place en laisse, le reste compté
		const FBSMenuTextStyle Probe = BSMenuDraw::Title(26.f);
		int32 Shown = 0;
		for (const FBSMenuHearthPiece& P : Gain.Lit)
		{
			const FString More = Big.IsEmpty() ? P.Name : Big + FString(TEXT(", ")) + P.Name;
			const int32 Rest = Gain.Lit.Num() - Shown - 1;
			if (Shown > 0 && C.TextWidth(Rest > 0 ? BS_SAY("%s et %d autres", More, 99) : More, Probe) > W) { break; }
			Big = More;
			++Shown;
		}
		const int32 Left = Gain.Lit.Num() - Shown;
		if (Left > 0) { Big = BSLangue::Fill(BSLangue::Plural(Left, BS_TR("%s et %d autre"), BS_TR("%s et %d autres")), {Big, FString::FromInt(Left)}); }
		Under = Gain.Next.Name.IsEmpty() ? BS_TR("Toute la forge est rallumée.") : BSLangue::Fill(bPaid ? BS_TR("À la prochaine partie : %s") : BS_TR("Bientôt : %s"), {Gain.Next.Name});
	}
	else if (Gain.WavesShort > 0)
	{
		Big = BS_TR("Rien n'a pris");
		Under = BS_COUNT(Gain.WavesShort, "La prochaine fois, tiens %d vague.", "La prochaine fois, tiens %d vagues.");
	}
	else if (Gain.Next.Name.IsEmpty())
	{
		Big = Gain.bNight ? BS_TR("Une nuit entière, veillée") : (Gain.Candles > 1 ? BS_SAY("%d bougies de plus", Gain.Candles) : (Gain.Candles > 0 ? BS_TR("Une bougie de plus") : BS_TR("La cire fond")));
		Under = Gain.Candles > 0 ? BS_TR("Elle porte le nom de cette partie, à la Couronne.") : BS_TR("Encore un peu, et la Couronne gagne une bougie.");
	}
	else
	{
		Big = BS_SAY("Bientôt : %s", Gain.Next.Name);
		Under = bPaid ? BSMenuHearthDetail::PaidText() : BSLangue::Fill(BSLangue::Plural(Gain.NextCost - Gain.NextHave, BS_TR("%s, encore %d braise"), BS_TR("%s, encore %d braises")), {Gain.NextWork, FString::FromInt(Gain.NextCost - Gain.NextHave)});
	}
	C.TextFit(X, R.Y + Low + 112.f, W, Big, BSMenuDraw::Title(bLit ? 31.f : 28.f, bLit || Gain.Candles > 0 ? GoldLight : Ink), 21.f);
	if (!Gain.Next.Name.IsEmpty() && Gain.WavesShort == 0 && !bPaid)
	{
		// Au-delà de huit braises, un compte tient mieux qu'une file
		if (Gain.NextCost <= 8) { Pips = PaintEmbers(C, X, R.Y + Low + 143.f, Gain.NextHave, Gain.NextCost, Gain.NextColor) + 10.f; }
		else
		{
			const FString Tally = FString::FromInt(Gain.NextHave) + FString(TEXT(" / ")) + FString::FromInt(Gain.NextCost);
			C.Text(X, R.Y + Low + 150.f, Tally, BSMenuDraw::Number(19.f, Gain.NextColor));
			Pips = C.TextWidth(Tally, BSMenuDraw::Number(19.f)) + 14.f;
		}
	}
	C.TextFit(X + Pips, R.Y + Low + 150.f, W - Pips, Under, Small, 18.f);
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
	const float Tall = Pitch * static_cast<float>(Rows) + NextH - BrickH;
	return {Edge + (W + ColGap) * static_cast<float>(Column), Hearthstone - Tall, W, Tall};
}

FBSMenuRect FBSMenuHearthScreen::BrickRect(int32 Column, int32 Row) const
{
	using namespace BSMenuHearthDetail;
	const FBSMenuRect Col = ColumnRect(Column);
	const int32 Next = NextRow(Column);
	const float Lift = Next >= 0 && Row >= Next ? NextH - BrickH : 0.f;
	return {Col.X, Hearthstone - Pitch * static_cast<float>(Row + 1) - Lift, Col.W, Row == Next ? NextH : BrickH};
}

int32 FBSMenuHearthScreen::NextRow(int32 Column) const
{
	const TArray<FBSMenuHearthPiece>* Row = Column == BSMenuHearthDetail::BenchColumn ? &State.Bench : (State.Works.IsValidIndex(Column) ? &State.Works[Column].Pieces : nullptr);
	for (int32 I = 0; Row != nullptr && I < Row->Num(); ++I) { if (!(*Row)[I].bOwned) { return I; } }
	return -1;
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
	for (int32 I = 0; State.bCrown && I < State.CandleTotal; ++I)
	{
		const float Step = (ColumnRect(BenchColumn).Right() - Edge) / static_cast<float>(FMath::Max(State.CandleTotal, 1));
		Add(FString(TEXT("candle:")) + FString::FromInt(I), {Edge + Step * static_cast<float>(I), 956.f, Step - 6.f, 84.f});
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
	const FBSMenuHearthPiece* P = PieceAt(Spot);
	// Le pied d'un ouvrage, ou n'importe laquelle de ses briques froides : on l'attise sans redescendre
	if (State.Works.IsValidIndex(Spot.Column) && State.Works[Spot.Column].Cost > 0 && !State.Works[Spot.Column].bWinsOnly && (P == nullptr || !P->bOwned))
	{
		Sound(EBSMenuSound::Mode);
		Emit(TEXT("stoke"), State.Works[Spot.Column].Genre);
		return;
	}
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
	const int32 Next = NextRow(Spot.Column) < 0 ? Row.Num() : NextRow(Spot.Column);
	const bool bNext = !bTrophy && Next == Spot.Row;
	const FBSMenuPoint Mid{R.X + R.W * 0.5f, R.Y + R.H * 0.5f};
	const int32 Cut = Spot.Column * 13 + Spot.Row;
	if (!bOwned && !bNext)
	{
		// Pas encore bâtie : le conduit éteint se peint d'un bloc (OnPaint), la brique ne se devine qu'au passage
		if (It.Glow > 0.01f || bTrophy) { BSMenuHearth::PaintSign(C, Kind, Mid, 22.f, bTrophy ? Dim.WithA(FMath::Max(0.5f, It.Glow)) : Soft.WithA(It.Glow)); }
		if (It.Glow > 0.01f) { C.Frame(R, 2.f, SteelLight.WithA(0.95f * It.Glow)); }
		return;
	}
	const float Fresh = bTrophy ? 0.f : FMath::Clamp(1.f - 0.3f * static_cast<float>(Next - 1 - Spot.Row), 0.f, 1.f);
	BSMenuDraw::Stone(C, R, Cut, bOwned ? FBSMenuColor{0.55f + 0.45f * Tint.R, 0.55f + 0.45f * Tint.G, 0.55f + 0.45f * Tint.B, 1.f} : FBSMenuColor{0.42f, 0.42f, 0.42f, 1.f}, Tint.WithA(bOwned ? 0.15f + 0.65f * Fresh : 0.f));
	if (bOwned)
	{
		// La brique sous la flamme rougeoie ; les plus anciennes, tout en bas, ont refroidi
		const float Heat = bTrophy ? 0.5f : FMath::Clamp(1.f - 0.17f * static_cast<float>(Next - 1 - Spot.Row), 0.12f, 1.f);
		C.Gradient(R, false, {{0.f, Tint.WithA(0.14f + 0.3f * Heat)}, {1.f, Tint.WithA(0.1f + 0.1f * Heat)}});
		C.Box({R.X, R.Y, R.W, 2.f}, Tint.WithA(0.18f + 0.75f * Heat));
	}
	if (bNext) { C.Frame(R, 1.f, Tint.WithA(0.55f)); }
	const FBSMenuColor Mark = bOwned ? FBSMenuColor{0.62f + 0.38f * Tint.R, 0.62f + 0.38f * Tint.G, 0.62f + 0.38f * Tint.B, 1.f} : Soft;
	if (bNext)
	{
		// Son nom, sur deux lignes au plus, puis ce qui manque
		C.Gradient(R, false, {{0.f, Tint.WithA(0.02f)}, {1.f, Tint.WithA(0.13f)}});
		const FBSMenuTextStyle Name = R.W < 130.f ? BSMenuDraw::Body(18.f, Ink) : BSMenuDraw::Strong(18.f, Ink);
		const TArray<FString> Lines = C.Wrap(P->Name, Name, R.W - (R.W < 130.f ? 2.f : 12.f));
		// Trop peu de place pour tout le nom : il se lit dans la fiche, la case garde un grand signe et le compte
		const bool bSign = Lines.Num() > 2 || (R.W < 130.f && BSComfort::Get().TextScale > 1.15f);
		for (int32 I = 0; !bSign && I < Lines.Num(); ++I)
		{
			C.TextFit(R.X + (R.W < 130.f ? 2.f : 10.f), R.Y + 23.f + 20.f * static_cast<float>(I), R.W - (R.W < 130.f ? 2.f : 12.f), Lines[I], Name, 18.f);
		}
		if (bSign)
		{
			BSMenuHearth::PaintSign(C, Kind, {Mid.X, R.Y + 27.f}, 32.f, Mark);
			const FString Count = bBench ? FString::FromInt(P->Stamps) : FString::FromInt(State.Works[Spot.Column].Have) + FString(TEXT(" / ")) + FString::FromInt(State.Works[Spot.Column].Cost);
			C.Text(Mid.X, R.Y + 74.f, Count, BSMenuDraw::Number(18.f, Soft).Aligned(EBSMenuAlign::Center));
			if (P->bWorn) { C.Circle({R.Right() - 14.f, Mid.Y}, 4.f, 0.f, Tint); }
			if (It.Glow > 0.01f) { C.Frame(R.Grow(2.f), 2.f, SteelLight.WithA(0.95f * It.Glow)); }
			return;
		}
		BSMenuHearth::PaintSign(C, Kind, {R.X + 21.f, R.Y + 67.f}, 21.f, Mark);
		const bool bPaid = !bBench && State.Works[Spot.Column].Have >= State.Works[Spot.Column].Cost;
		const FString Left = bBench ? BSMenuHearthDetail::Stamps(P->Stamps) : bPaid ? BS_TR("payé") : FString::FromInt(State.Works[Spot.Column].Have) + FString(TEXT(" / ")) + FString::FromInt(State.Works[Spot.Column].Cost);
		if (!bBench && !bPaid && static_cast<float>(State.Works[Spot.Column].Cost) * 21.f < R.W - 66.f) { BSMenuHearth::PaintEmbers(C, R.X + 40.f, R.Y + 67.f, State.Works[Spot.Column].Have, State.Works[Spot.Column].Cost, Tint); }
		else if (!bBench || R.W > 150.f) { C.Text(R.X + 40.f, R.Y + 74.f, Left, BSMenuDraw::Number(18.f, Soft)); }
		else { C.Text(R.X + 40.f, R.Y + 74.f, FString::FromInt(P->Stamps), BSMenuDraw::Number(18.f, Soft)); }
	}
	else
	{
		// Ce que la brique a donné, par son vrai nom, toujours : « Carte » ou « Page » ne disent rien au joueur
		const FBSMenuTextStyle Cutting = BSMenuDraw::Strong(18.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Center);
		const FString Won = bTrophy ? State.Trophies[Spot.Row - TrophyRow].Object : P->Name;
		const FString Before = bBench && !bTrophy ? FString::FromInt(P->Stamps) + FString(TEXT("  ·  ")) : FString();
		const float Room = R.W - 6.f;
		// Du plus dit au moins dit : le nom sur une ligne, sur deux (coupé aux espaces ou au trait d'union), sans l'agrandissement du joueur, sans les poinçons, puis son nom court
		TArray<FString> Said;
		const bool bWasExact = C.bExactText;
		const auto Fits = [&C, &Cutting, Room](const FString& One) { return C.TextWidth(One, Cutting) <= Room; };
		const auto Halved = [&C, &Cutting, &Fits, Room](const FString& Whole)
		{
			TArray<FString> Out = C.Wrap(Whole, Cutting, Room);
			for (int32 At = 1; Out.Num() == 1 && At < Whole.Len() - 1; ++At)
			{
				if ((*Whole)[At] != TEXT('-')) { continue; }
				Out.Reset();
				Out.Add(Whole.Mid(0, At + 1));
				Out.Add(Whole.Mid(At + 1, Whole.Len() - At - 1));
			}
			bool bOk = Out.Num() == 2;
			for (const FString& One : Out) { bOk = bOk && Fits(One); }
			return bOk ? Out : TArray<FString>();
		};
		TArray<FString> Ways = {Before + Won, Won};
		if (!bTrophy && !P->Short.IsEmpty()) { Ways.Add(P->Short); }
		for (int32 Way = 0; Said.Num() == 0 && Way < Ways.Num(); ++Way)
		{
			for (int32 Try = 0; Said.Num() == 0 && Try < 4; ++Try)
			{
				C.bExactText = bWasExact || Try >= 2;
				if (Try % 2 == 0 && Fits(Ways[Way])) { Said.Add(Ways[Way]); }
				else if (Try % 2 != 0 && (C.bExactText || BSComfort::Get().TextScale < 1.06f)) { Said = Halved(Ways[Way]); }
			}
		}
		if (Said.Num() == 0) { Said.Add(Ways.Last()); }
		// La braise s'éteint sous le mot : creux sombre fondu aux deux bouts, puis le nom en clair
		float Wide = 0.f;
		for (const FString& One : Said) { Wide = FMath::Max(Wide, C.TextWidth(One, Cutting)); }
		const float Bed = FMath::Min(Wide + 56.f, R.W);
		const float Rim = FMath::Clamp((Bed - Wide) * 0.5f / FMath::Max(Bed, 1.f), 0.03f, 0.3f);
		const FBSMenuColor Ash = InkGround.WithA(0.74f);
		C.Gradient({Mid.X - Bed * 0.5f, R.Y + 2.f, Bed, R.H - 3.f}, true, {{0.f, InkGround.WithA(Wide + 56.f > R.W ? 0.6f : 0.f)}, {Rim, Ash}, {1.f - Rim, Ash}, {1.f, InkGround.WithA(Wide + 56.f > R.W ? 0.6f : 0.f)}});
		for (int32 I = 0; I < Said.Num(); ++I) { C.TextFit(Mid.X, Mid.Y + (Said.Num() == 1 ? 6.f : -3.f + 17.f * static_cast<float>(I)), R.W - 4.f, Said[I], Cutting); }
		C.bExactText = bWasExact;
	}
	if (P != nullptr && P->bWorn) { C.Circle({R.Right() - 14.f, Mid.Y}, 4.f, 0.f, Tint); }
	if (It.Glow > 0.01f)
	{
		C.Box(R, Steel.WithA(0.10f * It.Glow + 0.14f * It.Press));
		C.Frame(R.Grow(2.f), 2.f, SteelLight.WithA(0.95f * It.Glow));
	}
}

void FBSMenuHearthScreen::PaintShaft(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Cut) const
{
	using namespace BSMenuHearthDetail;
	BSMenuDraw::Stone(C, R, 40 + Cut, FBSMenuColor{0.5f, 0.51f, 0.54f, 1.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.f});
	const FBSMenuColor Joint{0.f, 0.f, 0.f, 0.5f};
	int32 Course = 0;
	for (float Y = R.Bottom(); Y > R.Y + 1.f; Y -= Pitch * 0.5f, ++Course)
	{
		const float Tall = FMath::Min(Pitch * 0.5f, Y - R.Y);
		C.Box({R.X, Y - Tall, R.W, 2.f}, Joint);
		// Joints montants à la main : jamais au même endroit d'un rang à l'autre
		const float Shift = (Course % 2 == 0 ? 0.31f : 0.6f) + 0.07f * FMath::Sin(static_cast<float>(Course * 5 + Cut * 3));
		C.Box({R.X + R.W * Shift, Y - Tall, 2.f, Tall}, Joint);
		if (Course % 3 == 1) { C.Box({R.X + R.W * (Shift - 0.36f), Y - Tall, 2.f, Tall}, Joint); }
	}
	C.Gradient(R, false, {{0.f, InkGround.WithA(0.74f)}, {1.f, InkGround.WithA(0.08f)}});
	// La braise du bas monte dans le conduit
	const auto Ember = [](float Y)
	{
		const float Low = FMath::Clamp((Y - 480.f) / (Hearthstone - 480.f), 0.f, 1.f);
		return FBSMenuColor{1.f, 0.42f, 0.13f, 0.13f * Low * Low};
	};
	C.Gradient(R, false, {{0.f, Ember(R.Y)}, {0.5f, Ember(R.Y + R.H * 0.5f)}, {1.f, Ember(R.Bottom())}});
}

void FBSMenuHearthScreen::PaintSheet(IBSMenuCanvas& C) const
{
	using namespace BSMenuHearthDetail;
	const FSpot Spot = SpotOf(Page.FocusId());
	const FBSMenuRect R = SheetRect();
	const FBSMenuHearthWork* W = State.Works.IsValidIndex(Spot.Column) ? &State.Works[Spot.Column] : nullptr;
	const FBSMenuColor Tint = W != nullptr ? W->Color : (Spot.Row >= TrophyRow ? Gold : SteelLight);
	BSMenuDraw::Matter(C, R.Grow(8.f), EBSMatter::Slate, 0.78f);
	C.Gradient({R.X + 20.f, R.Y, R.W - 40.f, 2.f}, true, {{0.f, (Spot.Column >= 0 ? Tint : Steel).WithA(0.f)}, {0.5f, Spot.Column >= 0 ? Tint : Steel}, {1.f, (Spot.Column >= 0 ? Tint : Steel).WithA(0.f)}});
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
		if (Page.FocusId().StartsWith(TEXT("candle:")))
		{
			int32 At = 0;
			const FString Rest = Page.FocusId().Mid(7, 4);
			for (int32 I = 0; I < Rest.Len(); ++I) { At = At * 10 + static_cast<int32>((*Rest)[I] - '0'); }
			Y -= 6.f;
			if (State.Candles.IsValidIndex(At))
			{
				const FBSMenuCandle& Wax = State.Candles[At];
				Head(BS_SAY("Bougie %d", At + 1), Wax.Hero);
				Say(Wax.How, Soft);
			}
			else
			{
				Head(BS_SAY("Bougie %d", At + 1), BS_TR("Mèche froide"));
				Say(At == State.Candles.Num() ? BS_COUNT(State.CandleCost - State.CandleHave, "Encore %d braise. Elle gardera ton héros, ta vague et ce qui t'a eu.", "Encore %d braises. Elle gardera ton héros, ta vague et ce qui t'a eu.") : BS_TR("Les autres d'abord."), Soft);
			}
			Say(BS_TR("Vingt-quatre bougies, une par heure de nuit. Elles ne donnent rien. Elles éclairent."), Dim);
		}
		else { Say(BS_TR("Ce qui met fin à ta partie chauffe un ouvrage. Plus tu vas loin, plus il y a de braises. Quitter n'en laisse aucune."), Soft); }
	}
	else if (Spot.Row < 0 && W != nullptr)
	{
		Head(W->Label, W->Name);
		Say(W->How, Soft);
		if (W->Cost > 0)
		{
			C.Text(X, Y + 14.f, BS_TR("Prochain palier"), BSMenuDraw::Body(19.f, Dim));
			Y += 46.f;
			const FBSMenuHearthPiece* Up = nullptr;
			for (const FBSMenuHearthPiece& P : W->Pieces) { if (!P.bOwned && Up == nullptr) { Up = &P; } }
			if (Up != nullptr) { C.TextFit(X, Y, In, Up->Name, BSMenuDraw::Title(28.f), 20.f); }
			const bool bRow = W->Cost <= 12;
			if (W->Have >= W->Cost) { C.TextFit(X, Y + 34.f, In, PaidText(), BSMenuDraw::Body(19.f, W->Color), 18.f); }
			else if (bRow) { BSMenuHearth::PaintEmbers(C, X, Y + 28.f, W->Have, W->Cost, W->Color); }
			else { C.Text(X, Y + 36.f, FString::FromInt(W->Have) + FString(TEXT(" / ")) + FString::FromInt(W->Cost), BSMenuDraw::Number(22.f, W->Color)); }
			Y += 78.f;
			if (!W->bWinsOnly)
			{
				Say(W->bChosen ? BS_TR("Attisé : les braises du chemin, des boss et des records viennent ici.")
					: (W->bStoked ? BS_TR("Le plus près d'ouvrir : les braises du chemin, des boss et des records y vont d'elles-mêmes.") : BS_TR("Attise-le : les braises du chemin, des boss et des records viendront ici.")), Dim);
				Action = W->bChosen ? BS_TR("Laisser faire") : BS_TR("Attiser");
			}
		}
		else { Say(BS_TR("Il ne lui manque plus rien. Il se débrouille."), Dim); }
	}
	else if (Spot.Row < 0)
	{
		Head(BS_TR("À la Porte"), BS_TR("Le Banc d'épreuve"));
		Say(State.bWon ? BS_TR("À la Porte, choisis ce qui te rendra la partie plus dure. Gagne quand même, et la forge te frappe un poinçon ou deux par épreuve.") : BS_TR("Il s'ouvre avec ta première victoire."), Soft);
		if (State.bWon) { Say(State.Stamps > 0 ? BS_SAY("Le plus de poinçons en une partie : %d sur 12.", State.Stamps) : BS_TR("Aucun poinçon pour l'instant."), Dim); }
	}
	else if (Spot.Column == BenchColumn && Spot.Row >= TrophyRow)
	{
		const FBSMenuTrophy& Won = State.Trophies[Spot.Row - TrophyRow];
		Head(Won.bOwned ? Won.Name : BS_TR("Socle vide"), Won.bOwned ? Won.Object : Won.Name);
		Say(Won.bOwned ? Won.Text : BS_TR("Fais-le tomber et sa pièce viendra se poser au Parvis."), Soft);
	}
	else if (const FBSMenuHearthPiece* P = PieceAt(Spot))
	{
		int32 Before = 0;
		const TArray<FBSMenuHearthPiece>& Row = W != nullptr ? W->Pieces : State.Bench;
		for (int32 I = 0; I < Spot.Row; ++I) { Before += Row[I].bOwned ? 0 : 1; }
		const bool bNamed = P->bOwned || Before == 0;
		Head(BSMenuHearth::KindName(P->Kind), bNamed ? P->Name : BS_TR("Encore froid"));
		if (P->bOwned)
		{
			Say(P->Text.IsEmpty() ? Catalog.HearthNote(P->Kind, P->Target) : P->Text, Soft);
			Say(BSMenuHearth::KindUse(P->Kind), Dim);
			if (P->Kind == FString(TEXT("lueur")) || P->Kind == FString(TEXT("voile"))) { Action = P->bWorn ? BS_TR("Retirer") : BS_TR("Porter"); }
		}
		else if (P->Stamps > 0) { Say(BS_COUNT(P->Stamps, "Gagne une partie avec %d poinçon en jeu, ou plus.", "Gagne une partie avec %d poinçons en jeu, ou plus."), Soft); if (P->Stamps > State.ShortStamps) { Say(BS_TR("En partie complète seulement."), Dim); } }
		else if (bNamed && W != nullptr)
		{
			if (P->Kind != FString(TEXT("page"))) { Say(Catalog.HearthNote(P->Kind, P->Target), Soft); }
			Say(W->Have >= W->Cost ? PaidText() : BS_COUNT(W->Cost - W->Have, "Il manque %d braise.", "Il manque %d braises."), Dim);
			if (!W->bWinsOnly) { Action = W->bChosen ? BS_TR("Laisser faire") : BS_TR("Attiser l'ouvrage"); }
		}
		else { Say(Before > 1 ? BS_SAY("%d paliers à rallumer avant lui.", Before) : BS_TR("Un palier à rallumer avant lui."), Dim); }
	}
	if (!Action.IsEmpty())
	{
		const FString Name = Env.bPad ? TEXT("A") : TEXT("Entrée");
		BSMenuDraw::Key(C, X, R.Bottom() - 32.f, Name);
		C.Text(X + BSMenuDraw::KeyWidth(C, Name) + 12.f, R.Bottom() - 32.f, Action, BSMenuDraw::Strong(20.f));
	}
}

void FBSMenuHearthScreen::PaintFoot(IBSMenuCanvas& C) const
{
	using namespace BSMenuHearthDetail;
	if (!State.bCrown)
	{
		// Légende des signes, sur la largeur des conduits
		const TArray<FString> Kinds = {FString(TEXT("carte")), FString(TEXT("mutateur")), FString(TEXT("arene")), FString(TEXT("lueur")), FString(TEXT("voile")), FString(TEXT("titre")), FString(TEXT("page")), FString(TEXT("boss"))};
		const FBSMenuTextStyle Style = BSMenuDraw::Body(19.f, Soft);
		const auto Label = [](const FString& Kind) { return Kind == FString(TEXT("boss")) ? BS_TR("Pièce de boss") : (Kind == FString(TEXT("voile")) ? BS_TR("Voile") : BSMenuHearth::KindName(Kind)); };
		float Sum = 0.f;
		for (const FString& Kind : Kinds) { Sum += 34.f + C.TextWidth(Label(Kind), Style); }
		const float Gap = FMath::Clamp((ColumnRect(BenchColumn).Right() - Edge - Sum) / static_cast<float>(Kinds.Num() - 1), 8.f, 34.f);
		float X = Edge;
		for (const FString& Kind : Kinds)
		{
			BSMenuHearth::PaintSign(C, Kind, {X + 12.f, 988.f}, 23.f, SteelLight);
			C.Text(X + 32.f, 995.f, Label(Kind), Style);
			X += 34.f + C.TextWidth(Label(Kind), Style) + Gap;
		}
		return;
	}
	for (const FBSMenuItem& It : Page.Items)
	{
		if (!It.Id.StartsWith(TEXT("candle:"))) { continue; }
		int32 I = 0;
		const FString Rest = It.Id.Mid(7, 4);
		for (int32 D = 0; D < Rest.Len(); ++D) { I = I * 10 + static_cast<int32>((*Rest)[D] - '0'); }
		const FBSMenuRect& R = It.Rect;
		const bool bLit = State.Candles.IsValidIndex(I);
		const float Mid = R.X + R.W * 0.5f;
		// Les plus anciennes ont fondu
		const float Tall = bLit ? 40.f - 16.f * static_cast<float>(State.Candles.Num() - 1 - I) / static_cast<float>(FMath::Max(State.CandleTotal, 1)) : 42.f;
		C.Box({Mid - 6.f, R.Bottom() - 6.f - Tall, 12.f, Tall}, FBSMenuColor{0.86f, 0.8f, 0.66f, bLit ? 0.92f : 0.2f});
		C.Box({Mid - 11.f, R.Bottom() - 6.f, 22.f, 3.f}, Gold.WithA(bLit ? 0.9f : 0.3f));
		if (bLit) { BSMenuHearth::PaintFlame(C, {Mid, R.Bottom() - 6.f - Tall}, 24.f, State.Candles[I].bWon ? GoldLight : Gold, Env.bReduceMotion ? 0.f : Time + 1.3f * static_cast<float>(I)); }
		if (It.Glow > 0.01f) { C.Frame(R, 2.f, SteelLight.WithA(0.95f * It.Glow)); }
	}
	const FString Say = BSLangue::Fill(BSLangue::Plural(State.Candles.Num(), BS_TR("%d bougie sur %d"), BS_TR("%d bougies sur %d")), BSLangue::Words({State.Candles.Num(), State.CandleTotal})) + (State.Nights > 0 ? FString(TEXT("  ·  ")) + BS_COUNT(State.Nights, "%d nuit veillée", "%d nuits veillées") : FString());
	C.Text(Edge, 1062.f, Say, BSMenuDraw::Body(19.f, Soft));
}

void FBSMenuHearthScreen::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuHearthDetail;
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.22f);
	const float Wd = C.Width();
	C.Box({0.f, 0.f, Wd, IBSMenuCanvas::Height}, InkGround.WithA(0.72f * K));
	C.Gradient({0.f, 520.f, Wd, 560.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.85f * K)}});
	{
		// Le mur de la salle, et le feu sous les sept conduits : plus il y a de paliers rallumés, plus il éclaire
		int32 Warm = 0;
		int32 Of = 0;
		for (const FBSMenuHearthWork& W : State.Works) { Warm += W.Lit; Of += W.Pieces.Num(); }
		BSMenuDraw::Matter(C, {-60.f, -60.f, Wd + 120.f, IBSMenuCanvas::Height + 120.f}, EBSMatter::Slate, 0.62f, 0.9f * K);
		C.Gradient({0.f, 0.f, Wd, 300.f}, false, {{0.f, InkGround.WithA(0.6f * K)}, {1.f, InkGround.WithA(0.f)}});
		const FBSMenuRect First = ColumnRect(0);
		const float Span = ColumnRect(BenchColumn).Right() - First.X;
		const float Heat = 0.26f + 0.3f * static_cast<float>(Warm) / static_cast<float>(FMath::Max(Of, 1));
		const FBSMenuColor Fire{1.f, 0.42f, 0.13f, 1.f};
		C.Gradient({0.f, 330.f, Wd, 750.f}, false, {{0.f, Fire.WithA(0.f)}, {(Hearthstone - 330.f) / 750.f, Fire.WithA(0.2f * Heat * K)}, {1.f, Fire.WithA(0.f)}});
		C.Glow({First.X + 120.f, Hearthstone - 40.f, Span - 240.f, FootH + 60.f}, 230.f, Fire.WithA(Heat * K));
	}
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	C.Text(Edge - 2.f, 122.f, BS_TR("Le Foyer"), BSMenuDraw::Title(66.f));
	int32 Lit = 0;
	int32 Total = 0;
	for (const FBSMenuHearthWork& W : State.Works) { Lit += W.Lit; Total += W.Pieces.Num(); }
	C.Text(Wd - Edge, 122.f, FString::FromInt(Lit) + FString(TEXT(" / ")) + FString::FromInt(Total), BSMenuDraw::Number(40.f).Aligned(EBSMenuAlign::Right));
	C.Text(Wd - Edge, 150.f, BS_TR("paliers rallumés"), BSMenuDraw::Body(19.f, Dim).Aligned(EBSMenuAlign::Right));
	if (!State.Line.IsEmpty())
	{
		// La Veilleuse parle : sa flamme, de la couleur de la dernière partie, ouvre la phrase
		BSMenuHearth::PaintFlame(C, {Edge + 12.f, 190.f}, 36.f, State.Flame, MotionTime());
		C.Paragraph(Edge + 40.f, 182.f, Wd - Edge * 2.f - 300.f, State.Line, BSMenuDraw::Body(23.f), 30.f, 2);
	}
	// Écran étroit : tous les conduits prennent leur nom court, jamais un mélange
	const FString BenchName = BS_TR("Le Banc d'épreuve");
	float Widest = C.TextWidth(BenchName, BSMenuDraw::Title(24.f));
	for (const FBSMenuHearthWork& W : State.Works) { Widest = FMath::Max(Widest, C.TextWidth(W.Name, BSMenuDraw::Title(24.f))); }
	// Même taille pour tous, avec une marge de chaque côté
	const float NamePx = FMath::Min(24.f, 24.f * (ColumnRect(0).W - 28.f) / FMath::Max(Widest, 1.f));
	const bool bShort = NamePx < 19.f;
	// Au-dessus du palier suivant, le conduit est éteint : une seule maçonnerie, joints décalés, qui se perd dans le noir
	for (int32 Col = 0; Col <= BenchColumn; ++Col)
	{
		const int32 Bricks = Col < BenchColumn ? (State.Works.IsValidIndex(Col) ? State.Works[Col].Pieces.Num() : 0) : State.Bench.Num();
		const int32 Next = NextRow(Col);
		const FBSMenuRect Whole = ColumnRect(Col);
		const float Low = Next >= 0 ? BrickRect(Col, Next).Y - Pitch + BrickH : Whole.Y;
		const float High = Next >= 0 && Next + 1 < Bricks ? BrickRect(Col, Bricks - 1).Y : Low;
		if (Low - High > 8.f) { PaintShaft(C, {Whole.X, High, Whole.W, Low - High}, Col); }
		if (Col == BenchColumn && State.Trophies.Num() > 0)
		{
			const FBSMenuRect Up = BrickRect(Col, TrophyRow + State.Trophies.Num() - 1);
			PaintShaft(C, {Whole.X, Up.Y, Whole.W, BrickRect(Col, TrophyRow).Bottom() - Up.Y}, Col + 1);
		}
	}
	// La pierre d'âtre : une seule dalle sous les sept conduits, leurs noms gravés dessus
	{
		const float Right = ColumnRect(BenchColumn).Right();
		BSMenuDraw::Matter(C, {Edge - 14.f, Hearthstone, Right - Edge + 28.f, FootH + 12.f}, EBSMatter::Slate, 0.9f);
	}
	for (const FBSMenuItem& It : Page.Items)
	{
		const FSpot Spot = SpotOf(It.Id);
		if (Spot.Column < 0) { continue; }
		if (Spot.Row >= 0) { PaintBrick(C, It, Spot); continue; }
		const FBSMenuRect& R = It.Rect;
		const FBSMenuHearthWork* W = State.Works.IsValidIndex(Spot.Column) ? &State.Works[Spot.Column] : nullptr;
		const FBSMenuColor Tint = W != nullptr ? W->Color : SteelLight;
		if (W != nullptr && W->bStoked) { C.Gradient(R, false, {{0.f, Tint.WithA(0.34f)}, {1.f, Tint.WithA(0.04f)}}); }
		C.Box({R.X, R.Y, R.W, 3.f}, Tint.WithA(W == nullptr || W->Lit > 0 || W->Have > 0 ? 0.95f : 0.3f));
		const FString Full = W != nullptr ? W->Name : BenchName;
		const FBSMenuTextStyle Name = BSMenuDraw::Title(bShort ? 24.f : NamePx, It.Glow > 0.5f ? Ink : Soft).Aligned(EBSMenuAlign::Center);
		C.Text(R.X + R.W * 0.5f, R.Y + 38.f, !bShort ? Full : (W != nullptr ? W->Label : BS_TR("Banc")), Name);
		const FString Under = W == nullptr ? (State.bWon ? BSMenuHearthDetail::Stamps(State.Stamps) : BS_TR("fermé"))
			: (bShort ? FString() : W->Label + FString(TEXT("  ·  "))) + FString::FromInt(W->Lit) + FString(TEXT(" / ")) + FString::FromInt(W->Pieces.Num());
		// Sous le nom, ce qui chauffe l'ouvrage : « Trait » dit ce que « La Cible » attend
		C.TextFit(R.X + R.W * 0.5f, R.Y + 67.f, R.W - 6.f, Under, BSMenuDraw::Strong(19.f, Soft).Aligned(EBSMenuAlign::Center), 18.f);
		if (It.Glow > 0.01f) { C.Frame(R.Grow(2.f), 2.f, SteelLight.WithA(0.95f * It.Glow)); }
	}
	// Les flammes par-dessus les briques : chacune se tient sur la dernière ouverte
	for (int32 Col = 0; Col < State.Works.Num() && Col < BenchColumn; ++Col)
	{
		const FBSMenuHearthWork& W = State.Works[Col];
		if (W.Lit <= 0 && W.Have <= 0) { continue; }
		const int32 Next = NextRow(Col) < 0 ? W.Pieces.Num() : NextRow(Col);
		const FBSMenuRect R = BrickRect(Col, FMath::Min(Next, Rows - 1));
		const bool bDone = Next >= W.Pieces.Num();
		const float Phase = Env.bReduceMotion ? 0.f : Time + 1.7f * static_cast<float>(Col);
		BSMenuHearth::PaintFlame(C, {R.Right() - 20.f, bDone ? R.Y : R.Bottom() - 2.f}, bDone ? 46.f : 34.f, W.Color, Phase);
	}
	PaintSheet(C);
	PaintFoot(C);
	DrawItems(C);
}
