#include "PvP/BSPvpEnd.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSPvpEndImpl
{
	constexpr FBSMenuColor Ink{0.929f, 0.902f, 0.839f, 1.f};
	constexpr FBSMenuColor InkDim{0.71f, 0.678f, 0.62f, 1.f};
	constexpr FBSMenuColor GoldLight{0.886f, 0.8f, 0.592f, 1.f};
	constexpr FBSMenuColor IronDark{0.067f, 0.063f, 0.059f, 1.f};
	constexpr FBSMenuColor Rust{0.643f, 0.278f, 0.227f, 1.f};
	constexpr float Line = 1.26f;
	constexpr float Pad = 20.f;
	constexpr float Gap = 8.f;
	constexpr float RowGap = 14.f;
	/** Marge du bas, et bord gauche des héros à partir du centre (places de pvp_fin.json). */
	constexpr float EdgePx = 14.f;
	constexpr float StagePx = 215.f;
	constexpr float TableQuietS = 0.3f;

	/** Les deux lignes d'un en-tête (« Dégâts\naux héros »). */
	void Split(const FString& Text, FString& A, FString& B)
	{
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			if (Text.Mid(I, 1) == FString(TEXT("\n"))) { A = Text.Mid(0, I); B = Text.Mid(I + 1, Text.Len() - I - 1); return; }
		}
		A = FString();
		B = Text;
	}

	const TCHAR* ColumnKey(int32 Column)
	{
		static const TCHAR* Keys[] = {TEXT("pvp.end.col_hero_damage"), TEXT("pvp.end.col_kos"), TEXT("pvp.end.col_deaths"), TEXT("pvp.end.col_fanal_damage"), TEXT("pvp.end.col_kills")};
		return Keys[Column];
	}
	int32 Whole(float V) { return FMath::TruncToInt(V); }
}

EBSPvpEndResult BSPvpEndModel::ResultFor(EBSPvpWinner Winner, EBSPvpTeam Local)
{
	if (Winner != EBSPvpWinner::Rouge && Winner != EBSPvpWinner::Bleu) { return EBSPvpEndResult::Draw; }
	return (Winner == EBSPvpWinner::Rouge) == (Local == EBSPvpTeam::Rouge) ? EBSPvpEndResult::Won : EBSPvpEndResult::Lost;
}

FString BSPvpEndModel::TitleKey(EBSPvpEndResult Result)
{
	return Result == EBSPvpEndResult::Won ? TEXT("pvp.end.title.won") : (Result == EBSPvpEndResult::Lost ? TEXT("pvp.end.title.lost") : TEXT("pvp.end.title.draw"));
}

FString BSPvpEndModel::ReasonKey(EBSPvpEndResult Result, const FString& Reason)
{
	if (Reason == TEXT("fanal") || Reason == TEXT("timeout"))
	{
		return FString(TEXT("pvp.end.reason.")) + Reason + FString(Result == EBSPvpEndResult::Won ? TEXT("_won") : (Result == EBSPvpEndResult::Lost ? TEXT("_lost") : TEXT("_draw")));
	}
	return Reason == TEXT("abandon") || Reason == TEXT("abandoned") ? TEXT("pvp.end.reason.abandoned") : TEXT("pvp.end.reason.other");
}

void BSPvpEndModel::FanalTexts(float RatioA, float RatioB, FString& OutA, FString& OutB)
{
	const float A = FMath::Clamp(RatioA, 0.f, 1.f) * 100.f;
	const float B = FMath::Clamp(RatioB, 0.f, 1.f) * 100.f;
	const int32 Ia = A > 0.f ? FMath::Max(1, FMath::RoundToInt(A)) : 0;
	const int32 Ib = B > 0.f ? FMath::Max(1, FMath::RoundToInt(B)) : 0;
	const bool bTie = Ia == Ib && FMath::Abs(A - B) > 0.0005f;
	OutA = bTie ? BSMenuFormat::OneDecimal(A) : FString::FromInt(Ia);
	OutB = bTie ? BSMenuFormat::OneDecimal(B) : FString::FromInt(Ib);
}

void BSPvpEndModel::MarkBest(TArray<FBSPvpEndPlayer>& Players)
{
	for (int32 Col = 0; Col < FBSPvpEndPlayer::Columns; ++Col)
	{
		int32 High = 0;
		int32 Low = 0;
		for (int32 I = 0; I < Players.Num(); ++I)
		{
			High = I == 0 ? Players[I].Values[Col] : FMath::Max(High, Players[I].Values[Col]);
			Low = I == 0 ? Players[I].Values[Col] : FMath::Min(Low, Players[I].Values[Col]);
		}
		const int32 Best = Col == static_cast<int32>(EBSPvpEndColumn::Deaths) ? Low : High;
		for (FBSPvpEndPlayer& P : Players) { P.bBest[Col] = High > 0 && P.Values[Col] == Best; }
	}
}

FBSPvpEndData BSPvpEndModel::Gather(const FBSPvpMatch& Match, const TArray<FBSPvpEndPlayer>& Players, int32 LocalSlot)
{
	using namespace BSPvpEndImpl;
	const EBSPvpTeam Local = BSPvpTeams::ForSlot(LocalSlot);
	const EBSPvpTeam Order[2] = {Local, BSDebordementRules::Other(Local)};
	FBSPvpEndData D;
	D.Result = ResultFor(Match.GetWinner(), Local);
	D.ReasonId = Match.GetEndReason();
	D.bSudden = Match.IsSudden();
	D.TimeS = Match.Clock();
	TArray<FBSPvpEndPlayer> All = Players;
	for (FBSPvpEndPlayer& P : All)
	{
		const auto& S = Match.Stats().Player(P.Slot);
		P.bLocal = P.Slot == LocalSlot;
		P.Values[static_cast<int32>(EBSPvpEndColumn::HeroDamage)] = Whole(static_cast<float>(S.HeroDamage));
		P.Values[static_cast<int32>(EBSPvpEndColumn::Kos)] = Whole(static_cast<float>(S.Kos));
		P.Values[static_cast<int32>(EBSPvpEndColumn::Deaths)] = Whole(static_cast<float>(S.Deaths));
		P.Values[static_cast<int32>(EBSPvpEndColumn::FanalDamage)] = Whole(static_cast<float>(S.FanalDamage));
	}
	All.Sort([](const FBSPvpEndPlayer& A, const FBSPvpEndPlayer& B) { return A.Slot < B.Slot; });
	MarkBest(All);
	for (int32 I = 0; I < 2; ++I)
	{
		FBSPvpEndTeam& T = D.Teams[I];
		const auto& S = Match.Stats().Team(Order[I]);
		T.bWon = Match.GetWinner() == (Order[I] == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu);
		T.Fanal = FMath::Clamp(Match.FanalRatio(Order[I]), 0.f, 1.f);
		T.Spent = Whole(static_cast<float>(S.Spent));
		T.Sends = Whole(static_cast<float>(S.Sends));
		T.Bosses = Whole(static_cast<float>(S.Bosses));
		for (const FBSPvpEndPlayer& P : All) { if (BSPvpTeams::ForSlot(P.Slot) == Order[I]) { T.Players.Add(P); } }
	}
	FanalTexts(D.Teams[0].Fanal, D.Teams[1].Fanal, D.Teams[0].FanalText, D.Teams[1].FanalText);
	return D;
}

float BSPvpEndModel::OpenDelay(const FString& Reason, float DelayS, float CollapseS)
{
	constexpr float BreathS = 0.4f; // la poussière retombe avant la coupe
	if (Reason != TEXT("fanal")) { return DelayS; }
	const float Fall = CollapseS <= SlowS * SlowK ? CollapseS / SlowK : SlowS + CollapseS - SlowS * SlowK;
	return FMath::Max(DelayS, Fall + BreathS);
}

bool BSPvpEndModel::Unlocked(float Age, float SincePress, float Lock, float Quiet, float MaxLock)
{
	return Age >= FMath::Max(Lock, 0.f) && (Age >= MaxLock || SincePress >= Quiet);
}

FBSPvpEndConfig FBSPvpEndConfig::Load(const IBSPvpNumbers& Hud)
{
	FBSPvpEndConfig C;
	const FString Root = TEXT("pvp_menus.end.");
	const auto F = [&Hud](const FString& Key, float& InOut) { double V = 0.0; if (Hud.Number(Key, V)) { InOut = static_cast<float>(V); } };
	const auto S = [&Hud, &Root](const TCHAR* Key, FString& InOut) { FString V; if (Hud.Text(Root + FString(Key), V)) { InOut = V; } };
	F(Root + TEXT("delay_s"), C.DelayS);
	F(Root + TEXT("fade_s"), C.FadeS);
	F(Root + TEXT("title_rise_px"), C.TitleRisePx);
	F(Root + TEXT("panels_delay_s"), C.PanelsDelayS);
	F(Root + TEXT("veil_alpha"), C.VeilAlpha);
	F(Root + TEXT("title_px"), C.TitlePx);
	F(Root + TEXT("reason_px"), C.ReasonPx);
	F(Root + TEXT("team_px"), C.TeamPx);
	F(Root + TEXT("fanal_px"), C.FanalPx);
	F(Root + TEXT("gauge_h"), C.GaugeH);
	F(Root + TEXT("row_px"), C.RowPx);
	F(Root + TEXT("label_px"), C.LabelPx);
	F(Root + TEXT("panel_w"), C.PanelW);
	F(Root + TEXT("col_w"), C.ColW);
	F(Root + TEXT("col_gap_px"), C.ColGapPx);
	F(Root + TEXT("team_gap_px"), C.TeamGapPx);
	F(Root + TEXT("gap_px"), C.GapPx);
	F(Root + TEXT("hint_gap_px"), C.HintGapPx);
	F(Root + TEXT("button_w"), C.ButtonW);
	F(Root + TEXT("button_h"), C.ButtonH);
	F(TEXT("end_screen_lock"), C.LockS);
	F(TEXT("end_screen_lock_quiet"), C.LockQuietS);
	F(TEXT("end_screen_lock_max"), C.LockMaxS);
	S(TEXT("sounds.won"), C.SoundWon);
	S(TEXT("sounds.lost"), C.SoundLost);
	S(TEXT("sounds.draw"), C.SoundDraw);
	return C;
}

FBSPvpEndScreen::FBSPvpEndScreen(const FBSPvpEndConfig& InCfg, const FBSMenuTexts& InTexts, const FBSPvpEndData& InData)
	: Cfg(InCfg), Texts(&InTexts), Data(InData), Age(-InCfg.DelayS)
{
	if (Data.CanReplay()) { Buttons.Add(FButton{EBSPvpEndAnswer::Replay, Texts->Get(TEXT("end.replay"))}); }
	Buttons.Add(FButton{EBSPvpEndAnswer::Lobby, Texts->Get(TEXT("pvp.end.lobby"))});
	Buttons.Add(FButton{EBSPvpEndAnswer::Menu, Texts->Get(TEXT("pvp.end.menu"))});
}

void FBSPvpEndScreen::Update(float Dt)
{
	Age += Dt;
	SincePress += Dt;
	if (bHurry && TableAt > Age && Age >= Cfg.LockS) { TableAt = Age; }
	// Boutons sourds tant que le bilan n'est pas entièrement là, et un instant de plus : l'appui qui l'appelle ne choisit rien
	const bool bTable = TableAt < 0.f || Age >= TableAt + Cfg.FadeS + BSPvpEndImpl::TableQuietS;
	bUnlocked = bUnlocked || (bTable && BSPvpEndModel::Unlocked(Age, SincePress, Cfg.LockS, Cfg.LockQuietS, Cfg.LockMaxS));
}

float FBSPvpEndScreen::TableK() const
{
	const float At = TableAt < 0.f ? Cfg.PanelsDelayS : TableAt;
	return Cfg.FadeS <= 0.f ? (Age >= At ? 1.f : 0.f) : FMath::Clamp((Age - At) / Cfg.FadeS, 0.f, 1.f);
}

void FBSPvpEndScreen::AnyPress()
{
	SincePress = 0.f;
	bHurry = true;
	if (TableAt > Age && Age >= Cfg.LockS) { TableAt = Age; }
}

void FBSPvpEndScreen::Move(int32 Step)
{
	if (bUnlocked) { Focus = (((Focus + Step) % Buttons.Num()) + Buttons.Num()) % Buttons.Num(); }
}

void FBSPvpEndScreen::Cancel() { Choose(Buttons.Num() - 1); }

void FBSPvpEndScreen::Choose(int32 Button)
{
	if (bUnlocked && Answer == EBSPvpEndAnswer::None && Buttons.IsValidIndex(Button))
	{
		Focus = Button;
		Answer = Buttons[Button].Id;
	}
}

FString FBSPvpEndScreen::TakeSound()
{
	if (!bSoundDue || Age < 0.f) { return FString(); }
	bSoundDue = false;
	return Data.Result == EBSPvpEndResult::Won ? Cfg.SoundWon : (Data.Result == EBSPvpEndResult::Lost ? Cfg.SoundLost : Cfg.SoundDraw);
}

FString FBSPvpEndScreen::Who(const FBSPvpEndPlayer& P) const
{
	return P.bLocal ? Texts->Get(TEXT("pvp.lobby.you")) : (P.bBot ? Texts->Get(TEXT("pvp.lobby.bot")) : FString());
}

float FBSPvpEndScreen::RowH(const FBSPvpEndPlayer& P) const
{
	using namespace BSPvpEndImpl;
	return Cfg.RowPx * Line + (P.bLocal || P.bBot ? Cfg.LabelPx * Line : 0.f);
}

FBSPvpEndScreen::FPlaces FBSPvpEndScreen::Places(const IBSPvpCanvas& C) const
{
	using namespace BSPvpEndImpl;
	FPlaces P;
	P.PanelW = FMath::Min(Cfg.PanelW, (C.Width() - 96.f - Cfg.TeamGapPx) * 0.5f);
	const float Head = Cfg.TeamPx * Line + Gap + Cfg.GaugeH + Gap * 2.f + Cfg.LabelPx * Line * 2.f;
	for (const FBSPvpEndTeam& T : Data.Teams)
	{
		float H = Pad * 2.f + Head + Gap * 2.f + Cfg.LabelPx * Line;
		for (const FBSPvpEndPlayer& Row : T.Players) { H += RowGap + RowH(Row); }
		P.PanelH = FMath::Max(P.PanelH, H);
	}
	// Tableau et boutons en bas, titre à gauche : le haut de l'image reste aux héros et au Fanal
	P.Hints = IBSPvpCanvas::Height - EdgePx - 30.f;
	P.Buttons = P.Hints - Cfg.GapPx - Cfg.ButtonH;
	P.Panels = P.Buttons - Cfg.GapPx - P.PanelH;
	P.Left = C.Width() * 0.5f - P.PanelW - Cfg.TeamGapPx * 0.5f;
	P.TitleW = C.Width() * 0.5f - StagePx - P.Left;
	return P;
}

FBSMenuRect FBSPvpEndScreen::ButtonRect(const IBSPvpCanvas& C, int32 Button) const
{
	const float N = static_cast<float>(Buttons.Num());
	const float Total = N * Cfg.ButtonW + (N - 1.f) * Cfg.GapPx;
	return FBSMenuRect{C.Width() * 0.5f - Total * 0.5f + (Cfg.ButtonW + Cfg.GapPx) * static_cast<float>(Button), Places(C).Buttons, Cfg.ButtonW, Cfg.ButtonH};
}

int32 FBSPvpEndScreen::ButtonAt(const IBSPvpCanvas& C, const FBSMenuPoint& P) const
{
	for (int32 I = 0; I < Buttons.Num(); ++I)
	{
		const FBSMenuRect R = ButtonRect(C, I);
		if (P.X >= R.X && P.X <= R.Right() && P.Y >= R.Y && P.Y <= R.Bottom()) { return I; }
	}
	return -1;
}

void FBSPvpEndScreen::DrawTeam(IBSPvpCanvas& C, const FBSMenuRect& R, int32 Side) const
{
	using namespace BSPvpEndImpl;
	const FBSPvpEndTeam& T = Data.Teams[Side];
	const FBSMenuColor Tone = Side == 0 ? Cfg.Ally : Cfg.Enemy;
	// Le grand étendard de chaque camp ; celui des vainqueurs garde sa couleur, l'autre pend dans l'ombre
	const float Dye = T.bWon ? 0.6f : 0.4f;
	BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu)
	{
		// Le tissu s'arrête avant les bouts de sa barre : elle déborde pour que chaque chiffre tombe sur l'étoffe
		BSMenuDraw::Banner(Menu, {R.X - R.W * 0.055f, R.Y, R.W * 1.11f, R.H * 1.14f}, FBSMenuColor{Tone.R * Dye, Tone.G * Dye, Tone.B * Dye, 1.f}, 1.f, Side == 1);
		Menu.Gradient({R.X, R.Y + 4.f, R.W, R.H}, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.2f}}, {0.4f, FBSMenuColor{0.f, 0.f, 0.f, 0.42f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.3f}}});
	});
	const float X = R.X + Pad;
	const float W = R.W - 2.f * Pad;
	float Y = R.Y + Pad;
	const FString Team = Texts->Get(Side == 0 ? TEXT("pvp.team.mine") : TEXT("pvp.team.theirs"));
	C.Text(X, Y, Team, EBSMenuFont::Title, Cfg.TeamPx, BSPvpDraw::Mix(Tone, Ink, 0.35f));
	const FString Lamp = Texts->Format(TEXT("pvp.end.fanal"), {T.FanalText});
	const float Low = Y + (Cfg.TeamPx - Cfg.FanalPx) * 0.7f;
	C.Text(X, Low, Lamp, EBSMenuFont::Label, Cfg.FanalPx, T.Fanal <= 0.f ? InkDim : Ink, EBSMenuAlign::Right, W);
	if (T.bWon)
	{
		const float TeamW = C.TextWidth(Team, EBSMenuFont::Title, Cfg.TeamPx);
		C.Text(X + TeamW + 16.f, Y + (Cfg.TeamPx - Cfg.LabelPx) * 0.72f, Texts->Get(TEXT("pvp.end.winner_tag")), EBSMenuFont::Label, Cfg.LabelPx, GoldLight);
	}
	Y += Cfg.TeamPx * Line + Gap;
	// Fanal éteint : un creux vide, dit aussi par « 0 % »
	C.Rect(FBSMenuRect{X, Y, W, Cfg.GaugeH}, FBSMenuColor{0.f, 0.f, 0.f, 0.7f});
	C.Rect(FBSMenuRect{X, Y + Cfg.GaugeH, W, 1.f}, Ink.WithA(0.14f));
	if (T.Fanal > 0.f) { C.RectV(FBSMenuRect{X, Y, W * T.Fanal, Cfg.GaugeH}, Tone, BSPvpDraw::Mix(Tone, IronDark, 0.35f)); }
	Y += Cfg.GaugeH + Gap * 2.f;
	const float LabelH = Cfg.LabelPx * Line;
	// Panneau étroit (4:3) : les colonnes de chiffres se serrent pour laisser au nom de quoi tenir entier
	constexpr float NameLeast = 190.f;
	const float ColW = FMath::Min(Cfg.ColW, (W - NameLeast) / static_cast<float>(FBSPvpEndPlayer::Columns) - Cfg.ColGapPx);
	const auto ColX = [&](int32 Col) { return R.Right() - Pad - (ColW + Cfg.ColGapPx) * static_cast<float>(FBSPvpEndPlayer::Columns - Col) + Cfg.ColGapPx; };
	for (int32 Col = 0; Col < FBSPvpEndPlayer::Columns; ++Col)
	{
		FString A;
		FString B;
		Split(Texts->Get(ColumnKey(Col)), A, B);
		C.Text(ColX(Col), Y, A, EBSMenuFont::Body, Cfg.LabelPx, InkDim, EBSMenuAlign::Right, ColW);
		C.Text(ColX(Col), Y + LabelH, B, EBSMenuFont::Body, Cfg.LabelPx, InkDim, EBSMenuAlign::Right, ColW);
	}
	Y += LabelH * 2.f;
	for (const FBSPvpEndPlayer& P : T.Players)
	{
		C.Rect(FBSMenuRect{X, Y + RowGap * 0.5f - 1.f, W, 1.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
		C.Rect(FBSMenuRect{X, Y + RowGap * 0.5f, W, 1.f}, Ink.WithA(0.08f));
		Y += RowGap;
		const float H = RowH(P);
		if (P.bLocal) { C.RectH(FBSMenuRect{X - 8.f, Y - 3.f, W + 16.f, H + 6.f}, Ink.WithA(0.09f), Ink.WithA(0.02f)); }
		const FBSMenuColor Color = P.bLocal ? Ink : Ink.WithA(0.82f);
		// Trop long (écran 4:3) : le nom entier sur deux lignes, et « Toi » ou « Bot » à sa suite ; il ne perd jamais un mot
		const float NameRoom = ColX(0) - X - 8.f;
		const TArray<FString> Name = BSPvpDraw::Wrap(C, EBSMenuFont::Label, P.Name, Cfg.RowPx, NameRoom);
		const bool bTwo = Name.Num() > 1;
		const float NamePx = bTwo ? FMath::Min(Cfg.RowPx, 20.f) : Cfg.RowPx;
		C.Text(X, Y, BSPvpDraw::Fit(C, EBSMenuFont::Label, Name.Num() > 0 ? Name[0] : P.Name, NamePx, NameRoom), EBSMenuFont::Label, NamePx, Color);
		if (bTwo) { C.Text(X, Y + NamePx * Line, BSPvpDraw::Fit(C, EBSMenuFont::Label, Name[1], NamePx, NameRoom), EBSMenuFont::Label, NamePx, Color); }
		const FString Tag = Who(P);
		const float TagX = bTwo ? C.TextWidth(Name[1], EBSMenuFont::Label, NamePx) + 10.f : 0.f;
		C.Text(X + TagX, Y + (bTwo ? NamePx * Line + (NamePx - Cfg.LabelPx) * 0.8f : Cfg.RowPx * Line), Tag, EBSMenuFont::Body, Cfg.LabelPx, InkDim);
		for (int32 Col = 0; Col < FBSPvpEndPlayer::Columns; ++Col)
		{
			C.Text(ColX(Col), Y + (H - Cfg.RowPx * Line) * 0.5f, BSMenuFormat::GroupDigits(P.Values[Col]), P.bBest[Col] ? EBSMenuFont::Number : EBSMenuFont::Label, Cfg.RowPx,
				P.bBest[Col] ? GoldLight : Color, EBSMenuAlign::Right, ColW);
		}
		Y += H;
	}
	C.Text(X, R.Bottom() - Pad - Cfg.LabelPx * Line, Texts->Format(TEXT("pvp.end.team_line"), {FString::FromInt(T.Spent), FString::FromInt(T.Sends), FString::FromInt(T.Bosses)}), EBSMenuFont::Body, Cfg.LabelPx, InkDim);
}

void FBSPvpEndScreen::DrawBackdrop(IBSPvpCanvas& C, const FPlaces& P) const
{
	using namespace BSPvpEndImpl;
	const float W = C.Width();
	constexpr float Fade = 24.f; // sous les pieds des héros, jamais sur leurs jambes
	if (!bStaged)
	{
		C.Rect(FBSMenuRect{0.f, 0.f, W, IBSPvpCanvas::Height}, IronDark.WithA(Cfg.VeilAlpha));
		return;
	}
	// Ombre sous le titre à gauche, puis sous le tableau : la scène reste nue entre les deux
	C.RectH(FBSMenuRect{0.f, 0.f, P.Left + P.TitleW, IBSPvpCanvas::Height}, IronDark.WithA(0.72f), IronDark.WithA(0.f));
	const float Low = TableK();
	C.RectV(FBSMenuRect{0.f, P.Panels - Fade, W, Fade}, IronDark.WithA(0.f), IronDark.WithA(0.5f * Low));
	C.RectV(FBSMenuRect{0.f, P.Panels, W, IBSPvpCanvas::Height - P.Panels}, IronDark.WithA(0.5f * Low), IronDark.WithA(0.88f * Low));
}

void FBSPvpEndScreen::DrawHeading(IBSPvpCanvas& C, const FPlaces& P, float K) const
{
	using namespace BSPvpEndImpl;
	const FBSMenuColor TitleColor = Data.Result == EBSPvpEndResult::Won ? GoldLight : Ink;
	const FString Title = Texts->Get(BSPvpEndModel::TitleKey(Data.Result));
	FString Reason = Texts->Get(BSPvpEndModel::ReasonKey(Data.Result, Data.ReasonId));
	if (Data.bSudden && Data.ReasonId == TEXT("fanal")) { Reason = Texts->Get(TEXT("pvp.end.sudden")) + FString(TEXT(" ")) + Reason; }
	const TArray<FString> Lines = BSPvpDraw::Wrap(C, EBSMenuFont::Body, Reason, Cfg.ReasonPx, P.TitleW);
	// Écran étroit : le titre rétrécit plutôt que de passer sur les héros
	const float Px = Cfg.TitlePx * FMath::Min(P.TitleW / FMath::Max(C.DrawnWidth(Title, EBSMenuFont::Title, Cfg.TitlePx), 1.f), 1.f);
	const float Block = Px * 1.2f + Cfg.GapPx * 2.f + 1.f + Cfg.ReasonPx * Line * static_cast<float>(Lines.Num()) + Cfg.GapPx * 0.5f + Cfg.LabelPx * Line;
	float Y = (P.Panels - Block) * 0.5f;
	// Sous 0,1 d'opacité, la lueur du titre ne compte pas comme une plaque : elle n'empêche plus « Fanal 62 % » de grandir
	C.Halo(FBSMenuPoint{P.Left + P.TitleW * 0.45f, Y + Px * 0.6f}, 420.f, TitleColor.WithA(0.095f));
	C.SetLayer(K, Cfg.TitleRisePx * (1.f - K));
	C.Text(P.Left, Y, Title, EBSMenuFont::Title, Px, TitleColor);
	C.SetLayer(K, 0.f);
	Y += Px * 1.2f + Cfg.GapPx;
	const FBSMenuColor Under = Data.Result == EBSPvpEndResult::Lost ? Rust : TitleColor;
	C.RectH(FBSMenuRect{P.Left, Y, P.TitleW, 2.f}, Under.WithA(0.9f), Under.WithA(0.f));
	Y += 1.f + Cfg.GapPx;
	for (const FString& Row : Lines)
	{
		C.Text(P.Left, Y, Row, EBSMenuFont::Body, Cfg.ReasonPx, Ink);
		Y += Cfg.ReasonPx * Line;
	}
	C.Text(P.Left, Y + Cfg.GapPx * 0.5f, Texts->Format(TEXT("pvp.end.time"), {BSMenuFormat::Clock(Data.TimeS)}), EBSMenuFont::Body, Cfg.LabelPx, InkDim);
}

void FBSPvpEndScreen::DrawNames(IBSPvpCanvas& C) const
{
	using namespace BSPvpEndImpl;
	constexpr float Px = 20.f;
	constexpr float Sign = 16.f;
	constexpr float Room = 170.f;
	for (const FBSPvpEndName& N : Names)
	{
		// Le signe d'équipe, comme en jeu : on sait qui est debout même quand les deux camps ont pris le même héros
		const TArray<FString> Words = BSPvpDraw::Wrap(C, EBSMenuFont::Label, N.Name, Px, Room);
		const FString Text = N.bLocal ? Texts->Get(TEXT("pvp.lobby.you")) : (Words.Num() > 0 ? Words[0] : N.Name);
		const FBSMenuColor Tone = N.bMine ? Cfg.Ally : Cfg.Enemy;
		const float Tw = C.TextWidth(Text, EBSMenuFont::Label, Px);
		const float X = C.Width() * 0.5f + N.At.X - (Tw + Sign + 8.f) * 0.5f;
		const float Y = FMath::Max(N.At.Y, 24.f);
		C.Rect(FBSMenuRect{X - 8.f, Y - 14.f, Tw + Sign + 24.f, 28.f}, IronDark.WithA(0.6f));
		BSPvpDraw::TeamShape(C, N.bMine, FBSMenuRect{X, Y - 9.f, Sign, 18.f}, Tone);
		C.Text(X + Sign + 8.f, Y - Px * Line * 0.5f, Text, EBSMenuFont::Label, Px, Tone);
	}
}

void FBSPvpEndScreen::Draw(IBSPvpCanvas& C) const
{
	using namespace BSPvpEndImpl;
	if (Age < FMath::Max(TitleAt, 0.f)) { return; }
	BSKeyGlyph::SetPadShown(bPad);
	const float W = C.Width();
	const FPlaces P = Places(C);
	const float K = Cfg.FadeS <= 0.f ? (Age >= TitleAt ? 1.f : 0.f) : FMath::Clamp((Age - TitleAt) / Cfg.FadeS, 0.f, 1.f);
	const float Late = TableK();
	C.SetLayer(K, 0.f);
	DrawBackdrop(C, P);
	DrawHeading(C, P, K);
	C.SetLayer(K, 0.f);
	DrawNames(C);
	const float Full = P.PanelW * 2.f + Cfg.TeamGapPx;
	C.SetLayer(Late, Cfg.TitleRisePx * (1.f - Late));
	for (int32 I = 0; I < 2; ++I)
	{
		DrawTeam(C, FBSMenuRect{W * 0.5f - Full * 0.5f + (P.PanelW + Cfg.TeamGapPx) * static_cast<float>(I), P.Panels, P.PanelW, P.PanelH}, I);
	}
	for (int32 I = 0; I < Buttons.Num(); ++I)
	{
		const FBSMenuRect R = ButtonRect(C, I);
		// Les boutons des menus, tels quels : cuivre pour rejouer, fer pour le reste
		FBSMenuItem It;
		It.Label = Buttons[I].Text;
		It.Kind = I == 0 ? EBSMenuItemKind::Primary : EBSMenuItemKind::Button;
		It.Rect = R;
		It.bEnabled = bUnlocked;
		It.Glow = bUnlocked && I == Focus ? 1.f : 0.f;
		C.Rect(R, FBSMenuColor{0.f, 0.f, 0.f, 0.8f});
		BSPvpDraw::OnMenus(C, [&](IBSMenuCanvas& Menu) { BSMenuDraw::Item(Menu, It, It.Glow > 0.f, FMath::Max(Age, 0.f)); });
	}
	// Touches : valider, retour à l'accueil
	const FBSPvpPalette Pal;
	const FString Keys[2] = {Texts->Get(bPad ? TEXT("end.pad_replay") : TEXT("end.key_replay")), Texts->Get(bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub"))};
	const FString Says[2] = {Texts->Get(TEXT("menu.hint_confirm")), Texts->Get(TEXT("pvp.end.menu"))};
	float Total = Cfg.HintGapPx;
	for (int32 I = 0; I < 2; ++I) { Total += BSPvpDraw::KeycapWidth(C, Keys[I], 16.f) + 8.f + C.TextWidth(Says[I], EBSMenuFont::Body, Cfg.LabelPx); }
	float X = W * 0.5f - Total * 0.5f;
	for (int32 I = 0; I < 2; ++I)
	{
		X += BSPvpDraw::Keycap(C, X, P.Hints, Keys[I], 16.f, Pal) + 8.f;
		C.Text(X, P.Hints + (BSPvpDraw::KeycapHeight(16.f) - Cfg.LabelPx * Line) * 0.5f, Says[I], EBSMenuFont::Body, Cfg.LabelPx, InkDim);
		X += C.TextWidth(Says[I], EBSMenuFont::Body, Cfg.LabelPx) + Cfg.HintGapPx;
	}
	C.SetLayer(1.f, 0.f);
	C.Flush();
}
