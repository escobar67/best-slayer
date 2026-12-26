#include "PvP/BSPvpOfferBand.h"

#include "PvP/BSPvpConfig.h"
#include "PvP/BSPvpVitals.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuPause.h"
#include "UI/Menus/BSMenuTexts.h"

namespace BSPvpOfferBandImpl
{
	constexpr EBSMenuFont Tech = EBSMenuFont::Label;
	constexpr float CardW = 264.f;
	constexpr float CardH = 112.f;
	constexpr float GapPx = 12.f;
	constexpr float ColumnW = 290.f;
	constexpr float ColumnMinW = 252.f;
	constexpr float ColumnGap = 14.f;
	constexpr float SideMargin = 16.f;
	constexpr float PadPx = 14.f;
	constexpr float ArtPx = 50.f;
	constexpr float LiftPx = 8.f;
	constexpr float FadeS = 0.15f;
	constexpr float AppearS = 0.2f;
	constexpr float StaggerS = 0.05f;
	/** Au-dessus de la lame de vie et des compétences, qui restent lisibles pendant le choix. */
	float BottomY() { return FBSPvpVitals::Block(0.f).Y - 10.f; }
	/** Cartes non choisies, et cartes sous verrou. */
	constexpr float DimK = 0.8f;
	constexpr float LockedK = 0.5f;
	/** Fond des cartes non choisies : le sol se devine derrière. */
	constexpr float RestPlate = 0.72f;
	constexpr float NamePx = 23.f;
	constexpr float SmallPx = 18.f;
	constexpr float EffectPx = 20.f;
	constexpr float Leading = 1.28f;
	constexpr int32 MaxEffectLines = 7;
	constexpr int32 MaxPreviews = 3;

	const FBSMenuColor Better = FBSMenuColor::Hex(0x9EDB94);
	const FBSMenuColor Worse = FBSMenuColor::Hex(0xF2806B);
	const FBSMenuColor Steel = FBSMenuColor::Hex(0x9EC6CE);

	float ColumnWidth(float W)
	{
		const float Room = (W - 3.f * CardW - 2.f * GapPx) * 0.5f - ColumnGap - SideMargin;
		return FMath::Clamp(Room, ColumnMinW, ColumnW);
	}

	void ReadBand(const IBSPvpNumbers& N, const TCHAR* Key, float& Out)
	{
		double V = 0.0;
		if (N.Number(Key, V)) { Out = static_cast<float>(V); }
	}
}

FBSPvpBandConfig FBSPvpBandConfig::Load(const IBSPvpNumbers& Progression, const FBSHudTuning& InTuning)
{
	FBSPvpBandConfig C;
	C.Tuning = InTuning;
	BSPvpOfferBandImpl::ReadBand(Progression, TEXT("offer_band.reroll_hold"), C.RerollHoldS);
	BSPvpOfferBandImpl::ReadBand(Progression, TEXT("offer_band.denied_feedback"), C.DeniedS);
	return C;
}

FBSPvpOfferBand::FBSPvpOfferBand(const FBSPvpBandConfig& InCfg, const FBSMenuTexts& InTexts) : Cfg(InCfg), Texts(&InTexts) { Queue.Configure(Cfg.Tuning); }

void FBSPvpOfferBand::Open(const FBSPvpBandOffer& InOffer, bool bContinuing)
{
	Queue.Clear();
	Offer = InOffer;
	Ask = FAsk();
	HoldS = -1.f;
	DeniedLeft = 0.f;
	SinceCards = 0.f;
	if (!bContinuing)
	{
		Shown = 0.f;
		Sounds.Add(TEXT("ui.offer_open"));
	}
	Queue.Enqueue(Offer.bBoss ? EBSOfferKind::Boss : EBSOfferKind::Level, Offer.Level);
	Queue.OpenNext();
	Queue.SetCards(Offer.Cards);
	Queue.NotePress(); // l'appui qui vient d'ouvrir ou de choisir compte dans le verrou
	for (float& L : Lift) { L = 0.f; }
}

void FBSPvpOfferBand::Replace(const FBSPvpBandOffer& InOffer)
{
	if (!IsOpen())
	{
		return;
	}
	Offer = InOffer;
	Queue.SetCards(Offer.Cards);
	SinceCards = 0.f;
	Sounds.Add(TEXT("ui.offer_open"));
}

void FBSPvpOfferBand::DenyReroll() { DeniedLeft = Cfg.DeniedS; }

void FBSPvpOfferBand::Close()
{
	Queue.Clear();
	Ask = FAsk();
	HoldS = -1.f;
	Waiting = 0;
}

void FBSPvpOfferBand::Move(int32 Step)
{
	const int32 Before = Queue.Selected();
	if (Queue.MoveSelection(Step) != Before) { Sounds.Add(TEXT("ui.card_hover")); }
}

void FBSPvpOfferBand::Press(EBSPvpBandKey Key)
{
	if (!IsOpen())
	{
		return;
	}
	if (Key == EBSPvpBandKey::RerollUp)
	{
		HoldS = -1.f;
		return;
	}
	if (!Queue.IsUnlocked())
	{
		Queue.NotePress(); // le verrou ne compte que les commandes de la bande : frapper ne le retient pas
		return;
	}
	switch (Key)
	{
	case EBSPvpBandKey::Prev: Move(-1); break;
	case EBSPvpBandKey::Next: Move(1); break;
	case EBSPvpBandKey::RerollDown:
		if (Offer.Rerolls > 0) { HoldS = 0.f; }
		else { DenyReroll(); }
		break;
	default:
	{
		const int32 Index = Key == EBSPvpBandKey::Take ? Queue.Selected() : static_cast<int32>(Key) - static_cast<int32>(EBSPvpBandKey::TakeFirst);
		if (Offer.Cards.IsValidIndex(Index))
		{
			Queue.SetSelected(Index);
			Ask.Take = Index;
			Sounds.Add(TEXT("ui.card_pick"));
		}
		break;
	}
	}
}

void FBSPvpOfferBand::Tick(float Dt, float Stick, bool bBlocked)
{
	using namespace BSPvpOfferBandImpl;
	if (!IsOpen())
	{
		return;
	}
	Queue.Tick(Dt);
	Shown = FMath::Min(Shown + Dt / FadeS, 1.f);
	SinceCards += Dt;
	DeniedLeft = FMath::Max(DeniedLeft - Dt, 0.f);
	for (int32 I = 0; I < 3; ++I) { Lift[I] = FMath::Clamp(Lift[I] + (I == Queue.Selected() ? Dt : -Dt) / 0.1f, 0.f, 1.f); }
	if (bBlocked)
	{
		HoldS = -1.f;
		return;
	}
	if (const int32 Step = Stepper.Step(Stick, Dt, Cfg.Tuning); Step != 0)
	{
		if (Queue.IsUnlocked()) { Move(Step); }
		else { Queue.NotePress(); }
	}
	if (HoldS >= 0.f)
	{
		HoldS += Dt;
		if (HoldS >= Cfg.RerollHoldS)
		{
			HoldS = -1.f;
			Ask.bReroll = true;
		}
	}
}

FBSPvpOfferBand::FAsk FBSPvpOfferBand::TakeAsk()
{
	const FAsk Out = Ask;
	Ask = FAsk();
	return Out;
}

TArray<FString> FBSPvpOfferBand::TakeSounds()
{
	const TArray<FString> Out = Sounds;
	Sounds.Reset();
	return Out;
}

// --- Dessin ---------------------------------------------------------------------------------------------------------

FBSMenuRect FBSPvpOfferBand::CardRect(float W, int32 Index, int32 Count)
{
	using namespace BSPvpOfferBandImpl;
	const float N = static_cast<float>(FMath::Max(Count, 1));
	const float Row = N * CardW + (N - 1.f) * GapPx;
	return FBSMenuRect{(W - Row) * 0.5f + (CardW + GapPx) * static_cast<float>(Index), BottomY() - CardH, CardW, CardH};
}

FBSMenuRect FBSPvpOfferBand::Bounds(float W)
{
	using namespace BSPvpOfferBandImpl;
	const float Total = 3.f * CardW + 2.f * (GapPx + ColumnGap + ColumnWidth(W));
	const float Top = BottomY() - CardH - LiftPx;
	return FBSMenuRect{(W - Total) * 0.5f, Top, Total, CardH + LiftPx};
}

void FBSPvpOfferBand::Draw(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const
{
	if (!IsOpen())
	{
		return;
	}
	for (int32 I = 0; I < Offer.Cards.Num() && I < 3; ++I) { DrawCard(C, Pal, I, bPad); }
	C.SetLayer(Shown, 0.f);
	DrawHelp(C, Pal, bPad);
	DrawDetail(C, Pal);
	C.SetLayer(1.f, 0.f);
	C.Flush();
}

void FBSPvpOfferBand::DrawCard(IBSPvpCanvas& C, const FBSPvpPalette& Pal, int32 Index, bool bPad) const
{
	using namespace BSPvpOfferBandImpl;
	const FBSOfferCard& Card = Offer.Cards[Index];
	const float In = FMath::Clamp((SinceCards - StaggerS * static_cast<float>(Index)) / AppearS, 0.f, 1.f);
	const float Ease = 1.f - (1.f - In) * (1.f - In);
	const float Up = Lift[Index];
	const bool bLocked = !Queue.IsUnlocked();
	C.SetLayer(Shown * Ease * (bLocked ? LockedK : 1.f), bReduceMotion ? 0.f : 18.f * (1.f - Ease) - LiftPx * Up);
	const float K = FMath::Lerp(DimK, 1.f, Up);
	const FBSMenuColor Rarity = BSMenuRarity::Color(BSRunOfferBoard::RarityId(Card.Rarity)).WithA(K);
	const FBSMenuRect R = CardRect(C.Width(), Index, FMath::Min(Offer.Cards.Num(), 3));
	const FBSMenuColor Line = Pal.Ink.WithA(Up);
	BSPvpDraw::Plate(C, R, 10.f, Pal, FMath::Lerp(RestPlate, 1.f, Up), Up > 0.01f ? &Line : nullptr);
	// Rareté : filet de couleur, mot et nombre de crans, jamais la couleur seule
	C.Rect(FBSMenuRect{R.X + 10.f, R.Y, R.W - 20.f, 4.f}, Rarity);
	const FString Id = BSRunOfferBoard::RarityId(Card.Rarity);
	const FString Word = BSMenuFormat::Upper(BSMenuRarity::Name(Id));
	// Le mot s'éclaircit pour se lire sur la plaque ; le filet et les crans gardent la vraie teinte
	C.Text(R.X + PadPx, R.Y + 12.f, Word, Tech, SmallPx, BSPvpDraw::Mix(Rarity, Pal.Ink, 0.42f).WithA(FMath::Lerp(0.92f, 1.f, Up)));
	const int32 Rank = BSOfferMath::RarityRank(Card.Rarity) + 1;
	for (int32 I = 0; I < 6; ++I)
	{
		C.Rect(FBSMenuRect{R.X + PadPx + 17.f * static_cast<float>(I), R.Y + 37.f, 12.f, 3.f}, I < Rank ? Rarity : Pal.Ink.WithA(0.14f));
	}
	const bool bDigit = !bPad && Index < 3 && bPickKeys[Index];
	if (bDigit) { BSPvpDraw::Keycap(C, R.Right() - PadPx - BSPvpDraw::KeycapWidth(C, FString::FromInt(Index + 1), SmallPx), R.Y + 12.f, FString::FromInt(Index + 1), SmallPx, Pal, K); }

	const FBSMenuRect Art = BSPvpDraw::Bezel(C, FBSMenuRect{R.X + PadPx, R.Y + 50.f, ArtPx, ArtPx}, 1.f);
	const FString Emblem = Offer.Extras.IsValidIndex(Index) ? Offer.Extras[Index].Emblem : FString();
	if (!Emblem.IsEmpty()) { C.Image(Emblem, Art, K); }
	const float Tx = R.X + PadPx + ArtPx + 12.f;
	const float Tw = R.Right() - PadPx - Tx;
	TArray<FString> Name = BSPvpDraw::Wrap(C, EBSMenuFont::Title, Card.Name, NamePx, Tw);
	if (Name.Num() > 2) { Name = {Name[0], BSPvpDraw::Fit(C, EBSMenuFont::Title, Name[1] + TEXT(" ") + Name[2], NamePx, Tw)}; }
	const float Row = NamePx * 1.16f;
	float Y = R.Y + 50.f + (ArtPx - Row * static_cast<float>(Name.Num())) * 0.5f;
	for (const FString& L : Name)
	{
		C.Text(Tx, Y, L, EBSMenuFont::Title, NamePx, Pal.Ink.WithA(K));
		Y += Row;
	}
	const FString Owned = Card.Owned <= 0 ? Texts->Get(TEXT("pvp.band.new")) : BSPvpText::Fill(Texts->Get(TEXT("pvp.band.owned")), {{TEXT("n"), FString::FromInt(Card.Owned)}});
	const float KeyW = !bDigit ? 0.f : BSPvpDraw::KeycapWidth(C, FString::FromInt(Index + 1), SmallPx) + 10.f;
	C.Text(R.X + PadPx, R.Y + 13.f, Owned, Tech, SmallPx, (Card.Owned <= 0 ? Steel : Pal.Ink).WithA(0.9f * K), EBSMenuAlign::Right, R.W - 2.f * PadPx - KeyW);
	if (Offer.Extras.IsValidIndex(Index) && !Offer.Extras[Index].Progress.IsEmpty())
	{
		// Un losange : la carte avance une transformation (détail à droite)
		const FBSMenuPoint At{R.Right() - PadPx - 4.f, R.Y + 42.f};
		const float D = Offer.Extras[Index].bCompletes ? 7.f : 5.f;
		C.Fill(TArray<FBSMenuPoint>{{At.X, At.Y - D}, {At.X + D, At.Y}, {At.X, At.Y + D}, {At.X - D, At.Y}}, Offer.Extras[Index].ProgressColor.WithA(K));
	}
}

void FBSPvpOfferBand::DrawHelp(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const
{
	using namespace BSPvpOfferBandImpl;
	struct FHelp { FString Key; FString Words; };
	const TArray<FHelp> Helps = {
		{Texts->Get(bPad ? TEXT("pvp.band.stick") : TEXT("pvp.band.wheel")), Texts->Get(TEXT("pvp.band.change"))},
		{TakeKey.IsEmpty() ? FString(bPad ? TEXT("LB") : TEXT("C")) : TakeKey, Texts->Get(TEXT("pvp.band.take"))},
		{RerollKey.IsEmpty() ? (bPad ? Texts->Get(TEXT("pvp.band.pad_up")) : FString(TEXT("R"))) : RerollKey, Offer.Rerolls > 0 ? BSPvpText::Fill(Texts->Get(TEXT("pvp.band.hold_reroll")), {{TEXT("n"), FString::FromInt(Offer.Rerolls)}}) : Texts->Get(TEXT("pvp.band.no_reroll"))},
		{Texts->Get(bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub")), Texts->Get(TEXT("pvp.band.later"))}};
	const float RowH = BSPvpDraw::KeycapHeight(SmallPx) + 5.f;
	const float WaitH = Waiting > 0 ? 26.f : 0.f;
	const float H = PadPx * 2.f + 36.f + WaitH + 8.f + RowH * static_cast<float>(Helps.Num());
	const float W = ColumnWidth(C.Width());
	const FBSMenuRect R{CardRect(C.Width(), 0, 3).X - ColumnGap - W, BottomY() - H, W, H};
	BSPvpDraw::Plate(C, R, 10.f, Pal, 0.92f);
	float Y = R.Y + PadPx - 4.f;
	const FString Title = Offer.bBoss ? Texts->Get(TEXT("pvp.band.boss")) : BSPvpText::Fill(Texts->Get(TEXT("pvp.band.level")), {{TEXT("n"), FString::FromInt(Offer.Level)}});
	C.Text(R.X + PadPx, Y, Title, EBSMenuFont::Title, 28.f, Pal.Ink);
	Y += 38.f;
	if (Waiting > 0)
	{
		C.Text(R.X + PadPx, Y, BSPvpText::Fill(Texts->Get(TEXT("pvp.band.waiting")), {{TEXT("n"), FString::FromInt(Waiting)}}), Tech, SmallPx, Steel);
		Y += WaitH;
	}
	// Verrou anti-clic, puis maintien de la relance : la même jauge fine sous le titre
	const bool bHeld = HoldS >= 0.f;
	const float Part = bHeld ? HoldS / FMath::Max(Cfg.RerollHoldS, 0.01f) : (Queue.IsUnlocked() ? 0.f : Queue.LockProgress());
	const FBSMenuRect Gauge{R.X + PadPx, Y + 1.f, W - 2.f * PadPx, bHeld ? 5.f : 3.f};
	C.Rect(Gauge, FBSMenuColor{0.f, 0.f, 0.f, 0.55f});
	C.Rect(FBSMenuRect{Gauge.X, Gauge.Y, Gauge.W * FMath::Clamp(Part, 0.f, 1.f), Gauge.H}, bHeld ? Pal.Ink : Steel);
	Y += 10.f;
	for (int32 I = 0; I < Helps.Num(); ++I)
	{
		const bool bReroll = I == 2;
		const bool bDenied = bReroll && DeniedLeft > 0.f;
		const float A = !Queue.IsUnlocked() && I < 3 ? 0.45f : (bReroll && Offer.Rerolls <= 0 && !bDenied ? 0.5f : 1.f);
		const float Kw = BSPvpDraw::Keycap(C, R.X + PadPx, Y, Helps[I].Key, SmallPx, Pal, A);
		const float Room = W - 2.f * PadPx - Kw - 10.f;
		C.Text(R.X + PadPx + Kw + 10.f, Y + 2.f, BSPvpDraw::Fit(C, Tech, Helps[I].Words, SmallPx, Room), Tech, SmallPx, (bDenied ? Worse : Pal.Ink).WithA(A));
		Y += RowH;
	}
}

void FBSPvpOfferBand::DrawDetail(IBSPvpCanvas& C, const FBSPvpPalette& Pal) const
{
	using namespace BSPvpOfferBandImpl;
	const int32 At = Queue.Selected();
	if (!Offer.Cards.IsValidIndex(At))
	{
		return;
	}
	const float W = ColumnWidth(C.Width());
	const float In = W - 2.f * PadPx;
	TArray<FString> Lines;
	for (const FString& Effect : Offer.Cards[At].EffectLines)
	{
		for (const FString& L : BSPvpDraw::Wrap(C, Tech, BSRunHudFormat::Clean(Effect), EffectPx, In)) { Lines.Add(L); }
	}
	if (Lines.Num() > MaxEffectLines)
	{
		TArray<FString> Kept;
		for (int32 I = 0; I < MaxEffectLines; ++I) { Kept.Add(Lines[I]); }
		Kept[MaxEffectLines - 1] = BSPvpDraw::Fit(C, Tech, Kept[MaxEffectLines - 1] + TEXT(" ") + Lines[MaxEffectLines], EffectPx, In);
		Lines = Kept;
	}
	const FBSRunOfferExtra More = Offer.Extras.IsValidIndex(At) ? Offer.Extras[At] : FBSRunOfferExtra();
	const int32 Values = FMath::Min(More.Previews.Num(), MaxPreviews);
	const TArray<FString> Forms = More.Progress.IsEmpty() ? TArray<FString>() : BSPvpDraw::Wrap(C, Tech, More.Progress, SmallPx, In);
	const float ValueH = 48.f;
	const float HeadH = SmallPx * Leading + 4.f;
	const float H = 2.f * PadPx + HeadH + EffectPx * Leading * static_cast<float>(Lines.Num()) + (Values > 0 ? 8.f : 0.f) + ValueH * static_cast<float>(Values)
		+ (Forms.Num() > 0 ? 8.f : 0.f) + SmallPx * Leading * static_cast<float>(Forms.Num());
	const float Tall = FMath::Max(H, CardH);
	const FBSMenuRect R{CardRect(C.Width(), 2, 3).Right() + ColumnGap, BottomY() - Tall, W, Tall};
	BSPvpDraw::Plate(C, R, 10.f, Pal, 0.92f);
	float Y = R.Y + PadPx - 3.f;
	// Le nom de la carte levée : le détail dit de quoi il parle, même loin d'elle
	C.Text(R.X + PadPx, Y, BSPvpDraw::Fit(C, Tech, Offer.Cards[At].Name, SmallPx, In), Tech, SmallPx, Steel);
	Y += HeadH;
	for (const FString& L : Lines)
	{
		C.Text(R.X + PadPx, Y, L, Tech, EffectPx, Pal.Ink);
		Y += EffectPx * Leading;
	}
	Y += Values > 0 ? 8.f : 0.f;
	for (int32 I = 0; I < Values; ++I)
	{
		const FBSRunHudPreview& P = More.Previews[I];
		C.Text(R.X + PadPx, Y, BSPvpDraw::Fit(C, Tech, P.Label, SmallPx, In), Tech, SmallPx, Pal.Ink.WithA(0.7f));
		const FString After = P.bSame ? P.After + TEXT("  ") + Texts->Get(TEXT("pvp.band.capped")) : P.After;
		const float Aw = C.TextWidth(After, EBSMenuFont::Number, 22.f);
		C.Text(R.X + PadPx, Y + 20.f, After, EBSMenuFont::Number, 22.f, P.bSame ? Pal.Ink.WithA(0.7f) : (P.bBetter ? Better : Worse), EBSMenuAlign::Right, In);
		if (!P.bSame) { C.Text(R.X + PadPx, Y + 22.f, P.Before + TEXT("  →  "), Tech, SmallPx, Pal.Ink.WithA(0.7f), EBSMenuAlign::Right, In - Aw); }
		Y += ValueH;
	}
	Y += Forms.Num() > 0 ? 8.f : 0.f;
	for (const FString& L : Forms)
	{
		C.Text(R.X + PadPx, Y, L, Tech, SmallPx, More.ProgressColor);
		Y += SmallPx * Leading;
	}
}
