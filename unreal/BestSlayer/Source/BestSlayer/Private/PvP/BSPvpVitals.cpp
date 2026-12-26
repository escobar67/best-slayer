#include "PvP/BSPvpVitals.h"

#include "Core/BSLangue.h"
#include "Hero/Common/BSFlatJson.h"
#include "PvP/BSPvpForgeBand.h"
#include "UI/BSComfort.h"
#include "UI/Hud/BSRunHudBoss.h"

namespace BSPvpVitalsImpl
{
	constexpr float ViewH = IBSPvpCanvas::Height;
	constexpr EBSMenuFont Tech = EBSMenuFont::Label;
	constexpr EBSMenuFont Number = EBSMenuFont::Number;
	const FBSMenuColor Steel = FBSMenuColor::Hex(0x9EC6CE);
	constexpr float HurtLifeS = 0.9f;
	/** Partage et horloge, sous la barre du boss. */
	constexpr float ClockHalfW = 120.f;
	constexpr float ClockH = 62.f;
	FBSMenuColor Black(float A) { return FBSMenuColor{0.f, 0.f, 0.f, A}; }
	FBSMenuColor White(float A) { return FBSMenuColor{1.f, 1.f, 1.f, A}; }

	void ReadNumber(const IBSPvpNumbers& N, const TCHAR* Key, float& Out)
	{
		double V = 0.0;
		if (N.Number(Key, V)) { Out = static_cast<float>(V); }
	}
}

FBSPvpVitalsConfig FBSPvpVitalsConfig::Load(const IBSPvpNumbers& Hud, const FBSHudTuning& InTuning)
{
	using namespace BSPvpVitalsImpl;
	FBSPvpVitalsConfig C;
	C.Tuning = InTuning;
	FBSFlatJson Bars;
	for (const FString& Key : Hud.Children(TEXT("foe_bars")))
	{
		double V = 0.0;
		if (Hud.Number(FString(TEXT("foe_bars.")) + Key, V)) { Bars.AddNumber(FString(TEXT("foe_bars.")) + Key, static_cast<float>(V)); }
	}
	C.Run.Foes.Load(Bars);
	FAim& A = C.Aim;
	ReadNumber(Hud, TEXT("aim_cursor.size"), A.Size);
	ReadNumber(Hud, TEXT("aim_cursor.fade_s"), A.FadeS);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.alpha"), A.Alpha);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.dot_px"), A.DotPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.tick_px"), A.TickPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.gap_px"), A.GapPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.width_px"), A.WidthPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.outline_px"), A.OutlinePx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.outline_alpha"), A.OutlineAlpha);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.spread_px"), A.SpreadPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.spread_hold_s"), A.SpreadHoldS);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.spread_back_s"), A.SpreadBackS);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.target_px"), A.TargetPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.target_width_px"), A.TargetWidthPx);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.target_alpha"), A.TargetAlpha);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.target_fade_s"), A.TargetFadeS);
	ReadNumber(Hud, TEXT("aim_cursor.crosshair.target_range_m"), A.TargetRangeM);
	return C;
}

FString FBSPvpVitalsConfig::IconOf(const IBSPvpNumbers& Hud, const FString& HeroId, const FString& Ability)
{
	FString Path;
	const FString Root = TEXT("forged_hud.icons.");
	if (!Hud.Text(Root + HeroId + TEXT(".") + Ability, Path) && !Hud.Text(Root + Ability, Path))
	{
		return FString();
	}
	const FString Prefix = TEXT("res://assets/ui/");
	return Path.StartsWith(Prefix) ? Path.Mid(Prefix.Len(), Path.Len() - Prefix.Len()) : Path;
}

FBSPvpVitals::FBSPvpVitals(const FBSPvpVitalsConfig& InCfg, const FBSMenuTexts& InTexts, const FBSMenuColor& InAlly, const FBSMenuColor& InEnemy)
	: Cfg(InCfg), Texts(&InTexts), Ally(InAlly), Enemy(InEnemy)
{
	Health.Configure(Cfg.Tuning);
	Boss.Configure(Cfg.Tuning);
	Board.Configure(Cfg.Run, InTexts);
}

void FBSPvpVitals::Update(float Dt, const FBSPvpVitalsFrame& InFrame)
{
	using namespace BSPvpVitalsImpl;
	TimeS += Dt;
	Captions.Update(Dt);
	for (int32 I = 0; I < 3; ++I)
	{
		FCell& K = Cells[I];
		const FBSPvpAbility& New = InFrame.Abilities[I];
		const bool bWasReady = K.Now.Ready >= 1.f || K.Now.Ready < 0.f;
		K.SinceReadyS = !bWasReady && New.Ready >= 1.f ? 0.f : K.SinceReadyS + Dt;
		// Vitesse de recharge lue d'une image à l'autre : les secondes suivent la hâte et les réductions
		const float Gain = New.Ready - K.Now.Ready;
		if (New.Ready >= 1.f || New.Ready < 0.f || New.bGauge) { K.LeftS = 0.f; }
		else if (Gain > 0.f && Dt > 0.f)
		{
			const float Raw = (1.f - New.Ready) * Dt / Gain;
			K.LeftS = K.LeftS <= 0.f ? Raw : FMath::Lerp(FMath::Max(K.LeftS - Dt, 0.f), Raw, 0.25f);
		}
		K.Now = New;
	}
	ForgeAge = InFrame.bForge ? ForgeAge + Dt : 0.f;
	FBSRunHudView Seen;
	Seen.Level = InFrame.Level;
	Seen.XpShare = InFrame.XpShare;
	Seen.Offers = InFrame.Offers;
	Seen.OfferKey = InFrame.OfferKey;
	for (const FBSPvpPurse& P : InFrame.Purse)
	{
		FBSRunHudResource R;
		R.Id = R.Icon = P.Icon;
		R.Count = P.Held;
		Seen.Resources.Add(R);
	}
	Seen.Foes = InFrame.Monsters;
	Seen.Hero = InFrame.bDown ? FBSMenuRect{} : InFrame.Hero;
	Seen.Reticle = InFrame.bDown ? FBSMenuPoint{-1.f, -1.f} : InFrame.Reticle;
	if (InFrame.bBoss)
	{
		const FBSRunHudBoss Bar;
		const FBSMenuRect Life = Bar.Bar(InFrame.ScreenW, 1.f);
		const float Foot = Bar.Bottom(1.f) + 8.f;
		Seen.Shut.Add(FBSMenuRect{Life.X, 0.f, Life.W, Foot});
		Seen.Shut.Add(FBSMenuRect{InFrame.ScreenW * 0.5f - ClockHalfW, Foot, 2.f * ClockHalfW, ClockH});
	}
	Seen.bQuiet = InFrame.bSendsOpen || InFrame.bDown || InFrame.bQuitAsk;
	Seen.bFight = true;
	Seen.bReduceMotion = bReduceMotion;
	Seen.bPhotosensitive = bPhotosensitive;
	Board.Update(Seen, Dt);
	Health.Update(InFrame.bDown ? 0.f : InFrame.Health, InFrame.MaxHealth, Dt);
	if (InFrame.bBoss) { Boss.Update(InFrame.BossHealth, InFrame.BossMaxHealth, Dt); }
	else if (Boss.IsActive()) { Boss.Stop(); }
	const auto Toward = [Dt](float Now, bool bOn, float S) { return FMath::Clamp(Now + (bOn ? Dt : -Dt) / FMath::Max(S, 0.01f), 0.f, 1.f); };
	AimShown = Toward(AimShown, InFrame.bAim && !InFrame.bDown && !InFrame.bQuitAsk, Cfg.Aim.FadeS);
	AimTarget = Toward(AimTarget, InFrame.bAimed && InFrame.bAim, Cfg.Aim.TargetFadeS);
	DownShown = Toward(DownShown, InFrame.bDown, 0.2f);
	QuitShown = Toward(QuitShown, InFrame.bQuitAsk, 0.15f);
	float Ready[FBSRunHudFocus::Skills];
	for (int32 I = 0; I < FBSRunHudFocus::Skills; ++I)
	{
		Ready[I] = InFrame.Abilities[I].Ready;
		Focus.SetIcon(I, InFrame.Abilities[I].Icon);
	}
	Focus.Update(InFrame.Beat, Ready, Dt);
	Frame = InFrame;
}

float FBSPvpVitals::Zoom() { return BSComfort::Get().HudScale; }

FBSMenuRect FBSPvpVitals::Block(float W) { return BSRunHudGauges::Room(W, FBSRunHudGaugeLayout(), Zoom()); }

FBSMenuRect FBSPvpVitals::Slot(float W, int32 Index)
{
	const FBSRunHudGaugeLayout L;
	const float K = Zoom();
	return FBSMenuRect{W * 0.5f + (L.Side + (L.SlotPx + L.SlotGap) * static_cast<float>(Index)) * K, IBSPvpCanvas::Height - (IBSPvpCanvas::Height - L.BladeY - 26.f) * K, L.SlotPx * K, L.SlotPx * K};
}

FBSMenuRect FBSPvpVitals::Corner(float W)
{
	const FBSRunHudGaugeLayout L;
	const float K = Zoom();
	const float X = (L.Left - 10.f) * K;
	return FBSMenuRect{X, IBSPvpCanvas::Height - (IBSPvpCanvas::Height - L.BarTop + 76.f) * K, Block(W).X - 10.f - X, (IBSPvpCanvas::Height - L.BarTop + 36.f) * K};
}

void FBSPvpVitals::DrawWorld(IBSPvpCanvas& C) const
{
	C.SetDim(BSComfort::Get().HudOpacity);
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu) { Board.PaintFoes(Menu, 1.f); });
	DrawAim(C);
	DrawNear(C);
	DrawHurt(C);
	DrawThreats(C);
	C.Flush();
	C.SetDim(1.f);
}

void FBSPvpVitals::DrawScreen(IBSPvpCanvas& C) const
{
	C.SetDim(BSComfort::Get().HudOpacity);
	DrawHealth(C);
	DrawForgeSign(C);
	if (Boss.IsRevealed())
	{
		FBSRunHudBoss Bar = FBSRunHudBoss::From(Frame.BossName, Cfg.Tuning);
		Bar.bDead = !Frame.bBoss;
		Bar.bReduceMotion = bReduceMotion;
		Bar.bPhotosensitive = bPhotosensitive;
		Bar.Clock = TimeS;
		BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu) { Bar.Paint(Menu, Boss, 1.f, 1.f, 1.f); });
	}
	DrawCaptions(C);
	C.SetDim(1.f); // à terre ou devant une question, tout se lit en plein
	DrawDown(C);
	DrawQuit(C);
	C.SetLayer(1.f, 0.f);
	C.Flush();
}

void FBSPvpVitals::DrawHealth(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (Health.LowPulse() > 0.f)
	{
		// Vie basse : les deux bords de l'écran rougissent, le centre reste net
		const FBSMenuColor Hot = Cfg.Pal.Alert.WithA(0.55f * Health.LowPulse());
		C.RectH(FBSMenuRect{0.f, 0.f, 130.f, ViewH}, Hot, Hot.WithA(0.f));
		C.RectH(FBSMenuRect{C.Width() - 130.f, 0.f, 130.f, ViewH}, Hot.WithA(0.f), Hot);
	}
	FBSRunHudGaugeLayout L;
	L.bReduceMotion = bReduceMotion;
	L.bPhotosensitive = bPhotosensitive;
	TArray<FBSRunHudSlot> Slots;
	for (const FCell& K : Cells)
	{
		FBSRunHudSlot& S = Slots.AddDefaulted_GetRef();
		S.Icon = K.Now.Icon;
		bool bHeld = false;
		const TArray<FString> Drawn = BSPvpDraw::KeyNames(K.Now.Key, bHeld);
		S.Key = Drawn.Num() > 0 ? Drawn[0] : K.Now.Key; // une touche dessinée, comme en solo
		S.bShown = K.Now.Ready >= 0.f;
		S.bGauge = K.Now.bGauge;
		S.Ready = K.Now.Ready;
		S.Seconds = !K.Now.bGauge && K.LeftS > Cfg.Tuning.AbilitySecondsMin ? K.LeftS : -1.f;
		S.Flash = BSHudMath::FlashAlpha(K.SinceReadyS, Cfg.Tuning.ReadyFlash);
	}
	FBSRunHudVitals V = FBSRunHudVitals::From(Health, Cfg.LifeMid, Cfg.Pal.Alert);
	V.Heat = Frame.Beat.Heat;
	V.HeatMax = Frame.Beat.HeatMax;
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu)
	{
		BSRunHudGauges::PaintVitals(Menu, L, V, 1.f, Zoom());
		BSRunHudGauges::PaintSlots(Menu, L, Slots, FBSRunHudCrescents(), Frame.bDown ? 0.35f : 1.f, Zoom());
		Board.Paint(Menu, 1.f, Zoom());
	});
}

void FBSPvpVitals::DrawForgeSign(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (!Frame.bForge || Frame.bSendsOpen || Frame.bDown || Frame.bQuitAsk) { return; }
	// De quoi payer, et on est chez soi : la touche suffit. Grisée tant que le dernier coup est trop frais
	const float Fresh = bReduceMotion ? 0.f : FMath::Clamp(1.f - ForgeAge / 0.6f, 0.f, 1.f);
	const float A = Frame.bForgeShut ? 0.4f : 1.f;
	const FString Said = Texts->Get(TEXT("pvp.vitals.forge"));
	const float K = Zoom();
	const float Sw = C.TextWidth(Said, Tech, 21.f * K);
	const float Kw = BSPvpDraw::KeycapWidth(C, Frame.ForgeKey, 18.f * K);
	// Même plaque et même ligne que les cartes en réserve, à leur droite
	const FBSRunHudGaugeLayout L;
	const FBSMenuRect R{(L.Left - 10.f + (Frame.Offers > 0 ? 262.f : 0.f)) * K, ViewH - (ViewH - L.BarTop + 60.f) * K, Sw + Kw + 46.f * K, 38.f * K};
	C.Rect(R, FBSMenuColor{0.027f, 0.035f, 0.051f, 0.82f * A});
	C.RectH(FBSMenuRect{R.X, R.Bottom() - 2.f, R.W, 2.f}, Steel.WithA(A), Steel.WithA(0.f));
	C.Text(R.X + 16.f * K, R.Y + 5.f * K, Said, Tech, 21.f * K, Cfg.Pal.Ink.WithA(A));
	const FBSMenuRect Cap{R.X + 28.f * K + Sw, R.Y + (R.H - BSPvpDraw::KeycapHeight(18.f * K)) * 0.5f, Kw, BSPvpDraw::KeycapHeight(18.f * K)};
	BSPvpDraw::Keycap(C, Cap.X, Cap.Y, Frame.ForgeKey, 18.f * K, Cfg.Pal, A);
	if (Fresh > 0.f && !Frame.bForgeShut)
	{
		const FBSMenuRect F = Cap.Grow(10.f * (1.f - Fresh));
		C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{F.X, F.Y}, FBSMenuPoint{F.Right(), F.Y}, FBSMenuPoint{F.Right(), F.Bottom()}, FBSMenuPoint{F.X, F.Bottom()}}, 2.f, Steel.WithA(Fresh));
	}
}

void FBSPvpVitals::DrawCaptions(IBSPvpCanvas& C) const
{
	if (!Frame.bCaptions || Frame.bQuitAsk) { return; }
	// Au-dessus de la lame, comme en solo ; cartes ou forge ouvertes, leur place est prise : au-dessus du niveau
	FBSMenuRect Over = Block(C.Width());
	Over.Y -= Frame.bAsked ? 92.f : 40.f; // la ligne des refus, puis celle des accords, passent entre les deux
	if (Frame.bBandOpen || Frame.bForgeOpen) { Over = FBSMenuRect{Corner(C.Width()).X, IBSPvpCanvas::Height - (Frame.Offers > 0 ? 190.f : 108.f) * Zoom(), 400.f, 20.f}; }
	const bool bWas = C.bExactText;
	C.bExactText = true; // ils s'agrandissent en bloc
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu) { Captions.PaintOver(Menu, Over, Zoom(), Frame.Ear, Frame.EarYaw, 1.f); });
	C.bExactText = bWas;
}

void FBSPvpVitals::DrawNear(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	const float A = Frame.bDown || Frame.bQuitAsk ? 0.f : 1.f;
	if (A <= 0.f) { return; }
	const float X = C.Width() * 0.5f;
	const float Y = ViewH * 0.5f * (1.f + Frame.AimDrop); // devant un boss aux bras levés, le viseur descend
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu) { Focus.Paint(Menu, X, Y, 1.f, A, bReduceMotion, bPhotosensitive, Frame.Lock); });
}

void FBSPvpVitals::DrawAim(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	const FBSPvpVitalsConfig::FAim& A = Cfg.Aim;
	const float Alpha = AimShown * A.Alpha;
	if (Alpha <= 0.01f)
	{
		return;
	}
	const FBSMenuPoint Mid{C.Width() * 0.5f, ViewH * 0.5f * (1.f + Frame.AimDrop)};
	const float K = A.Size;
	const float Rim = A.OutlinePx * K;
	const FBSMenuColor Light = A.Color.WithA(Alpha);
	const FBSMenuColor Dark = Black(Alpha * A.OutlineAlpha);
	const auto Bar = [&](float X, float Y, float W, float H)
	{
		const FBSMenuRect R{X - W * 0.5f, Y - H * 0.5f, W, H};
		C.Rect(R.Grow(Rim), Dark);
		C.Rect(R, Light);
	};
	const float Dot = FMath::Max(2.f * A.DotPx * K, 2.f);
	Bar(Mid.X, Mid.Y, Dot, Dot);
	const float Spread = 1.f - FMath::Clamp((Frame.SinceAttackS - A.SpreadHoldS) / FMath::Max(A.SpreadBackS, 0.01f), 0.f, 1.f);
	const float Long = A.TickPx * K;
	const float Wide = FMath::Max(A.WidthPx * K, 1.f);
	const float Off = (A.GapPx + A.SpreadPx * Spread) * K + Long * 0.5f;
	for (const float Side : {-1.f, 1.f})
	{
		Bar(Mid.X + Side * Off, Mid.Y, Long, Wide);
		Bar(Mid.X, Mid.Y + Side * Off, Wide, Long);
	}
	if (AimTarget > 0.01f)
	{
		// Ennemi à portée : quatre coins
		const float R = A.TargetPx * K;
		const float Leg = R * 0.45f;
		for (const float X : {-1.f, 1.f})
		{
			for (const float Y : {-1.f, 1.f})
			{
				const FBSMenuPoint Tip{Mid.X + X * R, Mid.Y + Y * R};
				const TArray<FBSMenuPoint> Corner{FBSMenuPoint{Tip.X, Tip.Y - Y * Leg}, Tip, FBSMenuPoint{Tip.X - X * Leg, Tip.Y}};
				C.Outline(Corner, A.TargetWidthPx * K + 2.f * Rim, Dark.Fade(AimTarget * A.TargetAlpha), false);
				C.Outline(Corner, FMath::Max(A.TargetWidthPx * K, 1.f), Light.Fade(AimTarget * A.TargetAlpha), false);
			}
		}
	}
}

void FBSPvpVitals::DrawHurt(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (Frame.HurtAgeS >= HurtLifeS || Frame.bDown)
	{
		return;
	}
	// Arc du côté du coup ; 0 = devant, donc en haut de l'écran
	const float A = FMath::Square(1.f - Frame.HurtAgeS / HurtLifeS);
	const FBSMenuPoint Mid{C.Width() * 0.5f, ViewH * 0.5f};
	const float At = Frame.HurtRad - PI * 0.5f;
	constexpr float Half = 0.42f;
	C.Arc(Mid, 210.f, At - Half, At + Half, 9.f, Black(0.5f * A));
	C.Arc(Mid, 210.f, At - Half, At + Half, 5.f, Cfg.Pal.Alert.WithA(A));
}

FBSMenuPoint FBSPvpVitals::ThreatAt(float W, const FVector2D& Way, float RightX)
{
	const float X = static_cast<float>(Way.X);
	const float Y = static_cast<float>(Way.Y);
	constexpr float ClearPx = 34.f; // demi-flèche et son contour, à leur plus fort
	const float Side = X > 0.f && RightX > 0.f ? FMath::Min(W * 0.32f, RightX - ClearPx - W * 0.5f) : W * 0.32f;
	const float Reach = FMath::Min(Side / FMath::Max(FMath::Abs(X), 0.001f), BSPvpVitalsImpl::ViewH * 0.24f / FMath::Max(FMath::Abs(Y), 0.001f));
	return FBSMenuPoint{W * 0.5f + X * Reach, BSPvpVitalsImpl::ViewH * 0.5f + Y * Reach};
}

void FBSPvpVitals::DrawThreats(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (Frame.bDown || Frame.bQuitAsk)
	{
		return;
	}
	for (const FBSMatchThreat& T : Frame.Threats)
	{
		// Encre pour les monstres (l'orange serait l'équipe adverse, `debordement_hud.gd`), rouge pour le boss commun
		const bool bNow = T.Kind != FBSMatchThreat::EKind::Foe;
		const bool bBoss = T.Kind == FBSMatchThreat::EKind::Boss;
		const bool bWindup = T.Kind == FBSMatchThreat::EKind::Windup;
		const float Near = BSMatchPlay::ThreatAlpha(T.DistM);
		const float A = bNow ? FMath::Max(Near, 0.75f) : 0.6f * Near;
		const float Beat = bWindup && !bReduceMotion ? 1.f + 0.18f * FMath::Abs(FMath::Sin(TimeS * 9.f)) : 1.f;
		const float K = Beat * (bBoss ? 1.5f : (bNow ? 1.2f : 0.85f));
		const FBSMenuPoint At = ThreatAt(C.Width(), T.Way, Frame.bForgeOpen ? FBSPvpForgeBand::Bounds(C.Width()).X : 0.f);
		const float Dx = static_cast<float>(T.Way.X);
		const float Dy = static_cast<float>(T.Way.Y);
		const auto Spot = [&](float Along, float Aside) { return FBSMenuPoint{At.X + (Dx * Along - Dy * Aside) * K, At.Y + (Dy * Along + Dx * Aside) * K}; };
		const FBSMenuColor Tone = (bBoss ? Cfg.Pal.Alert : Cfg.Pal.Ink).WithA(A);
		const TArray<FBSMenuPoint> Head{Spot(17.f, 0.f), Spot(-9.f, 13.f), Spot(-4.f, 0.f), Spot(-9.f, -13.f)};
		C.Outline(Head, 5.f, Black(0.75f * A));
		C.Fill(Head, Tone);
		if (bWindup)
		{
			// Coup imminent : une barre derrière la pointe, lisible sans la couleur
			C.Line(Spot(-16.f, 13.f), Spot(-16.f, -13.f), 7.f, Black(0.75f * A));
			C.Line(Spot(-16.f, 13.f), Spot(-16.f, -13.f), 3.5f, Tone);
		}
		else if (T.Kind == FBSMatchThreat::EKind::Shot)
		{
			// Tir qui arrive : une boule derrière la pointe
			const FBSMenuPoint Ball = Spot(-17.f, 0.f);
			C.Arc(Ball, 3.f, 0.f, 2.f * PI, 9.f, Black(0.75f * A));
			C.Arc(Ball, 2.5f, 0.f, 2.f * PI, 5.f, Tone);
		}
	}
}

void FBSPvpVitals::DrawDown(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (DownShown <= 0.01f)
	{
		return;
	}
	const float W = C.Width();
	C.SetLayer(DownShown, 0.f);
	const float Top = ViewH * 0.40f;
	const FBSMenuColor Ink = Black(0.62f);
	C.RectH(FBSMenuRect{W * 0.5f - 460.f, Top, 460.f, 132.f}, Ink.WithA(0.f), Ink);
	C.RectH(FBSMenuRect{W * 0.5f, Top, 460.f, 132.f}, Ink, Ink.WithA(0.f));
	C.Text(0.f, Top + 6.f, Texts->Get(TEXT("hud.ko_title")), EBSMenuFont::Title, 62.f, BSPvpDraw::Mix(Cfg.Pal.Alert, Cfg.Pal.Ink, 0.2f), EBSMenuAlign::Center, W);
	const FString Back = BSPvpText::Fill(Texts->Get(TEXT("hud.ally.down")), {{TEXT("seconds"), FString::FromInt(FMath::Max(FMath::CeilToInt(Frame.BackS), 0))}});
	C.Text(0.f, Top + 88.f, Back, Tech, 24.f, Cfg.Pal.Ink, EBSMenuAlign::Center, W);
}

FBSMenuRect FBSPvpVitals::QuitButton(float W, int32 Index)
{
	return FBSMenuRect{W * 0.5f - 320.f + static_cast<float>(Index) * 330.f, 574.f, 310.f, 58.f};
}

void FBSPvpVitals::DrawQuit(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (QuitShown <= 0.01f)
	{
		return;
	}
	const float W = C.Width();
	C.SetLayer(QuitShown, 0.f);
	C.Rect(FBSMenuRect{0.f, 0.f, W, ViewH}, Black(0.45f));
	const FBSMenuRect R{W * 0.5f - 360.f, 372.f, 720.f, 336.f};
	BSPvpDraw::Plate(C, R, 18.f, Cfg.Pal);
	C.Text(R.X, R.Y + 24.f, Texts->Get(TEXT("pause.abandon_title")), EBSMenuFont::Title, 46.f, Cfg.Pal.Ink, EBSMenuAlign::Center, R.W);
	C.Text(R.X, R.Y + 92.f, Texts->Get(Frame.bHosts ? TEXT("pause.abandon_warning_host") : TEXT("pause.abandon_warning")), Tech, 22.f, Cfg.Pal.Ink.WithA(0.85f), EBSMenuAlign::Center, R.W);
	C.Text(R.X, R.Y + 124.f, Texts->Get(TEXT("pvp.quit.running")), Tech, 20.f, Cfg.Pal.Ink.WithA(0.7f), EBSMenuAlign::Center, R.W);
	for (int32 I = 0; I < 2; ++I)
	{
		const bool bChosen = (I == 1) == Frame.bQuitYes;
		const FBSMenuRect B = QuitButton(W, I);
		BSPvpDraw::Plate(C, B, 10.f, Cfg.Pal, 1.f, bChosen ? &Cfg.Pal.Ink : nullptr);
		C.Text(B.X, B.Y + 14.f, Texts->Get(I == 0 ? TEXT("pause.abandon_no") : TEXT("pause.abandon_yes")), Tech, 22.f, Cfg.Pal.Ink.WithA(bChosen ? 1.f : 0.65f), EBSMenuAlign::Center, B.W);
	}
	// Touches au milieu, sous les deux réponses : « valider » vaut pour celle qui est entourée
	const FString Keys[2] = {Texts->Get(Frame.bPad ? TEXT("end.pad_replay") : TEXT("end.key_replay")), Texts->Get(Frame.bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub"))};
	const FString Words[2] = {Texts->Get(TEXT("pvp.quit.accept")), Texts->Get(TEXT("pvp.quit.stay"))};
	float Widths[2];
	for (int32 I = 0; I < 2; ++I) { Widths[I] = BSPvpDraw::KeycapWidth(C, Keys[I], 18.f) + 10.f + C.TextWidth(Words[I], Tech, 18.f); }
	const float KeyY = QuitButton(W, 0).Bottom() + 24.f;
	float X = (W - Widths[0] - 36.f - Widths[1]) * 0.5f;
	for (int32 I = 0; I < 2; ++I)
	{
		BSPvpDraw::Keycap(C, X, KeyY, Keys[I], 18.f, Cfg.Pal);
		C.Text(X + BSPvpDraw::KeycapWidth(C, Keys[I], 18.f) + 10.f, KeyY + 2.f, Words[I], Tech, 18.f, Cfg.Pal.Ink.WithA(0.7f));
		X += Widths[I] + 36.f;
	}
}
