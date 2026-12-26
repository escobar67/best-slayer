#include "PvP/BSPvpForgeBand.h"

#include "PvP/BSPvpVitals.h"
#include "UI/Menus/BSMenuPause.h"
#include "UI/Menus/BSMenuTexts.h"

namespace BSPvpForgeBandImpl
{
	constexpr EBSMenuFont Tech = EBSMenuFont::Label;
	/** Un étal étroit contre le bord droit : le héros, la visée et le sol autour d'eux restent à découvert. */
	constexpr float RightPx = 40.f;
	constexpr float TopPx = 300.f;
	constexpr float BottomPx = 190.f;
	constexpr float PanelW = 392.f;
	constexpr float GapPx = 8.f;
	constexpr float PadPx = 14.f;
	constexpr float HeadH = 78.f;
	constexpr float TabH = 32.f;
	constexpr float CardH = 86.f;
	constexpr float ArtPx = 50.f;
	constexpr float IconPx = 22.f;
	constexpr float SlidePx = 10.f;
	constexpr float FadeS = 0.15f;
	constexpr float AppearS = 0.2f;
	constexpr float StaggerS = 0.05f;
	constexpr float BoughtS = 0.45f;
	/** L'enchantement est l'achat le plus rare : sa carte reste un peu plus. */
	constexpr float LeaveS = 0.7f;
	/** Appui qui ouvre : un second, nerveux, ne doit rien acheter. */
	constexpr float OpenLockS = 0.45f;
	/** Tenir la touche Interagir ce temps forge. */
	constexpr float HoldS = 0.35f;
	constexpr float DeniedS = 0.8f;
	/** Cartes hors de prix : lisibles, mais en retrait. */
	constexpr float PoorK = 0.62f;
	constexpr float RestPlate = 0.7f;
	constexpr float NamePx = 23.f;
	constexpr float SmallPx = 18.f;
	constexpr float TextPx = 19.f;
	constexpr float HelpPx = 17.f;
	constexpr float Leading = 1.28f;

	const FBSMenuColor Better = FBSMenuColor::Hex(0x9EDB94);
	const FBSMenuColor Worse = FBSMenuColor::Hex(0xF2806B);
	const FBSMenuColor Steel = FBSMenuColor::Hex(0x9EC6CE);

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
		return; // sans sève, la page ne montrerait que des refus
	}
	// Une seule page d'enchantement, sur l'objet le plus rare qui n'en a pas et peut en recevoir un ; un objet ramassé ne remplace pas celui qu'on regarde
	const FBSForgeSheetItem* Best = nullptr;
	const auto Weight = [this](const FBSForgeSheetItem& Item)
	{
		return (BSPvpForgeBandImpl::FirstPayable(Item.Rows) != -1 ? 1000 : 0) + (Item.Id == OnItem ? 100 : 0) + Item.RarityRank;
	};
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		if (Item.bEnchanted || Item.Rows.IsEmpty()) { continue; }
		if (!Best || Weight(Item) > Weight(*Best)) { Best = &Item; }
	}
	OnItem = Best ? Best->Id : FString();
	if (!Best)
	{
		return;
	}
	FPage P;
	P.Title = Texts->Get(TEXT("pvp.forge.enchant"));
	P.ItemId = Best->Id;
	P.ItemName = Best->Name;
	P.Rows = Best->Rows;
	Pages.Add(P);
}

void FBSPvpForgeBand::Open(const FBSForgeSheet& Sheet)
{
	OnItem = FString();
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
		if (Pages[I].Title != KeptTitle || !Pages[I].CanBuy()) { continue; }
		Page = I;
		// Un autre objet a pris la page : la carte choisie ne vaut plus
		Row = Pages[I].ItemId == KeptItem && Pages[I].Rows.IsValidIndex(KeptRow) && Pages[I].Rows[KeptRow].CanBuy() ? KeptRow : BSPvpForgeBandImpl::FirstPayable(Pages[I].Rows);
	}
	LockS = FMath::Max(AgainS, BSPvpForgeBandImpl::OpenLockS); // l'appui qui ouvre n'achète pas
	Shown = 0.f;
	SinceCards = 0.f;
	BoughtLeft = 0.f;
	DeniedLeft = 0.f;
	HeldS = -1.f; // la touche qui ouvre peut être encore tenue
	for (float& L : Lift) { L = 0.f; }
	Sounds.Add(TEXT("ui.offer_open"));
}

void FBSPvpForgeBand::Close()
{
	if (bOpen && Pages.IsValidIndex(Page))
	{
		KeptTitle = Pages[Page].Title;
		KeptItem = Pages[Page].ItemId;
		KeptRow = Row;
	}
	bOpen = false;
	HeldS = -1.f;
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
		// L'objet suivant attend derrière, à la même place
		After = FPage();
		if (Pages.Num() > 0 && !Pages.Last().ItemId.IsEmpty())
		{
			After = Pages.Last();
			Pages.RemoveAt(Pages.Num() - 1);
		}
		Pages.Add(Old);
		Page = Pages.Num() - 1;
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
		// La carte change sous le doigt : un appui déjà parti n'achète pas ce que personne n'a lu
		if (Page == I)
		{
			LockS = BSPvpForgeBandImpl::OpenLockS;
			HeldS = -1.f;
		}
		Pages.RemoveAt(I);
		if (!After.ItemId.IsEmpty())
		{
			Pages.Add(After); // la page d'enchantement est toujours la dernière
			After = FPage();
			if (Page == I && Pages[I].CanBuy())
			{
				Row = BSPvpForgeBandImpl::FirstPayable(Pages[I].Rows);
				SinceCards = 0.f;
				continue;
			}
		}
		if (Pages.IsEmpty())
		{
			Close();
			return;
		}
		if (Page == I)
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
		HeldS = -1.f; // l'appui visait la carte d'avant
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
	if (Key == EBSPvpForgeKey::HoldDown)
	{
		HeldS = 0.f;
		PressedS = 0.f;
		return;
	}
	if (Key == EBSPvpForgeKey::HoldUp || Key == EBSPvpForgeKey::HoldUpClose)
	{
		const bool bTap = HeldS >= 0.f && PressedS < BSPvpForgeBandImpl::HoldS;
		HeldS = -1.f;
		if (bTap && Key == EBSPvpForgeKey::HoldUp) { Cycle(); }
		else if (bTap) { Close(); }
		return;
	}
	const int32 Pick = static_cast<int32>(Key) - static_cast<int32>(EBSPvpForgeKey::PickFirst);
	if (Pages[Page].Rows.IsValidIndex(Pick))
	{
		const int32 OldRow = Row;
		Row = Pick;
		Land(Page, OldRow);
	}
}

void FBSPvpForgeBand::Cycle()
{
	if (Page < Pages.Num() - 1 || Row < FMath::Min(Pages[Page].Rows.Num(), 3) - 1)
	{
		Move(1);
		return;
	}
	const int32 OldPage = Page;
	const int32 OldRow = Row;
	Page = 0;
	Row = 0;
	Land(OldPage, OldRow);
}

void FBSPvpForgeBand::Buy()
{
	if (LockS > 0.f || Pages[Page].bLeaving)
	{
		return;
	}
	if (!Pages[Page].Rows.IsValidIndex(Row))
	{
		return;
	}
	const FBSForgeSheetRow& R = Pages[Page].Rows[Row];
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
	PressedS += Dt;
	if (HeldS >= 0.f && LockS <= 0.f)
	{
		HeldS += Dt;
		if (HeldS >= HoldS)
		{
			HeldS = -1.f;
			Buy();
		}
	}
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
	if (R.bDone || R.CanBuy() || Pages[Page].bLeaving) { return FString(); }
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

FBSMenuRect FBSPvpForgeBand::Bounds(float W)
{
	using namespace BSPvpForgeBandImpl;
	FBSMenuRect R{W - RightPx - PanelW, TopPx, PanelW, IBSPvpCanvas::Height - BottomPx - TopPx};
	// En 4:3, l'étal arrive au-dessus de la lame et des compétences : il monte au lieu de les couvrir
	const FBSMenuRect Life = FBSPvpVitals::Block(W);
	if (R.X < Life.Right() + 10.f) { R.Y = FMath::Min(R.Y, Life.Y - 10.f - R.H); }
	return R;
}

void FBSPvpForgeBand::Draw(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const
{
	using namespace BSPvpForgeBandImpl;
	if (!bOpen)
	{
		return;
	}
	const FBSMenuRect All = Bounds(C.Width());
	C.SetLayer(Shown, 0.f);
	DrawHead(C, Pal, FBSMenuRect{All.X, All.Y, All.W, HeadH});
	DrawTabs(C, Pal, FBSMenuRect{All.X, All.Y + HeadH + 4.f, All.W, TabH});
	float Y = All.Y + HeadH + 4.f + TabH + GapPx;
	for (int32 I = 0; I < Pages[Page].Rows.Num() && I < 3; ++I)
	{
		const FDetail More = DetailOf(C, Pages[Page].Rows[I]);
		// La carte choisie s'ouvre sur sa description, les autres restent basses
		const FBSMenuRect R{All.X, Y, All.W, CardH + More.High * Lift[I]};
		DrawCard(C, Pal, I, R, More, bPad);
		Y += R.H + GapPx;
	}
	C.SetLayer(Shown, 0.f);
	DrawHelp(C, Pal, FBSMenuPoint{All.X, Y}, bPad);
	C.SetLayer(1.f, 0.f);
	C.Flush();
}

void FBSPvpForgeBand::DrawHead(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSMenuRect& R) const
{
	using namespace BSPvpForgeBandImpl;
	BSPvpDraw::Plate(C, R, 10.f, Pal, 0.92f);
	const float In = R.W - 2.f * PadPx;
	C.Text(R.X + PadPx, R.Y + 6.f, Texts->Get(TEXT("pvp.vitals.forge")), EBSMenuFont::Title, 28.f, Pal.Ink);
	C.Text(R.X + PadPx, R.Y + 14.f, BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.weapon_rank")), {{TEXT("n"), FString::FromInt(WeaponRank)}, {TEXT("max"), FString::FromInt(WeaponMax)}}), Tech, SmallPx, Steel, EBSMenuAlign::Right, In);
	// Écarts égaux entre les ressources, d'après la largeur vraie des nombres : cinq chiffres d'or ne touchent pas le fer
	const int32 Kinds = FMath::Min(Purse.Num(), 4);
	float Taken = 0.f;
	for (int32 I = 0; I < Kinds; ++I) { Taken += 27.f + C.TextWidth(FString::FromInt(Purse[I].Held), EBSMenuFont::Number, SmallPx); }
	const float Gap = FMath::Clamp((In - Taken) / static_cast<float>(FMath::Max(Kinds - 1, 1)), 4.f, 40.f);
	float X = R.X + PadPx;
	for (int32 I = 0; I < Kinds; ++I)
	{
		const FString Held = FString::FromInt(Purse[I].Held);
		C.Image(Purse[I].Icon, FBSMenuRect{X, R.Y + 45.f, IconPx, IconPx});
		C.Text(X + 27.f, R.Y + 45.f, Held, EBSMenuFont::Number, SmallPx, Pal.Ink);
		X += 27.f + C.TextWidth(Held, EBSMenuFont::Number, SmallPx) + Gap;
	}
}

void FBSPvpForgeBand::DrawTabs(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSMenuRect& Bar) const
{
	using namespace BSPvpForgeBandImpl;
	BSPvpDraw::Plate(C, Bar, 8.f, Pal, 0.8f);
	// Écarts égaux entre les titres : « Enchantement » prend la place que « Arme » laisse
	float Taken = 0.f;
	for (const FPage& P : Pages) { Taken += C.TextWidth(P.Title, Tech, SmallPx) + (P.CanBuy() ? 14.f : 0.f); }
	const float Gap = (Bar.W - Taken) / static_cast<float>(Pages.Num());
	float X = Bar.X + Gap * 0.5f;
	for (int32 I = 0; I < Pages.Num(); ++I)
	{
		const bool bNow = I == Page;
		const bool bPay = Pages[I].CanBuy();
		const FString& Name = Pages[I].Title;
		const float Nw = C.TextWidth(Name, Tech, SmallPx);
		X += bPay ? 14.f : 0.f;
		C.Text(X, Bar.Y + 4.f, Name, Tech, SmallPx, Pal.Ink.WithA(bNow ? 1.f : (bPay ? 0.85f : 0.72f)));
		// Losange : quelque chose s'y paie tout de suite
		if (bPay) { Diamond(C, FBSMenuPoint{X - 10.f, Bar.Y + 16.f}, 4.5f, Steel.WithA(bNow ? 1.f : 0.8f)); }
		if (bNow) { C.Rect(FBSMenuRect{X - 4.f, Bar.Bottom() - 3.f, Nw + 8.f, 3.f}, Pal.Ink); }
		X += Nw + Gap;
	}
}

FBSPvpForgeBand::FDetail FBSPvpForgeBand::DetailOf(IBSPvpCanvas& C, const FBSForgeSheetRow& Now) const
{
	using namespace BSPvpForgeBandImpl;
	const float In = PanelW - 2.f * PadPx;
	FDetail D;
	FString Said;
	if (Now.Kind == EBSForgeRowKind::Track) { Said = Now.Desc; }
	else if (Now.Kind == EBSForgeRowKind::Enchant) { Said = Texts->Get(TEXT("pvp.forge.on_item")); }
	else { Said = Texts->Get(Now.Kind == EBSForgeRowKind::Locked ? FString(TEXT("pvp.forge.mutation_say")) : FString(TEXT("pvp.forge.mut_")) + Now.Id); }
	D.Lines = BSPvpDraw::Wrap(C, Tech, Said, TextPx, In);
	if (D.Lines.Num() > 3) { D.Lines = {D.Lines[0], D.Lines[1], BSPvpDraw::Fit(C, Tech, D.Lines[2] + TEXT(" ") + D.Lines[3], TextPx, In)}; }
	D.bValue = Now.Line.bValid && Now.Kind != EBSForgeRowKind::Locked;
	// Le pied de la carte porte déjà le motif d'une carte fermée : ici, seulement ce qui manque pour payer
	if (!Now.bBarred && !Now.Cost.IsEmpty()) { D.Why = WhyNot(Now); }
	D.High = 4.f + TextPx * Leading * static_cast<float>(D.Lines.Num()) + (D.bValue ? 28.f : 0.f) + (D.Why.IsEmpty() ? 0.f : 25.f) + 8.f;
	return D;
}

void FBSPvpForgeBand::DrawCard(IBSPvpCanvas& C, const FBSPvpPalette& Pal, int32 Index, const FBSMenuRect& R, const FDetail& More, bool bPad) const
{
	using namespace BSPvpForgeBandImpl;
	const FBSForgeSheetRow& Now = Pages[Page].Rows[Index];
	const float In = FMath::Clamp((SinceCards - StaggerS * static_cast<float>(Index)) / AppearS, 0.f, 1.f);
	const float Ease = 1.f - (1.f - In) * (1.f - In);
	const float Up = Lift[Index];
	const bool bPay = Now.CanBuy();
	const bool bDenied = DeniedLeft > 0.f && Index == Row;
	const float Struck = BoughtLeft > 0.f && Index == BoughtRow ? FMath::Min(BoughtLeft / BoughtS, 1.f) : 0.f;
	C.SetLayer(Shown * Ease, bReduceMotion ? 0.f : SlidePx * (1.f - Ease) + 4.f * Struck);
	const float K = bPay || Now.bDone ? FMath::Lerp(0.85f, 1.f, Up) : FMath::Lerp(PoorK, 0.85f, Up);
	const FBSMenuColor Line = bDenied ? Worse : Pal.Ink.WithA(Up);
	BSPvpDraw::Plate(C, R, 10.f, Pal, FMath::Lerp(RestPlate, 0.96f, Up), Up > 0.01f ? &Line : nullptr);
	// Payable tout de suite : son bord du bas s'allume
	if (bPay) { C.RectH(FBSMenuRect{R.X + 10.f, R.Bottom() - 3.f, R.W - 20.f, 3.f}, Steel.WithA(K), Steel.WithA(0.1f * K)); }

	const FBSMenuRect Art = BSPvpDraw::Bezel(C, FBSMenuRect{R.X + PadPx, R.Y + (CardH - ArtPx) * 0.5f, ArtPx, ArtPx}, 1.f);
	if (!Now.Art.IsEmpty()) { C.Image(Now.Art, Art, K); }
	else { BSPvpDraw::Glyph(C, TEXT("lock"), Art.Grow(-6.f), Pal.Ink.WithA(0.6f)); }
	const float Tx = R.X + PadPx + ArtPx + 14.f;
	const float Tw = R.Right() - PadPx - Tx;
	float KeyW = 0.f;
	if (!bPad && Index < 3 && bPickKeys[Index] && Now.Kind != EBSForgeRowKind::Locked)
	{
		const FString Digit = FString::FromInt(Index + 1);
		KeyW = BSPvpDraw::KeycapWidth(C, Digit, SmallPx);
		BSPvpDraw::Keycap(C, R.Right() - PadPx - KeyW, R.Y + 10.f, Digit, SmallPx, Pal, K); // elle choisit, elle n'achète pas
		KeyW += 10.f;
	}
	const bool bLocked = Now.Kind == EBSForgeRowKind::Locked;
	const FString Label = bLocked ? Texts->Get(TEXT("pvp.forge.sealed")) : Now.Label;
	C.Text(Tx, R.Y + 8.f, BSPvpDraw::Fit(C, EBSMenuFont::Title, Label, NamePx, Tw - KeyW), EBSMenuFont::Title, NamePx, Pal.Ink.WithA(K));

	// À droite du pied : rangs de la voie, objet enchanté, ou état
	const float Foot = R.Y + 50.f;
	FString State;
	if (Now.Kind == EBSForgeRowKind::Track) { State = Now.bDone ? Texts->Get(TEXT("forge.mastered")) : BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.rank")), {{TEXT("n"), FString::FromInt(Now.Rank)}, {TEXT("max"), FString::FromInt(Now.Max)}}); }
	else if (Now.bDone) { State = Texts->Get(Now.Kind == EBSForgeRowKind::Enchant ? TEXT("pvp.forge.enchanted") : TEXT("forge.mutation_on")); }
	else if (Now.Kind == EBSForgeRowKind::Enchant) { State = Pages[Page].ItemName; }
	const FString Why = WhyNot(Now);
	float X = Tx;
	if (!Why.IsEmpty() && (Now.bBarred || Now.Cost.IsEmpty()))
	{
		State = FString(); // le motif suffit
		C.Text(X, Foot, BSPvpDraw::Fit(C, Tech, Why, SmallPx, Tw), Tech, SmallPx, bDenied ? Worse : Pal.Ink.WithA(0.75f));
	}
	else if (!Now.bDone)
	{
		for (const FBSForgeCost& Cost : Now.Cost)
		{
			const FString Need = FString::FromInt(Cost.Need);
			C.Image(Cost.Icon, FBSMenuRect{X, Foot, IconPx, IconPx}, K);
			X += IconPx + 4.f;
			C.Text(X, Foot, Need, EBSMenuFont::Number, TextPx, Cost.IsMissing() ? Worse : Pal.Ink.WithA(K));
			X += C.TextWidth(Need, EBSMenuFont::Number, TextPx) + 12.f;
		}
	}
	if (!State.IsEmpty())
	{
		const float Room = R.Right() - PadPx - X;
		C.Text(X, Foot + 1.f, BSPvpDraw::Fit(C, Tech, State, SmallPx, Room), Tech, SmallPx, (Now.bDone ? Steel : Pal.Ink).WithA(0.85f * K), EBSMenuAlign::Right, Room);
	}
	if (Now.Kind == EBSForgeRowKind::Track)
	{
		for (int32 I = 0; I < Now.Max && I < 8; ++I)
		{
			C.Rect(FBSMenuRect{Tx + 17.f * static_cast<float>(I), R.Y + 40.f, 12.f, 3.f}, I < Now.Rank ? Pal.Ink.WithA(K) : Pal.Ink.WithA(0.3f));
		}
	}
	// Description, une fois la carte assez ouverte pour la contenir
	const float Seen = FMath::Clamp((Up - 0.6f) / 0.4f, 0.f, 1.f);
	if (Seen > 0.f) { DrawDetail(C, Pal, Now, FBSMenuRect{R.X + PadPx, R.Y + CardH + 4.f, R.W - 2.f * PadPx, More.High}, More, Seen); }
	// Touche tenue à la manette : la barre se remplit au pied de la carte
	if (Index == Row && HeldS > 0.08f && bPay) { C.Rect(FBSMenuRect{R.X + 10.f, R.Bottom() - 5.f, (R.W - 20.f) * FMath::Min(HeldS / HoldS, 1.f), 4.f}, Pal.Ink); }
	if (Struck > 0.f) { C.Rect(R.Grow(-2.f), FBSMenuColor{1.f, 1.f, 1.f, 0.4f * Struck}); }
}

void FBSPvpForgeBand::DrawDetail(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSForgeSheetRow& Now, const FBSMenuRect& R, const FDetail& More, float A) const
{
	using namespace BSPvpForgeBandImpl;
	float Y = R.Y;
	for (const FString& L : More.Lines)
	{
		C.Text(R.X, Y, L, Tech, TextPx, Pal.Ink.WithA(A));
		Y += TextPx * Leading;
	}
	if (More.bValue)
	{
		// Déjà acquis : la valeur du moment seule ; sinon avant → après
		const FBSForgeStatLine& V = Now.Line;
		const bool bStep = !Now.bDone && !V.After.IsEmpty();
		const FString& Last = bStep ? V.After : V.Before;
		const FString From = bStep ? V.Before + TEXT("  →  ") : FString();
		const float Aw = C.TextWidth(Last, EBSMenuFont::Number, 21.f);
		const float Bw = bStep ? C.TextWidth(From, Tech, SmallPx) : 0.f;
		C.Text(R.X, Y + 4.f, BSPvpDraw::Fit(C, Tech, V.Label, SmallPx, R.W - Aw - Bw - 10.f), Tech, SmallPx, Pal.Ink.WithA(0.7f * A));
		C.Text(R.X, Y + 1.f, Last, EBSMenuFont::Number, 21.f, (Now.bDone ? Pal.Ink : Better).WithA(A), EBSMenuAlign::Right, R.W);
		if (bStep) { C.Text(R.X, Y + 4.f, From, Tech, SmallPx, Pal.Ink.WithA(0.7f * A), EBSMenuAlign::Right, R.W - Aw); }
		Y += 28.f;
	}
	if (!More.Why.IsEmpty()) { C.Text(R.X, Y + 1.f, BSPvpDraw::Fit(C, Tech, More.Why, SmallPx, R.W), Tech, SmallPx, Worse.WithA(A)); }
}

void FBSPvpForgeBand::DrawHelp(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSMenuPoint& At, bool bPad) const
{
	using namespace BSPvpForgeBandImpl;
	struct FHelp { FString Key; FString Words; bool bBuy = false; };
	const FBSForgeSheetRow* Now = Current();
	const FString Hand = BuyKey.IsEmpty() ? FString(bPad ? TEXT("X") : TEXT("F")) : BuyKey;
	// Flèches réglées sur le héros : la molette seule passe d'une page à l'autre, et l'aide le dit
	const bool bPages = bPageKeys;
	TArray<FHelp> Helps;
	const bool bDigits = !bPad && bPages && bPickKeys[0] && bPickKeys[1] && bPickKeys[2];
	Helps.Add({bPad ? Hand : Texts->Get(bDigits ? TEXT("pvp.forge.wheel_digits") : TEXT("pvp.band.wheel")), Texts->Get(bPages ? TEXT("pvp.forge.pick") : TEXT("pvp.forge.pick_all"))});
	// « TENU forger » reste dans la colonne large, même sans l'aide des pages : sa touche peut avoir un nom long
	const FHelp Leave{bPad ? Texts->Get(TEXT("pvp.forge.pad_leave")) : Hand, Texts->Get(TEXT("pvp.forge.leave"))};
	if (!bPages) { Helps.Add(Leave); }
	if (bPages) { Helps.Add({Texts->Get(bPad ? TEXT("pvp.forge.pad_pages") : TEXT("pvp.forge.key_pages")), Texts->Get(TEXT("pvp.forge.page"))}); }
	Helps.Add({BSPvpText::Fill(Texts->Get(TEXT("pvp.forge.held")), {{TEXT("key"), Hand}}), Texts->Get(TEXT("pvp.forge.buy")), true});
	if (bPages) { Helps.Add(Leave); }
	const float RowH = BSPvpDraw::KeycapHeight(HelpPx) + 5.f;
	const FBSMenuRect R{At.X, At.Y, PanelW, 2.f * RowH + 11.f};
	BSPvpDraw::Plate(C, R, 8.f, Pal, 0.8f);
	const float Wide = PanelW - 2.f * PadPx;
	const float First = Wide * 0.6f; // « MOLETTE, 1 2 3 » demande plus de place que les pages
	for (int32 I = 0; I < Helps.Num(); ++I)
	{
		const float A = Helps[I].bBuy && (!Now || !Now->CanBuy()) ? 0.64f : 1.f;
		const float X = R.X + PadPx + First * static_cast<float>(I % 2);
		const float Room = I % 2 == 0 ? First : Wide - First;
		const float Y = R.Y + 8.f + RowH * static_cast<float>(I / 2);
		const float Kw = BSPvpDraw::Keycap(C, X, Y, Helps[I].Key, HelpPx, Pal, A);
		C.Text(X + Kw + 8.f, Y + 2.f, BSPvpDraw::Fit(C, Tech, Helps[I].Words, HelpPx, Room - Kw - 12.f), Tech, HelpPx, Pal.Ink.WithA(A));
	}
}
