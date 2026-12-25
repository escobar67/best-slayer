#include "PvP/BSPvpVitals.h"

#include "Core/BSLangue.h"
#include "PvP/BSPvpForgeBand.h"

namespace BSPvpVitalsImpl
{
	constexpr float ViewH = IBSPvpCanvas::Height;
	constexpr EBSMenuFont Tech = EBSMenuFont::Label;
	constexpr EBSMenuFont Number = EBSMenuFont::Number;
	/** Teintes de la vie (combat_hud_model.gd) : acier, ivoire chaud, rouge d'alerte. */
	const FBSMenuColor HpHigh = FBSMenuColor::Hex(0xC4D0D6); // acier : le vert dit un tir ennemi
	const FBSMenuColor HpMid = FBSMenuColor::Hex(0xE8DFC6);
	const FBSMenuColor HpTrail = FBSMenuColor::Hex(0x8F8676);
	const FBSMenuColor Steel = FBSMenuColor::Hex(0x9EC6CE);
	const FBSMenuColor Well{0.03f, 0.025f, 0.02f, 0.92f};
	constexpr float FrameH = 31.f;
	constexpr float HurtLifeS = 0.9f;
	/** Déséquilibre du boss : écart sous sa vie, mot, trait (px). */
	constexpr float StaggerGapPx = 9.f;
	constexpr float StaggerWordPx = 18.f;
	constexpr float StaggerWidthPx = 420.f;
	constexpr float StaggerHighPx = 7.f;
	constexpr float BossTopPx = 58.f;
	constexpr float BossNamePx = 28.f;
	constexpr float MonsterTrailHoldS = 0.25f;
	constexpr float MonsterTrailSpeed = 1.4f;

	FBSMenuColor Black(float A) { return FBSMenuColor{0.f, 0.f, 0.f, A}; }
	FBSMenuColor White(float A) { return FBSMenuColor{1.f, 1.f, 1.f, A}; }

	/** Barre en relief : reflet clair en haut, ombre en bas. */
	void Relief(IBSPvpCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Color)
	{
		if (R.W <= 0.f) { return; }
		C.Rect(R, Color);
		C.RectV(FBSMenuRect{R.X, R.Y, R.W, R.H * 0.45f}, White(0.22f), White(0.f));
		C.RectV(FBSMenuRect{R.X, R.Y + R.H * 0.55f, R.W, R.H * 0.45f}, Black(0.f), Black(0.35f));
	}

	/** Bande à deux pointes de la barre du boss, coupée à la part Share depuis la gauche. */
	TArray<FBSMenuPoint> Spike(const FBSMenuRect& R, float Share)
	{
		const float Cap = R.H * 0.5f;
		const float Mid = R.Y + Cap;
		const float End = R.X + R.W * FMath::Clamp(Share, 0.f, 1.f);
		TArray<FBSMenuPoint> P;
		const float L = FMath::Min(R.X + Cap, End);
		const float Open = Cap * (L - R.X) / FMath::Max(Cap, 0.01f);
		P.Add(FBSMenuPoint{R.X, Mid});
		P.Add(FBSMenuPoint{L, Mid - Open});
		const float Turn = R.Right() - Cap;
		if (End > Turn)
		{
			const float Left = FMath::Max(R.Right() - End, 0.f);
			P.Add(FBSMenuPoint{Turn, R.Y});
			P.Add(FBSMenuPoint{End, Mid - Left});
			if (Left > 0.5f) { P.Add(FBSMenuPoint{End, Mid + Left}); }
			P.Add(FBSMenuPoint{Turn, R.Bottom()});
		}
		else if (End > L + 0.01f)
		{
			P.Add(FBSMenuPoint{End, R.Y});
			P.Add(FBSMenuPoint{End, R.Bottom()});
		}
		P.Add(FBSMenuPoint{L, Mid + Open});
		return P;
	}

	void Diamond(IBSPvpCanvas& C, const FBSMenuPoint& At, float R, const FBSMenuColor& Color)
	{
		C.Fill(TArray<FBSMenuPoint>{FBSMenuPoint{At.X, At.Y - R}, FBSMenuPoint{At.X + R, At.Y}, FBSMenuPoint{At.X, At.Y + R}, FBSMenuPoint{At.X - R, At.Y}}, Color);
	}

	void ReadNumber(const IBSPvpNumbers& N, const TCHAR* Key, float& Out)
	{
		double V = 0.0;
		if (N.Number(Key, V)) { Out = static_cast<float>(V); }
	}
	void ReadColor(const IBSPvpNumbers& N, const TCHAR* Key, FBSMenuColor& Out)
	{
		FString T;
		if (N.Text(Key, T)) { Out = BSPvpDraw::Hex(T, Out); }
	}
}

void FBSPvpVitalsConfig::SetFoeBars(const FBSMenuColor& Fill, const FBSMenuColor& Trail, const FBSMenuColor& Empty)
{
	BarFill = Fill;
	BarTrail = Trail;
	BarEmpty = Empty;
	BossFill = Fill;
	BossTop = BSPvpDraw::Mix(Fill, Trail, 0.45f);
	BossTrail = Trail;
}

FBSPvpVitalsConfig FBSPvpVitalsConfig::Load(const IBSPvpNumbers& Hud, const FBSHudTuning& InTuning)
{
	using namespace BSPvpVitalsImpl;
	FBSPvpVitalsConfig C;
	C.Tuning = InTuning;
	C.SetFoeBars(C.BarFill, C.BarTrail, C.BarEmpty);
	ReadColor(Hud, TEXT("boss_bar.color_back"), C.BossBack);
	ReadColor(Hud, TEXT("boss_bar.color_frame"), C.BossFrame);
	ReadNumber(Hud, TEXT("forged_hud.ability_gap_px"), C.AbilityGapPx);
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
}

void FBSPvpVitals::Update(float Dt, const FBSPvpVitalsFrame& InFrame)
{
	using namespace BSPvpVitalsImpl;
	const bool bLevelUp = InFrame.Level > Frame.Level && TimeS > 0.f;
	TimeS += Dt;
	Captions.Update(Dt);
	LevelFlash = bLevelUp ? 1.f : FMath::Max(LevelFlash - Dt / 0.8f, 0.f);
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
	// Par ressource et non par place : la sève s'intercale dès la première goutte. Une bourse qui reparaît ne clignote pas
	TArray<float> Flash;
	for (const FBSPvpPurse& Now : InFrame.Purse)
	{
		float K = !Frame.Purse.IsEmpty() && Now.Held > 0 ? 1.f : 0.f;   // ressource toute neuve
		for (int32 I = 0; I < Frame.Purse.Num(); ++I)
		{
			if (Frame.Purse[I].Icon == Now.Icon) { K = Now.Held > Frame.Purse[I].Held ? 1.f : FMath::Max((PurseFlash.IsValidIndex(I) ? PurseFlash[I] : 0.f) - Dt / 0.5f, 0.f); }
		}
		Flash.Add(K);
	}
	PurseFlash = Flash;
	TArray<FMonster> Next;
	for (const FBSPvpMonsterBar& B : InFrame.Monsters)
	{
		FMonster M;
		for (const FMonster& Old : Monsters)
		{
			if (Old.Now.Id == B.Id) { M = Old; }
		}
		M.SinceHitS = B.Ratio < M.Now.Ratio - 0.0005f ? 0.f : M.SinceHitS + Dt;
		M.bTouched = M.bTouched || B.Ratio < 0.999f;
		M.Now = B;
		if (M.SinceHitS > MonsterTrailHoldS) { M.Trail -= MonsterTrailSpeed * Dt; }
		M.Trail = FMath::Max(M.Trail, B.Ratio);
		Next.Add(M);
	}
	Monsters = Next;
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
	NearLife = Toward(NearLife, !InFrame.bDown && (InFrame.HurtAgeS < 2.f || Health.Band() == EBSHpBand::Low), 0.15f);
	Frame = InFrame;
}

FBSMenuRect FBSPvpVitals::VitalsRect() const
{
	const FBSHudTuning& T = Cfg.Tuning;
	return FBSMenuRect{T.VitalsLeftPx + 7.f, BSPvpVitalsImpl::ViewH + T.VitalsTopPx + 7.f, T.VitalsWidthPx - 14.f, 17.f};
}

FBSMenuRect FBSPvpVitals::AbilityRect(float W, int32 Index) const
{
	const float Px = Cfg.Tuning.AbilityPx;
	const float X = W - Cfg.Tuning.AbilityRightPx - Px - static_cast<float>(2 - Index) * (Px + Cfg.AbilityGapPx);
	// La touche tient dessous
	return FBSMenuRect{X, BSPvpVitalsImpl::ViewH - Cfg.Tuning.AbilityBottomPx - 34.f - Px, Px, Px};
}

FBSMenuRect FBSPvpVitals::SkillsRect(float W) const
{
	const FBSMenuRect A = AbilityRect(W, 0);
	const FBSMenuRect B = AbilityRect(W, 2);
	return FBSMenuRect{A.X, A.Y, B.Right() - A.X, A.H};
}

void FBSPvpVitals::DrawWorld(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	C.SetLayer(1.f, 0.f);
	for (const FMonster& M : Monsters)
	{
		if (!IsBarShown(M.Now.Ratio, M.bTouched, M.Now.bElite)) { continue; }
		const float H = M.Now.bElite ? 7.f : 5.f;
		const FBSMenuRect R{M.Now.At.X - M.Now.WidthPx * 0.5f, M.Now.At.Y - H * 0.5f, M.Now.WidthPx, H};
		const FBSMenuColor Fill = M.Now.bSent && Cfg.bSentTeamColor ? (M.Now.bSentByAlly ? Ally : Enemy) : Cfg.BarFill;
		C.Rect(R.Grow(1.5f), Black(0.7f));
		C.Rect(R, Cfg.BarEmpty.WithA(0.9f));
		if (M.Trail > M.Now.Ratio + 0.001f) { C.Rect(FBSMenuRect{R.X, R.Y, R.W * M.Trail, R.H}, Cfg.BarTrail); }
		C.Rect(FBSMenuRect{R.X, R.Y, R.W * FMath::Clamp(M.Now.Ratio, 0.f, 1.f), R.H}, Fill);
		if (M.Now.bElite)
		{
			// Deux pointes : l'Élite se reconnaît aussi sans la couleur
			Diamond(C, FBSMenuPoint{R.X - 3.f, R.Y + H * 0.5f}, H * 0.8f, Fill);
			Diamond(C, FBSMenuPoint{R.Right() + 3.f, R.Y + H * 0.5f}, H * 0.8f, Fill);
		}
	}
	DrawAim(C);
	DrawNear(C);
	DrawHurt(C);
	DrawThreats(C);
	C.Flush();
}

void FBSPvpVitals::DrawScreen(IBSPvpCanvas& C) const
{
	C.SetLayer(1.f, 0.f);
	DrawHealth(C);
	for (int32 I = 0; I < 3; ++I)
	{
		if (Cells[I].Now.Ready >= 0.f) { DrawAbility(C, I); }
	}
	C.SetLayer(1.f, 0.f);
	DrawBoss(C);
	DrawCaptions(C);
	DrawDown(C);
	DrawQuit(C);
	C.SetLayer(1.f, 0.f);
	C.Flush();
}

void FBSPvpVitals::DrawHealth(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	const FBSHudTuning& T = Cfg.Tuning;
	const FBSMenuRect R = VitalsRect();
	const float Left = T.VitalsLeftPx;
	const float Top = ViewH + T.VitalsTopPx;
	const EBSHpBand Band = Health.Band();
	const FBSMenuColor Fill = Band == EBSHpBand::High ? HpHigh : (Band == EBSHpBand::Mid ? HpMid : Cfg.Pal.Alert);
	if (Health.LowPulse() > 0.f)
	{
		// Vie basse : les deux bords de l'écran rougissent, le centre reste net
		const FBSMenuColor Hot = Cfg.Pal.Alert.WithA(0.55f * Health.LowPulse());
		C.RectH(FBSMenuRect{0.f, 0.f, 130.f, ViewH}, Hot, Hot.WithA(0.f));
		C.RectH(FBSMenuRect{C.Width() - 130.f, 0.f, 130.f, ViewH}, Hot.WithA(0.f), Hot);
	}
	C.Rect(R, Well);
	if (Health.HasTrail()) { C.Rect(FBSMenuRect{R.X, R.Y, R.W * Health.TrailRatio(), R.H}, HpTrail); }
	const FBSMenuRect Now{R.X, R.Y, R.W * Health.Ratio(), R.H};
	Relief(C, Now, Fill);
	const float Flash = FMath::Max(Health.HitFlash(), Health.HealFlash());
	if (Flash > 0.f && Now.W > 0.f) { C.Rect(Now, White((bPhotosensitive ? 0.15f : 0.5f) * Flash)); }
	C.NineSlice(TEXT("v3/hp_frame_1x.png"), FBSMenuRect{Left, Top, T.VitalsWidthPx, FrameH}, 12.f, 6.f, 480.f, 26.f);
	const FString Hp = FString::FromInt(Health.ShownCurrent()) + TEXT(" / ") + FString::FromInt(Health.ShownMax());
	C.Text(Left, Top - 32.f, Hp, Number, 24.f, Cfg.Pal.Ink);
	// XP : filet d'acier sous la vie, éclat au passage de niveau
	const FBSMenuRect Xp{Left + 10.f, Top + FrameH + 8.f, T.VitalsWidthPx - 20.f, 4.f};
	C.Rect(Xp.Grow(1.f), Black(0.55f));
	C.Rect(FBSMenuRect{Xp.X, Xp.Y, Xp.W * FMath::Clamp(Frame.XpShare, 0.f, 1.f), Xp.H}, BSPvpDraw::Mix(Steel, White(1.f), LevelFlash));
	if (LevelFlash > 0.f) { C.Rect(Xp.Grow(2.f), White((bPhotosensitive ? 0.12f : 0.35f) * LevelFlash)); }
	const FString Rank = BSPvpText::Fill(Texts->Get(TEXT("hud.ally.level")), {{TEXT("level"), FString::FromInt(Frame.Level)}});
	C.Text(Left, Top - 28.f, Rank, Tech, 20.f, BSPvpDraw::Mix(Cfg.Pal.Ink, White(1.f), LevelFlash), EBSMenuAlign::Right, T.VitalsWidthPx - 6.f);
	// Bourse : entre la vie et le niveau, ce qu'il faut pour la forge
	float Px = Left + 178.f;
	for (int32 I = 0; I < Frame.Purse.Num(); ++I)
	{
		const FString Held = FString::FromInt(Frame.Purse[I].Held);
		const float Lit = PurseFlash.IsValidIndex(I) ? PurseFlash[I] : 0.f;
		C.Image(Frame.Purse[I].Icon, FBSMenuRect{Px, Top - 28.f, 22.f, 22.f});
		C.Text(Px + 26.f, Top - 28.f, Held, Number, 20.f, BSPvpDraw::Mix(Cfg.Pal.Ink.WithA(0.85f), White(1.f), Lit));
		if (Lit > 0.f) { C.Rect(FBSMenuRect{Px, Top - 5.f, 24.f + C.TextWidth(Held, Number, 20.f), 2.f}, White(0.8f * Lit)); }
		Px += 40.f + C.TextWidth(Held, Number, 20.f);
	}
	const float Y = Top + FrameH + 23.f;
	float X = Left + 18.f;
	if (Frame.Offers > 0)
	{
		// Cartes en réserve : elles s'ouvrent quand le joueur le veut (aucune pause en duel) ; un losange par carte
		const float Beat = bReduceMotion ? 0.5f : 0.5f + 0.5f * FMath::Sin(TimeS * 2.f * PI * 0.8f);
		const int32 Shown = FMath::Min(Frame.Offers, 5);
		for (int32 I = 0; I < Shown; ++I)
		{
			Diamond(C, FBSMenuPoint{X, Y + 14.f}, 9.f, Steel.WithA(0.25f + 0.25f * Beat));
			Diamond(C, FBSMenuPoint{X, Y + 14.f}, 6.f, Cfg.Pal.Ink);
			X += 21.f;
		}
		const FString Label = Texts->Get(Frame.Offers > 1 ? TEXT("pvp.vitals.offers") : TEXT("pvp.vitals.offer"));
		const FString Said = FString::FromInt(Frame.Offers) + TEXT(" ") + Label;
		C.Text(X + 2.f, Y + 1.f, Said, Tech, 20.f, Cfg.Pal.Ink);
		X += 14.f + C.TextWidth(Said, Tech, 20.f);
		X += BSPvpDraw::Keycap(C, X, Y + 1.f, Frame.OfferKey, 18.f, Cfg.Pal, 1.f, &Steel) + 28.f;
	}
	if (Frame.bForge)
	{
		// De quoi payer, et on est chez soi : la touche suffit. Grisée tant que le dernier coup est trop frais
		const float Fresh = bReduceMotion ? 0.f : FMath::Clamp(1.f - ForgeAge / 0.6f, 0.f, 1.f);
		const float A = Frame.bForgeShut ? 0.4f : 1.f;
		const FString Said = Texts->Get(TEXT("pvp.vitals.forge"));
		const float Sw = C.TextWidth(Said, Tech, 20.f);
		C.Text(X - 8.f, Y + 1.f, Said, Tech, 20.f, Cfg.Pal.Ink.WithA(A));
		const float Kw = BSPvpDraw::Keycap(C, X + 4.f + Sw, Y + 1.f, Frame.ForgeKey, 18.f, Cfg.Pal, A, Frame.bForgeShut ? nullptr : &Steel);
		if (Fresh > 0.f && !Frame.bForgeShut)
		{
			const FBSMenuRect F = FBSMenuRect{X + 4.f + Sw, Y + 1.f, Kw, BSPvpDraw::KeycapHeight(18.f)}.Grow(10.f * (1.f - Fresh));
			C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{F.X, F.Y}, FBSMenuPoint{F.Right(), F.Y}, FBSMenuPoint{F.Right(), F.Bottom()}, FBSMenuPoint{F.X, F.Bottom()}}, 2.f, Steel.WithA(Fresh));
		}
	}
}

void FBSPvpVitals::DrawAbility(IBSPvpCanvas& C, int32 Index) const
{
	using namespace BSPvpVitalsImpl;
	const FCell& K = Cells[Index];
	const FBSMenuRect R = AbilityRect(C.Width(), Index);
	const bool bReady = K.Now.Ready >= 1.f;
	C.SetLayer(Frame.bDown ? 0.35f : 1.f, 0.f);
	const FBSMenuRect Inner = BSPvpDraw::Bezel(C, R);
	if (!K.Now.Icon.IsEmpty()) { C.Image(K.Now.Icon, Inner.Grow(-Inner.W * 0.1f), bReady ? 1.f : 0.45f); }
	if (!bReady) { BSPvpDraw::Sector(C, Inner, 1.f - K.Now.Ready, Black(0.62f)); }
	else if (K.Now.bGauge)
	{
		// Ultime prêt : liseré clair qui respire, visible du coin de l'œil
		const float Beat = bReduceMotion ? 0.7f : 0.7f + 0.3f * FMath::Sin(TimeS * 2.f * PI * 1.2f);
		const FBSMenuRect F = Inner.Grow(-1.f);
		C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{F.X, F.Y}, FBSMenuPoint{F.Right(), F.Y}, FBSMenuPoint{F.Right(), F.Bottom()}, FBSMenuPoint{F.X, F.Bottom()}}, 3.f, Cfg.Pal.Ink.WithA(Beat));
	}
	const float Flash = BSHudMath::FlashAlpha(K.SinceReadyS, Cfg.Tuning.ReadyFlash);
	if (Flash > 0.f)
	{
		C.Rect(Inner, White((bPhotosensitive ? 0.15f : 0.4f) * Flash));
		const FBSMenuRect F = R.Grow(bReduceMotion ? 0.f : 10.f * (1.f - Flash));
		C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{F.X, F.Y}, FBSMenuPoint{F.Right(), F.Y}, FBSMenuPoint{F.Right(), F.Bottom()}, FBSMenuPoint{F.X, F.Bottom()}}, 2.f, Cfg.Pal.Ink.WithA(Flash));
	}
	FString Inside;
	if (!bReady && K.Now.bGauge) { Inside = FString::FromInt(FMath::FloorToInt(K.Now.Ready * 100.f)) + BSLangue::PercentSign(); }
	else if (!bReady && K.LeftS > Cfg.Tuning.AbilitySecondsMin) { Inside = FString::FromInt(FMath::CeilToInt(K.LeftS)); }
	const float Px = K.Now.bGauge ? 22.f : 28.f;
	if (!Inside.IsEmpty()) { C.Text(Inner.X, Inner.Y + Inner.H * 0.5f - Px * 0.66f, Inside, Number, Px, Cfg.Pal.Ink, EBSMenuAlign::Center, Inner.W); }
	const float Kw = BSPvpDraw::KeycapWidth(C, K.Now.Key, 18.f);
	BSPvpDraw::Keycap(C, R.X + (R.W - Kw) * 0.5f, R.Bottom() + 6.f, K.Now.Key, 18.f, Cfg.Pal, bReady ? 1.f : 0.55f);
}

void FBSPvpVitals::DrawBoss(IBSPvpCanvas& C) const
{
	using namespace BSPvpVitalsImpl;
	if (!Boss.IsRevealed())
	{
		return;
	}
	const FBSHudTuning& T = Cfg.Tuning;
	const FBSMenuRect R{C.Width() * 0.5f - T.BossBarWidthPx * 0.5f, BossTopPx, T.BossBarWidthPx, T.BossBarHeightPx};
	const FBSMenuRect Inner = R.Grow(-3.f);
	if (!Frame.BossName.IsEmpty())
	{
		C.Text(R.X, R.Y - BossNamePx * 1.42f, BSPvpDraw::Fit(C, EBSMenuFont::Title, Frame.BossName, BossNamePx, R.W), EBSMenuFont::Title, BossNamePx, Cfg.Pal.Ink, EBSMenuAlign::Center, R.W);
	}
	const float Low = Boss.IsLow() && !bReduceMotion ? 0.5f + 0.5f * FMath::Sin(TimeS * 2.f * PI * T.BossLowPulseHz) : 0.f;
	C.Fill(Spike(R, 1.f), Cfg.BossBack.WithA(0.94f));
	if (Boss.TrailRatio() > Boss.Shown() + 0.001f) { C.Fill(Spike(Inner, Boss.TrailRatio()), Cfg.BossTrail); }
	if (Boss.Shown() > 0.f)
	{
		const TArray<FBSMenuPoint> Shape = Spike(Inner, Boss.Shown());
		TArray<FBSMenuColor> Tones;
		const FBSMenuColor Base = BSPvpDraw::Mix(Cfg.BossFill, Cfg.BossTop, 0.5f * Low);
		for (const FBSMenuPoint& P : Shape) { Tones.Add(BSPvpDraw::Mix(Cfg.BossTop, Base, FMath::Clamp((P.Y - Inner.Y) / Inner.H, 0.f, 1.f))); }
		C.Fill(Shape, Tones);
		if (Boss.HitFlash() > 0.f) { C.Fill(Shape, White((bPhotosensitive ? 0.15f : 0.55f) * Boss.HitFlash())); }
	}
	C.Outline(Spike(R, 1.f), 2.f, Cfg.BossFrame);
	for (int32 I = 0; I < Boss.Anchors().Num(); ++I)
	{
		const FBSMenuPoint At{Inner.X + Inner.W * Boss.Anchors()[I], R.Y + R.H * 0.5f};
		const float Burst = Boss.MarkerBurst(I);
		Diamond(C, At, 8.f + (bReduceMotion ? 0.f : 14.f * (1.f - Burst) * (Burst > 0.f ? 1.f : 0.f)), Cfg.BossBack.WithA(Burst > 0.f ? 0.f : 1.f));
		Diamond(C, At, Burst > 0.f ? 6.f + 14.f * (1.f - Burst) : 5.f, Cfg.BossTrail.WithA(Burst > 0.f ? Burst : (Boss.Shown() < Boss.Anchors()[I] ? 0.4f : 1.f)));
	}
	DrawStagger(C, R.Bottom() + StaggerGapPx);
}

void FBSPvpVitals::DrawStagger(IBSPvpCanvas& C, float Top) const
{
	using namespace BSPvpVitalsImpl;
	// Une ligne entre la vie et le partage du boss : le mot, puis le trait qui monte à chaque coup lourd
	const bool bStun = Boss.IsStunned();
	const FString Word = BSPvpText::Bare(Texts->Get(bStun ? TEXT("hud.etourdi") : TEXT("hud.desequilibre")));
	const FBSMenuColor Tone = bStun ? White(1.f) : Cfg.BossTrail;
	const float WordW = C.TextWidth(Word, Tech, StaggerWordPx);
	const float Left = C.Width() * 0.5f - (WordW + 12.f + StaggerWidthPx) * 0.5f;
	C.Text(Left, Top, Word, Tech, StaggerWordPx, bStun ? Tone : Cfg.Pal.Ink.WithA(0.85f));
	const FBSMenuRect R{Left + WordW + 12.f, Top + StaggerWordPx * 0.66f - StaggerHighPx * 0.5f, StaggerWidthPx, StaggerHighPx};
	if (bStun)
	{
		// Fenêtre où frapper : toute la jauge blanche, avec un halo qui respire
		const float Beat = bReduceMotion ? 0.6f : 0.5f + 0.5f * FMath::Sin(TimeS * 2.f * PI * 3.f);
		C.Rect(R.Grow(5.f), White(0.28f * Beat));
	}
	C.Rect(R.Grow(1.5f), Black(0.75f));
	C.Rect(R, Cfg.BossBack);
	C.Rect(FBSMenuRect{R.X, R.Y, R.W * Boss.StaggerRatio(), R.H}, Tone);
}

void FBSPvpVitals::DrawCaptions(IBSPvpCanvas& C) const
{
	if (!Frame.bCaptions || Frame.bQuitAsk) { return; }
	const FBSMenuRect Life = VitalsRect();
	const bool bWas = C.bExactText;
	C.bExactText = true; // ils s'agrandissent en bloc
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu) { Captions.PaintOver(Menu, {Life.X - 4.f, Life.Y - 38.f, Life.W, Life.H}, 1.f, Frame.Ear, Frame.EarYaw, 1.f); });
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
	if (NearLife > 0.01f)
	{
		constexpr float Wide = 92.f;
		const FBSMenuRect R{X - Wide * 0.5f, FMath::Max(Y + 54.f, FBSRunHudFocus::Seats(X, Y, 1.f, Frame.Lock).Dash.Bottom() + 9.f), Wide, 5.f};
		C.Rect(R.Grow(2.f), Black(0.7f * NearLife));
		C.Rect(FBSMenuRect{R.X, R.Y, R.W * Health.Ratio(), R.H}, (Health.Band() == EBSHpBand::Low ? Cfg.Pal.Alert : HpMid).WithA(NearLife));
	}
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
