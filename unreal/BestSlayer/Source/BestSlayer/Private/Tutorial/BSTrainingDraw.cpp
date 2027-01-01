#include "Tutorial/BSTrainingDraw.h"
#include "Core/BSLangue.h"

namespace BSTrainingDrawDetail
{
	/** Vie moyenne (combat_hud_model.gd). */
	const FBSMenuColor HpMid = FBSMenuColor::Hex(0xE8DFC6);

	FBSRunHudGaugeLayout Layout(const FBSMenuEnv& Env)
	{
		FBSRunHudGaugeLayout L;
		L.bReduceMotion = Env.bReduceMotion;
		L.bPhotosensitive = Env.bPhotosensitive;
		return L;
	}

	/** Part prête d'une capacité ; négative : absente. */
	float ReadyOf(float Cooldown) { return Cooldown < 0.f ? -1.f : 1.f - Cooldown; }
}

void IBSTrainingOverlay::Tick(float Dt)
{
	Time += Dt;
	Life.SetReduceMotion(Env.bReduceMotion);
	Life.Update(Hero.Health, Hero.MaxHealth, Dt);
	const float Ready[FBSRunHudFocus::Skills] = {BSTrainingDrawDetail::ReadyOf(Hero.Dash), BSTrainingDrawDetail::ReadyOf(Hero.Skill), Hero.Ultimate};
	for (int32 I = 0; I < FBSRunHudFocus::Skills; ++I)
	{
		constexpr float FlashS = 0.35f;
		ReadyFlash[I] = Ready[I] >= 1.f && WasReady[I] < 1.f && WasReady[I] >= 0.f ? 1.f : FMath::Max(ReadyFlash[I] - Dt / FlashS, 0.f);
		WasReady[I] = Ready[I];
	}
	const TCHAR* const Pieces[] = {TEXT("dash"), TEXT("skill"), TEXT("ultimate")};
	for (int32 I = 0; I < FBSRunHudFocus::Skills; ++I) { Focus.SetIcon(I, BSTrainingDraw::KitIcon(Hero.Id, FString(Pieces[I]))); }
	Focus.Update(Hero.Beat, Ready, Dt);
	Captions.Update(Dt);
	OnTick(Dt);
}

void FBSTrainingAim::Read(const FBSFlatJson& Hud)
{
	const auto Num = [&Hud](const TCHAR* Key, float& Value) { Value = Hud.NumberOr(FString(TEXT("aim_cursor.")) + Key, Value); };
	bOn = Hud.BoolOr(TEXT("aim_cursor.enabled"), true);
	const TArray<float> Rgb = Hud.Numbers(TEXT("aim_cursor.color"));
	if (Rgb.Num() >= 3)
	{
		Color = FBSMenuColor{Rgb[0], Rgb[1], Rgb[2], 1.f};
	}
	Num(TEXT("size"), Size);
	Num(TEXT("crosshair.alpha"), Alpha);
	Num(TEXT("crosshair.dot_px"), Dot);
	Num(TEXT("crosshair.tick_px"), Tick);
	Num(TEXT("crosshair.gap_px"), Gap);
	Num(TEXT("crosshair.width_px"), Wide);
	Num(TEXT("crosshair.outline_px"), Outline);
	Num(TEXT("crosshair.outline_alpha"), OutlineAlpha);
	Num(TEXT("crosshair.spread_px"), Spread);
}

void BSTrainingDraw::Crosshair(IBSMenuCanvas& C, const FBSTrainingAim& Aim, float Spread)
{
	if (!Aim.bOn)
	{
		return;
	}
	const float X = C.Width() * 0.5f;
	const float Y = IBSMenuCanvas::Height * 0.5f * (1.f + Aim.Drop);
	const float K = Aim.Size;
	const float Rim = Aim.Outline * K;
	const auto Bar = [&C, &Aim, Rim](float Cx, float Cy, float W, float H)
	{
		const FBSMenuRect R{Cx - W * 0.5f, Cy - H * 0.5f, W, H};
		C.Box(R.Grow(Rim), FBSMenuColor{0.f, 0.f, 0.f, Aim.Alpha * Aim.OutlineAlpha});
		C.Box(R, Aim.Color.WithA(Aim.Alpha));
	};
	const float Dot = FMath::Max(2.f * Aim.Dot * K, 2.f);
	Bar(X, Y, Dot, Dot);
	const float Long = Aim.Tick * K;
	const float Wide = FMath::Max(Aim.Wide * K, 1.f);
	const float Far = (Aim.Gap + Aim.Spread * FMath::Clamp(Spread, 0.f, 1.f)) * K + Long * 0.5f;
	for (const float Side : {-1.f, 1.f})
	{
		Bar(X + Side * Far, Y, Long, Wide);
		Bar(X, Y + Side * Far, Wide, Long);
	}
}

void BSTrainingDraw::Labels(IBSMenuCanvas& C, const TArray<FBSMenuHubLabel>& List, bool bPad, float MarginPx, float Zoom)
{
	using namespace BSMenuTint;
	const FString KeyName = BSTutorial::KeyName(TEXT("interact"), bPad);
	TArray<FBSMenuRect> Placed;
	for (const FBSMenuHubLabel& L : List)
	{
		// Hors champ : pas de bout de nom coupé au bord
		if (!L.bInFront || L.Anchor.X < 0.f || L.Anchor.X > C.Width() || L.Anchor.Y < 0.f || L.Anchor.Y > IBSMenuCanvas::Height)
		{
			continue;
		}
		const FBSMenuTextStyle Name = BSMenuDraw::Title(30.f, L.bInside ? Ink : Ink.Fade(0.88f));
		const FBSMenuTextStyle Small = BSMenuDraw::Body(20.f, Ink);
		const float KeyW = L.bInside ? BSMenuDraw::KeyWidth(C, KeyName) + 14.f : 0.f;
		const float NameW = C.TextWidth(L.Text, Name);
		const float SubW = L.Sub.IsEmpty() ? 0.f : C.TextWidth(L.Sub, Small);
		const float W = FMath::Max(KeyW + NameW, SubW) + 36.f;
		const float H = L.Sub.IsEmpty() ? 46.f : 76.f;
		const FBSMenuPoint Mid = BSMenuHub::ClampCenter(L.Anchor, {W * Zoom * 0.5f, H * Zoom * 0.5f}, C.Width(), IBSMenuCanvas::Height, MarginPx);
		FBSMenuRect Seat{Mid.X - W * Zoom * 0.5f, Mid.Y - H * Zoom * 0.5f, W * Zoom, H * Zoom};
		Seat.Y -= BSMenuHub::LiftToClear(Seat, Placed, BSMenuHub::LabelGapPx);
		Placed.Add(Seat);
		FBSTrainingScaled Big(C, Zoom, Seat.Y);
		const FBSMenuRect R{Seat.X / Zoom, Seat.Y, W, H};
		const FBSMenuLayer Layer(Big, L.bInside ? 1.f : FMath::Clamp(1.25f - L.Distance * 0.045f, 0.85f, 1.f));
		BSMenuDraw::PlaceShade(Big, R, NameW + KeyW, L.Tint, L.bInside);
		const float X = R.X + (W - KeyW - NameW) * 0.5f;
		if (L.bInside)
		{
			BSMenuDraw::Key(Big, X, R.Y + 32.f, KeyName);
		}
		Big.Text(X + KeyW, R.Y + 32.f, L.Text, Name);
		if (!L.Sub.IsEmpty())
		{
			Big.Text(R.X + W * 0.5f, R.Y + 62.f, L.Sub, Small.Aligned(EBSMenuAlign::Center));
		}
	}
}

float BSTrainingDraw::KeysWidth(const IBSMenuCanvas& C, const TArray<FString>& Names)
{
	float W = 0.f;
	for (const FString& Name : Names)
	{
		W += BSMenuDraw::KeyWidth(C, Name) + (W > 0.f ? 5.f : 0.f);
	}
	return W;
}

float BSTrainingDraw::Keys(IBSMenuCanvas& C, float X, float BaselineY, const TArray<FString>& Names)
{
	for (int32 I = 0; I < Names.Num(); ++I)
	{
		X += I > 0 ? 5.f : 0.f;
		BSMenuDraw::Key(C, X, BaselineY, Names[I]);
		X += BSMenuDraw::KeyWidth(C, Names[I]);
	}
	return X;
}

void BSTrainingDraw::Ribbon(IBSMenuCanvas& C, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, const FBSMenuColor& Tint, float At)
{
	using namespace BSMenuTint;
	const float Mid = At > 0.f ? At : C.Width() * 0.5f;
	// Une consigne longue sur un écran étroit rapetisse plutôt que de sortir du cadre
	const float Most = 2.f * FMath::Min(Mid, C.Width() - Mid) - 24.f;
	FBSMenuTextStyle Fits = Style.Aligned(EBSMenuAlign::Left);
	while (Fits.Px > 18.f && BSMenuDraw::KeyedWidth(C, Text, Fits) > Most) { Fits.Px -= 1.f; }
	const float TextW = BSMenuDraw::KeyedWidth(C, Text, Fits);
	const float W = FMath::Min(TextW + 240.f, Most);
	const float Up = Style.Px * 1.15f;
	const float H = Style.Px * 1.85f;
	const FBSMenuRect R{Mid - W * 0.5f, BaselineY - Up, W, H};
	C.Gradient(R, true, {{0.f, InkGround.WithA(0.f)}, {0.2f, InkGround.WithA(0.82f)}, {0.8f, InkGround.WithA(0.82f)}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({R.X, R.Bottom() - 2.f, R.W, 2.f}, true, {{0.f, Tint.WithA(0.f)}, {0.5f, Tint}, {1.f, Tint.WithA(0.f)}});
	BSMenuDraw::Keyed(C, Mid - TextW * 0.5f, BaselineY, TextW + 4.f, Text, Fits, Fits.Px * 1.3f, 1);
}

FString BSTrainingDraw::KitIcon(const FString& HeroId, const FString& Piece)
{
	if (Piece == FString(TEXT("dash")))
	{
		return FString(TEXT("v3/icon_dash.png"));
	}
	const bool bUltimate = Piece == FString(TEXT("ultimate"));
	if (HeroId == FString(TEXT("fantassin")))
	{
		return FString(bUltimate ? TEXT("v3/icon_tempest.png") : TEXT("v3/icon_boomerang.png"));
	}
	return FString(TEXT("v3/icon_")) + HeroId + FString(bUltimate ? TEXT("_ult.png") : TEXT("_skill.png"));
}

FBSMenuRect BSTrainingDraw::HeroRoom(float W, float Zoom)
{
	return BSRunHudGauges::Room(W, FBSRunHudGaugeLayout(), Zoom);
}

void BSTrainingDraw::Around(IBSMenuCanvas& C, const IBSTrainingOverlay& View, float Zoom)
{
	View.Focus.Paint(C, C.Width() * 0.5f, IBSMenuCanvas::Height * 0.5f * (1.f + View.Aim.Drop), Zoom, 1.f, View.Env.bReduceMotion, View.Env.bPhotosensitive, View.Hero.Lock);
}

void BSTrainingDraw::Vitals(IBSMenuCanvas& C, const IBSTrainingOverlay& View, float Zoom, const FBSMenuColor& LowTint, bool bShield,
	const FString& Wanted, const FString& WantedWord)
{
	using namespace BSTrainingDrawDetail;
	const FBSTrainingHero& Hero = View.Hero;
	const FBSRunHudGaugeLayout L = Layout(View.Env);
	FBSRunHudVitals V = FBSRunHudVitals::From(View.Life, HpMid, LowTint);
	V.Heat = Hero.Beat.Heat;
	V.HeatMax = Hero.Beat.HeatMax;
	BSRunHudGauges::PaintVitals(C, L, V, 1.f, Zoom);
	const FBSMenuRect Room = HeroRoom(C.Width(), Zoom);
	if (bShield)
	{
		// Triche de l'Entraînement : dite au bout de la lame, là où une partie compte les vies de réserve
		C.Text(Room.Right() - 6.f, Room.Y + 30.f * Zoom, BS_TR("Invincible"), BSMenuDraw::Strong(20.f, BSMenuTint::SteelLight).Aligned(EBSMenuAlign::Right));
	}

	struct FPiece
	{
		const TCHAR* Piece;
		const TCHAR* Name;
		float Ready;
	};
	const FPiece All[] = {{TEXT("dash"), BS_N("Dash"), ReadyOf(Hero.Dash)}, {TEXT("skill"), BS_N("Compétence"), ReadyOf(Hero.Skill)},
		{TEXT("ultimate"), BS_N("Ultime"), Hero.Ultimate}};
	TArray<FBSRunHudSlot> Row;
	for (int32 I = 0; I < FBSRunHudFocus::Skills; ++I)
	{
		const FPiece& P = All[I];
		FBSRunHudSlot S;
		S.Icon = KitIcon(Hero.Id, FString(P.Piece));
		S.Name = BSLangue::Tr(FString(P.Name));
		S.Key = BSTutorial::KeyName(FString(P.Piece), View.Env.bPad);
		S.bShown = P.Ready >= 0.f;
		S.bGauge = I == 2;
		S.Ready = FMath::Clamp(P.Ready, 0.f, 1.f);
		S.Flash = View.ReadyFlash[I];
		if (I == 1 && !Hero.Again.IsEmpty())
		{
			S.Again = Hero.Again;
			S.AgainS = Hero.AgainS;
			S.AgainShare = Hero.AgainShare;
		}
		else if (Wanted == FString(P.Piece) && S.Ready >= 1.f)
		{
			// La leçon attend cette touche : sa plaque s'allume comme pour un second appui, avec son nom
			S.bLesson = true;
			S.Again = WantedWord;
			S.AgainShare = -1.f;
		}
		Row.Add(S);
	}
	BSRunHudGauges::PaintSlots(C, L, Row, Hero.Crescents, 1.f, Zoom);
	if (View.bCaptions) { View.Captions.PaintOver(C, Room, Zoom, View.Ear, View.EarYaw, 1.f); }
}

void BSTrainingDraw::Shell(IBSMenuCanvas& C, const FBSMenuRect& R, float K, const FString& Title, const FBSMenuColor& Accent, EBSMatter Kind)
{
	using namespace BSMenuTint;
	C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, InkGround.WithA(0.6f * K));
	C.Glow(R, 34.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	BSMenuDraw::Matter(C, R, Kind, 0.5f, 0.98f);
	C.TextFit(R.X + 56.f, R.Y + 78.f, R.W - 112.f, Title, BSMenuDraw::Title(56.f), 36.f);
	BSMenuDraw::Groove(C, R.X + 56.f, R.Y + 104.f, R.W - 112.f);
	C.Gradient({R.X + 56.f, R.Y + 103.f, 260.f, 2.f}, true, {{0.f, Accent.WithA(0.9f)}, {1.f, Accent.WithA(0.f)}});
}

void FBSTrainingScaled::DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float TextScale)
{
	FBSMenuTextStyle Grown = Style.At(TextPx(Style.Px));
	Grown.Shadow = Style.Shadow * K;
	const bool bWas = Out.bExactText;
	Out.bExactText = bWas || bExactText;
	Out.Text(X * K, DownY(BaselineY), Text, Grown, TextScale);
	Out.bExactText = bWas;
}
