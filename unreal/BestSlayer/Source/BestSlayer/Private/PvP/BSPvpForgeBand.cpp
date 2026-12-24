#include "PvP/BSPvpForgeBand.h"

#include "UI/Menus/BSMenuPause.h"
#include "UI/Menus/BSMenuTexts.h"

namespace BSPvpForgeBandImpl
{
	constexpr EBSMenuFont Tech = EBSMenuFont::Label;
	/** Mêmes places que la bande de cartes (BSPvpOfferBand.cpp), un étage de plus pour le prix. */
	constexpr float BottomPx = 190.f;
	constexpr float CardW = 264.f;
	constexpr float CardH = 138.f;
	constexpr float GapPx = 12.f;
	constexpr float ColumnW = 290.f;
	constexpr float ColumnMinW = 252.f;
	constexpr float ColumnGap = 14.f;
	constexpr float SideMargin = 16.f;
	constexpr float PadPx = 14.f;
	constexpr float ArtPx = 50.f;
	constexpr float IconPx = 24.f;
	constexpr float LiftPx = 8.f;
	constexpr float TabH = 34.f;
	constexpr int32 MaxTabs = 5;
	constexpr float FadeS = 0.15f;
	constexpr float AppearS = 0.2f;
	constexpr float StaggerS = 0.05f;
	constexpr float BoughtS = 0.45f;
	/** L'enchantement est l'achat le plus rare : sa carte reste un peu plus. */
	constexpr float LeaveS = 0.7f;
	constexpr float DeniedS = 0.8f;
	/** Cartes hors de prix : lisibles, mais en retrait. */
	constexpr float PoorK = 0.62f;
	constexpr float RestPlate = 0.6f;
	constexpr float NamePx = 23.f;
	constexpr float SmallPx = 18.f;
	constexpr float TextPx = 20.f;
	constexpr float Leading = 1.28f;

	const FBSMenuColor Better = FBSMenuColor::Hex(0x9EDB94);
	const FBSMenuColor Worse = FBSMenuColor::Hex(0xF2806B);
	const FBSMenuColor Steel = FBSMenuColor::Hex(0x9EC6CE);

	float ColumnWidth(float W)
	{
		const float Room = (W - 3.f * CardW - 2.f * GapPx) * 0.5f - ColumnGap - SideMargin;
		return FMath::Clamp(Room, ColumnMinW, ColumnW);
	}

	void Diamond(IBSPvpCanvas& C, const FBSMenuPoint& At, float D, const FBSMenuColor& Color)
	{
		C.Fill(TArray<FBSMenuPoint>{{At.X, At.Y - D}, {At.X + D, At.Y}, {At.X, At.Y + D}, {At.X - D, At.Y}}, Color);
	}

	int32 FirstPayable(const TArray<FBSForgeSheetRow>& Rows)
	{
		for (int32 I = 0; I < Rows.Num(); ++I) { if (Rows[I].CanBuy()) { return I; } }
		return -1;
	}
}

bool FBSPvpForgeBand::FPage::CanBuy() const { return BSPvpForgeBandImpl::FirstPayable(Rows) != -1; }

FBSPvpForgeBand::FBSPvpForgeBand(const FBSMenuTexts& InTexts, float InAgainS)
	: Texts(&InTexts), AgainS(InAgainS)
{
}

void FBSPvpForgeBand::Build(const FBSForgeSheet& Sheet)
{
	Purse = Sheet.Purse;
	WeaponRank = Sheet.WeaponRank;
	WeaponMax = Sheet.WeaponMax;
	Pages.Reset();
	FPage Weapon;
	Weapon.Title = Texts->Get(TEXT("forge.tab_weapon"));
	FPage Mutations;
	Mutations.Title = Texts->Get(TEXT("forge.mutations_header"));
	for (const FBSForgeSheetRow& R : Sheet.Rows) { (R.Kind == EBSForgeRowKind::Track ? Weapon : Mutations).Rows.Add(R); }
	if (Weapon.Rows.Num() > 0) { Pages.Add(Weapon); }
	if (Mutations.Rows.Num() > 0) { Pages.Add(Mutations); }
	if (Sheet.Sap <= 0)
	{
		return; // sans sève, une page par objet ne montrerait que des refus
	}
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		if (Item.bEnchanted || Item.Rows.IsEmpty()) { continue; }
		FPage P;
		P.Title = Item.Name;
		P.ItemId = Item.Id;
		P.Rows = Item.Rows;
		Pages.Add(P);
	}
}

void FBSPvpForgeBand::Open(const FBSForgeSheet& Sheet)
{
	Build(Sheet);
	if (Pages.IsEmpty())
	{
		return;
	}
	bOpen = true;
	Ask = FString();
	Page = FMath::Max(Payable(), 0);
	Row = FMath::Max(BSPvpForgeBandImpl::FirstPayable(Pages[Page].Rows), 0);
	for (int32 I = 0; I < Pages.Num(); ++I)
	{
		if (Pages[I].ItemId != KeptItem || Pages[I].Title != KeptTitle || !Pages[I].CanBuy()) { continue; }
		Page = I;
		Row = Pages[I].Rows.IsValidIndex(KeptRow) && Pages[I].Rows[KeptRow].CanBuy() ? KeptRow : BSPvpForgeBandImpl::FirstPayable(Pages[I].Rows);
	}
	LockS = AgainS; // l'appui qui ouvre n'achète pas
	Shown = 0.f;
	SinceCards = 0.f;
	BoughtLeft = 0.f;
	DeniedLeft = 0.f;
	for (float& L : Lift) { L = 0.f; }
	Sounds.Add(TEXT("ui.offer_open"));
}

void FBSPvpForgeBand::Close()
{
	if (bOpen && Pages.IsValidIndex(Page))
	{
		KeptItem = Pages[Page].ItemId;
		KeptTitle = Pages[Page].Title;
		KeptRow = Row;
	}
	bOpen = false;
	Ask = FString();
}

int32 FBSPvpForgeBand::Payable() const
{
	for (int32 I = 0; I < Pages.Num(); ++I) { if (Pages[I].CanBuy()) { return I; } }
	return -1;
}

void FBSPvpForgeBand::Refresh(const FBSForgeSheet& Sheet)
{
	if (!bOpen)
	{
		return;
	}
	FPage Old = Pages[Page];
	Build(Sheet);
	int32 Same = -1;
	for (int32 I = 0; I < Pages.Num(); ++I)
	{
		if (Pages[I].ItemId == Old.ItemId && Pages[I].Title == Old.Title) { Same = I; }
	}
	if (Same == -1 && BoughtLeft > 0.f && Old.Rows.IsValidIndex(BoughtRow))
	{
		// L'objet vient d'être enchanté : sa page reste le temps de voir l'enchantement posé
		if (!Old.bLeaving) { BoughtLeft = BSPvpForgeBandImpl::LeaveS; }
		Old.bLeaving = true;
		for (FBSForgeSheetRow& R : Old.Rows) { R.Action = FString(); }
		Old.Rows[BoughtRow].bDone = true;
		Page = FMath::Clamp(Page, 0, Pages.Num());
		Pages.Insert(Old, Page);
		return;
	}
	if (Same == -1)
	{
		const int32 Next = Payable();
		Page = FMath::Clamp(Next == -1 ? Page : Next, 0, FMath::Max(Pages.Num() - 1, 0));
		BoughtLeft = 0.f;
		SinceCards = 0.f;
	}
	else { Page = Same; }
	if (Pages.IsEmpty())
	{
		Close();
		return;
	}
	Row = Same == -1 ? FMath::Max(BSPvpForgeBandImpl::FirstPayable(Pages[Page].Rows), 0) : FMath::Clamp(Row, 0, Pages[Page].Rows.Num() - 1);
}

const FBSForgeSheetRow* FBSPvpForgeBand::Current() const
{
	return bOpen && Pages.IsValidIndex(Page) && Pages[Page].Rows.IsValidIndex(Row) ? &Pages[Page].Rows[Row] : nullptr;
}

void FBSPvpForgeBand::DropLeaving()
{
	for (int32 I = Pages.Num() - 1; I >= 0; --I)
	{
		if (!Pages[I].bLeaving) { continue; }
		Pages.RemoveAt(I);
		if (Pages.IsEmpty())
		{
			Close();
			return;
		}
		if (Page > I) { --Page; }
		else if (Page == I)
		{
			const int32 Next = Payable();
			Page = FMath::Clamp(Next == -1 ? Page : Next, 0, Pages.Num() - 1);
			Row = FMath::Max(BSPvpForgeBandImpl::FirstPayable(Pages[Page].Rows), 0);
			SinceCards = 0.f;
			for (float& L : Lift) { L = 0.f; }
		}
	}
}

void FBSPvpForgeBand::Turn(int32 Step)
{
	const int32 OldPage = Page;
	const int32 OldRow = Row;
	Page = FMath::Clamp(Page + Step, 0, Pages.Num() - 1);
	if (Page != OldPage) { Row = FMath::Max(BSPvpForgeBandImpl::FirstPayable(Pages[Page].Rows), 0); }
	Land(OldPage, OldRow);
}

void FBSPvpForgeBand::Move(int32 Step)
{
	const int32 OldPage = Page;
	const int32 OldRow = Row;
	Row += Step;
	if (Row < 0 && Page > 0)
	{
		--Page;
		Row = Pages[Page].Rows.Num() - 1;
	}
	else if (Row >= Pages[Page].Rows.Num() && Page + 1 < Pages.Num())
	{
		++Page;
		Row = 0;
	}
	Row = FMath::Clamp(Row, 0, FMath::Min(Pages[Page].Rows.Num(), 3) - 1);
	Land(OldPage, OldRow);
}

void FBSPvpForgeBand::Land(int32 OldPage, int32 OldRow)
{
	if (Page != OldPage)
	{
		SinceCards = 0.f;
		BoughtLeft = 0.f;
		for (float& L : Lift) { L = 0.f; }
	}
	if (Page != OldPage || Row != OldRow)
	{
		DeniedLeft = 0.f;
		Sounds.Add(TEXT("ui.card_hover"));
	}
}

void FBSPvpForgeBand::Press(EBSPvpForgeKey Key)
{
	if (!bOpen)
	{
		return;
	}
	if (Key == EBSPvpForgeKey::Prev || Key == EBSPvpForgeKey::Next)
	{
		Move(Key == EBSPvpForgeKey::Prev ? -1 : 1);
		return;
	}
	if (Key == EBSPvpForgeKey::PrevPage || Key == EBSPvpForgeKey::NextPage)
	{
		Turn(Key == EBSPvpForgeKey::PrevPage ? -1 : 1);
		return;
	}
	if (LockS > 0.f || Pages[Page].bLeaving)
	{
		return;
	}
	const int32 Index = Key == EBSPvpForgeKey::Buy ? Row : static_cast<int32>(Key) - static_cast<int32>(EBSPvpForgeKey::BuyFirst);
	if (!Pages[Page].Rows.IsValidIndex(Index))
	{
		return;
	}
	Row = Index;
	const FBSForgeSheetRow& R = Pages[Page].Rows[Index];
	if (!R.CanBuy())
	{
		NoteDenied();
		return;
	}
	LockS = AgainS;
	Ask = Pages[Page].ItemId.IsEmpty() ? R.Action : Pages[Page].ItemId + TEXT("|") + R.Action;
}

void FBSPvpForgeBand::Tick(float Dt)
{
	using namespace BSPvpForgeBandImpl;
	if (!bOpen)
	{
		return;
	}
	Shown = FMath::Min(Shown + Dt / FadeS, 1.f);
	SinceCards += Dt;
	LockS = FMath::Max(LockS - Dt, 0.f);
	BoughtLeft = FMath::Max(BoughtLeft - Dt, 0.f);
	DeniedLeft = FMath::Max(DeniedLeft - Dt, 0.f);
	for (int32 I = 0; I < 3; ++I) { Lift[I] = FMath::Clamp(Lift[I] + (I == Row ? Dt : -Dt) / 0.1f, 0.f, 1.f); }
	if (BoughtLeft <= 0.f) { DropLeaving(); }
}

FString FBSPvpForgeBand::TakeAsk()
{
	const FString Out = Ask;
	Ask = FString();
	return Out;
}

void FBSPvpForgeBand::NoteBought()
{
	BoughtLeft = BSPvpForgeBandImpl::BoughtS;
	BoughtRow = Row;
	DeniedLeft = 0.f;
	Sounds.Add(TEXT("forge.strike"));
}

void FBSPvpForgeBand::NoteDenied()
{
	DeniedLeft = BSPvpForgeBandImpl::DeniedS;
	Sounds.Add(TEXT("ui.refuse"));
}

TArray<FString> FBSPvpForgeBand::TakeSounds()
{
	const TArray<FString> Out = Sounds;
	Sounds.Reset();
	return Out;
}

TArray<FString> FBSPvpForgeBand::ArtOf(const FBSForgeSheet& Sheet)
{
	TArray<FString> Out;
	const auto Put = [&Out](const FString& Art) { if (!Art.IsEmpty() && !Out.Contains(Art)) { Out.Add(Art); } };
	for (const FBSForgeSheetRow& R : Sheet.Rows) { Put(R.Art); }
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		for (const FBSForgeSheetRow& R : Item.Rows) { Put(R.Art); }
	}
	for (const FBSForgeCost& P : Sheet.Purse) { Put(P.Icon); }
	return Out;
}

FString FBSPvpForgeBand::WhyNot(const FBSForgeSheetRow& R) const
{
	if (R.bDone || R.CanBuy()) { return FString(); }
	if (R.Kind == EBSForgeRowKind::Locked || (R.bBarred && R.Kind == EBSForgeRowKind::Mutation))
	{
		return BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.needs_rank")), {{TEXT("n"), FString::FromInt(R.Required)}});
	}
	if (R.bBarred) { return Texts->Get(TEXT("pvp.forge.weapon_max")); }
	for (const FBSForgeCost& Cost : R.Cost)
	{
		if (Cost.IsMissing())
		{
			return BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.short_of")), {{TEXT("n"), FString::FromInt(Cost.Need - Cost.Held)}, {TEXT("what"), Texts->Get(FString(TEXT("pvp.forge.res_")) + Cost.Id)}});
		}
	}
	return Texts->Get(TEXT("pvp.forge.no_effect"));
}

// --- Dessin ---------------------------------------------------------------------------------------------------------

FBSMenuRect FBSPvpForgeBand::CardRect(float W, int32 Index, int32 Count)
{
	using namespace BSPvpForgeBandImpl;
	const float N = static_cast<float>(FMath::Max(Count, 1));
	const float Line = N * CardW + (N - 1.f) * GapPx;
	return FBSMenuRect{(W - Line) * 0.5f + (CardW + GapPx) * static_cast<float>(Index), IBSPvpCanvas::Height - BottomPx - CardH, CardW, CardH};
}

FBSMenuRect FBSPvpForgeBand::Bounds(float W)
{
	using namespace BSPvpForgeBandImpl;
	const float Total = 3.f * CardW + 2.f * (GapPx + ColumnGap + ColumnWidth(W));
	const float High = CardH + LiftPx + TabH;
	return FBSMenuRect{(W - Total) * 0.5f, IBSPvpCanvas::Height - BottomPx - High, Total, High};
}

void FBSPvpForgeBand::Draw(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const
{
	if (!bOpen)
	{
		return;
	}
	for (int32 I = 0; I < Pages[Page].Rows.Num() && I < 3; ++I) { DrawCard(C, Pal, I, bPad); }
	C.SetLayer(Shown, 0.f);
	DrawTabs(C, Pal);
	DrawHelp(C, Pal, bPad);
	DrawDetail(C, Pal);
	C.SetLayer(1.f, 0.f);
	C.Flush();
}

void FBSPvpForgeBand::DrawTabs(IBSPvpCanvas& C, const FBSPvpPalette& Pal) const
{
	using namespace BSPvpForgeBandImpl;
	const FBSMenuRect Left = CardRect(C.Width(), 0, 3);
	const int32 Count = FMath::Min(Pages.Num(), MaxTabs);
	const int32 First = FMath::Clamp(Page - Count / 2, 0, Pages.Num() - Count);
	const float Wide = 3.f * CardW + 2.f * GapPx;
	const FBSMenuRect Bar{Left.X, Left.Y - LiftPx - TabH, Wide, TabH - 4.f};
	BSPvpDraw::Plate(C, Bar, 8.f, Pal, 0.8f);
	// Des pages hors de la barre : une pointe de ce côté le dit
	const auto Point = [&C, &Pal, &Bar](float X, float Way)
	{
		const float Mid = Bar.Y + 15.f;
		C.Fill(TArray<FBSMenuPoint>{{X, Mid - 6.f}, {X + 7.f * Way, Mid}, {X, Mid + 6.f}}, Pal.Ink.WithA(0.85f));
	};
	if (First > 0) { Point(Bar.X + 12.f, -1.f); }
	if (First + Count < Pages.Num()) { Point(Bar.Right() - 12.f, 1.f); }
	const float Slot = Wide / static_cast<float>(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		const FPage& P = Pages[First + I];
		const bool bNow = First + I == Page;
		const bool bPay = P.CanBuy();
		const FString Name = BSPvpDraw::Fit(C, Tech, P.Title, SmallPx, Slot - 44.f);
		const float Nw = C.TextWidth(Name, Tech, SmallPx);
		const float X = Bar.X + Slot * (static_cast<float>(I) + 0.5f) - Nw * 0.5f;
		C.Text(X, Bar.Y + 4.f, Name, Tech, SmallPx, Pal.Ink.WithA(bNow ? 1.f : (bPay ? 0.8f : 0.5f)));
		// Losange : quelque chose s'y paie tout de suite
		if (bPay) { Diamond(C, FBSMenuPoint{X - 13.f, Bar.Y + 15.f}, 5.f, Steel.WithA(bNow ? 1.f : 0.8f)); }
		if (bNow) { C.Rect(FBSMenuRect{X - 4.f, Bar.Bottom() - 3.f, Nw + 8.f, 3.f}, Pal.Ink); }
	}
}

void FBSPvpForgeBand::DrawCard(IBSPvpCanvas& C, const FBSPvpPalette& Pal, int32 Index, bool bPad) const
{
	using namespace BSPvpForgeBandImpl;
	const FBSForgeSheetRow& Now = Pages[Page].Rows[Index];
	const float In = FMath::Clamp((SinceCards - StaggerS * static_cast<float>(Index)) / AppearS, 0.f, 1.f);
	const float Ease = 1.f - (1.f - In) * (1.f - In);
	const float Up = Lift[Index];
	const bool bPay = Now.CanBuy();
	const bool bDenied = DeniedLeft > 0.f && Index == Row;
	const float Struck = BoughtLeft > 0.f && Index == BoughtRow ? FMath::Min(BoughtLeft / BoughtS, 1.f) : 0.f;
	C.SetLayer(Shown * Ease, bReduceMotion ? 0.f : 18.f * (1.f - Ease) - LiftPx * Up + 5.f * Struck);
	const float K = bPay || Now.bDone ? FMath::Lerp(0.85f, 1.f, Up) : FMath::Lerp(PoorK, 0.85f, Up);
	const FBSMenuRect R = CardRect(C.Width(), Index, FMath::Min(Pages[Page].Rows.Num(), 3));
	const FBSMenuColor Line = bDenied ? Worse : Pal.Ink.WithA(Up);
	BSPvpDraw::Plate(C, R, 10.f, Pal, FMath::Lerp(RestPlate, 1.f, Up), Up > 0.01f ? &Line : nullptr);
	C.Rect(FBSMenuRect{R.X + 10.f, R.Y, R.W - 20.f, 4.f}, bPay ? Steel.WithA(K) : Pal.Ink.WithA(0.16f));

	// En-tête : rangs de la voie, ou genre de l'achat
	FString Head;
	if (Now.Kind == EBSForgeRowKind::Track)
	{
		Head = Now.bDone ? Texts->Get(TEXT("forge.mastered")) : BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.rank")), {{TEXT("n"), FString::FromInt(Now.Rank)}, {TEXT("max"), FString::FromInt(Now.Max)}});
		for (int32 I = 0; I < Now.Max && I < 8; ++I)
		{
			C.Rect(FBSMenuRect{R.X + PadPx + 17.f * static_cast<float>(I), R.Y + 37.f, 12.f, 3.f}, I < Now.Rank ? Pal.Ink.WithA(K) : Pal.Ink.WithA(0.16f));
		}
	}
	else if (Now.Kind == EBSForgeRowKind::Enchant) { Head = Texts->Get(Now.bDone ? TEXT("pvp.forge.enchanted") : TEXT("pvp.forge.enchant")); }
	else { Head = Texts->Get(Now.bDone ? TEXT("forge.mutation_on") : TEXT("pvp.forge.mutation")); }
	C.Text(R.X + PadPx, R.Y + 12.f, Head, Tech, SmallPx, (Now.bDone ? Steel : Pal.Ink).WithA(0.9f * K));
	if (!bPad && Now.Kind != EBSForgeRowKind::Locked)
	{
		const FString Digit = FString::FromInt(Index + 1);
		BSPvpDraw::Keycap(C, R.Right() - PadPx - BSPvpDraw::KeycapWidth(C, Digit, SmallPx), R.Y + 12.f, Digit, SmallPx, Pal, bPay ? K : 0.45f);
	}

	const FBSMenuRect Art = BSPvpDraw::Bezel(C, FBSMenuRect{R.X + PadPx, R.Y + 48.f, ArtPx, ArtPx}, 1.f);
	if (!Now.Art.IsEmpty()) { C.Image(Now.Art, Art, K); }
	else { BSPvpDraw::Glyph(C, TEXT("lock"), Art.Grow(-6.f), Pal.Ink.WithA(0.6f)); }
	const float Tx = R.X + PadPx + ArtPx + 12.f;
	const float Tw = R.Right() - PadPx - Tx;
	const FString Label = Now.Kind == EBSForgeRowKind::Locked ? Texts->Get(TEXT("forge.mutations_header")) : Now.Label;
	TArray<FString> Name = BSPvpDraw::Wrap(C, EBSMenuFont::Title, Label, NamePx, Tw);
	if (Name.Num() > 2) { Name = {Name[0], BSPvpDraw::Fit(C, EBSMenuFont::Title, Name[1] + TEXT(" ") + Name[2], NamePx, Tw)}; }
	const float High = NamePx * 1.16f;
	float Y = R.Y + 48.f + (ArtPx - High * static_cast<float>(Name.Num())) * 0.5f;
	for (const FString& L : Name)
	{
		C.Text(Tx, Y, L, EBSMenuFont::Title, NamePx, Pal.Ink.WithA(K));
		Y += High;
	}

	// Pied : le prix, ou ce qui manque quand on insiste
	const float Foot = R.Bottom() - 32.f;
	const FString Why = WhyNot(Now);
	if (!Why.IsEmpty() && (bDenied || Now.bBarred || Now.Cost.IsEmpty()))
	{
		C.Text(R.X + PadPx, Foot, BSPvpDraw::Fit(C, Tech, Why, SmallPx, R.W - 2.f * PadPx), Tech, SmallPx, bDenied ? Worse : Pal.Ink.WithA(0.75f));
	}
	else if (!Now.bDone)
	{
		float X = R.X + PadPx;
		for (const FBSForgeCost& Cost : Now.Cost)
		{
			const FString Need = FString::FromInt(Cost.Need);
			C.Image(Cost.Icon, FBSMenuRect{X, Foot, IconPx, IconPx}, K);
			X += IconPx + 5.f;
			C.Text(X, Foot + 1.f, Need, EBSMenuFont::Number, TextPx, Cost.IsMissing() ? Worse : Pal.Ink.WithA(K));
			X += C.TextWidth(Need, EBSMenuFont::Number, TextPx) + 16.f;
		}
	}
	if (Struck > 0.f) { C.Rect(R.Grow(-2.f), FBSMenuColor{1.f, 1.f, 1.f, 0.4f * Struck}); }
}

void FBSPvpForgeBand::DrawHelp(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const
{
	using namespace BSPvpForgeBandImpl;
	struct FHelp { FString Key; FString Words; };
	const FBSForgeSheetRow* Now = Current();
	const TArray<FHelp> Helps = {
		{Texts->Get(bPad ? TEXT("pvp.forge.cross") : TEXT("pvp.band.wheel")), Texts->Get(TEXT("pvp.band.change"))},
		{Texts->Get(bPad ? TEXT("pvp.forge.pad_pages") : TEXT("pvp.forge.key_pages")), Texts->Get(TEXT("pvp.forge.page"))},
		{BuyKey.IsEmpty() ? FString(bPad ? TEXT("X") : TEXT("F")) : BuyKey, Texts->Get(TEXT("pvp.forge.buy"))},
		{Texts->Get(bPad ? TEXT("end.pad_hub") : TEXT("end.key_hub")), Texts->Get(TEXT("pvp.forge.leave"))}};
	const float RowH = BSPvpDraw::KeycapHeight(SmallPx) + 5.f;
	const float H = PadPx * 2.f + 34.f + 26.f + 34.f + RowH * static_cast<float>(Helps.Num());
	const float W = ColumnWidth(C.Width());
	const FBSMenuRect R{CardRect(C.Width(), 0, 3).X - ColumnGap - W, IBSPvpCanvas::Height - BottomPx - H, W, H};
	BSPvpDraw::Plate(C, R, 10.f, Pal, 0.92f);
	float Y = R.Y + PadPx - 4.f;
	C.Text(R.X + PadPx, Y, Texts->Get(TEXT("pvp.vitals.forge")), EBSMenuFont::Title, 28.f, Pal.Ink);
	Y += 36.f;
	C.Text(R.X + PadPx, Y, BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.weapon_rank")), {{TEXT("n"), FString::FromInt(WeaponRank)}, {TEXT("max"), FString::FromInt(WeaponMax)}}), Tech, SmallPx, Steel);
	Y += 28.f;
	// Écarts égaux entre les ressources, d'après la largeur vraie des nombres : cinq chiffres d'or ne touchent pas le fer
	const int32 Kinds = FMath::Min(Purse.Num(), 4);
	float Taken = 0.f;
	for (int32 I = 0; I < Kinds; ++I) { Taken += 25.f + C.TextWidth(FString::FromInt(Purse[I].Held), EBSMenuFont::Number, SmallPx); }
	const float Gap = FMath::Clamp((W - 2.f * PadPx - Taken) / static_cast<float>(FMath::Max(Kinds - 1, 1)), 4.f, 26.f);
	float X = R.X + PadPx;
	for (int32 I = 0; I < Kinds; ++I)
	{
		C.Image(Purse[I].Icon, FBSMenuRect{X, Y, 22.f, 22.f});
		C.Text(X + 25.f, Y, FString::FromInt(Purse[I].Held), EBSMenuFont::Number, SmallPx, Pal.Ink);
		X += 25.f + C.TextWidth(FString::FromInt(Purse[I].Held), EBSMenuFont::Number, SmallPx) + Gap;
	}
	Y += 32.f;
	for (int32 I = 0; I < Helps.Num(); ++I)
	{
		const float A = I == 2 && (!Now || !Now->CanBuy()) ? 0.45f : 1.f;
		const float Kw = BSPvpDraw::Keycap(C, R.X + PadPx, Y, Helps[I].Key, SmallPx, Pal, A);
		C.Text(R.X + PadPx + Kw + 10.f, Y + 2.f, BSPvpDraw::Fit(C, Tech, Helps[I].Words, SmallPx, W - 2.f * PadPx - Kw - 10.f), Tech, SmallPx, Pal.Ink.WithA(A));
		Y += RowH;
	}
}

void FBSPvpForgeBand::DrawDetail(IBSPvpCanvas& C, const FBSPvpPalette& Pal) const
{
	using namespace BSPvpForgeBandImpl;
	const FBSForgeSheetRow* Now = Current();
	if (!Now)
	{
		return;
	}
	const float W = ColumnWidth(C.Width());
	const float In = W - 2.f * PadPx;
	const bool bValue = Now->Line.bValid && Now->Kind != EBSForgeRowKind::Locked;
	FString Said;
	if (Now->Kind == EBSForgeRowKind::Track) { Said = Now->Desc; }
	else if (Now->Kind == EBSForgeRowKind::Enchant) { Said = BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.on_item")), {{TEXT("item"), Pages[Page].Title}}); }
	else { Said = Texts->Get(TEXT("pvp.forge.mutation_say")); }
	const TArray<FString> Lines = BSPvpDraw::Wrap(C, Tech, Said, TextPx, In);
	const FString Why = WhyNot(*Now);
	const TArray<FString> Reason = Why.IsEmpty() ? TArray<FString>() : BSPvpDraw::Wrap(C, Tech, Why, SmallPx, In);
	const float HeadH = SmallPx * Leading + 4.f;
	const float ValueH = bValue ? 56.f : 0.f;
	const float H = 2.f * PadPx + HeadH + TextPx * Leading * static_cast<float>(Lines.Num()) + ValueH + (Reason.Num() > 0 ? 6.f : 0.f) + SmallPx * Leading * static_cast<float>(Reason.Num());
	const float Tall = FMath::Max(H, CardH);
	const FBSMenuRect R{CardRect(C.Width(), 2, 3).Right() + ColumnGap, IBSPvpCanvas::Height - BottomPx - Tall, W, Tall};
	BSPvpDraw::Plate(C, R, 10.f, Pal, 0.92f);
	float Y = R.Y + PadPx - 3.f;
	const FString Label = Now->Kind == EBSForgeRowKind::Locked ? Texts->Get(TEXT("forge.mutations_header")) : Now->Label;
	C.Text(R.X + PadPx, Y, BSPvpDraw::Fit(C, Tech, Label, SmallPx, In), Tech, SmallPx, Steel);
	Y += HeadH;
	for (const FString& L : Lines)
	{
		C.Text(R.X + PadPx, Y, L, Tech, TextPx, Pal.Ink);
		Y += TextPx * Leading;
	}
	if (bValue)
	{
		const FBSForgeStatLine& V = Now->Line;
		Y += 8.f;
		C.Text(R.X + PadPx, Y, BSPvpDraw::Fit(C, Tech, V.Label, SmallPx, In), Tech, SmallPx, Pal.Ink.WithA(0.7f));
		// Déjà acquis : la valeur du moment seule ; sinon avant → après
		const FString& Last = Now->bDone || V.After.IsEmpty() ? V.Before : V.After;
		const float Aw = C.TextWidth(Last, EBSMenuFont::Number, 22.f);
		C.Text(R.X + PadPx, Y + 20.f, Last, EBSMenuFont::Number, 22.f, Now->bDone ? Pal.Ink : Better, EBSMenuAlign::Right, In);
		if (!Now->bDone && !V.After.IsEmpty()) { C.Text(R.X + PadPx, Y + 22.f, V.Before + TEXT("  →  "), Tech, SmallPx, Pal.Ink.WithA(0.7f), EBSMenuAlign::Right, In - Aw); }
		Y += ValueH - 8.f;
	}
	Y += Reason.Num() > 0 ? 6.f : 0.f;
	for (const FString& L : Reason)
	{
		C.Text(R.X + PadPx, Y, L, Tech, SmallPx, Worse);
		Y += SmallPx * Leading;
	}
}
