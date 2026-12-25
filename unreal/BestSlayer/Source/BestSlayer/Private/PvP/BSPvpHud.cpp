#include "PvP/BSPvpHud.h"

#include "Core/BSLangue.h"

#include "Progression/BSPvpCards.h"
#include "PvP/BSPvpVitals.h"
#include "UI/BSComfort.h"
#include "UI/Hud/BSRunHudBoss.h"

namespace BSPvpHudImpl
{
	/** Lecteur à préfixe des réglages du HUD (nom propre à ce fichier : compilations regroupées). */
	struct FHudReader
	{
		const IBSPvpNumbers& Src;
		FString Root;
		void F(const TCHAR* Key, float& InOut) const
		{
			double Out = 0.0;
			if (Src.Number(Root + FString(Key), Out)) { InOut = static_cast<float>(Out); }
		}
		void I(const TCHAR* Key, int32& InOut) const
		{
			double Out = 0.0;
			if (Src.Number(Root + FString(Key), Out)) { InOut = static_cast<int32>(Out); }
		}
		void S(const TCHAR* Key, FString& InOut) const
		{
			FString Out;
			if (Src.Text(Root + FString(Key), Out)) { InOut = Out; }
		}
		FHudReader At(const FString& Key) const { return FHudReader{Src, Root + Key + FString(TEXT("."))}; }
		TArray<FString> Names(const TCHAR* Key) const { return Src.Children(Root + FString(Key)); }
	};

	FString Number(int32 V) { return FString::FromInt(V); }
	int32 Percent(float Ratio) { return FMath::CeilToInt(Ratio * 100.f - 0.0001f); }
}

FBSPvpHudConfig FBSPvpHudConfig::Load(const IBSPvpNumbers& Hud)
{
	using BSPvpHudImpl::FHudReader;
	FBSPvpHudConfig C;
	const FHudReader H{Hud, TEXT("pvp_hud.")};
	FString Tint;
	H.S(TEXT("ink"), Tint);
	C.Pal.Ink = BSPvpDraw::Hex(Tint, C.Pal.Ink);
	H.S(TEXT("iron"), Tint);
	C.Pal.Iron = BSPvpDraw::Hex(Tint, C.Pal.Iron);
	H.S(TEXT("iron_light"), Tint);
	C.Pal.IronLight = BSPvpDraw::Hex(Tint, C.Pal.IronLight);
	H.S(TEXT("iron_dark"), Tint);
	C.Pal.IronDark = BSPvpDraw::Hex(Tint, C.Pal.IronDark);
	H.F(TEXT("top_px"), C.TopPx);
	H.F(TEXT("veil_alpha"), C.VeilAlpha);
	FHudReader R = H.At(TEXT("gauge"));
	R.F(TEXT("width_px"), C.Gauge.WidthPx);
	R.F(TEXT("gap_px"), C.Gauge.GapPx);
	R.F(TEXT("shape_px"), C.Gauge.ShapePx);
	R.F(TEXT("value_px"), C.Gauge.ValuePx);
	R.F(TEXT("bar_top_px"), C.Gauge.BarTopPx);
	R.F(TEXT("bar_h_px"), C.Gauge.BarHPx);
	R.F(TEXT("notch_h_px"), C.Gauge.NotchHPx);
	R.F(TEXT("hit_flash_s"), C.Gauge.HitFlashS);
	R.F(TEXT("over_pulse_hz"), C.Gauge.OverPulseHz);
	R.F(TEXT("warn_ratio"), C.Gauge.WarnRatio);
	R.F(TEXT("beat_ratio"), C.Gauge.BeatRatio);
	R.F(TEXT("beat_hz"), C.Gauge.BeatHz);
	const FHudReader P = H.At(TEXT("players"));
	P.F(TEXT("height_px"), C.Players.HeightPx);
	P.F(TEXT("gap_y_px"), C.Players.GapYPx);
	P.F(TEXT("gap_px"), C.Players.GapPx);
	P.F(TEXT("text_px"), C.Players.TextPx);
	P.F(TEXT("shape_px"), C.Players.ShapePx);
	P.F(TEXT("compact_min_px"), C.Players.CompactMinPx);
	const FHudReader K = H.At(TEXT("clock"));
	K.F(TEXT("size_px"), C.Clock.SizePx);
	K.F(TEXT("breach_px"), C.Clock.BreachPx);
	K.F(TEXT("breach_open_px"), C.Clock.BreachOpenPx);
	K.F(TEXT("clock_small_px"), C.Clock.ClockSmallPx);
	K.F(TEXT("label_px"), C.Clock.LabelPx);
	K.F(TEXT("icon_px"), C.Clock.IconPx);
	K.F(TEXT("sudden_px"), C.Clock.SuddenPx);
	K.F(TEXT("warn_pulse_hz"), C.Clock.WarnPulseHz);
	K.F(TEXT("height_px"), C.Clock.HeightPx);
	const FHudReader B = H.At(TEXT("boss_share"));
	B.F(TEXT("width_px"), C.Share.WidthPx);
	B.F(TEXT("height_px"), C.Share.HeightPx);
	B.F(TEXT("text_px"), C.Share.TextPx);
	const FHudReader N = H.At(TEXT("rancune"));
	N.F(TEXT("amount_px"), C.Rancune.AmountPx);
	N.F(TEXT("gain_px"), C.Rancune.GainPx);
	N.F(TEXT("gain_s"), C.Rancune.GainS);
	N.F(TEXT("gain_rise_px"), C.Rancune.GainRisePx);
	N.F(TEXT("pulse_s"), C.Rancune.PulseS);
	N.F(TEXT("key_px"), C.Rancune.KeyPx);
	N.F(TEXT("wait_px"), C.Rancune.WaitPx);
	const FHudReader U = H.At(TEXT("curses"));
	U.F(TEXT("spacing_px"), C.Curses.SpacingPx);
	U.F(TEXT("height_px"), C.Curses.HeightPx);
	U.F(TEXT("text_px"), C.Curses.TextPx);
	const FHudReader M = H.At(TEXT("sends"));
	const auto Sizes = [](const FHudReader& At, FBSPvpHudConfig::FMenuSize& Out)
	{
		At.F(TEXT("left_px"), Out.LeftPx);
		At.F(TEXT("bottom_px"), Out.BottomPx);
		At.F(TEXT("width_px"), Out.WidthPx);
		At.F(TEXT("cell_h_px"), Out.CellHPx);
		At.F(TEXT("gap_px"), Out.GapPx);
		At.F(TEXT("icon_px"), Out.IconPx);
		At.F(TEXT("head_h_px"), Out.HeadHPx);
		At.F(TEXT("detail_h_px"), Out.DetailHPx);
		At.F(TEXT("price_px"), Out.PricePx);
		At.F(TEXT("name_px"), Out.NamePx);
		At.F(TEXT("effect_px"), Out.EffectPx);
	};
	Sizes(M, C.Menu);
	C.Menu.Narrow = C.Menu;
	M.F(TEXT("narrow.below_px"), C.Menu.NarrowBelowPx);
	Sizes(M.At(TEXT("narrow")), C.Menu.Narrow);
	H.At(TEXT("menu")).F(TEXT("open_s"), C.Menu.OpenS);
	H.At(TEXT("menu")).F(TEXT("waiting_alpha"), C.Menu.WaitingAlpha);
	for (const FString& Rank : M.Names(TEXT("families")))
	{
		const FHudReader FR = M.At(FString(TEXT("families.")) + Rank);
		FBSPvpHudConfig::FMenu::FFamily Fam;
		FR.S(TEXT("id"), Fam.Id);
		for (const FString& At : FR.Names(TEXT("kinds")))
		{
			FString Kind;
			FR.S(*(FString(TEXT("kinds.")) + At), Kind);
			if (!Kind.IsEmpty() && Fam.Kinds.Num() < 4) { Fam.Kinds.Add(Kind); }
		}
		if (Fam.Kinds.Num() > 0) { C.Menu.Families.Add(Fam); }
	}
	const FHudReader A = H.At(TEXT("markers"));
	A.F(TEXT("height_m"), C.Markers.HeightM);
	A.F(TEXT("icon_px"), C.Markers.IconPx);
	A.F(TEXT("text_px"), C.Markers.TextPx);
	A.F(TEXT("margin_px"), C.Markers.MarginPx);
	A.F(TEXT("refresh_s"), C.Markers.RefreshS);
	A.F(TEXT("edge_pad_px"), C.Markers.EdgePadPx);
	A.F(TEXT("bar_w_px"), C.Markers.BarWPx);
	A.F(TEXT("bar_h_px"), C.Markers.BarHPx);
	const FHudReader Q = H.At(TEXT("compact"));
	Q.F(TEXT("boss_half_px"), C.Compact.BossHalfPx);
	Q.F(TEXT("gauge_gap_px"), C.Compact.GaugeGapPx);
	Q.F(TEXT("left_reserve_px"), C.Compact.LeftReservePx);
	Q.F(TEXT("gauge_min_px"), C.Compact.GaugeMinPx);
	Q.F(TEXT("gauge_max_px"), C.Compact.GaugeMaxPx);
	Q.F(TEXT("gauge_top_px"), C.Compact.GaugeTopPx);
	Q.F(TEXT("shape_px"), C.Compact.ShapePx);
	Q.F(TEXT("value_px"), C.Compact.ValuePx);
	Q.F(TEXT("bar_top_px"), C.Compact.BarTopPx);
	Q.F(TEXT("bar_h_px"), C.Compact.BarHPx);
	Q.F(TEXT("notch_h_px"), C.Compact.NotchHPx);
	Q.F(TEXT("share_top_px"), C.Compact.ShareTopPx);
	Q.F(TEXT("line_top_px"), C.Compact.LineTopPx);
	Q.F(TEXT("line_px"), C.Compact.LinePx);
	const FHudReader O = H.At(TEXT("confirm"));
	O.F(TEXT("width_px"), C.Confirm.WidthPx);
	O.F(TEXT("height_px"), C.Confirm.HeightPx);
	O.F(TEXT("text_px"), C.Confirm.TextPx);
	O.F(TEXT("key_px"), C.Confirm.KeyPx);

	const FHudReader G = H.At(TEXT("messages"));
	G.F(TEXT("fade_s"), C.FadeS);
	G.F(TEXT("overflow_rearm_s"), C.OverflowRearmS);
	G.F(TEXT("announce_slide_px_s"), C.AnnounceSlidePxS);
	for (const FString& Name : G.Names(TEXT("zones")))
	{
		FBSPvpZoneConfig& Z = C.Zones.AddDefaulted_GetRef();
		Z.Name = Name;
		const FHudReader ZR = G.At(FString(TEXT("zones.")) + Name);
		ZR.I(TEXT("max_visible"), Z.MaxVisible);
		ZR.I(TEXT("max_pending"), Z.MaxPending);
		ZR.F(TEXT("top_px"), Z.TopPx);
		ZR.F(TEXT("bottom_px"), Z.BottomPx);
		ZR.F(TEXT("left_px"), Z.LeftPx);
		ZR.F(TEXT("right_px"), Z.RightPx);
		ZR.F(TEXT("title_px"), Z.TitlePx);
		ZR.F(TEXT("sub_px"), Z.SubPx);
		ZR.F(TEXT("line_px"), Z.LinePx);
		ZR.F(TEXT("width_px"), Z.WidthPx);
	}
	for (const FString& Name : G.Names(TEXT("kinds")))
	{
		FBSPvpKindConfig& Kind = C.Kinds.AddDefaulted_GetRef();
		Kind.Name = Name;
		const FHudReader KR = G.At(FString(TEXT("kinds.")) + Name);
		KR.S(TEXT("zone"), Kind.Zone);
		KR.I(TEXT("priority"), Kind.Priority);
		KR.F(TEXT("seconds"), Kind.Seconds);
	}
	// Mise à terre : absente de Godot, donc de hud.json
	C.Kinds.Add(FBSPvpKindConfig{TEXT("ko"), TEXT("feed"), 3, 3.f});
	C.Kinds.Add(FBSPvpKindConfig{TEXT("fanal_hit"), TEXT("breach"), 8, 2.5f});
	C.Kinds.Add(FBSPvpKindConfig{TEXT("form"), TEXT("breach"), 6, 3.f});
	C.Kinds.Add(FBSPvpKindConfig{TEXT("ko_mine"), TEXT("breach"), 7, 2.f});
	// Objets de duel : la parade dans l'encart des consignes, assez large pour une phrase ; ce qui vient d'arriver dans le fil
	C.Kinds.Add(FBSPvpKindConfig{TEXT("item"), TEXT("guide"), 2, 5.f});
	C.Kinds.Add(FBSPvpKindConfig{TEXT("item_hit"), TEXT("feed"), 5, 2.5f});
	for (FBSPvpZoneConfig& Z : C.Zones) { if (Z.Name == TEXT("guide")) { Z.MaxPending = FMath::Max(Z.MaxPending, 3); } }
	const FHudReader D = H.At(TEXT("guide"));
	int32 Enabled = 1;
	D.I(TEXT("enabled"), Enabled);
	C.bGuide = Enabled != 0;
	D.F(TEXT("min_gap_s"), C.GuideMinGapS);
	D.F(TEXT("miniboss_window_s"), C.MinibossWindowS);
	D.S(TEXT("sound"), C.GuideSound);
	for (const FString& Index : D.Names(TEXT("hints")))
	{
		FBSPvpHintConfig& Hint = C.Hints.AddDefaulted_GetRef();
		const FHudReader HR = D.At(FString(TEXT("hints.")) + Index);
		HR.S(TEXT("id"), Hint.Id);
		HR.S(TEXT("when"), Hint.When);
		HR.S(TEXT("text"), Hint.Text);
		HR.F(TEXT("after_s"), Hint.AfterS);
		HR.F(TEXT("at"), Hint.At);
		HR.F(TEXT("seconds"), Hint.Seconds);
	}
	// La forge n'existe pas dans le Débordement de Godot : sa consigne non plus
	FBSPvpHintConfig& Smith = C.Hints.AddDefaulted_GetRef();
	Smith.Id = TEXT("forge");
	Smith.When = TEXT("forge");
	Smith.Text = TEXT("pvp.guide.forge");
	Smith.AfterS = 15.f;
	Smith.Seconds = 8.f;
	const FHudReader S = H.At(TEXT("sounds"));
	S.S(TEXT("send_in"), C.SendInSound);
	S.S(TEXT("danger"), C.DangerSound);
	S.F(TEXT("danger_repeat_s"), C.DangerRepeatS);
	S.F(TEXT("danger_hp_ratio"), C.DangerHpRatio);
	return C;
}

const FBSPvpZoneConfig& FBSPvpHudConfig::Zone(const FString& Name) const
{
	static const FBSPvpZoneConfig Default;
	for (const FBSPvpZoneConfig& Z : Zones) { if (Z.Name == Name) { return Z; } }
	return Default;
}

// --- Calculs purs -----------------------------------------------------------------------------------

FString BSPvpHudModel::ClockText(float Seconds)
{
	const int32 S = FMath::Max(FMath::TruncToInt(Seconds), 0);
	const int32 R = S % 60;
	return FString::FromInt(S / 60) + FString(R < 10 ? TEXT(":0") : TEXT(":")) + FString::FromInt(R);
}

BSPvpHudModel::FNext BSPvpHudModel::NextCost(const TArray<FBSPvpMenuEntry>& Entries, float Now)
{
	FNext Best;
	FNext Soonest;
	for (const FBSPvpMenuEntry& E : Entries)
	{
		if (E.Reason == EBSPvpRefusal::Locked)
		{
			const float Wait = FMath::Max(E.UnlockS - Now, 0.f);
			const bool bTie = FMath::Abs(Wait - Soonest.WaitS) < 0.00001f;
			if (!Soonest.bValid || (bTie ? E.Price < Soonest.Price : Wait < Soonest.WaitS)) { Soonest = FNext{true, E.Price, E.Kind, Wait, E.UnlockS}; }
		}
		else if (!Best.bValid || E.Price < Best.Price) { Best = FNext{true, E.Price, E.Kind, 0.f, 0.f}; }
	}
	return Best.bValid ? Best : Soonest;
}

float BSPvpHudModel::WaitRatio(const FNext& Next)
{
	return Next.WaitS <= 0.f ? 0.f : FMath::Clamp(Next.WaitS / FMath::Max(Next.UnlockS, 0.01f), 0.f, 1.f);
}

float BSPvpHudModel::BossShare(float Mine, float Theirs)
{
	const float M = FMath::Max(Mine, 0.f);
	const float Total = M + FMath::Max(Theirs, 0.f);
	return Total <= 0.f ? 0.5f : FMath::Clamp(M / Total, 0.f, 1.f);
}

int32 BSPvpHudModel::Cycle(int32 Index, int32 Step, int32 Count)
{
	return Count <= 0 ? 0 : (((Index + Step) % Count) + Count) % Count;
}

FString BSPvpHudModel::ReasonId(EBSPvpRefusal Reason)
{
	switch (Reason)
	{
	case EBSPvpRefusal::None: return FString();
	case EBSPvpRefusal::Locked: return TEXT("locked");
	case EBSPvpRefusal::Funds: return TEXT("funds");
	case EBSPvpRefusal::Cap: return TEXT("cap");
	case EBSPvpRefusal::Full: return TEXT("full");
	case EBSPvpRefusal::Cooldown: return TEXT("cooldown");
	case EBSPvpRefusal::Active: return TEXT("active");
	case EBSPvpRefusal::Pending: return TEXT("pending");
	case EBSPvpRefusal::Unconfirmed: return TEXT("unconfirmed");
	default: return TEXT("unknown");
	}
}

float BSPvpHudModel::ReasonWait(const FBSPvpMenuEntry& Entry, float Now)
{
	if (Entry.Reason == EBSPvpRefusal::Locked) { return FMath::Max(Entry.UnlockS - Now, 0.f); }
	return Entry.Reason == EBSPvpRefusal::Cooldown ? FMath::Max(Entry.CooldownLeft, 0.f) : 0.f;
}

bool BSPvpHudModel::OverflowLineDue(bool bOver, bool bWasOver, float Now, float LastShown, float RearmS)
{
	return bOver && !bWasOver && Now - LastShown >= RearmS;
}

TArray<FBSMenuRect> BSPvpHudModel::PlayersLayout(const TArray<float>& Widths, const FBSMenuRect& R, bool bFromRight, float Gap)
{
	TArray<FBSMenuRect> Out;
	const int32 N = Widths.Num();
	if (N == 0) { return Out; }
	float Total = static_cast<float>(N - 1) * Gap;
	for (const float W : Widths) { Total += W; }
	const float Cap = Total > R.W ? FMath::Max((R.W - static_cast<float>(N - 1) * Gap) / static_cast<float>(N), 0.f) : 1.0e9f;
	float X = bFromRight ? R.Right() : R.X;
	for (const float W : Widths)
	{
		const float Cw = FMath::Min(W, Cap);
		Out.Add(FBSMenuRect{bFromRight ? X - Cw : X, R.Y, Cw, R.H});
		X += bFromRight ? -(Cw + Gap) : Cw + Gap;
	}
	return Out;
}

float BSPvpHudModel::MarkerLeft(float CenterX, float Total, float ViewW, float Pad)
{
	return FMath::Clamp(CenterX - Total * 0.5f, Pad, FMath::Max(ViewW - Pad - Total, Pad));
}

float BSPvpHudModel::MarkerY(float Y, float Half, float StackBottom, float ViewH, float Pad)
{
	const float Top = StackBottom + Pad + Half;
	return FMath::Clamp(Y, Top, FMath::Max(ViewH - Pad - Half, Top));
}

int32 BSPvpHudModel::PressureLevel(const FBSPressureNotches& N, const FBSPvpHudConfig::FGauge& G)
{
	const float Share = static_cast<float>(N.Count) / static_cast<float>(FMath::Max(N.Limit, 1));
	if (N.bOverflowing || N.Over > 0) { return 3; }
	return Share >= G.BeatRatio ? 2 : (Share >= G.WarnRatio ? 1 : 0);
}

// --- Messages ---------------------------------------------------------------------------------------

void FBSPvpFeed::Configure(const FBSPvpHudConfig& InCfg)
{
	Queues.Reset();
	Kinds = InCfg.Kinds;
	FadeS = InCfg.FadeS;
	for (const FBSPvpZoneConfig& Z : InCfg.Zones)
	{
		FQueue& Q = Queues.AddDefaulted_GetRef();
		Q.Zone = Z.Name;
		Q.MaxVisible = FMath::Max(Z.MaxVisible, 1);
		Q.MaxPending = FMath::Max(Z.MaxPending, 0);
	}
}

const FBSPvpKindConfig* FBSPvpFeed::KindOf(const FString& Kind) const
{
	for (const FBSPvpKindConfig& K : Kinds) { if (K.Name == Kind) { return &K; } }
	return nullptr;
}

FBSPvpFeed::FQueue* FBSPvpFeed::QueueOf(const FString& Zone)
{
	for (FQueue& Q : Queues) { if (Q.Zone == Zone) { return &Q; } }
	return nullptr;
}

void FBSPvpFeed::Insert(TArray<FEntry>& List, const FEntry& E)
{
	int32 I = 0;
	while (I < List.Num() && (List[I].Priority != E.Priority ? List[I].Priority > E.Priority : List[I].Serial < E.Serial)) { ++I; }
	List.Insert(E, I);
}

void FBSPvpFeed::Refill(FQueue& Q)
{
	while (Q.Visible.Num() < Q.MaxVisible && Q.Pending.Num() > 0)
	{
		const FEntry First = Q.Pending[0];
		Q.Pending.RemoveAt(0);
		Insert(Q.Visible, First);
	}
}

bool FBSPvpFeed::Push(const FString& Kind, const FString& Title, const FString& Sub, EBSPvpTone Tone, float Seconds)
{
	const FBSPvpKindConfig* K = KindOf(Kind);
	FQueue* Q = K != nullptr ? QueueOf(K->Zone) : nullptr;
	if (Q == nullptr) { return false; }
	FEntry E;
	E.Kind = Kind;
	E.Title = Title;
	E.Sub = Sub;
	E.Tone = Tone;
	E.Priority = K->Priority;
	E.Seconds = Seconds > 0.f ? Seconds : K->Seconds;
	E.Left = E.Seconds;
	E.Serial = ++NextSerial;
	if (Q->Visible.Num() < Q->MaxVisible)
	{
		Insert(Q->Visible, E);
		return true;
	}
	if (E.Priority > Q->Visible.Last().Priority)
	{
		// Plus prioritaire que la dernière ligne : elle cède sa place (elle a déjà été vue)
		Q->Visible.RemoveAt(Q->Visible.Num() - 1);
		Insert(Q->Visible, E);
		return true;
	}
	Insert(Q->Pending, E);
	if (Q->Pending.Num() > Q->MaxPending)
	{
		const int32 Dropped = Q->Pending.Last().Serial;
		Q->Pending.RemoveAt(Q->Pending.Num() - 1);
		return Dropped != E.Serial;
	}
	return true;
}

void FBSPvpFeed::Hold(const FString& Kind, const FString& Title, EBSPvpTone Tone)
{
	const FBSPvpKindConfig* K = KindOf(Kind);
	FQueue* Q = K != nullptr ? QueueOf(K->Zone) : nullptr;
	if (Q == nullptr) { return; }
	for (FEntry& E : Q->Visible) { if (E.Kind == Kind) { E.Title = Title; return; } }
	for (FEntry& E : Q->Pending) { if (E.Kind == Kind) { E.Title = Title; return; } }
	Push(Kind, Title, FString(), Tone);
}

void FBSPvpFeed::RemoveKind(const FString& Kind)
{
	for (FQueue& Q : Queues)
	{
		Q.Visible.RemoveAll([&Kind](const FEntry& E) { return E.Kind == Kind; });
		Q.Pending.RemoveAll([&Kind](const FEntry& E) { return E.Kind == Kind; });
		Refill(Q);
	}
}

void FBSPvpFeed::Tick(float Dt)
{
	for (FQueue& Q : Queues)
	{
		for (FEntry& E : Q.Visible)
		{
			E.Age += Dt;
			if (E.Seconds >= 0.f) { E.Left -= Dt; }
		}
		Q.Visible.RemoveAll([](const FEntry& E) { return E.Seconds >= 0.f && E.Left <= 0.f; });
		Refill(Q);
	}
}

void FBSPvpFeed::Clear()
{
	for (FQueue& Q : Queues)
	{
		Q.Visible.Reset();
		Q.Pending.Reset();
	}
}

const TArray<FBSPvpFeed::FEntry>& FBSPvpFeed::Lines(const FString& Zone) const
{
	for (const FQueue& Q : Queues) { if (Q.Zone == Zone) { return Q.Visible; } }
	return None;
}

int32 FBSPvpFeed::WaitingCount(const FString& Zone) const
{
	for (const FQueue& Q : Queues) { if (Q.Zone == Zone) { return Q.Pending.Num(); } }
	return 0;
}

float FBSPvpFeed::AlphaOf(const FEntry& E) const
{
	if (FadeS <= 0.f) { return 1.f; }
	const float In = FMath::Clamp(E.Age / FadeS, 0.f, 1.f);
	return E.Seconds < 0.f ? In : FMath::Min(In, FMath::Clamp(E.Left / FadeS, 0.f, 1.f));
}

// --- Consignes --------------------------------------------------------------------------------------

void FBSPvpGuide::Configure(const FBSPvpHudConfig& InCfg, const TArray<FString>& SeenFlags)
{
	Hints = InCfg.Hints;
	bEnabled = InCfg.bGuide;
	MinGapS = InCfg.GuideMinGapS;
	SinceS = 1.0e9f;
	Seen.Reset();
	for (const FBSPvpHintConfig& H : Hints) { if (SeenFlags.Contains(FlagOf(H.Id))) { Seen.Add(H.Id); } }
}

bool FBSPvpGuide::IsDone() const { return !bEnabled || Seen.Num() >= Hints.Num(); }

bool FBSPvpGuide::Triggered(const FBSPvpHintConfig& H, const FContext& Ctx)
{
	if (H.When == TEXT("start")) { return Ctx.Clock >= H.AfterS; }
	if (H.When == TEXT("pressure")) { return Ctx.Pressure >= H.At; }
	if (H.When == TEXT("rancune")) { return Ctx.bAffordable; }
	if (H.When == TEXT("forge")) { return Ctx.bForge && Ctx.Clock >= H.AfterS; }
	if (H.When == TEXT("breach_open")) { return Ctx.bBreachOpen; }
	if (H.When == TEXT("miniboss_in")) { return Ctx.bMinibossIn; }
	if (H.When == TEXT("boss")) { return Ctx.bBoss; }
	return H.When == TEXT("sudden") && Ctx.bSudden;
}

const FBSPvpHintConfig* FBSPvpGuide::Tick(float Dt, const FContext& Ctx)
{
	SinceS = FMath::Min(SinceS + Dt, 1.0e9f);
	if (!bEnabled || Ctx.bBusy || SinceS < MinGapS) { return nullptr; }
	for (const FBSPvpHintConfig& H : Hints)
	{
		if (H.Id.IsEmpty() || Seen.Contains(H.Id) || !Triggered(H, Ctx)) { continue; }
		Seen.Add(H.Id);
		SinceS = 0.f;
		return &H;
	}
	return nullptr;
}

// --- État affiché -----------------------------------------------------------------------------------

FBSPvpHud::FBSPvpHud(const FBSPvpHudConfig& InCfg, const FBSMenuTexts& InTexts, const FBSMenuColor& InAlly, const FBSMenuColor& InEnemy, const TArray<FString>& SeenGuides)
	: Cfg(InCfg), Ally(InAlly), Enemy(InEnemy), Texts(&InTexts)
{
	Feed.Configure(Cfg);
	Guide.Configure(Cfg, SeenGuides);
}

FString FBSPvpHud::AffixLabel(const FBSPvpHudFrame& Frame, const FString& Id) const
{
	for (const FBSPvpArg& A : Frame.AffixLabels) { if (A.Key == Id) { return A.Value; } }
	return Id;
}

bool FBSPvpHud::IsAskedByAlly(const FBSPvpMatch& Match) const
{
	const FBSPvpPending& P = Match.Pending(Team);
	return P.bActive && P.BySlot != 0 && P.BySlot != Slot;
}

void FBSPvpHud::OpenMenu(bool bOpen)
{
	if (bOpen && !bMenuOpen) { Family = -1; }
	bMenuOpen = bOpen;
	bAimedCell = false;
}

void FBSPvpHud::OpenFamily(int32 Index)
{
	if (!Families.IsValidIndex(Index)) { return; }
	Family = FamilyCursor = Index;
	bAimedCell = false;
	// La case levée d'abord : la première qu'on peut envoyer
	Cursor = Families[Index].Cells[0];
	for (int32 I = Families[Index].Cells.Num() - 1; I >= 0; --I) { if (Cells[Families[Index].Cells[I]].Entry.bOk) { Cursor = Families[Index].Cells[I]; } }
}

void FBSPvpHud::MoveCursor(int32 Step)
{
	if (Families.Num() == 0) { Cursor = BSPvpHudModel::Cycle(Cursor, Step, Cells.Num()); return; }
	if (!Families.IsValidIndex(Family)) { FamilyCursor = BSPvpHudModel::Cycle(FamilyCursor, Step, Families.Num()); return; }
	const TArray<int32>& Row = Families[Family].Cells;
	for (int32 I = 0; I < Row.Num(); ++I)
	{
		if (Row[I] == Cursor) { Cursor = Row[BSPvpHudModel::Cycle(I, Step, Row.Num())]; return; }
	}
	Cursor = Row[0];
}

void FBSPvpHud::SendSelected(FBSPvpMatch& Match)
{
	if (bMenuOpen && !IsAskedByAlly(Match) && Families.Num() > 0 && Family < 0) { OpenFamily(FamilyCursor); return; }
	SendIndex(Match, Cursor);
}

void FBSPvpHud::PressDigit(FBSPvpMatch& Match, int32 Index)
{
	if (IsListing() || Index < 0) { return; }
	if (IsAskedByAlly(Match) || Families.Num() == 0) { SendIndex(Match, Index); }
	else if (Family < 0) { OpenFamily(Index); }
	else if (Families[Family].Cells.IsValidIndex(Index)) { AimAt(Match, Families[Family].Cells[Index]); }
}

void FBSPvpHud::PressWay(FBSPvpMatch& Match, int32 Way)
{
	if (IsListing() || Families.Num() == 0) { return; }
	if (Family < 0) { OpenFamily(Way); return; }
	const TArray<int32>& Row = Families[Family].Cells;
	// Deux envois seulement : gauche et droite les désignent, haut et bas règlent l'affixe du Champion
	const bool bPair = Row.Num() <= 2;
	if (bPair && (Way == 1 || Way == 3)) { CycleAffix(Way == 1 ? -1 : 1); return; }
	const int32 At = bPair ? Way / 2 : Way;
	if (Row.IsValidIndex(At)) { AimAt(Match, Row[At]); }
}

void FBSPvpHud::AimAt(FBSPvpMatch& Match, int32 Index)
{
	if (bAimedCell && Cursor == Index) { SendIndex(Match, Cursor); return; }
	Cursor = Index;
	bAimedCell = true;
}

bool FBSPvpHud::StepBack()
{
	if (Families.Num() == 0 || Family < 0) { return false; }
	Family = -1;
	bAimedCell = false;
	return true;
}

void FBSPvpHud::CycleAffix(int32 Step)
{
	if (!Cells.IsValidIndex(Cursor)) { return; }
	const TArray<FString>& List = Cells[Cursor].Entry.Affixes;
	for (int32 I = 0; I < List.Num(); ++I)
	{
		if (List[I] == Affix)
		{
			Affix = List[BSPvpHudModel::Cycle(I, Step, List.Num())];
			return;
		}
	}
}

void FBSPvpHud::SendIndex(FBSPvpMatch& Match, int32 Index)
{
	if (IsListing()) { return; }
	if (IsAskedByAlly(Match))
	{
		Match.ConfirmSend(Team, Slot);
		return;
	}
	if (!Cells.IsValidIndex(Index)) { return; }
	Cursor = Index;
	const FString Kind = Cells[Index].Entry.Kind;
	Match.RequestSend(Team, Kind, Cells[Index].Entry.Affixes.Num() > 0 ? Affix : FString(), Slot);
}

void FBSPvpHud::UpdateCells(const FBSPvpMatch& Match, const FBSPvpHudFrame& Frame)
{
	using namespace BSPvpHudImpl;
	const FBSDebordementConfig& Deb = Match.GetSetup().Debordement;
	const FBSPvpMatchConfig& Rules = Match.GetSetup().Match;
	Cells.Reset();
	bAffordable = false;
	TeamWaitS = 0.f;
	const TArray<FBSPvpMenuEntry> Menu = Match.Menu(Team);
	Affix = BSDebordementSends::SendAffix(TEXT("champion"), Affix, Deb);
	for (const FBSPvpMenuEntry& E : Menu)
	{
		FBSPvpMenuCell& Cell = Cells.AddDefaulted_GetRef();
		Cell.Entry = E;
		Cell.Name = SendName(E.Kind);
		for (const FString& Id : E.Affixes) { Cell.AffixLabels.Add(AffixLabel(Frame, Id)); }
		const float Duration = BSPvpFindNamed(Deb.CurseDurations, E.Kind, Rules.GiftFuseS);
		const FString Key = FString(TEXT("pvp.effect.")) + E.Kind;
		Cell.Effect = TrF(Key, {{TEXT("n"), Number(E.Units)}, {TEXT("s"), Number(FMath::TruncToInt(Duration))},
			{TEXT("pct"), Number(FMath::RoundToInt((1.f - Rules.HeavyMoveMult) * 100.f))}, {TEXT("petards"), Number(Deb.GiftPetards)}});
		bAffordable = bAffordable || E.bOk;
		if (E.bOk || E.Reason == EBSPvpRefusal::None) { continue; }
		Cell.Why = Tr(FString(TEXT("pvp.refuse.")) + BSPvpHudModel::ReasonId(E.Reason));
		Cell.OpensInS = E.Reason == EBSPvpRefusal::Locked ? BSPvpHudModel::ReasonWait(E, Clock) : 0.f;
	}
	// La recharge que toutes les cases partagent ; le mini-boss a en plus la sienne, dite sur sa case
	for (int32 I = 0; I < Cells.Num(); ++I) { TeamWaitS = I == 0 ? Cells[I].Entry.CooldownLeft : FMath::Min(TeamWaitS, Cells[I].Entry.CooldownLeft); }
	for (FBSPvpMenuCell& Cell : Cells)
	{
		if (Cell.Entry.Reason == EBSPvpRefusal::Cooldown && Cell.Entry.CooldownLeft > TeamWaitS + 0.5f) { Cell.OpensInS = Cell.Entry.CooldownLeft; }
	}
	Families.Reset();
	for (const FBSPvpHudConfig::FMenu::FFamily& Known : Cfg.Menu.Families)
	{
		FFamily Fam;
		Fam.Id = Known.Id;
		Fam.Name = Known.Id == TEXT("foes") ? BS_TR("Monstres") : (Known.Id == TEXT("curses") ? BS_TR("Malédictions") : BS_TR("Champions"));
		for (const FString& Kind : Known.Kinds)
		{
			for (int32 I = 0; I < Cells.Num(); ++I) { if (Cells[I].Entry.Kind == Kind) { Fam.Cells.Add(I); } }
		}
		if (Fam.Cells.Num() > 0) { Families.Add(Fam); }
	}
	Family = FMath::Min(Family, Families.Num() - 1);
	FamilyCursor = FMath::Clamp(FamilyCursor, 0, FMath::Max(Families.Num() - 1, 0));
	Next = BSPvpHudModel::NextCost(Menu, Clock);
	Cursor = FMath::Clamp(Cursor, 0, FMath::Max(Cells.Num() - 1, 0));
}

void FBSPvpHud::UpdateOverflow()
{
	const bool Now[2] = {Sides[0].Notches.bOverflowing, Sides[1].Notches.bOverflowing};
	for (int32 I = 0; I < 2; ++I)
	{
		if (BSPvpHudModel::OverflowLineDue(Now[I], bOver[I], TimeS, OverShown[I], Cfg.OverflowRearmS))
		{
			OverShown[I] = TimeS;
			if (I == 0) { Feed.Push(TEXT("overflow"), Tr(TEXT("pvp.msg.overflow_line")), FString(), EBSPvpTone::Alert); }
			else { Feed.Push(TEXT("enemy_overflow"), Tr(TEXT("pvp.msg.enemy_overflow")), FString(), EBSPvpTone::Enemy); }
		}
		bOver[I] = Now[I];
	}
}

void FBSPvpHud::UpdateDanger(float Dt)
{
	DangerT -= Dt;
	const bool bLow = Sides[0].Ratio > 0.f && Sides[0].Ratio <= Cfg.DangerHpRatio;
	if ((bOver[0] && DangerT <= 0.f) || (bLow && !bLowWarned))
	{
		DangerT = FMath::Max(Cfg.DangerRepeatS, 1.f);
		if (!Cfg.DangerSound.IsEmpty()) { Sounds.Add(Cfg.DangerSound); }
	}
	bLowWarned = bLow;
	if (!bOver[0]) { DangerT = FMath::Min(DangerT, 0.f); }
}

void FBSPvpHud::OnEvent(const FBSPvpEvent& E, const FBSPvpMatch& Match, const FBSPvpHudFrame& Frame)
{
	using namespace BSPvpHudImpl;
	const bool bMine = E.Team == Team;
	const FBSDebordementConfig& Deb = Match.GetSetup().Debordement;
	switch (E.Type)
	{
	case EBSPvpEventType::BreachesChanged:
		if (E.bOn) { Feed.Push(TEXT("breach_open"), Tr(TEXT("pvp.msg.breach_open"))); }
		else if (E.bWarn) { Feed.Push(TEXT("breach_warn"), TrF(TEXT("pvp.msg.breach_warn"), {{TEXT("s"), Number(FMath::TruncToInt(Deb.BreachWarnS))}})); }
		else { Feed.Push(TEXT("breach_closed"), Tr(TEXT("pvp.msg.breach_closed"))); }
		break;
	case EBSPvpEventType::SuddenDeath:
		Feed.Push(TEXT("sudden"), Tr(TEXT("pvp.msg.sudden")), Tr(TEXT("pvp.msg.sudden_sub")), EBSPvpTone::Alert);
		break;
	case EBSPvpEventType::SendLaunched:
		if (bMine) { Feed.Push(TEXT("send_out"), TrF(TEXT("pvp.msg.send_out"), {{TEXT("send"), SendName(E.Kind)}}), FString(), EBSPvpTone::Ally); }
		else
		{
			if (E.Kind == TEXT("gift")) { Feed.Push(TEXT("gift"), Tr(TEXT("pvp.msg.gift_in")), FString(), EBSPvpTone::Enemy); }
			else if (E.Count > 0 && E.Kind != TEXT("champion") && !E.Kind.StartsWith(TEXT("curse_")) && !BSDebordementSends::SendIsMiniboss(E.Kind, Deb))
			{
				Feed.Push(TEXT("send_in"), TrF(TEXT("pvp.msg.send_in"), {{TEXT("send"), SendName(E.Kind)}, {TEXT("n"), Number(E.Count)}}), FString(), EBSPvpTone::Enemy);
			}
			if (!Cfg.SendInSound.IsEmpty()) { Sounds.Add(Cfg.SendInSound); }
		}
		break;
	case EBSPvpEventType::AffixAnnounced:
		Feed.Push(bMine ? TEXT("send_out") : TEXT("send_in"), TrF(bMine ? TEXT("pvp.msg.champion_out") : TEXT("pvp.msg.champion_in"),
			{{TEXT("send"), SendName(E.Kind)}, {TEXT("affix"), AffixLabel(Frame, E.Text)}}), FString(), bMine ? EBSPvpTone::Ally : EBSPvpTone::Enemy);
		break;
	case EBSPvpEventType::SendResolved:
		if (bMine && !E.bOn && E.Reason != EBSPvpRefusal::Confirm)
		{
			Feed.Push(TEXT("refusal"), TrF(TEXT("pvp.msg.refused"), {{TEXT("send"), SendName(E.Kind)}, {TEXT("reason"), Tr(FString(TEXT("pvp.refuse.")) + BSPvpHudModel::ReasonId(E.Reason))}}));
		}
		break;
	case EBSPvpEventType::MinibossIncoming:
		if (!bMine)
		{
			MinibossAt = Clock;
			MinibossDue = Clock + E.Amount;
		}
		break;
	case EBSPvpEventType::CurseChanged:
		if (bMine && E.bOn) { Feed.Push(TEXT("curse"), TrF(TEXT("pvp.msg.cursed"), {{TEXT("curse"), SendName(E.Kind)}}), FString(), EBSPvpTone::Enemy); }
		break;
	case EBSPvpEventType::GiftExploded:
		if (bMine) { Feed.Push(TEXT("gift"), Tr(TEXT("pvp.msg.gift_exploded")), FString(), EBSPvpTone::Enemy); }
		break;
	case EBSPvpEventType::GiftOpened:
		if (bMine && E.Count == 0) { Feed.Push(TEXT("gift"), TrF(TEXT("pvp.msg.gift_gold"), {{TEXT("n"), Number(FMath::TruncToInt(E.Amount))}}), FString(), EBSPvpTone::Ally); }
		else if (bMine) { Feed.Push(TEXT("gift"), TrF(TEXT("pvp.msg.gift_petards"), {{TEXT("n"), Number(E.Count)}}), FString(), EBSPvpTone::Enemy); }
		break;
	case EBSPvpEventType::BossSpawned:
		// La règle (« l'équipe qui inflige… ») est déjà dans la consigne : l'annonce ne garde que l'événement
		Feed.Push(TEXT("boss"), BSPvpText::Head(TrF(TEXT("pvp.msg.boss_appeared"), {{TEXT("boss"), Frame.BossName}})));
		break;
	case EBSPvpEventType::BossWithdrawn:
		Feed.Push(TEXT("boss"), Tr(TEXT("pvp.msg.boss_withdrew")));
		break;
	case EBSPvpEventType::BossDefeated:
		if (E.Winner == EBSPvpWinner::Nul) { break; }
		if (E.Winner == (Team == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu))
		{
			Feed.Push(TEXT("boss"), TrF(TEXT("pvp.msg.boss_won"), {{TEXT("rancune"), Number(FMath::TruncToInt(E.Amount))}, {TEXT("repair"), Number(FMath::RoundToInt(100.f * E.Extra))}}),
				FString(), EBSPvpTone::Ally);
		}
		else { Feed.Push(TEXT("boss"), Tr(TEXT("pvp.msg.boss_lost")), FString(), EBSPvpTone::Enemy); }
		break;
	case EBSPvpEventType::RancuneGained:
		if (bMine && E.Amount >= 0.5f)
		{
			Gains.Add(FGain{E.Amount, 0.f});
			if (Gains.Num() > 4) { Gains.RemoveAt(0); }
			Pulse = Cfg.Rancune.PulseS;
		}
		break;
	case EBSPvpEventType::FanalHit:
		// Le coup s'entend de près seulement : au loin, c'est cette ligne qui rappelle le joueur chez lui
		if (bMine && TimeS - FanalAlertAt >= Cfg.FanalAlertS)
		{
			FanalAlertAt = TimeS;
			Feed.Push(TEXT("fanal_hit"), Tr(TEXT("pvp.msg.fanal_hit")), FString(), EBSPvpTone::Alert);
			if (!Cfg.DangerSound.IsEmpty()) { Sounds.Add(Cfg.DangerSound); }
		}
		break;
	case EBSPvpEventType::HeroDown:
	{
		const FString Who = NameOf(Frame, E.Slot);
		const FString By = E.Id > 0 ? NameOf(Frame, E.Id) : FString();
		if (E.Id == Slot && E.Slot != Slot)
		{
			Feed.Push(TEXT("ko_mine"), TrF(TEXT("pvp.msg.ko_mine"), {{TEXT("who"), Who}}), FString(), EBSPvpTone::Ally);
			if (!Cfg.KoSound.IsEmpty()) { Sounds.Add(Cfg.KoSound); }
		}
		else if (E.Slot == Slot)
		{
			// Tué par un monstre : son propre K.O. est déjà écrit au centre
			if (!By.IsEmpty()) { Feed.Push(TEXT("ko"), TrF(TEXT("pvp.msg.ko_me"), {{TEXT("by"), By}}), FString(), EBSPvpTone::Enemy); }
		}
		else
		{
			Feed.Push(TEXT("ko"), By.IsEmpty() ? TrF(TEXT("pvp.msg.ko_alone"), {{TEXT("who"), Who}})
				: TrF(TEXT("pvp.msg.ko_other"), {{TEXT("by"), By}, {TEXT("who"), Who}}), FString(), bMine ? EBSPvpTone::Enemy : EBSPvpTone::Ally);
		}
		break;
	}
	case EBSPvpEventType::ItemTaken:
	{
		if (bMine) { break; }
		FTaken* Had = FoeTaken.FindByPredicate([&E](const FTaken& T) { return T.By == E.Slot && T.Id == E.Kind; });
		if (!Had)
		{
			Had = &FoeTaken.AddDefaulted_GetRef();
			Had->By = E.Slot;
			Had->Id = E.Kind;
		}
		Had->Count = FMath::Max(E.Count, 1);
		if (!E.bOn && Frame.Cards && !Frame.Cards->AnswerTo(E.Kind).IsEmpty())
		{
			Feed.Push(TEXT("item"), BSLangue::Show(Frame.Cards->AnswerTo(E.Kind)), BS_SAY("%s a pris : %s · %s : la liste", NameOf(Frame, E.Slot), BSLangue::Show(Frame.Cards->NameOf(E.Kind)), Frame.FoeItemsKey), EBSPvpTone::Enemy);
		}
		break;
	}
	case EBSPvpEventType::ItemMoment:
	{
		const FString Who = NameOf(Frame, E.Slot);
		if (E.bOn || E.Id != Slot || Slot <= 0) { break; }
		if (E.Text == TEXT("slow")) { Feed.Push(TEXT("item_hit"), BS_SAY("%s t’alourdit", Who), FString(), EBSPvpTone::Enemy); }
		else if (E.Text == TEXT("cut")) { Feed.Push(TEXT("item_hit"), BS_SAY("%s fend ton armure", Who), FString(), EBSPvpTone::Enemy); }
		else if (E.Text == TEXT("reap")) { Feed.Push(TEXT("item_hit"), BS_SAY("Coup de grâce de %s", Who), FString(), EBSPvpTone::Enemy); }
		else if (E.Text == TEXT("broken") && !bMine) { Feed.Push(TEXT("item_hit"), BS_TR("Écorce cassée : frappe fort"), FString(), EBSPvpTone::Ally); }
		break;
	}
	case EBSPvpEventType::Decided:
	{
		Feed.Clear();
		bMenuOpen = false;
		if (E.Winner == EBSPvpWinner::Nul) { Feed.Push(TEXT("decided"), Tr(TEXT("pvp.msg.draw"))); break; }
		const bool bWon = E.Winner == (Team == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu);
		// « Leur Fanal est tombé » ne se dit que s'il est tombé : au temps écoulé ou après un abandon, le titre suffit
		const FString Sub = E.Text == TEXT("fanal") ? Tr(bWon ? TEXT("pvp.msg.victory_sub") : TEXT("pvp.msg.defeat_sub")) : FString();
		Feed.Push(TEXT("decided"), Tr(bWon ? TEXT("pvp.msg.victory") : TEXT("pvp.msg.defeat")), Sub, bWon ? EBSPvpTone::Ally : EBSPvpTone::Enemy);
		break;
	}
	default:
		break;
	}
}

FString FBSPvpHud::NameOf(const FBSPvpHudFrame& Frame, int32 InSlot)
{
	for (const FBSPvpHudFrame::FPlayer& P : Frame.Players)
	{
		if (P.Slot == InSlot) { return P.Name; }
	}
	return FString();
}

void FBSPvpHud::Update(float Dt, const FBSPvpMatch& Match, const TArray<FBSPvpEvent>& Events, const FBSPvpHudFrame& Frame)
{
	using namespace BSPvpHudImpl;
	TimeS += Dt;
	Slot = Frame.LocalSlot;
	Team = BSPvpTeams::ForSlot(Slot);
	const EBSPvpTeam Foe = BSDebordementRules::Other(Team);
	Clock = Match.Clock();
	bSudden = Match.IsSudden();
	bBreachOpen = Match.Breach().bOpen;
	bBreachWarn = Match.Breach().bWarn;
	BreachLeft = Match.BreachSecondsLeft();
	NextBoss = bBreachOpen ? -1 : Match.NextBreachBoss();
	bBoss = Match.IsBossAlive();
	BossShare = BSPvpHudModel::BossShare(Match.BossDamage(Team), Match.BossDamage(Foe));
	bBossTouched = Match.BossDamage(Team) + Match.BossDamage(Foe) > 0.f;
	Rancune = Match.RancuneOf(Team);
	MenuKey = Frame.MenuKey;
	bPad = Frame.bPad;
	SendKey = !Frame.SendKey.IsEmpty() ? Frame.SendKey : Tr(Frame.bPad ? TEXT("pvp.key.pad_send") : TEXT("pvp.key.kb_send"));
	bFanalWay = Frame.bFanalWay;
	FanalRad = Frame.FanalRad;
	const float Slide = Cfg.AnnounceSlidePxS * Dt;
	AnnounceBottom += FMath::Clamp(Frame.AnnounceBottom - AnnounceBottom, -Slide, Slide);

	for (int32 I = 0; I < 2; ++I)
	{
		FSide& S = Sides[I];
		const EBSPvpTeam Of = I == 0 ? Team : Foe;
		const float Ratio = Match.FanalRatio(Of);
		S.Flash = FMath::Max(S.Flash - Dt, 0.f);
		if (Ratio < S.Ratio - 0.0005f) { S.Flash = Cfg.Gauge.HitFlashS; }
		S.Ratio = Ratio;
		S.Notches = BSDebordementRules::PressureNotches(Match.WeightedAlive(Of), Match.ThresholdNow(), Match.GetSetup().Debordement);
	}

	for (FGain& G : Gains) { G.Age += Dt; }
	const float Life = Cfg.Rancune.GainS;
	Gains.RemoveAll([Life](const FGain& G) { return G.Age >= Life; });
	Pulse = FMath::Max(Pulse - Dt, 0.f);
	Feed.Tick(Dt);
	for (const FBSPvpEvent& E : Events) { OnEvent(E, Match, Frame); }
	if (!Match.IsFinished())
	{
		UpdateOverflow();
		UpdateDanger(Dt);
	}
	if (MinibossDue >= 0.f)
	{
		if (Clock >= MinibossDue || Match.IsFinished())
		{
			MinibossDue = -1.f;
			Feed.RemoveKind(TEXT("miniboss_in"));
		}
		else { Feed.Hold(TEXT("miniboss_in"), TrF(TEXT("pvp.msg.miniboss_in"), {{TEXT("s"), Number(FMath::Max(FMath::CeilToInt(MinibossDue - Clock), 1))}}), EBSPvpTone::Enemy); }
	}

	UpdateCells(Match, Frame);
	UpdateFoeItems(Dt, Match, Frame);
	FBSPvpGuide::FContext Ctx;
	Ctx.Clock = Clock;
	Ctx.Pressure = Match.Pressure(Team);
	Ctx.bAffordable = bAffordable;
	Ctx.bForge = Frame.bForge;
	Ctx.bBreachOpen = bBreachOpen;
	Ctx.bMinibossIn = Clock - MinibossAt < Cfg.MinibossWindowS;
	Ctx.bBoss = bBoss;
	Ctx.bSudden = bSudden;
	Ctx.bBusy = Match.IsFinished();
	if (const FBSPvpHintConfig* Hint = Guide.Tick(Dt, Ctx))
	{
		Feed.Push(TEXT("guide"), TrF(Hint->Text, {{TEXT("key"), MenuKey}, {TEXT("forge"), Frame.ForgeKey}}), Tr(TEXT("pvp.guide.title")), EBSPvpTone::Ink, Hint->Seconds);
		SeenNow.Add(FBSPvpGuide::FlagOf(Hint->Id));
		if (!Cfg.GuideSound.IsEmpty()) { Sounds.Add(Cfg.GuideSound); }
	}

	// Allié d'abord, puis adversaires ; soi n'y est pas
	Roster.Reset();
	Markers.Reset();
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FBSPvpHero& H : Match.Heroes())
		{
			const bool bAlly = H.Team == Team;
			if (H.Slot == Slot || bAlly != (Pass == 0)) { continue; }
			FRosterRow Row;
			Row.bAlly = bAlly;
			Row.bDown = !H.bAlive;
			Row.Ratio = FMath::Clamp(H.Health / FMath::Max(H.MaxHealth, 1.f), 0.f, 1.f);
			for (const FBSPvpHudFrame::FPlayer& P : Frame.Players)
			{
				if (P.Slot != H.Slot) { continue; }
				Row.Name = P.Name;
				if (P.bOnScreen && H.bAlive) { Markers.Add(FMarker{P.Screen, P.Name, bAlly, Row.Ratio}); }
			}
			Roster.Add(Row);
		}
	}
	CurseChips.Reset();
	for (const FBSPvpCurse& Curse : Match.Curses(Team))
	{
		const float Left = Match.CurseLeft(Team, Curse.Kind);
		if (Left > 0.f) { CurseChips.Add(FChip{Curse.Kind, TrF(TEXT("pvp.hud.curse_chip"), {{TEXT("curse"), SendName(Curse.Kind)}, {TEXT("s"), Number(FMath::CeilToInt(Left))}})}); }
	}

	const FBSPvpPending& P = Match.Pending(Team);
	bConfirm = P.bActive;
	PendingLeft = P.bActive ? FMath::Max(P.Until - Clock, 0.f) : 0.f;
	if (bConfirm)
	{
		const bool bAsk = IsAskedByAlly(Match);
		ConfirmText = TrF(bAsk ? TEXT("pvp.msg.confirm_ask") : TEXT("pvp.msg.confirm_wait"), {{TEXT("send"), SendName(P.Kind)}});
		ConfirmKey = bAsk ? SendKey : FString();
		ConfirmRatio = FMath::Clamp((P.Until - Clock) / FMath::Max(P.Until - P.AskedAt, 0.01f), 0.f, 1.f);
	}
	const float Step = Dt / FMath::Max(Cfg.Menu.OpenS, 0.01f);
	MenuAmount = FMath::Clamp(MenuAmount + (bMenuOpen ? Step : -Step), 0.f, 1.f);
}

void FBSPvpHud::UpdateFoeItems(float Dt, const FBSPvpMatch& Match, const FBSPvpHudFrame& Frame)
{
	// La demande d'un allié n'attend que quelques secondes : elle referme la liste, pour être lue avant d'être acceptée
	const bool bShow = Frame.bFoeItems && !IsAskedByAlly(Match);
	const float Step = bReduceMotion ? 1.f : Dt / 0.12f;
	FoeItemsAmount = FMath::Clamp(FoeItemsAmount + (bShow ? Step : -Step), 0.f, 1.f);
	FoeItems.Reset();
	TArray<FString> Ids;
	for (const FTaken& T : FoeTaken)
	{
		// Deux adversaires peuvent avoir le même objet : une seule parade à lire
		FString Who = NameOf(Frame, T.By);
		if (T.Count > 1) { Who = Who + FString(TEXT(" ×")) + FString::FromInt(T.Count); }
		int32 At = 0;
		while (At < Ids.Num() && Ids[At] != T.Id) { ++At; }
		if (At < Ids.Num()) { FoeItems[At].Who = FoeItems[At].Who + FString(TEXT(", ")) + Who; continue; }
		if (!Frame.Cards) { continue; }
		Ids.Add(T.Id);
		FFoeItem& Line = FoeItems.AddDefaulted_GetRef();
		Line.Who = Who;
		Line.Name = BSLangue::ShowKept(Frame.Cards->NameOf(T.Id));
		Line.Answer = BSLangue::ShowKept(Frame.Cards->AnswerTo(T.Id));
		Line.Emblem = Frame.Cards->EmblemOf(T.Id);
	}
}

TArray<FString> FBSPvpHud::TakeSounds()
{
	const TArray<FString> Out = Sounds;
	Sounds.Reset();
	return Out;
}

TArray<FString> FBSPvpHud::TakeSeenGuides()
{
	const TArray<FString> Out = SeenNow;
	SeenNow.Reset();
	return Out;
}

// --- Vue --------------------------------------------------------------------------------------------

namespace BSPvpHudViewImpl
{
	constexpr float ViewH = IBSPvpCanvas::Height;
	constexpr EBSMenuFont TitleFont = EBSMenuFont::Title;
	constexpr EBSMenuFont Tech = EBSMenuFont::Label;
	constexpr EBSMenuFont Num = EBSMenuFont::Label;

	float Wave(float TimeS, float Hz) { return 0.5f + 0.5f * FMath::Sin(TimeS * 2.f * PI * Hz); }

	/** Partage du boss, sous sa barre et sa jauge de déséquilibre, à toute taille de texte. */
	float CompactTop(const FBSPvpHud& H) { return FMath::Max(H.Cfg.Compact.ShareTopPx, FBSRunHudBoss().Bottom(1.f) + 14.f); }
	/** Envois montrés (et non les familles) : la case choisie s'explique. */
	bool HasDetail(const FBSPvpHud& H) { return H.Families.Num() == 0 || H.Family >= 0; }

	struct FDims { float BarTop, BarH, NotchH, Value, Shape; };
	FDims Dims(const FBSPvpHud& H)
	{
		const FBSPvpHudConfig::FCompact& C = H.Cfg.Compact;
		const FBSPvpHudConfig::FGauge& G = H.Cfg.Gauge;
		return H.bBoss ? FDims{C.BarTopPx, C.BarHPx, C.NotchHPx, C.ValuePx, C.ShapePx} : FDims{G.BarTopPx, G.BarHPx, G.NotchHPx, G.ValuePx, G.ShapePx};
	}

	FString Seconds(const FBSPvpHud& H, float Left) { return H.TrF(TEXT("pvp.hud.seconds"), {{TEXT("s"), FString::FromInt(FMath::CeilToInt(Left))}}); }
	FString PercentText(const FBSPvpHud& H, int32 N) { return H.TrF(TEXT("pvp.hud.percent"), {{TEXT("n"), FString::FromInt(N)}}); }

	float HerseAlpha(const FBSPvpHud& H)
	{
		return (H.bBreachOpen || H.bBreachWarn) ? 0.8f + 0.2f * Wave(H.TimeS, H.Cfg.Clock.WarnPulseHz) : 1.f;
	}

	void DrawVeil(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		// Le bandeau reste lisible sur un ciel clair ; dégradé continu, sans marches
		const float Bottom = BSPvpHudView::StackBottom(C.Width(), H) + 26.f;
		C.RectV(FBSMenuRect{0.f, 0.f, C.Width(), Bottom}, FBSMenuColor{0.f, 0.f, 0.f, H.Cfg.VeilAlpha}, FBSMenuColor{0.f, 0.f, 0.f, 0.f});
	}

	void DrawClock(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpHudConfig::FClock& K = H.Cfg.Clock;
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSMenuRect R = BSPvpHudView::ClockRect(C.Width(), H);
		const float Cx = R.X + R.W * 0.5f;
		const FBSMenuColor Hot = BSPvpDraw::Mix(Pal.Alert, Pal.Ink, 0.25f);
		const FBSMenuColor ClockColor = H.bSudden ? Hot : Pal.Ink;
		const FBSMenuColor RuleColor = H.bSudden ? Pal.Alert.WithA(0.8f) : Pal.Ink.WithA(0.45f);
		const FString ClockText = BSPvpHudModel::ClockText(H.Clock);
		float Y = R.Y;
		if (H.bBreachOpen)
		{
			// Brèche ouverte : son compte à rebours est le seul grand chiffre, l'horloge passe dessous
			const FString Left = Seconds(H, H.BreachLeft);
			const float X = Cx - (K.IconPx + 12.f + C.TextWidth(Left, Num, K.BreachOpenPx)) * 0.5f;
			BSPvpDraw::Glyph(C, TEXT("herse_open"), FBSMenuRect{X, Y + K.BreachOpenPx * 0.34f, K.IconPx, K.IconPx}, Pal.Ink.WithA(HerseAlpha(H)));
			C.Text(X + K.IconPx + 12.f, Y, Left, Num, K.BreachOpenPx, Pal.Ink);
			Y += K.BreachOpenPx * 1.2f;
			BSPvpDraw::Rule(C, Cx, Y, 96.f, RuleColor);
			Y += 8.f;
			C.Text(R.X, Y, ClockText, Num, K.ClockSmallPx, ClockColor.WithA(0.9f), EBSMenuAlign::Center, R.W);
			Y += K.ClockSmallPx * 1.3f;
		}
		else
		{
			C.Text(R.X, Y, ClockText, Num, K.SizePx, ClockColor, EBSMenuAlign::Center, R.W);
			Y += K.SizePx * 1.3f;
			BSPvpDraw::Rule(C, Cx, Y, 96.f, RuleColor);
			Y += 8.f;
			const FString Left = BSPvpHudModel::ClockText(H.BreachLeft);
			const FString Boss = H.NextBoss >= 0 ? H.Tr(TEXT("pvp.hud.boss_sign")) : FString();
			const float LeftW = C.TextWidth(Left, Num, K.BreachPx);
			const float BossW = Boss.IsEmpty() ? 0.f : C.TextWidth(Boss, Tech, K.LabelPx) + 12.f;
			const float X = Cx - (K.IconPx + 10.f + LeftW + BossW) * 0.5f;
			BSPvpDraw::Glyph(C, TEXT("herse"), FBSMenuRect{X, Y + 3.f, K.IconPx, K.IconPx}, Pal.Ink.WithA(HerseAlpha(H)));
			C.Text(X + K.IconPx + 10.f, Y - 2.f, Left, Num, K.BreachPx, Pal.Ink);
			C.Text(X + K.IconPx + 22.f + LeftW, Y + (K.BreachPx - K.LabelPx) * 0.7f, Boss, Tech, K.LabelPx, Pal.Ink);
			Y += K.BreachPx * 1.25f;
		}
		if (H.bSudden) { C.Text(R.X - 60.f, Y + 2.f, H.Tr(TEXT("pvp.hud.sudden_tag")), Tech, K.SuddenPx, Hot, EBSMenuAlign::Center, R.W + 120.f); }
	}

	void DrawCompactLine(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSMenuRect R = BSPvpHudView::ClockRect(C.Width(), H);
		const float Px = H.Cfg.Compact.LinePx;
		const FString Breach = H.bBreachOpen ? Seconds(H, H.BreachLeft) : BSPvpHudModel::ClockText(H.BreachLeft);
		const FString ClockText = BSPvpHudModel::ClockText(H.Clock);
		const float Icon = H.Cfg.Clock.IconPx - 4.f;
		const float Bw = C.TextWidth(Breach, Num, Px);
		const float X = R.X + R.W * 0.5f - (Icon + 46.f + Bw + C.TextWidth(ClockText, Num, Px)) * 0.5f;
		BSPvpDraw::Glyph(C, H.bBreachOpen ? TEXT("herse_open") : TEXT("herse"), FBSMenuRect{X, R.Y + 5.f, Icon, Icon}, Pal.Ink.WithA(HerseAlpha(H)));
		C.Disc(FBSMenuPoint{X + Icon + 28.f + Bw, R.Y + Px * 0.66f}, 2.5f, Pal.Ink.WithA(0.6f));
		C.Text(X + Icon + 10.f, R.Y, Breach, Num, Px, Pal.Ink);
		C.Text(X + Icon + 46.f + Bw, R.Y, ClockText, Num, Px, H.bSudden ? BSPvpDraw::Mix(Pal.Alert, Pal.Ink, 0.25f) : Pal.Ink.WithA(0.85f));
	}

	/** Crémaillère de pression : une dent par monstre, butée après la dernière permise ; pleine = danger. */
	void DrawRack(IBSPvpCanvas& C, const FBSPvpHud& H, int32 Side, const FBSMenuRect& R, const FBSMenuColor& TeamColor)
	{
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSPressureNotches& N = H.Sides[Side].Notches;
		const int32 Total = FMath::Max(N.Total, 1);
		const bool bMine = Side == 0;
		const float Pitch = R.W / static_cast<float>(Total);
		const bool bWide = Pitch > 10.f;
		const float Tooth = FMath::Max(Pitch - (bWide ? 4.f : 2.f), 2.f);
		const float Slant = bWide ? 5.f : 2.f;
		const int32 Level = BSPvpHudModel::PressureLevel(N, H.Cfg.Gauge);
		const float Beat = Level >= 2 ? Wave(H.TimeS, Level == 3 ? H.Cfg.Gauge.OverPulseHz : H.Cfg.Gauge.BeatHz) : 0.f;
		const FBSMenuColor Full = Level == 0 || !bMine ? TeamColor : Pal.Alert; // le rouge n'annonce que son propre danger
		// Plaque pleine : les dents vides se lisent aussi devant un ciel clair
		C.Rect(FBSMenuRect{R.X - 3.f, R.Y - 3.f, R.W + 6.f, R.H + 6.f}, FBSMenuColor{0.03f, 0.025f, 0.02f, 0.92f});
		C.Line(FBSMenuPoint{R.X, R.Bottom() + 1.f}, FBSMenuPoint{R.Right(), R.Bottom() + 1.f}, 2.f, Pal.IronLight);
		for (int32 I = 0; I < Total; ++I)
		{
			const float X = R.X + Pitch * static_cast<float>(bMine ? I : Total - 1 - I) + 1.f;
			const float TopShift = bMine ? Slant : 0.f;
			const float LowShift = bMine ? 0.f : Slant;
			const TArray<FBSMenuPoint> P{FBSMenuPoint{X + TopShift, R.Y}, FBSMenuPoint{X + Tooth + TopShift, R.Y},
				FBSMenuPoint{X + Tooth + LowShift, R.Bottom()}, FBSMenuPoint{X + LowShift, R.Bottom()}};
			if (I >= N.Limit)
			{
				// Dent condamnée par la mort subite : vide, barrée
				C.Fill(P, Pal.IronDark.WithA(0.55f));
				C.Line(P[0], P[2], 1.5f, Pal.IronLight.WithA(0.8f));
			}
			else if (I < N.Filled)
			{
				const FBSMenuColor Top = BSPvpDraw::Mix(Full, Pal.Ink, 0.5f * Beat);
				const FBSMenuColor Low = BSPvpDraw::Mix(Top, Pal.IronDark, 0.28f);
				C.Fill(P, TArray<FBSMenuColor>{Top, Top, Low, Low});
			}
			else
			{
				C.Fill(P, bWide ? Pal.IronDark : BSPvpDraw::Mix(Pal.IronDark, Pal.IronLight, 0.45f));
				if (bWide) { C.Outline(P, 1.f, Pal.IronLight.WithA(0.75f)); }
			}
		}
		const float Stop = FMath::Clamp(bMine ? R.X + Pitch * static_cast<float>(N.Limit) : R.Right() - Pitch * static_cast<float>(N.Limit), R.X + 2.f, R.Right() - 2.f);
		C.Line(FBSMenuPoint{Stop, R.Y - 6.f}, FBSMenuPoint{Stop, R.Bottom() + 6.f}, 5.f, FBSMenuColor{0.f, 0.f, 0.f, 0.8f});
		C.Line(FBSMenuPoint{Stop, R.Y - 6.f}, FBSMenuPoint{Stop, R.Bottom() + 6.f}, 3.f, Pal.Ink);
	}

	void DrawGauge(IBSPvpCanvas& C, const FBSPvpHud& H, int32 Side)
	{
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FDims D = Dims(H);
		const FBSPvpHud::FSide& S = H.Sides[Side];
		const bool bMine = Side == 0;
		const FBSMenuColor TeamColor = bMine ? H.Ally : H.Enemy;
		const FBSMenuRect R = BSPvpHudView::GaugeRect(C.Width(), H, Side);
		const FBSMenuRect Shape{bMine ? R.X : R.Right() - D.Shape, R.Y + 2.f, D.Shape, D.Shape + 2.f};
		BSPvpDraw::TeamShape(C, bMine, Shape, TeamColor);
		// Barre de PV dans le cadre de fer du HUD de combat ; l'adverse se vide en miroir
		const FBSMenuRect Bar{R.X, R.Y + D.BarTop, R.W, D.BarH};
		const FBSMenuRect Inner{Bar.X + 7.f, Bar.Y + 6.f, Bar.W - 14.f, Bar.H - 12.f};
		C.Rect(Inner, FBSMenuColor{0.03f, 0.025f, 0.02f, 0.92f});
		FBSMenuRect Fill = Inner;
		Fill.W = Inner.W * FMath::Clamp(S.Ratio, 0.f, 1.f);
		if (!bMine) { Fill.X = Inner.Right() - Fill.W; }
		const FBSMenuColor Body = BSPvpDraw::Mix(TeamColor, Pal.Ink, 0.6f * S.Flash / FMath::Max(H.Cfg.Gauge.HitFlashS, 0.01f));
		C.RectV(FBSMenuRect{Fill.X, Fill.Y, Fill.W, Fill.H * 0.42f}, BSPvpDraw::Mix(Body, FBSMenuColor{}, 0.32f), BSPvpDraw::Mix(Body, FBSMenuColor{}, 0.08f));
		C.RectV(FBSMenuRect{Fill.X, Fill.Y + Fill.H * 0.42f, Fill.W, Fill.H * 0.58f}, Body, BSPvpDraw::Mix(Body, Pal.IronDark, 0.42f));
		C.NineSlice(TEXT("v3/hp_frame_1x.png"), Bar, 12.f, 6.f, 480.f, 26.f);
		DrawRack(C, H, Side, FBSMenuRect{R.X, Bar.Bottom() + 8.f, R.W, D.NotchH}, TeamColor);
		if (S.Notches.Over > 0)
		{
			const FString Over = H.TrF(TEXT("pvp.hud.over"), {{TEXT("n"), FString::FromInt(S.Notches.Over)}});
			const float X = bMine ? Shape.Right() + 10.f : Shape.X - 10.f - C.TextWidth(Over, Num, D.Value);
			C.Text(X, R.Y - 4.f, Over, Num, D.Value, BSPvpDraw::Mix(bMine ? Pal.Alert : TeamColor, Pal.Ink, 0.15f + 0.25f * Wave(H.TimeS, H.Cfg.Gauge.OverPulseHz)));
		}
		C.Text(R.X, R.Y - 4.f, PercentText(H, BSPvpHudImpl::Percent(S.Ratio)), Num, D.Value, Pal.Ink, bMine ? EBSMenuAlign::Right : EBSMenuAlign::Left, R.W);
	}

	void DrawPlayers(IBSPvpCanvas& C, const FBSPvpHud& H, int32 Side)
	{
		const FBSPvpHudConfig::FPlayers& P = H.Cfg.Players;
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const bool bMine = Side == 0;
		const FString Down = H.Tr(TEXT("pvp.hud.down"));
		TArray<const FBSPvpHud::FRosterRow*> Rows;
		TArray<float> Widths;
		for (const FBSPvpHud::FRosterRow& Row : H.Roster)
		{
			if (Row.bAlly != bMine) { continue; }
			Rows.Add(&Row);
			const FString Label = Row.bDown ? Row.Name + FString(TEXT("  ")) + Down : Row.Name;
			Widths.Add(P.ShapePx + 22.f + C.TextWidth(Label, Tech, P.TextPx));
		}
		const TArray<FBSMenuRect> Rects = BSPvpHudModel::PlayersLayout(Widths, BSPvpHudView::PlayersRect(C.Width(), H, Side), !bMine, P.GapPx);
		const FBSMenuColor DownColor = BSPvpDraw::Mix(Pal.Alert, Pal.Ink, 0.3f);
		for (int32 I = 0; I < Rows.Num(); ++I)
		{
			const FBSPvpHud::FRosterRow& Row = *Rows[I];
			const FBSMenuRect& R = Rects[I];
			const float Up = bMine ? 2.f : 0.f;
			BSPvpDraw::Plate(C, R, 5.f, Pal, 0.9f);
			BSPvpDraw::TeamShape(C, bMine, FBSMenuRect{R.X + 6.f, R.Y + (R.H - P.ShapePx - 2.f) * 0.5f - Up, P.ShapePx, P.ShapePx + 2.f},
				Row.bDown ? DownColor : (bMine ? H.Ally : H.Enemy), Row.bDown);
			const float X = R.X + P.ShapePx + 12.f;
			const float Room = R.Right() - 6.f - X;
			if (bMine)
			{
				const FBSMenuRect Bar{X, R.Bottom() - 6.f, Room, 3.f};
				C.Rect(Bar, FBSMenuColor{0.f, 0.f, 0.f, 0.75f});
				C.Rect(FBSMenuRect{Bar.X, Bar.Y, Bar.W * (Row.bDown ? 1.f : Row.Ratio), Bar.H}, Row.bDown ? Pal.Alert.WithA(0.85f) : H.Ally);
			}
			// À l'étroit, l'état prime sur le nom
			FString Label = Row.Name;
			if (Row.bDown)
			{
				Label = Row.Name + FString(TEXT("  ")) + Down;
				if (C.TextWidth(Label, Tech, P.TextPx) > Room + 0.5f) { Label = Down; }
			}
			else { Label = BSPvpDraw::Fit(C, Tech, Label, P.TextPx, Room + 0.5f); }
			C.Text(X, R.Y + (R.H - P.TextPx * 1.26f) * 0.5f - Up, Label, Tech, P.TextPx, Row.bDown ? DownColor : Pal.Ink);
		}
	}

	void DrawBossShare(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		// Avant le premier coup, 50 / 50 n'apprend rien
		if (!H.bBossTouched) { return; }
		const FBSPvpHudConfig::FShare& B = H.Cfg.Share;
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const float Y = CompactTop(H);
		const FBSMenuRect R{C.Width() * 0.5f - B.WidthPx * 0.5f, Y, B.WidthPx, B.HeightPx};
		const float Cut = R.W * H.BossShare;
		const float A = 1.f;
		C.Rect(R.Grow(2.f), FBSMenuColor{0.f, 0.f, 0.f, 0.8f});
		C.Rect(R, Pal.IronDark.WithA(0.95f));
		const FBSMenuColor Deep = Pal.IronDark;
		C.RectV(FBSMenuRect{R.X, R.Y, Cut - 1.5f, R.H}, H.Ally.WithA(A), BSPvpDraw::Mix(H.Ally, Deep, 0.3f).WithA(A));
		C.RectV(FBSMenuRect{R.X + Cut + 1.5f, R.Y, R.W - Cut - 1.5f, R.H}, H.Enemy.WithA(A), BSPvpDraw::Mix(H.Enemy, Deep, 0.3f).WithA(A));
		const float Mid = R.X + R.W * 0.5f;
		C.Line(FBSMenuPoint{Mid, R.Y - 6.f}, FBSMenuPoint{Mid, R.Bottom() + 6.f}, 2.f, Pal.Ink);
		BSPvpDraw::TeamShape(C, true, FBSMenuRect{R.X - 34.f, Y - 5.f, 22.f, 24.f}, H.Ally);
		BSPvpDraw::TeamShape(C, false, FBSMenuRect{R.Right() + 12.f, Y - 5.f, 22.f, 24.f}, H.Enemy);
		const int32 Mine = FMath::RoundToInt(H.BossShare * 100.f);
		C.Text(R.X - 140.f, Y - 7.f, PercentText(H, Mine), Num, B.TextPx, H.Ally, EBSMenuAlign::Right, 98.f);
		C.Text(R.Right() + 42.f, Y - 7.f, PercentText(H, 100 - Mine), Num, B.TextPx, H.Enemy);
	}

	void DrawMarkers(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpHudConfig::FMarkers& M = H.Cfg.Markers;
		const float Stack = BSPvpHudView::StackBottom(C.Width(), H);
		for (const FBSPvpHud::FMarker& K : H.Markers)
		{
			const FBSMenuColor Color = K.bAlly ? H.Ally : H.Enemy;
			const float Y = BSPvpHudModel::MarkerY(K.At.Y, M.IconPx * 0.5f + 1.f, Stack, ViewH, M.EdgePadPx);
			const float Total = M.IconPx + 8.f + C.TextWidth(K.Name, Tech, M.TextPx);
			const float X = BSPvpHudModel::MarkerLeft(K.At.X, Total, C.Width(), M.EdgePadPx);
			BSPvpDraw::TeamShape(C, K.bAlly, FBSMenuRect{X, Y - M.IconPx * 0.5f - 1.f, M.IconPx, M.IconPx + 2.f}, Color);
			if (H.bBreachOpen && !K.bAlly)
			{
				const float Bx = FMath::Clamp(X + Total * 0.5f - M.BarWPx * 0.5f, M.EdgePadPx, C.Width() - M.EdgePadPx - M.BarWPx);
				const FBSMenuRect Bar{Bx, Y + M.TextPx * 0.62f, M.BarWPx, M.BarHPx};
				C.Rect(Bar.Grow(1.f), FBSMenuColor{0.f, 0.f, 0.f, 0.8f});
				C.Rect(FBSMenuRect{Bar.X, Bar.Y, Bar.W * K.Ratio, Bar.H}, Color);
			}
			C.Text(X + M.IconPx + 8.f, Y - M.TextPx * 0.66f, K.Name, Tech, M.TextPx, Color);
		}
	}

	void DrawRancune(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpHudConfig::FRancune& K = H.Cfg.Rancune;
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSMenuRect R = BSPvpHudView::RancuneRect(C.Width(), H);
		const float P = H.Pulse / FMath::Max(K.PulseS, 0.01f);
		const float Z = FBSPvpVitals::Zoom();
		const FBSMenuRect Inner = BSPvpDraw::Bezel(C, R.Grow(3.f * P));
		const float Wait = BSPvpHudModel::WaitRatio(H.Next);
		const FBSMenuColor Lit = BSPvpDraw::Mix(Pal.Ink, FBSMenuColor{}, 0.4f * P);
		BSPvpDraw::Glyph(C, TEXT("caltrop"), Inner.Grow(-Inner.W * 0.12f), Wait > 0.f ? Lit.WithA(0.3f) : Lit);
		if (Wait > 0.f)
		{
			BSPvpDraw::Sector(C, Inner, Wait, FBSMenuColor{0.f, 0.f, 0.f, 0.62f});
			C.Text(Inner.X, Inner.Y + Inner.H * 0.5f - K.WaitPx * Z * 0.66f, BSPvpHudModel::ClockText(static_cast<float>(FMath::CeilToInt(H.Next.WaitS))), Num, K.WaitPx * Z, Pal.Ink, EBSMenuAlign::Center, Inner.W);
		}
		if (H.bAffordable)
		{
			// Liseré froid : un envoi est payable
			const FBSMenuRect F = R.Grow(-R.W * 0.1f);
			C.Outline(TArray<FBSMenuPoint>{FBSMenuPoint{F.X, F.Y}, FBSMenuPoint{F.Right(), F.Y}, FBSMenuPoint{F.Right(), F.Bottom()}, FBSMenuPoint{F.X, F.Bottom()}}, 2.f, H.Ally.WithA(0.9f));
		}
		const float Kw = BSPvpDraw::KeycapWidth(C, H.MenuKey, K.KeyPx * Z);
		BSPvpDraw::Keycap(C, R.X + (R.W - Kw) * 0.5f, R.Bottom() + 17.f * Z, H.MenuKey, K.KeyPx * Z, Pal, H.bAffordable ? 1.f : 0.55f, H.bAffordable ? &H.Ally : nullptr);
		const float Ax = R.Right() + 14.f * Z;
		const float Ay = R.Y + R.H * 0.5f - K.AmountPx * Z * 0.66f;
		const FString Held = FString::FromInt(FMath::TruncToInt(H.Rancune));
		C.Text(Ax, Ay, Held, Num, K.AmountPx * Z, Lit);
		for (const FBSPvpHud::FGain& G : H.Gains)
		{
			const float T = FMath::Clamp(G.Age / FMath::Max(K.GainS, 0.01f), 0.f, 1.f);
			const FString Text = H.TrF(TEXT("pvp.hud.gain"), {{TEXT("n"), FString::FromInt(FMath::RoundToInt(G.Amount))}});
			C.Text(Ax + C.TextWidth(Held, Num, K.AmountPx * Z) + 16.f * Z, Ay + (8.f - K.GainRisePx * T) * Z, Text, Num, K.GainPx * Z, Pal.Ink.WithA(1.f - T * T));
		}
	}

	/** Malédictions subies, sous le compte de Rancune : au bout de la lame, là où l'œil lit déjà sa vie. */
	void DrawCurses(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpHudConfig::FCurses& K = H.Cfg.Curses;
		const FBSMenuRect V = BSPvpHudView::RancuneRect(C.Width(), H);
		const float Z = FBSPvpVitals::Zoom();
		const float Px = K.TextPx * Z;
		float Width = 0.f;
		for (const FBSPvpHud::FChip& Chip : H.CurseChips) { Width = FMath::Max(Width, C.TextWidth(Chip.Text, Tech, Px) + 46.f * Z); }
		for (int32 I = 0; I < H.CurseChips.Num(); ++I)
		{
			const FBSMenuRect R{V.Right() + (14.f * Z) + (Width + K.SpacingPx) * static_cast<float>(I / 2), V.Bottom() + (10.f + (K.HeightPx + K.SpacingPx) * static_cast<float>(I % 2)) * Z, Width, K.HeightPx * Z};
			BSPvpDraw::Plate(C, R, 5.f, H.Cfg.Pal, 0.9f, &H.Enemy);
			BSPvpDraw::Glyph(C, H.CurseChips[I].Kind, FBSMenuRect{R.X + 7.f * Z, R.Y + (R.H - 22.f * Z) * 0.5f, 22.f * Z, 22.f * Z}, H.Enemy);
			C.Text(R.X + 36.f * Z, R.Y + (R.H - Px * 1.26f) * 0.5f, H.CurseChips[I].Text, Tech, Px, H.Cfg.Pal.Ink);
		}
	}

	constexpr int32 FoeColumn = 8;
	constexpr float FoeRowW = 640.f, FoeRowH = 78.f, FoeHeadH = 52.f, FoePad = 16.f, FoeEmblem = 58.f;

	/** Liste tenue ouverte : emblème, nom et porteur, parade. Fond sombre : elle se lit par-dessus le combat. */
	void DrawFoeItems(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSMenuRect R = BSPvpHudView::FoeItemsRect(C.Width(), H);
		BSPvpDraw::Plate(C, R, 10.f, Pal, 1.f, &H.Enemy);
		BSPvpDraw::TeamShape(C, false, FBSMenuRect{R.X + FoePad, R.Y + 14.f, 20.f, 22.f}, H.Enemy);
		C.Text(R.X + FoePad + 32.f, R.Y + 9.f, BS_TR("Objets adverses"), TitleFont, 26.f, Pal.Ink);
		if (H.FoeItems.Num() == 0)
		{
			C.Text(R.X + FoePad, R.Y + FoeHeadH + 6.f, BS_TR("Aucun objet spécial en face pour l’instant."), Tech, 20.f, Pal.Ink.WithA(0.85f));
			return;
		}
		for (int32 I = 0; I < H.FoeItems.Num(); ++I)
		{
			const FBSPvpHud::FFoeItem& It = H.FoeItems[I];
			const FBSMenuRect Row = BSPvpHudView::FoeItemRow(C.Width(), H, I);
			C.Line(FBSMenuPoint{Row.X, Row.Y}, FBSMenuPoint{Row.Right(), Row.Y}, 1.f, Pal.IronLight.WithA(0.6f));
			if (!It.Emblem.IsEmpty()) { C.Image(It.Emblem, FBSMenuRect{Row.X, Row.Y + (Row.H - FoeEmblem) * 0.5f, FoeEmblem, FoeEmblem}); }
			const float X = Row.X + FoeEmblem + 12.f;
			const float Room = Row.Right() - X;
			const float NameW = C.TextWidth(It.Name, Tech, 21.f);
			C.Text(X, Row.Y + 5.f, It.Name, Tech, 21.f, H.Enemy);
			C.Text(X + NameW + 14.f, Row.Y + 8.f, BSPvpDraw::Fit(C, Tech, It.Who, 17.f, Room - NameW - 14.f), Tech, 17.f, Pal.Ink.WithA(0.75f));
			const TArray<FString> Lines = BSPvpDraw::Wrap(C, Tech, It.Answer, 18.f, Room);
			for (int32 L = 0; L < Lines.Num() && L < 2; ++L) { C.Text(X, Row.Y + 31.f + 22.f * static_cast<float>(L), Lines[L], Tech, 18.f, Pal.Ink); }
		}
	}

	/** Genre du message de fin (hud.json > pvp_hud), dans la zone « alert ». */
	const TCHAR* const VerdictKind = TEXT("decided");

	void DrawMessage(IBSPvpCanvas& C, const FBSPvpHud& H, const FBSPvpZoneConfig& Z, int32 Row, const FBSPvpFeed::FEntry& E)
	{
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const float A = H.Feed.AlphaOf(E);
		const FBSMenuRect R = BSPvpHudView::ZoneRect(C, H, Z.Name, Row);
		const FBSMenuColor Tone = E.Tone == EBSPvpTone::Ally ? H.Ally : (E.Tone == EBSPvpTone::Enemy ? H.Enemy : (E.Tone == EBSPvpTone::Alert ? Pal.Alert : Pal.Ink));
		if (Z.Name == TEXT("alert"))
		{
			// Rare et central : voile fondu aux deux bouts, deux filets de couleur, titre toujours en encre
			const FBSMenuRect V{R.X, R.Y - 10.f, R.W, R.H + 20.f};
			const FBSMenuColor Dark{0.f, 0.f, 0.f, 0.62f * A};
			const float Edge = V.W * 0.3f;
			if (H.IsListing()) { BSPvpDraw::Plate(C, V, 10.f, Pal, A); } // sur la liste : fond plein, deux textes ne se mêlent pas
			else
			{
				C.RectH(FBSMenuRect{V.X, V.Y, Edge, V.H}, Dark.WithA(0.f), Dark);
				C.Rect(FBSMenuRect{V.X + Edge, V.Y, V.W - 2.f * Edge, V.H}, Dark);
				C.RectH(FBSMenuRect{V.Right() - Edge, V.Y, Edge, V.H}, Dark, Dark.WithA(0.f));
			}
			const float Cx = R.X + R.W * 0.5f;
			BSPvpDraw::Rule(C, Cx, V.Y, 380.f, Tone.WithA(A), 2.f);
			BSPvpDraw::Rule(C, Cx, V.Bottom(), 380.f, Tone.WithA(A), 2.f);
			const float Top = E.Sub.IsEmpty() ? R.Y + (R.H - Z.TitlePx * 1.2f) * 0.5f : R.Y + 2.f;
			C.Text(R.X, Top, E.Title, TitleFont, Z.TitlePx, Pal.Ink.WithA(A), EBSMenuAlign::Center, R.W);
			C.Text(R.X, R.Y + Z.TitlePx * 1.22f, E.Sub, Tech, Z.SubPx, Pal.Ink.WithA(0.9f * A), EBSMenuAlign::Center, R.W);
			return;
		}
		if (Z.Name == TEXT("guide"))
		{
			BSPvpDraw::Plate(C, R, 8.f, Pal, A);
			C.Rect(FBSMenuRect{R.X, R.Y + 8.f, 3.f, R.H - 16.f}, Pal.Ink.WithA(0.6f * A));
			C.Text(R.X + 20.f, R.Y + 8.f, BSMenuFormat::Upper(E.Sub), Tech, Z.SubPx, Pal.Ink.WithA(0.7f * A));
			const TArray<FString> Lines = BSPvpDraw::Wrap(C, Tech, E.Title, Z.TitlePx, R.W - 38.f);
			for (int32 I = 0; I < Lines.Num(); ++I)
			{
				C.Text(R.X + 20.f, R.Y + 12.f + Z.SubPx * 1.3f + Z.LinePx * static_cast<float>(I), Lines[I], Tech, Z.TitlePx, Pal.Ink.WithA(A));
			}
			return;
		}
		if (Z.Name == TEXT("feed"))
		{
			if (H.FeedBottom > 0.f && R.Bottom() > H.FeedBottom) { return; }
			const bool bTeam = E.Tone == EBSPvpTone::Ally || E.Tone == EBSPvpTone::Enemy;
			const float Lead = bTeam ? 24.f : 0.f;
			const FString Title = BSPvpDraw::Fit(C, Tech, E.Title, Z.TitlePx, R.W - 30.f - Lead);
			const float Tw = C.TextWidth(Title, Tech, Z.TitlePx);
			const float X = R.Right() - 12.f - Tw;
			const FBSMenuRect Plate{X - 12.f - Lead, R.Y + 1.f, Tw + 24.f + Lead, R.H - 4.f};
			BSPvpDraw::Plate(C, Plate, 5.f, Pal, 0.85f * A);
			C.Rect(FBSMenuRect{Plate.Right() - 3.f, Plate.Y + 4.f, 3.f, Plate.H - 8.f}, Tone.WithA(A));
			if (bTeam) { BSPvpDraw::TeamShape(C, E.Tone == EBSPvpTone::Ally, FBSMenuRect{Plate.X + 8.f, R.Y + (R.H - 20.f) * 0.5f, 16.f, 18.f}, Tone.WithA(A)); }
			C.Text(X - 2.f, R.Y + (R.H - Z.TitlePx * 1.26f) * 0.5f - 1.f, Title, Tech, Z.TitlePx, Pal.Ink.WithA(A));
			return;
		}
		// Ligne courte centrée : Brèches, boss commun, débordement, refus
		const EBSMenuFont Font = Z.Name == TEXT("breach") ? TitleFont : Tech;
		const bool bAlert = E.Tone == EBSPvpTone::Alert;
		const float Lead = bAlert ? 30.f : 0.f;
		// Où aller : une flèche au bout de la ligne, tournée vers son Fanal tant qu'elle reste à l'écran
		const bool bWay = H.bFanalWay && (E.Kind == TEXT("fanal_hit") || E.Kind == TEXT("overflow"));
		const float Tail = bWay ? 58.f : 0.f;
		const float Tw = C.TextWidth(E.Title, Font, Z.TitlePx);
		const FBSMenuRect Plate{R.X + R.W * 0.5f - Tw * 0.5f - 26.f - Lead, R.Y, Tw + 52.f + Lead + Tail, R.H};
		BSPvpDraw::Plate(C, Plate, 8.f, Pal, 0.9f * A);
		if (bWay)
		{
			const float S = FMath::Sin(H.FanalRad);
			const float K = FMath::Cos(H.FanalRad);
			// Elle arrive plus grande et se pose : le coin de l'œil la prend pour un ordre, pas pour un ornement
			const float Big = 1.f + (H.bReduceMotion ? 0.f : 0.3f * FMath::Square(1.f - FMath::Clamp(E.Age / 0.35f, 0.f, 1.f)));
			const FBSMenuPoint Mid{Plate.Right() - 40.f, R.Y + R.H * 0.5f};
			const auto Spot = [&](float Along, float Aside) { return FBSMenuPoint{Mid.X + Big * (S * Along + K * Aside), Mid.Y + Big * (S * Aside - K * Along)}; };
			const TArray<FBSMenuPoint> Head{Spot(18.f, 0.f), Spot(-16.f, 13.f), Spot(-9.f, 0.f), Spot(-16.f, -13.f)};
			C.Outline(Head, 4.f, FBSMenuColor{0.f, 0.f, 0.f, 0.7f * A});
			C.Fill(Head, H.Ally.WithA(A));
		}
		if (bAlert)
		{
			C.Rect(FBSMenuRect{Plate.X + 10.f, Plate.Bottom() - 2.f, Plate.W - 20.f, 2.f}, Pal.Alert.WithA(A));
			BSPvpDraw::TeamShape(C, true, FBSMenuRect{Plate.X + 18.f, R.Y + (R.H - 20.f) * 0.5f, 16.f, 19.f}, H.Ally.WithA(A));
		}
		const FBSMenuColor Ink = (E.Tone == EBSPvpTone::Ally || E.Tone == EBSPvpTone::Enemy) ? Tone : Pal.Ink;
		C.Text(R.X, R.Y + (R.H - Z.TitlePx * 1.26f) * 0.5f, E.Title, Font, Z.TitlePx, Ink.WithA(A), EBSMenuAlign::Center, R.W);
	}

	void DrawMessages(IBSPvpCanvas& C, const FBSPvpHud& H, const TArray<const TCHAR*>& Zones)
	{
		for (const TCHAR* Zone : Zones)
		{
			const TArray<FBSPvpFeed::FEntry>& Lines = H.Feed.Lines(Zone);
			for (int32 I = 0; I < Lines.Num(); ++I)
			{
				if (Lines[I].Kind != VerdictKind) { DrawMessage(C, H, H.Cfg.Zone(Zone), I, Lines[I]); }
			}
		}
	}

	void DrawConfirm(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		if (!H.bConfirm) { return; }
		const FBSPvpHudConfig::FConfirm& K = H.Cfg.Confirm;
		const FBSMenuRect R = BSPvpHudView::ConfirmRect(C, H);
		BSPvpDraw::Plate(C, R, 8.f, H.Cfg.Pal, 1.f, &H.Ally);
		const float Kw = H.ConfirmKey.IsEmpty() ? 0.f : BSPvpDraw::KeycapWidth(C, H.ConfirmKey, K.KeyPx) + 12.f;
		const float Tw = C.TextWidth(H.ConfirmText, Tech, K.TextPx);
		const float X = R.X + R.W * 0.5f - (28.f + Tw + Kw) * 0.5f;
		const float Y = R.Y + (R.H - 6.f - K.TextPx * 1.26f) * 0.5f;
		BSPvpDraw::TeamShape(C, true, FBSMenuRect{X, Y + 3.f, 18.f, 21.f}, H.Ally);
		const FBSMenuRect Bar{R.X + 12.f, R.Bottom() - 8.f, R.W - 24.f, 3.f};
		C.Rect(Bar, FBSMenuColor{0.f, 0.f, 0.f, 0.7f});
		C.Rect(FBSMenuRect{Bar.X, Bar.Y, Bar.W * H.ConfirmRatio, Bar.H}, H.Ally);
		C.Text(X + 28.f, Y, H.ConfirmText, Tech, K.TextPx, H.Cfg.Pal.Ink);
		if (Kw > 0.f) { BSPvpDraw::Keycap(C, X + 40.f + Tw, Y + (K.TextPx * 1.26f - BSPvpDraw::KeycapHeight(K.KeyPx)) * 0.5f, H.ConfirmKey, K.KeyPx, H.Cfg.Pal, 1.f, &H.Ally); }
	}

	/** Touche d'une place du menu : son chiffre, ou sa direction de la croix. */
	FString PlaceKey(const FBSPvpHud& H, int32 Place, int32 Count)
	{
		if (!H.bPad) { return Place < 9 && H.bPickKeys[Place] ? FString::FromInt(Place + 1) : FString(); }
		const TCHAR* const Ways[4] = {TEXT("Croix ←"), TEXT("Croix ↑"), TEXT("Croix →"), TEXT("Croix ↓")};
		const int32 Way = H.Family >= 0 && Count <= 2 ? Place * 2 : Place;
		return H.Families.Num() > 0 && Way < 4 ? FString(Ways[Way]) : FString();
	}

	/** Prix, ou temps avant l'ouverture, centré sur X. */
	void DrawPrice(IBSPvpCanvas& C, const FBSPvpHud& H, float X, float Y, float Px, int32 Price, float OpensInS, float A)
	{
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const bool bShut = OpensInS > 0.f;
		const FString Said = bShut ? BSPvpHudModel::ClockText(static_cast<float>(FMath::CeilToInt(OpensInS))) : FString::FromInt(Price);
		const FBSMenuColor Tone = Pal.Ink.WithA(A * (!bShut && H.Rancune >= static_cast<float>(Price) ? 1.f : 0.62f));
		const float Coin = Px * 0.86f;
		const float Left = X - (Coin + 7.f + C.TextWidth(Said, Num, Px)) * 0.5f;
		BSPvpDraw::Glyph(C, bShut ? TEXT("lock") : TEXT("caltrop"), FBSMenuRect{Left, Y + Px * 0.2f, Coin, Coin}, Tone);
		C.Text(Left + Coin + 7.f, Y, Said, Num, Px, Tone);
	}

	/** Une famille : ce qu'elle contient en icônes, son nom, et à partir de combien. */
	void DrawFamily(IBSPvpCanvas& C, const FBSPvpHud& H, int32 Index)
	{
		const FBSPvpHudConfig::FMenuSize& M = H.Cfg.Menu.At(C.Width());
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSPvpHud::FFamily& Fam = H.Families[Index];
		const FBSMenuRect R = BSPvpHudView::MenuCell(C.Width(), H, Index);
		const bool bSel = Index == H.FamilyCursor;
		int32 Cheap = -1;
		float Opens = 1.0e9f;
		for (const int32 I : Fam.Cells)
		{
			const FBSPvpMenuCell& Cell = H.Cells[I];
			if (Cell.OpensInS > 0.f) { Opens = FMath::Min(Opens, Cell.OpensInS); }
			else { Cheap = Cheap < 0 ? Cell.Entry.Price : FMath::Min(Cheap, Cell.Entry.Price); }
		}
		BSPvpDraw::Plate(C, R, 9.f, Pal, bSel ? 1.f : M.IdleAlpha, bSel ? &H.Ally : nullptr);
		// Les envois qu'elle garde : éclairés s'ils peuvent partir maintenant
		const float Tall = R.H / 150.f;
		const float Side = FMath::Min(40.f * Tall, (R.W - 34.f) / static_cast<float>(Fam.Cells.Num()) - 8.f);
		float X = R.X + R.W * 0.5f - ((Side + 8.f) * static_cast<float>(Fam.Cells.Num()) - 8.f) * 0.5f;
		for (const int32 I : Fam.Cells)
		{
			BSPvpDraw::Glyph(C, H.Cells[I].Entry.Kind, FBSMenuRect{X, R.Y + 47.f * Tall, Side, Side}, H.Cells[I].Entry.bOk ? Pal.Ink : BSPvpDraw::Mix(Pal.IronLight, Pal.Ink, 0.15f));
			X += Side + 8.f;
		}
		const FString Key = PlaceKey(H, Index, H.Families.Num());
		const float Kw = Key.IsEmpty() ? 0.f : BSPvpDraw::Keycap(C, R.X + 10.f, R.Y + 8.f, Key, M.KeyPx, Pal);
		C.Text(R.X + 20.f + Kw, R.Y + 9.f, BSPvpDraw::Fit(C, Tech, Fam.Name, M.NamePx + 2.f, R.W - Kw - 30.f), Tech, M.NamePx + 2.f, Pal.Ink);
		if (Cheap < 0) { DrawPrice(C, H, R.X + R.W * 0.5f, R.Bottom() - M.PricePx * 1.55f, M.PricePx, 0, Opens, 1.f); }
		else { DrawPrice(C, H, R.X + R.W * 0.5f, R.Bottom() - M.PricePx * 1.55f, M.PricePx, Cheap, 0.f, 1.f); }
	}

	/** Un envoi : icône, prix, touche et nom. Pourquoi il est refusé, et ce qu'il fait, s'écrivent au-dessus pour la case choisie. */
	void DrawCell(IBSPvpCanvas& C, const FBSPvpHud& H, int32 Place, int32 Count, int32 Index, float A)
	{
		const FBSPvpHudConfig::FMenuSize& M = H.Cfg.Menu.At(C.Width());
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSPvpMenuCell& Cell = H.Cells[Index];
		const FBSMenuRect R = BSPvpHudView::MenuCell(C.Width(), H, Place);
		const bool bSel = Index == H.Cursor;
		const bool bLit = Cell.Entry.bOk || H.PendingLeft > 0.f;
		BSPvpDraw::Plate(C, R, 9.f, Pal, A * (bSel ? 1.f : M.IdleAlpha), bSel ? &H.Ally : nullptr);
		const FBSMenuRect Icon{R.X + (R.W - M.IconPx) * 0.5f, R.Y + 8.f, M.IconPx, M.IconPx};
		const FBSMenuRect Inner = BSPvpDraw::Bezel(C, Icon, A);
		BSPvpDraw::Glyph(C, Cell.Entry.Kind, Inner.Grow(-Inner.W * 0.08f), (bLit ? Pal.Ink : Pal.IronLight).WithA(A));
		if (H.TeamWaitS <= 0.f && Cell.OpensInS <= 0.f && H.Rancune < static_cast<float>(Cell.Entry.Price))
		{
			// Ce qui manque de Rancune : l'ombre recule du bas vers le haut à mesure qu'elle monte
			const float Short = 1.f - FMath::Clamp(H.Rancune / FMath::Max(static_cast<float>(Cell.Entry.Price), 1.f), 0.f, 1.f);
			C.Rect(FBSMenuRect{Inner.X, Inner.Y, Inner.W, Inner.H * Short}, FBSMenuColor{0.f, 0.f, 0.f, 0.5f * A});
		}
		if (Cell.Entry.bConfirm)
		{
			// Deux écussons : un allié devra dire oui
			BSPvpDraw::TeamShape(C, true, FBSMenuRect{R.Right() - 36.f, R.Y + 10.f, 12.f, 14.f}, H.Ally.WithA(A));
			BSPvpDraw::TeamShape(C, true, FBSMenuRect{R.Right() - 21.f, R.Y + 10.f, 12.f, 14.f}, H.Ally.WithA(A));
		}
		const FString Key = PlaceKey(H, Place, Count);
		if (!Key.IsEmpty()) { BSPvpDraw::Keycap(C, R.X + 8.f, R.Y + 8.f, Key, M.KeyPx, Pal, A); }
		DrawPrice(C, H, R.X + R.W * 0.5f, Icon.Bottom() - 1.f, M.PricePx - 4.f, Cell.Entry.Price, Cell.OpensInS, A);
		// Un nom long se resserre plutôt que de se couper
		const float NamePx = M.NamePx * FMath::Clamp((R.W - 12.f) / FMath::Max(C.TextWidth(Cell.Name, Tech, M.NamePx), 1.f), 0.75f, 1.f);
		C.Text(R.X + 5.f, R.Bottom() - 6.f - M.NamePx * 1.26f + (M.NamePx - NamePx) * 0.6f, Cell.Name, Tech, NamePx, Pal.Ink.WithA(A * (bLit || bSel ? 1.f : 0.7f)), EBSMenuAlign::Center, R.W - 10.f);
	}

	/** La case choisie : nom, touche ou motif du refus, puis ce qu'elle fait ; affixe du Champion. */
	void DrawDetail(IBSPvpCanvas& C, const FBSPvpHud& H, const FBSMenuRect& R)
	{
		if (!H.Cells.IsValidIndex(H.Cursor)) { return; }
		const FBSPvpHudConfig::FMenuSize& M = H.Cfg.Menu.At(C.Width());
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSPvpMenuCell& Cell = H.Cells[H.Cursor];
		const bool bWaiting = H.PendingLeft > 0.f;
		const float X = R.X + 14.f;
		// Écran étroit : une bande basse, l'effet sur deux lignes au plus ; le nom est déjà sur la case
		const bool bLine = R.H < 60.f;
		const float Ty = R.Y + (bLine ? (R.H - M.EffectPx * 1.26f) * 0.5f : 8.f);
		if (!bLine) { C.Text(X, R.Y + 3.f, Cell.Name, TitleFont, M.TitlePx, H.Ally); }
		float Right = R.Right() - 14.f;
		if (H.TeamWaitS > 0.f && Cell.Entry.Reason == EBSPvpRefusal::Cooldown) {} // l'en-tête le dit déjà
		else if (!bWaiting && !Cell.Why.IsEmpty())
		{
			Right -= C.TextWidth(Cell.Why, Tech, M.EffectPx);
			C.Text(Right, Ty, Cell.Why, Tech, M.EffectPx, BSPvpDraw::Mix(Pal.Alert, Pal.Ink, 0.5f));
			Right -= 18.f;
		}
		else if (!bWaiting && !(bLine && Cell.Entry.Affixes.Num() > 0))
		{
			const FString Send = Cell.Entry.bConfirm ? H.Tr(TEXT("pvp.menu.needs_ally")) : H.Tr(TEXT("pvp.menu.hint_send"));
			Right -= C.TextWidth(Send, Tech, M.EffectPx);
			C.Text(Right, Ty, Send, Tech, M.EffectPx, Cell.Entry.bConfirm ? H.Ally : Pal.Ink);
			Right -= 10.f + BSPvpDraw::KeycapWidth(C, H.SendKey, M.KeyPx);
			BSPvpDraw::Keycap(C, Right, R.Y + 7.f, H.SendKey, M.KeyPx, Pal, 1.f, &H.Ally);
			Right -= 18.f;
		}
		float Room = bLine ? Right - X : R.W - 28.f;
		const TArray<FString>& Affixes = Cell.Entry.Affixes;
		if (Affixes.Num() > 0)
		{
			// Sa force, au choix : à droite de l'effet
			constexpr float Step = 34.f;
			FString Label;
			for (int32 I = 0; I < Affixes.Num(); ++I) { if (Affixes[I] == H.Affix) { Label = Cell.AffixLabels[I]; } }
			const bool bKey = H.bAffixKeys || H.bAffixClick;
			const FString Key = H.Tr(H.bAffixKeys ? TEXT("pvp.key.affix") : TEXT("pvp.key.affix_wheel"));
			const float Kw = bKey ? BSPvpDraw::KeycapWidth(C, Key, M.KeyPx) + 10.f : 0.f;
			const float Lw = FMath::Max(C.TextWidth(Label, Tech, M.EffectPx), 100.f);
			const float Block = Kw + Step * static_cast<float>(Affixes.Num()) + Lw + 4.f;
			const float Mid = R.Y + (bLine ? R.H * 0.5f : 62.f);
			float Ax = (bLine ? Right : R.Right() - 14.f) - Block;
			if (bKey) { BSPvpDraw::Keycap(C, Ax, Mid - BSPvpDraw::KeycapHeight(M.KeyPx) * 0.5f, Key, M.KeyPx, Pal); }
			Ax += Kw;
			for (int32 I = 0; I < Affixes.Num(); ++I)
			{
				const bool bOn = Affixes[I] == H.Affix;
				const FBSMenuRect G{Ax + Step * static_cast<float>(I), Mid - 14.f, 28.f, 28.f};
				BSPvpDraw::Glyph(C, Affixes[I], G, bOn ? Pal.Ink : Pal.IronLight);
				if (bOn) { C.Rect(FBSMenuRect{G.X, G.Bottom() + 3.f, G.W, 2.f}, H.Ally); }
			}
			C.Text(Ax + Step * static_cast<float>(Affixes.Num()) + 4.f, Mid - M.EffectPx * 0.66f, Label, Tech, M.EffectPx, H.Ally);
			Room -= Block + 18.f;
		}
		if (bLine)
		{
			const TArray<FString> Two = BSPvpDraw::Wrap(C, EBSMenuFont::Body, Cell.Effect, M.EffectPx, Room);
			const int32 Shown = FMath::Min(Two.Num(), 2);
			const float Step = M.EffectPx * 1.2f;
			for (int32 I = 0; I < Shown; ++I)
			{
				const FString Line = I + 1 < Shown || Two.Num() <= 2 ? Two[I] : BSPvpDraw::Fit(C, EBSMenuFont::Body, Two[I] + TEXT(" ") + Two[I + 1], M.EffectPx, Room);
				C.Text(X, R.Y + (R.H - Step * static_cast<float>(Shown)) * 0.5f + Step * static_cast<float>(I), Line, EBSMenuFont::Body, M.EffectPx, Pal.Ink);
			}
			return;
		}
		const TArray<FString> Lines = BSPvpDraw::Wrap(C, EBSMenuFont::Body, Cell.Effect, M.EffectPx, Room);
		for (int32 I = 0; I < Lines.Num() && I < 2; ++I) { C.Text(X, R.Y + 39.f + M.EffectPx * 1.25f * static_cast<float>(I), Lines[I], EBSMenuFont::Body, M.EffectPx, Pal.Ink); }
	}

	/** Menu d'envois : un seul bloc à gauche du héros. En-tête (où on est, recharge commune), case choisie, puis les choix. */
	void DrawSends(IBSPvpCanvas& C, const FBSPvpHud& H)
	{
		const FBSPvpHudConfig::FMenuSize& M = H.Cfg.Menu.At(C.Width());
		const FBSPvpPalette& Pal = H.Cfg.Pal;
		const FBSMenuRect B = BSPvpHudView::MenuBounds(C.Width(), H);
		const bool bDetail = HasDetail(H);
		BSPvpDraw::Plate(C, FBSMenuRect{B.X, B.Y, B.W, M.HeadHPx + (bDetail ? M.DetailHPx : 0.f)}, 9.f, Pal);
		const float Ty = B.Y + (M.HeadHPx - M.EffectPx * 1.26f) * 0.5f;
		const float CapY = B.Y + (M.HeadHPx - BSPvpDraw::KeycapHeight(M.KeyPx)) * 0.5f;
		float X = B.X + 14.f;
		if (H.Families.IsValidIndex(H.Family))
		{
			const FString Back = H.Tr(H.bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub"));
			X += BSPvpDraw::Keycap(C, X, CapY, Back, M.KeyPx, Pal) + 12.f;
			C.Text(X, Ty, H.Families[H.Family].Name, Tech, M.EffectPx + 1.f, Pal.Ink.WithA(0.85f));
		}
		else { C.Text(X, Ty, BS_TR("Envoyer chez eux"), Tech, M.EffectPx + 1.f, Pal.Ink); }
		if (H.TeamWaitS > 0.f)
		{
			// Une fois pour toutes les cases
			const FString Wait = H.Tr(TEXT("pvp.refuse.cooldown")) + FString(TEXT("  ")) + BSPvpHudModel::ClockText(static_cast<float>(FMath::CeilToInt(H.TeamWaitS)));
			C.Text(B.X, Ty, Wait, Tech, M.EffectPx + 1.f, BSPvpDraw::Mix(Pal.Alert, Pal.Ink, 0.5f), EBSMenuAlign::Right, B.W - 14.f);
		}
		if (bDetail)
		{
			C.Rect(FBSMenuRect{B.X + 10.f, B.Y + M.HeadHPx - 1.f, B.W - 20.f, 1.f}, Pal.IronLight.WithA(0.6f));
			DrawDetail(C, H, FBSMenuRect{B.X, B.Y + M.HeadHPx, B.W, M.DetailHPx});
			const float A = H.PendingLeft > 0.f ? M.WaitingAlpha : 1.f;
			if (H.Families.IsValidIndex(H.Family))
			{
				const TArray<int32>& Row = H.Families[H.Family].Cells;
				for (int32 I = 0; I < Row.Num(); ++I) { DrawCell(C, H, I, Row.Num(), Row[I], A); }
			}
			else { for (int32 I = 0; I < H.Cells.Num(); ++I) { DrawCell(C, H, I, H.Cells.Num(), I, A); } }
			return;
		}
		for (int32 I = 0; I < H.Families.Num(); ++I) { DrawFamily(C, H, I); }
	}
}

FBSMenuRect BSPvpHudView::GaugeRect(float W, const FBSPvpHud& Hud, int32 Side)
{
	const BSPvpHudViewImpl::FDims D = BSPvpHudViewImpl::Dims(Hud);
	const float H = D.BarTop + D.BarH + 8.f + D.NotchH + 2.f;
	const float Cx = W * 0.5f;
	if (Hud.bBoss)
	{
		// Contre la barre du boss, sans entrer dans la place de la série du HUD de combat
		const FBSPvpHudConfig::FCompact& C = Hud.Cfg.Compact;
		const float Gw = FMath::Clamp(Cx - C.BossHalfPx - C.GaugeGapPx - C.LeftReservePx, C.GaugeMinPx, C.GaugeMaxPx);
		return FBSMenuRect{Side == 0 ? Cx - C.BossHalfPx - C.GaugeGapPx - Gw : Cx + C.BossHalfPx + C.GaugeGapPx, C.GaugeTopPx, Gw, H};
	}
	const FBSPvpHudConfig::FGauge& G = Hud.Cfg.Gauge;
	return FBSMenuRect{Side == 0 ? Cx - G.GapPx - G.WidthPx : Cx + G.GapPx, Hud.Cfg.TopPx, G.WidthPx, H};
}

FBSMenuRect BSPvpHudView::PlayersRect(float W, const FBSPvpHud& Hud, int32 Side)
{
	const FBSPvpHudConfig::FPlayers& P = Hud.Cfg.Players;
	const FBSMenuRect G = GaugeRect(W, Hud, Side);
	const float Pw = Hud.bBoss && Side == 1 ? FMath::Max(G.W, P.CompactMinPx) : G.W;
	return FBSMenuRect{G.X, G.Bottom() + P.GapYPx, Pw, P.HeightPx};
}

FBSMenuRect BSPvpHudView::ClockRect(float W, const FBSPvpHud& Hud)
{
	const float Gap = Hud.Cfg.Gauge.GapPx;
	if (Hud.bBoss) { return FBSMenuRect{W * 0.5f - Gap, BSPvpHudViewImpl::CompactTop(Hud) + Hud.Cfg.Compact.LineTopPx - Hud.Cfg.Compact.ShareTopPx, Gap * 2.f, 34.f}; }
	return FBSMenuRect{W * 0.5f - Gap + 8.f, Hud.Cfg.TopPx - 8.f, Gap * 2.f - 16.f, Hud.Cfg.Clock.HeightPx};
}

float BSPvpHudView::StackBottom(float W, const FBSPvpHud& Hud)
{
	return FMath::Max(ClockRect(W, Hud).Bottom(), FMath::Max(PlayersRect(W, Hud, 0).Bottom(), PlayersRect(W, Hud, 1).Bottom()));
}

FBSMenuRect BSPvpHudView::RancuneRect(float W, const FBSPvpHud&) { return FBSPvpVitals::Slot(W, 3); }

FBSMenuRect BSPvpHudView::MenuBounds(float W, const FBSPvpHud& Hud)
{
	const FBSPvpHudConfig::FMenuSize& M = Hud.Cfg.Menu.At(W);
	const float Bottom = IBSPvpCanvas::Height - M.BottomPx;
	const float Rows = static_cast<float>(Hud.Families.Num() > 0 ? 1 : FMath::Max((Hud.Cells.Num() + 3) / 4, 1));
	const float High = M.HeadHPx + (BSPvpHudViewImpl::HasDetail(Hud) ? M.DetailHPx : 0.f) + (M.CellHPx + M.GapPx) * Rows;
	// À gauche du héros ; sur un écran très large, il ne s'éloigne pas du regard
	return FBSMenuRect{FMath::Max(M.LeftPx, W * 0.5f - 912.f), Bottom - High, M.WidthPx, High};
}

FBSMenuRect BSPvpHudView::MenuCell(float W, const FBSPvpHud& Hud, int32 Index)
{
	const FBSPvpHudConfig::FMenuSize& M = Hud.Cfg.Menu.At(W);
	const FBSMenuRect B = MenuBounds(W, Hud);
	const int32 Row = !BSPvpHudViewImpl::HasDetail(Hud) ? FMath::Max(Hud.Families.Num(), 1) : 4;
	const float Cw = (B.W - M.GapPx * static_cast<float>(Row - 1)) / static_cast<float>(Row);
	const float Lines = static_cast<float>(Hud.Families.Num() > 0 ? 1 : FMath::Max((Hud.Cells.Num() + 3) / 4, 1));
	const float Top = B.Bottom() - M.CellHPx * Lines - M.GapPx * (Lines - 1.f);
	return FBSMenuRect{B.X + (Cw + M.GapPx) * static_cast<float>(Index % Row), Top + (M.CellHPx + M.GapPx) * static_cast<float>(Index / Row), Cw, M.CellHPx};
}

FBSMenuRect BSPvpHudView::ZoneRect(const IBSPvpCanvas& C, const FBSPvpHud& Hud, const FString& Zone, int32 Row)
{
	const FBSPvpZoneConfig& Z = Hud.Cfg.Zone(Zone);
	const float W = C.Width();
	const float Stack = StackBottom(W, Hud);
	const float Line = Z.LinePx * static_cast<float>(Row);
	if (Zone == TEXT("feed"))
	{
		// Écran étroit ou boss : le fil passe sous la jauge adverse au lieu de la couvrir
		const float Left = W - Z.RightPx - Z.WidthPx;
		const bool bUnder = Hud.bBoss || Left < GaugeRect(W, Hud, 1).Right() + 10.f;
		return FBSMenuRect{Left, (bUnder ? FMath::Max(Z.TopPx, Stack + 10.f) : Z.TopPx) + Line, Z.WidthPx, Z.LinePx};
	}
	if (Zone == TEXT("refusal"))
	{
		if (Hud.BandTop > 0.f) { return FBSMenuRect{W * 0.5f - Z.WidthPx * 0.5f, Hud.BandTop - Z.LinePx - 6.f, Z.WidthPx, Z.LinePx}; }
		// Au-dessus de la lame, à droite du milieu : jamais sur le héros ni sur le menu d'envois
		const FBSMenuRect Life = FBSPvpVitals::Block(W);
		return FBSMenuRect{Life.X, Life.Y - Z.LinePx - 6.f, FMath::Min(Z.WidthPx, W - Life.X - 12.f), Z.LinePx};
	}
	if (Zone == TEXT("guide"))
	{
		int32 Count = 1;
		const TArray<FBSPvpFeed::FEntry>& Lines = Hud.Feed.Lines(Zone);
		if (Lines.IsValidIndex(Row)) { Count = FMath::Max(BSPvpDraw::Wrap(C, EBSMenuFont::Label, Lines[Row].Title, Z.TitlePx, Z.WidthPx - 38.f).Num(), 1); }
		return FBSMenuRect{Z.LeftPx, Z.TopPx, Z.WidthPx, 24.f + Z.SubPx * 1.3f + Z.LinePx * static_cast<float>(Count)};
	}
	// Le bandeau du haut et les annonces du HUD de combat poussent les zones centrales vers le bas
	const float Base = Hud.Cfg.Zone(TEXT("breach")).TopPx;
	float Push = FMath::Max(Stack + 14.f - Base, 0.f);
	if (Hud.AnnounceBottom > 0.f) { Push = FMath::Max(Push, Hud.AnnounceBottom + 8.f - Base); }
	return FBSMenuRect{W * 0.5f - Z.WidthPx * 0.5f, Z.TopPx + Push + Line, Z.WidthPx, Z.LinePx};
}

FBSMenuRect BSPvpHudView::ConfirmRect(const IBSPvpCanvas& C, const FBSPvpHud& Hud)
{
	const FBSPvpHudConfig::FConfirm& K = Hud.Cfg.Confirm;
	const FBSMenuRect Under = ZoneRect(C, Hud, TEXT("refusal"), 0);
	return FBSMenuRect{Under.X + (Under.W - K.WidthPx) * 0.5f, Under.Y - K.HeightPx - 6.f, K.WidthPx, K.HeightPx};
}

FBSMenuRect BSPvpHudView::FoeItemsRect(float W, const FBSPvpHud& Hud)
{
	using namespace BSPvpHudViewImpl;
	const int32 N = FMath::Max(Hud.FoeItems.Num(), 1);
	const float Columns = N > FoeColumn ? 2.f : 1.f;
	const float Pw = Columns * FoeRowW + (Columns + 1.f) * FoePad;
	return FBSMenuRect{(W - Pw) * 0.5f, StackBottom(W, Hud) + 24.f, Pw, FoeHeadH + FoeRowH * static_cast<float>(FMath::Min(N, FoeColumn)) + FoePad * 0.5f};
}

FBSMenuRect BSPvpHudView::FoeItemRow(float W, const FBSPvpHud& Hud, int32 Index)
{
	using namespace BSPvpHudViewImpl;
	const FBSMenuRect R = FoeItemsRect(W, Hud);
	return FBSMenuRect{R.X + FoePad + (FoeRowW + FoePad) * static_cast<float>(Index / FoeColumn), R.Y + FoeHeadH + FoeRowH * static_cast<float>(Index % FoeColumn), FoeRowW, FoeRowH};
}

void BSPvpHudView::Draw(IBSPvpCanvas& C, const FBSPvpHud& Hud)
{
	using namespace BSPvpHudViewImpl;
	const float Seen = BSComfort::Get().HudOpacity;
	C.SetDim(Seen);
	DrawMarkers(C, Hud);
	DrawVeil(C, Hud);
	if (Hud.bBoss)
	{
		DrawBossShare(C, Hud);
		DrawCompactLine(C, Hud);
	}
	else { DrawClock(C, Hud); }
	for (int32 Side = 0; Side < 2; ++Side)
	{
		DrawGauge(C, Hud, Side);
		DrawPlayers(C, Hud, Side);
	}
	DrawRancune(C, Hud);
	DrawCurses(C, Hud);
	if (Hud.FoeItemsAmount > 0.01f)
	{
		// Tenue ouverte, elle prend la place des astuces et du menu d'envois ; les alertes passent par-dessus
		C.SetDim(1.f); // un panneau ouvert se lit en plein
		C.SetLayer(Hud.FoeItemsAmount, (1.f - Hud.FoeItemsAmount) * 12.f);
		DrawFoeItems(C, Hud);
		C.SetDim(Seen);
		DrawMessages(C, Hud, {TEXT("breach"), TEXT("feed"), TEXT("refusal"), TEXT("alert")});
		C.Flush();
		C.SetDim(1.f);
		return;
	}
	if (Hud.MenuAmount > 0.01f && Hud.Cells.Num() > 0)
	{
		C.SetDim(1.f);
		C.SetLayer(Hud.MenuAmount, (1.f - Hud.MenuAmount) * 20.f);
		DrawSends(C, Hud);
		C.SetDim(Seen);
	}
	DrawMessages(C, Hud, {TEXT("breach"), TEXT("feed"), TEXT("refusal"), TEXT("guide"), TEXT("alert")});
	C.SetDim(1.f); // un allié attend une réponse
	DrawConfirm(C, Hud);
	C.Flush();
}

void BSPvpHudView::DrawVerdict(IBSPvpCanvas& C, const FBSPvpHud& Hud)
{
	using namespace BSPvpHudViewImpl;
	C.SetLayer(1.f, 0.f);
	const TArray<FBSPvpFeed::FEntry>& Lines = Hud.Feed.Lines(TEXT("alert"));
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		if (Lines[I].Kind == VerdictKind) { DrawMessage(C, Hud, Hud.Cfg.Zone(TEXT("alert")), I, Lines[I]); }
	}
	C.Flush();
}
