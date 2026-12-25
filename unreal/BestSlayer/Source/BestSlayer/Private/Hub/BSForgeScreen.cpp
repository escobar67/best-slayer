#include "Hub/BSForgeScreen.h"

#include "Hub/BSForgeSession.h"

#include "UI/Menus/BSMenuDraw.h"

namespace BSForgeScreenDetail
{
	const FBSMenuColor Ink = FBSMenuColor::Hex(0xEDE6D6);
	const FBSMenuColor InkDim = FBSMenuColor::Hex(0xB5AD9E);
	const FBSMenuColor Gold = FBSMenuColor::Hex(0xB8975A);
	const FBSMenuColor GoldLight = FBSMenuColor::Hex(0xE2CC97);
	const FBSMenuColor Iron = FBSMenuColor::Hex(0x1E1C1A);
	const FBSMenuColor IronDark = FBSMenuColor::Hex(0x11100F);
	const FBSMenuColor Rust = FBSMenuColor::Hex(0xD0705F);
	const FBSMenuColor Notch = FBSMenuColor::Hex(0xD6B268);
	const FBSMenuColor Warn{0.91f, 0.81f, 0.85f, 1.f};
	const FBSMenuColor Ember{1.f, 0.46f, 0.13f, 1.f};
	const FBSMenuColor HotWhite{1.f, 0.93f, 0.78f, 1.f};
	/** Braise sombre sous un texte clair : le mot « Brûler » reste lisible pendant que le bouton brûle. */
	const FBSMenuColor CoalDark = FBSMenuColor::Hex(0x3A140A);
	const FBSMenuColor Coal = FBSMenuColor::Hex(0x8A3010);

	constexpr float RowTop = 270.f;
	constexpr float RowStep = 112.f;
	constexpr float RowStepTight = 105.f;
	constexpr float RowH = 106.f;
	/** Mutations : trois paires, la couture « OU » serrée, les paires écartées. */
	constexpr float MutH = 100.f;
	constexpr float MutPair = 226.f;
	const TCHAR* const TabIds[3] = {TEXT("tab:weapon"), TEXT("tab:mutations"), TEXT("tab:items")};
	/** L'écran s'ouvre d'une touche de jeu : elle ne doit pas acheter. */
	constexpr float GuardS = 0.2f;
	/** Brasier : touche ou clic tenus (s) avant qu'un objet brûle. */
	constexpr float BurnHoldS = 0.8f;

	FBSMenuColor Mix(const FBSMenuColor& A, const FBSMenuColor& B, float K)
	{
		return FBSMenuColor{A.R + (B.R - A.R) * K, A.G + (B.G - A.G) * K, A.B + (B.B - A.B) * K, A.A + (B.A - A.A) * K};
	}

	FBSMenuColor ParseHex(const FString& Text)
	{
		uint32 Value = 0;
		int32 Digits = 0;
		const TCHAR* P = *Text;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			const TCHAR Ch = P[I];
			const int32 D = Ch >= '0' && Ch <= '9' ? Ch - '0' : (Ch >= 'a' && Ch <= 'f' ? Ch - 'a' + 10 : (Ch >= 'A' && Ch <= 'F' ? Ch - 'A' + 10 : -1));
			if (D >= 0)
			{
				Value = Value * 16u + static_cast<uint32>(D);
				++Digits;
			}
		}
		return Digits == 6 ? FBSMenuColor::Hex(Value) : Ink;
	}

	/** Nombre entre 0 et 1, toujours le même pour ce rang : étincelles sans hasard de jeu. */
	float Scatter(int32 I, int32 Salt)
	{
		const float V = FMath::Sin(static_cast<float>(I * 127 + Salt * 311) * 0.7193f) * 43758.547f;
		return V - static_cast<float>(FMath::FloorToInt(V));
	}

	/** Filet doré éteint aux deux bouts. */
	void Rule(IBSMenuCanvas& C, float X, float Y, float W, float Alpha)
	{
		C.Gradient({X, Y, W, 2.f}, true, {{0.f, Gold.WithA(0.f)}, {0.12f, Gold.WithA(Alpha)}, {0.88f, Gold.WithA(Alpha)}, {1.f, Gold.WithA(0.f)}});
	}

	/** Cran d'acier incliné ; Fill nul : contour seul. */
	void DrawNotch(IBSMenuCanvas& C, float X, float Y, float W, float H, const FBSMenuColor* Fill)
	{
		constexpr float Lean = 0.75f;
		const int32 Lines = FMath::RoundToInt(H);
		for (int32 I = 0; I < Lines; ++I)
		{
			const float Shift = (H - 1.f - static_cast<float>(I)) * Lean;
			const float Row = Y + static_cast<float>(I);
			if (Fill != nullptr) { C.Box({X + Shift, Row, W, 1.f}, *Fill); }
			else if (I == 0 || I == Lines - 1) { C.Box({X + Shift, Row, W, 1.f}, FBSMenuColor::Hex(0x6E685E)); }
			else
			{
				C.Box({X + Shift, Row, W, 1.f}, FBSMenuColor{0.09f, 0.085f, 0.08f, 0.9f});
				C.Box({X + Shift, Row, 1.5f, 1.f}, FBSMenuColor::Hex(0x6E685E));
				C.Box({X + Shift + W - 1.5f, Row, 1.5f, 1.f}, FBSMenuColor::Hex(0x6E685E));
			}
		}
	}

	/** Rangée de crans ; le cran Hot sort du feu (blanc, orange, puis or). Renvoie la largeur. */
	float DrawNotches(IBSMenuCanvas& C, float X, float Y, const FBSMenuPoint& Size, int32 Rank, int32 Top, int32 Hot, float Heat)
	{
		const float Step = Size.X + 6.f;
		for (int32 I = 0; I < Top; ++I)
		{
			const float At = X + Step * static_cast<float>(I);
			if (I >= Rank)
			{
				DrawNotch(C, At, Y, Size.X, Size.Y, nullptr);
				continue;
			}
			FBSMenuColor Fill = Notch;
			if (I == Hot && Heat > 0.f)
			{
				Fill = Heat > 0.5f ? Mix(Ember, HotWhite, (Heat - 0.5f) * 2.f) : Mix(Notch, Ember, Heat * 2.f);
				C.Glow({At, Y, Size.X, Size.Y}, 14.f, Ember.WithA(0.85f * Heat));
			}
			DrawNotch(C, At, Y, Size.X, Size.Y, &Fill);
		}
		return Step * static_cast<float>(Top) - 6.f;
	}

	/** Plaque de fer : liseré double, équerres aux coins, rivets. */
	void DrawIronPlate(IBSMenuCanvas& C, const FBSMenuRect& R)
	{
		C.Glow(R, 34.f, FBSMenuColor{0.f, 0.f, 0.f, 0.55f});
		C.Gradient(R, false, {{0.f, FBSMenuColor{0.085f, 0.08f, 0.075f, 0.95f}}, {1.f, FBSMenuColor{0.055f, 0.052f, 0.05f, 0.95f}}});
		C.Frame(R, 1.f, Gold.WithA(0.35f));
		C.Frame(R.Grow(-7.f), 1.f, Gold.WithA(0.1f));
		constexpr float Arm = 22.f;
		for (int32 K = 0; K < 4; ++K)
		{
			const bool bRight = (K & 1) != 0;
			const bool bLow = (K & 2) != 0;
			const float X = bRight ? R.Right() : R.X;
			const float Y = bLow ? R.Bottom() : R.Y;
			C.Box({bRight ? X - Arm : X, bLow ? Y - 2.f : Y, Arm, 2.f}, Gold.WithA(0.85f));
			C.Box({bRight ? X - 2.f : X, bLow ? Y - Arm : Y, 2.f, Arm}, Gold.WithA(0.85f));
			C.Box({(bRight ? X - 11.f : X + 7.f), (bLow ? Y - 11.f : Y + 7.f), 4.f, 4.f}, Gold.WithA(0.7f));
		}
	}

	void DrawMedallion(IBSMenuCanvas& C, const FBSMenuRect& R)
	{
		C.Box(R, FBSMenuColor{0.04f, 0.038f, 0.035f, 0.95f});
		C.Box(R.Grow(-4.f), FBSMenuColor{0.13f, 0.12f, 0.11f, 1.f});
		C.Frame(R.Grow(-4.f), 1.f, Gold.WithA(0.45f));
		C.Frame(R, 2.f, FBSMenuColor{0.f, 0.f, 0.f, 0.9f});
	}

	void DrawPadlock(IBSMenuCanvas& C, float CenterX, float CenterY)
	{
		const FBSMenuColor Metal = InkDim.WithA(0.8f);
		C.Box({CenterX - 11.f, CenterY - 3.f, 22.f, 17.f}, Metal);
		C.Box({CenterX - 7.f, CenterY - 14.f, 3.f, 11.f}, Metal);
		C.Box({CenterX + 4.f, CenterY - 14.f, 3.f, 11.f}, Metal);
		C.Box({CenterX - 7.f, CenterY - 16.f, 14.f, 3.f}, Metal);
	}

	/** Image tenue dans R sans déformation. */
	void DrawFitted(IBSMenuCanvas& C, const FString& Path, const FBSMenuRect& R, const FBSMenuColor& Tint)
	{
		const FBSMenuPoint Size = C.ImageSize(Path);
		if (Size.X <= 0.f || Size.Y <= 0.f)
		{
			return;
		}
		const float K = FMath::Min(R.W / Size.X, R.H / Size.Y);
		const float W = Size.X * K;
		const float H = Size.Y * K;
		C.Image(Path, {R.X + (R.W - W) * 0.5f, R.Y + (R.H - H) * 0.5f, W, H}, {0.f, 0.f, 1.f, 1.f}, Tint);
	}
}

FBSForgeScreen::FBSForgeScreen(const FBSMenuTexts& InTexts, const FBSForgeSheet& InSheet) : FBSMenuScreen(InTexts), Sheet(InSheet)
{
	ItemIndex = Sheet.PickItem(FString());
	Selected = FBSForgeSheet::Pick(Sheet.Rows, FString());
}

const TArray<FBSForgeSheetRow>& FBSForgeScreen::Rows() const
{
	static const TArray<FBSForgeSheetRow> None;
	if (!bItems)
	{
		return bMutations ? Sheet.Mutations : Sheet.Rows;
	}
	const FBSForgeSheetItem* Item = ShownItem();
	return Item != nullptr ? Item->Rows : None;
}

const FBSForgeSheetRow* FBSForgeScreen::SelectedRow() const
{
	const TArray<FBSForgeSheetRow>& List = Rows();
	return List.IsValidIndex(Selected) ? &List[Selected] : nullptr;
}

FBSForgeScreen::FLayout FBSForgeScreen::Layout() const
{
	FLayout L;
	const float Base = FMath::Min(Width, 1920.f);
	const float Margin = Base < 1900.f ? 48.f : 96.f;
	L.Left = (Width - Base) * 0.5f + Margin;
	L.Right = L.Left + Base - 2.f * Margin;
	const float Room = L.Right - L.Left;
	L.List = FBSMenuRect{L.Left, BSForgeScreenDetail::RowTop, static_cast<float>(FMath::RoundToInt(Room * 0.405f)), 640.f};
	const float DetailW = FMath::Min(640.f, static_cast<float>(FMath::RoundToInt(Room * 0.372f)));
	L.Detail = FBSMenuRect{L.Right - DetailW, 258.f, DetailW, 650.f};
	const float Gap = L.Detail.X - L.List.Right();
	const float ShowW = FMath::Min(340.f, Gap - 24.f);
	L.Show = FBSMenuRect{L.List.Right() + (Gap - ShowW) * 0.5f, 270.f, ShowW, 540.f};
	return L;
}

float FBSForgeScreen::Heat() const
{
	// Photosensible : le métal rougeoie sans jamais passer au blanc
	return FMath::Clamp(1.f - (Time - StrikeAt) / StrikeS, 0.f, 1.f) * (Env.bPhotosensitive ? 0.45f : 1.f);
}

FString FBSForgeScreen::Verb() const
{
	const FBSForgeSheetRow* Row = SelectedRow();
	if (Row != nullptr && Row->Kind == EBSForgeRowKind::Mutation) { return T(TEXT("forge.sheet.mutate")); }
	if (Row != nullptr && Row->Kind == EBSForgeRowKind::Burn) { return TEXT("Brûler (maintenir)"); }
	if (Row != nullptr && Row->Kind == EBSForgeRowKind::Debt) { return TEXT("Signer"); }
	if (Row != nullptr && Row->Kind == EBSForgeRowKind::Reroll) { return TEXT("Acheter"); }
	return T(Row != nullptr && Row->Kind == EBSForgeRowKind::Enchant ? TEXT("forge.sheet.enchant") : TEXT("forge.sheet.forge"));
}

FString FBSForgeScreen::DoneWord(const FBSForgeSheetRow& Row) const
{
	switch (Row.Kind)
	{
	case EBSForgeRowKind::Track: return T(TEXT("forge.mastered"));
	case EBSForgeRowKind::Mutation: return T(TEXT("forge.mutation_on"));
	case EBSForgeRowKind::Burn: return TEXT("Brûlé");
	case EBSForgeRowKind::Debt: return TEXT("Plus de crédit");
	default: return T(TEXT("forge.sheet.enchanted"));
	}
}

FBSMenuRect FBSForgeScreen::RowRect(const FLayout& L, int32 Index) const
{
	using namespace BSForgeScreenDetail;
	if (bMutations)
	{
		return {L.List.X, RowTop + MutPair * static_cast<float>(Index / 2) + MutH * static_cast<float>(Index % 2), L.List.W, MutH - 4.f};
	}
	// Six lignes à l'onglet de l'arme (deux dettes) : elles se serrent pour rester au-dessus du pied de page
	const float Step = Rows().Num() > 5 ? RowStepTight : RowStep;
	return {L.List.X, RowTop + Step * static_cast<float>(Index), L.List.W, Step - (RowStep - RowH)};
}

// --- État ------------------------------------------------------------------------------------------------------------

void FBSForgeScreen::Refresh(const FBSForgeSheet& NewSheet)
{
	const FString ItemId = ShownItem() != nullptr ? ShownItem()->Id : FString();
	const FBSForgeSheetRow* Row = SelectedRow();
	const FString Action = Row != nullptr ? Row->Action : FString();
	PurseBefore.Reset();
	for (const FBSForgeCost& C : Sheet.Purse) { PurseBefore.Add(C.Held); }
	const auto Open = [](const FBSForgeSheet& Of)
	{
		int32 Num = 0;
		for (const FBSForgeSheetRow& R : Of.Rows) { Num += R.Kind == EBSForgeRowKind::Mutation && !R.bDone && !R.bBarred ? 1 : 0; }
		for (const FBSForgeSheetRow& R : Of.Mutations) { Num += !R.bDone && !R.bBarred ? 1 : 0; }
		return Num;
	};
	// Le rang qui vient d'être forgé ouvre les mutations : l'écran le fête (une seule fois, pas à chaque achat)
	if (Open(Sheet) == 0 && Open(NewSheet) > 0) { UnlockAt = Time; }
	Sheet = NewSheet;
	bMutations = bMutations && !Sheet.Mutations.IsEmpty();
	ItemIndex = Sheet.PickItem(ItemId);
	Selected = FBSForgeSheet::Pick(Rows(), Action);
	Rebuild();
}

void FBSForgeScreen::Answer(const FString& Text, bool bOk, const FString& Order)
{
	Status = Text;
	bStatusOk = bOk;
	StatusAt = Time;
	if (!bOk)
	{
		Sound(EBSMenuSound::Refuse);
		return;
	}
	StrikeAt = Time;
	if (JustUnlocked()) { Status = Sheet.Mutations.IsEmpty() ? FString(TEXT("Forgé. Les mutations sont ouvertes : un bonus permanent, payé en or et en os")) : FString(TEXT("Forgé. Une mutation t’attend : regarde l’onglet Mutations")); }
	const FBSForgeSheetRow* Row = SelectedRow();
	FString Item;
	FString Struck = Order;
	FBSForgeSession::ReadEnchant(Order, Item, Struck);
	for (const FBSForgeSheetRow& R : Rows())
	{
		if (!Struck.IsEmpty() && R.Action == Struck) { Row = &R; }
	}
	StruckAction = Row != nullptr ? Row->Action : FString();
	StruckRank = Row != nullptr ? Row->Rank : 0;
}

void FBSForgeScreen::Choose(int32 Index, bool bSilent)
{
	const TArray<FBSForgeSheetRow>& List = Rows();
	if (!List.IsValidIndex(Index) || Index == Selected)
	{
		return;
	}
	Selected = Index;
	ChangeAt = Time;
	Status = FString(); // la réponse parlait d'une autre ligne
	Page.SetFocus(FString(TEXT("row:")) + FString::FromInt(Index));
	if (!bSilent) { Sound(EBSMenuSound::Focus); }
}

void FBSForgeScreen::StepRow(int32 Way)
{
	const int32 Num = Rows().Num();
	if (Num < 2)
	{
		return;
	}
	Choose((FMath::Max(Selected, 0) + Way + Num) % Num);
}

void FBSForgeScreen::StepItem(int32 Way)
{
	const int32 Num = Sheet.Items.Num();
	if (!bItems || Num < 2)
	{
		return;
	}
	ItemIndex = (ItemIndex + Way + Num) % Num;
	Selected = FBSForgeSheet::Pick(Rows(), FString());
	ChangeAt = Time;
	Status = FString();
	Sound(EBSMenuSound::Focus);
	Rebuild();
}

void FBSForgeScreen::StepTab(int32 Way)
{
	int32 Next = (TabIndex() + Way + 3) % 3;
	if (Next == 1 && Sheet.Mutations.IsEmpty()) { Next = (Next + Way + 3) % 3; }
	SetTab(Next);
}

void FBSForgeScreen::SetTab(int32 Tab)
{
	if (Tab == TabIndex() || (Tab == 1 && Sheet.Mutations.IsEmpty()))
	{
		return;
	}
	if (TabIndex() == 0) { WeaponRow = Selected; }
	bItems = Tab == 2;
	bMutations = Tab == 1;
	Selected = Tab == 0 && Sheet.Rows.IsValidIndex(WeaponRow) ? WeaponRow : FBSForgeSheet::Pick(Rows(), FString());
	ChangeAt = Time;
	Status = FString();
	Sound(EBSMenuSound::Mode);
	Rebuild();
}

void FBSForgeScreen::OnRelease()
{
	if (HoldAction.IsEmpty()) { return; }
	HoldAction = FString();
	HoldS = 0.f;
	Status = TEXT("Rien n’a brûlé. Maintiens jusqu’au bout pour brûler l’objet.");
	bStatusOk = false;
	StatusAt = Time;
}

void FBSForgeScreen::TickHold(float Dt)
{
	if (HoldAction.IsEmpty()) { return; }
	const FBSForgeSheetRow* Row = SelectedRow();
	const FBSMenuItem* Button = Page.Find(TEXT("pay"));
	const bool bOff = bHoldByPointer && (Button == nullptr || !Button->Rect.Contains(LastPointer));
	if (Row == nullptr || !(Row->Action == HoldAction) || !Row->CanBuy() || bOff)
	{
		OnRelease();
		return;
	}
	HoldS += Dt;
	if (HoldS < BSForgeScreenDetail::BurnHoldS) { return; }
	const FString Action = HoldAction;
	HoldAction = FString();
	HoldS = 0.f;
	Emit(TEXT("forge_buy"), Action);
}

void FBSForgeScreen::Pay(bool bPointer)
{
	const FBSForgeSheetRow* Row = SelectedRow();
	if (Row == nullptr || Time < BSForgeScreenDetail::GuardS)
	{
		return;
	}
	if (!Row->CanBuy())
	{
		FString Why = Row->Refusal;
		if (Row->Kind == EBSForgeRowKind::Locked) { Why = Texts.Format(TEXT("forge.mutation_requires"), {FString::FromInt(Row->Required)}); }
		else if (Row->bDone && (Row->Kind == EBSForgeRowKind::Burn || Row->Kind == EBSForgeRowKind::Debt)) { Why = DoneWord(*Row); }
		else if (Row->bDone) { Why = T(Row->Kind == EBSForgeRowKind::Track ? TEXT("forge.mastered") : (Row->Kind == EBSForgeRowKind::Mutation ? TEXT("forge.refusal.mutation_active") : TEXT("forge.refusal.enchanted"))); }
		Answer(Why, false);
		return;
	}
	if (Row->Kind == EBSForgeRowKind::Burn)
	{
		// Un objet détruit ne se rend pas : le feu prend tant que la touche est tenue, un appui bref ne brûle rien
		HoldAction = Row->Action;
		HoldS = 0.f;
		bHoldByPointer = bPointer;
		Status = FString();
		Sound(EBSMenuSound::Mode);
		return;
	}
	Emit(TEXT("forge_buy"), Row->Kind == EBSForgeRowKind::Enchant ? ShownItem()->Id + TEXT("|") + Row->Action : Row->Action);
}

void FBSForgeScreen::Rebuild()
{
	const FLayout L = Layout();
	TArray<FBSMenuItem> List;
	const auto Add = [&List](const FString& Id, const FBSMenuRect& R)
	{
		FBSMenuItem Item;
		Item.Id = Id;
		Item.Kind = EBSMenuItemKind::Custom;
		Item.Rect = R;
		List.Add(Item);
	};
	const int32 Num = Rows().Num();
	for (int32 I = 0; I < Num; ++I)
	{
		Add(FString(TEXT("row:")) + FString::FromInt(I), RowRect(L, I));
	}
	// Largeur des onglets : assez pour le mot le plus long, la souris y est à l'aise
	Add(TEXT("tab:weapon"), {L.Left - 8.f, 176.f, 96.f, 56.f});
	const bool bThree = !Sheet.Mutations.IsEmpty();
	if (bThree) { Add(TEXT("tab:mutations"), {L.Left + 104.f, 176.f, 158.f, 56.f}); }
	Add(TEXT("tab:items"), {L.Left + (bThree ? 270.f : 104.f), 176.f, 250.f, 56.f});
	if (bItems && Sheet.Items.Num() > 1)
	{
		Add(TEXT("prev"), {L.Show.X, 812.f, 50.f, 50.f});
		Add(TEXT("next"), {L.Show.Right() - 50.f, 812.f, 50.f, 50.f});
	}
	const FBSForgeSheetRow* Row = SelectedRow();
	if (Row != nullptr && !Row->bDone && Row->Kind != EBSForgeRowKind::Locked)
	{
		Add(TEXT("pay"), {L.Detail.X + 40.f, L.Detail.Y + 516.f, L.Detail.W - 80.f, 72.f});
	}
	Page.Set(List, FString(TEXT("row:")) + FString::FromInt(FMath::Max(Selected, 0)));
}

void FBSForgeScreen::OnTick(float Dt)
{
	TickHold(Dt);
	// Le bouton suit la ligne choisie : il n'existe que si elle se paie
	const FBSForgeSheetRow* Row = SelectedRow();
	const bool bWanted = Row != nullptr && !Row->bDone && Row->Kind != EBSForgeRowKind::Locked;
	if (bWanted != (Page.Find(TEXT("pay")) != nullptr)) { Rebuild(); }
}

bool FBSForgeScreen::OnInput(EBSMenuInput In)
{
	switch (In)
	{
	case EBSMenuInput::Up: StepRow(-1); return true;
	case EBSMenuInput::Down: StepRow(1); return true;
	case EBSMenuInput::Left: StepItem(-1); return true;
	case EBSMenuInput::Right: StepItem(1); return true;
	case EBSMenuInput::PrevTab: StepTab(-1); return true;
	case EBSMenuInput::NextTab: StepTab(1); return true;
	// Au clavier et à la manette, valider paie toujours la fiche affichée, même si la souris traîne ailleurs
	case EBSMenuInput::Accept: Pay(); return true;
	case EBSMenuInput::Start: OnBack(); return true;
	case EBSMenuInput::Interact:
		if (Time > BSForgeScreenDetail::GuardS)
		{
			bClosedByInteract = true;
			OnBack();
		}
		return true;
	default: return false;
	}
}

void FBSForgeScreen::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id == TEXT("pay")) { Pay(true); }
	else if (Item.Id == TEXT("prev")) { StepItem(-1); }
	else if (Item.Id == TEXT("next")) { StepItem(1); }
	else if (Item.Id == TEXT("tab:weapon")) { SetTab(0); }
	else if (Item.Id == TEXT("tab:mutations")) { SetTab(1); }
	else if (Item.Id == TEXT("tab:items")) { SetTab(2); }
	else
	{
		for (int32 I = 0; I < Rows().Num(); ++I)
		{
			if (Item.Id == FString(TEXT("row:")) + FString::FromInt(I)) { Choose(I); }
		}
	}
}

// --- Dessin ------------------------------------------------------------------------------------------------------------

void FBSForgeScreen::PaintHeader(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	C.Text(L.Left - 3.f, 100.f, BSMenuFormat::Upper(T(TEXT("forge.screen_title"))), Title(64.f, Ink));

	// Bourse : une dépense se voit descendre
	const FBSMenuTextStyle Count = Number(26.f, Ink);
	const float Fall = Env.bReduceMotion ? 1.f : FMath::Clamp((Time - StrikeAt) / 0.45f, 0.f, 1.f);
	float W = 22.f;
	TArray<FString> Numbers;
	for (int32 I = 0; I < Sheet.Purse.Num(); ++I)
	{
		const int32 From = PurseBefore.IsValidIndex(I) && PurseBefore.Num() == Sheet.Purse.Num() ? PurseBefore[I] : Sheet.Purse[I].Held;
		const int32 Shown = FMath::RoundToInt(static_cast<float>(From) + static_cast<float>(Sheet.Purse[I].Held - From) * Fall);
		Numbers.Add(BSMenuFormat::GroupDigits(Shown));
		W += 32.f + 8.f + C.TextWidth(Numbers[I], Count) + 26.f;
	}
	const FBSMenuRect Plate{L.Right - W, 62.f, W, 56.f};
	FString Intro = bItems ? FString(TEXT("Grave un effet de plus avec de la sève, ou brûle l’objet : sa braise reste dans ton arme.")) : T(TEXT("forge.intro"));
	if (bMutations)
	{
		Intro = FString(TEXT("Chaque mutation change un de tes gestes. Une par paire, ")) + FString::FromInt(Sheet.MutationMax) + TEXT(" par partie : ")
			+ FString::FromInt(Sheet.MutationsHeld) + TEXT(" / ") + FString::FromInt(Sheet.MutationMax) + TEXT(".");
	}
	C.TextFit(L.Left, 146.f, Plate.X - L.Left - 24.f, Intro, Body(22.f, Ink.WithA(0.7f)));
	C.Box(Plate, IronDark.WithA(0.85f));
	C.Frame(Plate, 1.f, Gold.WithA(0.3f));
	float X = Plate.X + 22.f;
	for (int32 I = 0; I < Sheet.Purse.Num(); ++I)
	{
		DrawFitted(C, Sheet.Purse[I].Icon, {X, 72.f, 32.f, 36.f}, FBSMenuColor{1.f, 1.f, 1.f, Sheet.Purse[I].Held > 0 ? 1.f : 0.45f});
		C.Text(X + 40.f, 99.f, Numbers[I], Count.Tint(Sheet.Purse[I].Held > 0 ? Ink : InkDim.WithA(0.7f)));
		X += 40.f + C.TextWidth(Numbers[I], Count) + 26.f;
	}

	// Onglets
	const FString Sap = FString::FromInt(Sheet.Sap);
	const FString Names[3] = {T(TEXT("forge.tab_weapon")), T(TEXT("forge.mutations_header")), Texts.Format(TEXT("forge.tab_items"), {Sap})};
	float End = L.Left;
	for (int32 I = 0; I < 3; ++I)
	{
		const FBSMenuItem* Item = Page.Find(TabIds[I]);
		if (Item == nullptr) { continue; }
		const bool bOn = I == TabIndex();
		const float TX = Item->Rect.X + 8.f;
		const FBSMenuTextStyle Style = Title(30.f, Ink.WithA(bOn ? 1.f : 0.5f + 0.35f * Item->Glow));
		// Les chiffres anciens de la police de titre feraient lire « o sève » : à partir du nombre, police de texte
		int32 Cut = 0;
		while (Cut < Names[I].Len() && (I != 2 || !(Names[I].Mid(Cut, Sap.Len()) == Sap))) { ++Cut; }
		const FString Head = Names[I].Mid(0, Cut);
		const FString Tail = Names[I].Mid(Cut, Names[I].Len() - Cut);
		const float HeadW = C.TextWidth(Head, Style);
		C.Text(TX, 212.f, Head, Style);
		float TW = HeadW;
		if (!Tail.IsEmpty())
		{
			const FBSMenuTextStyle Count2 = Body(23.f, Ink.WithA(bOn ? 1.f : 0.5f + 0.35f * Item->Glow));
			C.Text(TX + HeadW, 212.f, Tail, Count2);
			TW += C.TextWidth(Tail, Count2);
		}
		if (bOn) { C.Box({TX, 226.f, TW, 3.f}, Gold); }
		else if (I == 1 && Sheet.MutationReady())
		{
			// Une mutation se paie maintenant : l'onglet le dit sans qu'on l'ouvre
			const float Beat = Env.bReduceMotion ? 1.f : 0.75f + 0.25f * FMath::Sin(Time * 3.f);
			C.Glow({TX, 226.f, TW, 2.f}, 12.f, Ember.WithA(0.5f * Beat));
			C.Box({TX, 226.f, TW, 2.f}, Ember.WithA(0.9f * Beat));
		}
		End = TX + TW;
	}
	// Une touche que le joueur a donnée à Interagir ferme l'écran : elle ne s'annonce pas pour changer d'onglet
	float KeyX = End + 30.f;
	for (const FString& Name : TabKeys())
	{
		Key(C, KeyX, 211.f, Name);
		KeyX += KeyWidth(C, Name) + 6.f;
	}
	Rule(C, L.Left, 238.f, L.Right - L.Left, 0.45f);
}

void FBSForgeScreen::PaintRows(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	const TArray<FBSForgeSheetRow>& List = Rows();
	if (List.IsEmpty())
	{
		C.Paragraph(L.List.X, RowTop + 44.f, L.Right - L.Left, ItemsHint(), Body(24.f, InkDim), 34.f, 3);
		return;
	}
	if (bMutations)
	{
		PaintMutations(C, L);
		return;
	}
	for (int32 I = 0; I < List.Num(); ++I)
	{
		const FBSForgeSheetRow& Row = List[I];
		const FBSMenuItem* Item = Page.Find(FString(TEXT("row:")) + FString::FromInt(I));
		if (Item == nullptr) { continue; }
		const FBSMenuRect& R = Item->Rect;
		const bool bOn = I == Selected;
		const bool bLocked = Row.Kind == EBSForgeRowKind::Locked;
		const float RowIn = Env.bReduceMotion ? 1.f : Ease(Time, 0.04f * static_cast<float>(I), 0.24f);
		const FBSMenuLayer Layer(C, RowIn * (bLocked && !bOn ? 0.6f : 1.f), -22.f * (1.f - RowIn));
		if (bOn)
		{
			C.Gradient(R, false, {{0.f, FBSMenuColor{0.16f, 0.13f, 0.09f, 0.94f}}, {1.f, FBSMenuColor{0.09f, 0.085f, 0.08f, 0.9f}}});
			C.Frame(R, 1.f, Gold.WithA(0.6f));
			C.Box({R.X, R.Y, 5.f, R.H}, Gold);
			// Chevron vers la fiche
			for (int32 K = 0; K < 9; ++K)
			{
				const float Len = static_cast<float>(K < 5 ? K + 1 : 9 - K) * 1.5f;
				C.Box({R.Right() - 18.f, R.Y + R.H * 0.5f - 7.f + static_cast<float>(K) * 1.6f, Len, 1.6f}, Gold);
			}
		}
		else
		{
			C.Gradient(R, true, {{0.f, IronDark.WithA(0.42f)}, {1.f, IronDark.WithA(0.08f)}});
			C.Box({R.X, R.Bottom() + 2.f, R.W, 1.f}, Gold.WithA(0.14f));
			if (Item->Glow > 0.01f)
			{
				C.Box(R, FBSMenuColor{1.f, 1.f, 1.f, 0.04f * Item->Glow});
				C.Frame(R, 1.f, Gold.WithA(0.3f * Item->Glow));
			}
		}
		// Le métal qui vient d'être frappé rougeoie
		const float Hot = Row.Action == StruckAction && !Row.Action.IsEmpty() ? Heat() : 0.f;
		if (Hot > 0.f)
		{
			C.Gradient(R, true, {{0.f, Ember.WithA(0.38f * Hot)}, {0.6f, Ember.WithA(0.1f * Hot)}, {1.f, Ember.WithA(0.22f * Hot)}});
		}
		if (Row.Kind == EBSForgeRowKind::Mutation && !Row.bDone && !Row.bBarred && Time - UnlockAt < UnlockS)
		{
			// Mutation qui s'ouvre : l'or court sur le liseré, jamais sous le texte, qui garde son contraste
			const float Age = (Time - UnlockAt) / UnlockS;
			const float Gone = 1.f - Age;
			const float At = Env.bReduceMotion ? 0.5f : FMath::Clamp(Age * 1.6f, 0.02f, 0.98f);
			C.Glow({R.X, R.Y - 3.f, R.W, 3.f}, 16.f, Gold.WithA(0.34f * Gone * (Env.bPhotosensitive ? 0.4f : 1.f)));
			C.Glow({R.X, R.Bottom(), R.W, 3.f}, 16.f, Gold.WithA(0.34f * Gone * (Env.bPhotosensitive ? 0.4f : 1.f)));
			C.Frame(R, 2.f, Gold.WithA(0.75f * Gone));
			for (const float Edge : {R.Y - 1.f, R.Bottom() - 3.f})
			{
				C.Gradient({R.X, Edge, R.W, 4.f}, true, {{0.f, GoldLight.WithA(0.f)}, {At, HotWhite.WithA(Gone)}, {1.f, GoldLight.WithA(0.f)}});
			}
		}
		const FBSMenuRect Medal{R.X + 22.f, R.Y + 17.f, 72.f, 72.f};
		DrawMedallion(C, Medal);
		if (bLocked) { DrawPadlock(C, Medal.X + 36.f, Medal.Y + 36.f); }
		else { DrawFitted(C, Row.Art, Medal.Grow(4.f), FBSMenuColor{1.f, 1.f, 1.f, Row.CanBuy() || Row.bDone ? 1.f : (Row.bBarred ? 0.4f : 0.72f)}); }
		if (Row.bBarred && !bLocked) { DrawPadlock(C, Medal.X + 36.f, Medal.Y + 36.f); }

		const float X = R.X + 118.f;
		// Une voie longue (six crans pour Sévère) serre ses crans : le nom garde sa place
		const bool bNotched = Row.Kind == EBSForgeRowKind::Track || Row.Kind == EBSForgeRowKind::Debt;
		const float NotchW = Row.Max > 4 ? 15.f : 22.f;
		const float NW = (NotchW + 6.f) * static_cast<float>(Row.Max) - 6.f;
		const float Room = R.W - 118.f - FMath::Max(160.f, bNotched ? NW + 44.f : 0.f);
		const bool bBurn = Row.Kind == EBSForgeRowKind::Burn;
		C.TextFit(X, R.Y + 46.f, (Row.Kind == EBSForgeRowKind::Enchant || bBurn) && !Row.bDone ? R.W - 150.f : Room,
			bLocked ? T(TEXT("forge.mutations_header")) : (bBurn && !Row.bDone ? FString(TEXT("Brûler : ")) + Row.Label : Row.Label), Title(32.f, bOn ? GoldLight : Ink), 24.f);
		FString Effect = Row.Desc;
		if (bLocked) { Effect = Texts.Format(TEXT("forge.sheet.needs_rank"), {FString::FromInt(Row.Required)}); }
		// Une ligne fermée par une règle dit la règle : son avant → après la ferait croire à vendre
		else if (Row.bBarred) { Effect = Row.Refusal; }
		else if (Row.Line.bValid && !bBurn) { Effect = Row.bDone ? Row.Line.Before : Row.Line.Before + TEXT("  →  ") + Row.Line.After; }
		else if (!Row.Refusal.IsEmpty() && Row.Desc.IsEmpty()) { Effect = Row.Refusal; }
		if (Row.Kind == EBSForgeRowKind::Debt && Row.Line.bValid && !Row.bBarred) { Effect = Row.Lead + TEXT(" PV max ") + Effect; }
		const FBSMenuTextStyle Tag = Label(20.f, GoldLight).Aligned(EBSMenuAlign::Right);
		float EffectRight = R.Right() - 32.f;
		if (bNotched)
		{
			DrawNotches(C, R.Right() - 32.f - NW, R.Y + 34.f, {NotchW, 8.f}, Row.Rank, Row.Max, Hot > 0.f ? StruckRank - 1 : -1, Hot);
			C.Text(R.Right() - 28.f, R.Y + 80.f, Row.bDone ? BSMenuFormat::Upper(DoneWord(Row)) : FString::FromInt(Row.Rank) + TEXT(" / ") + FString::FromInt(Row.Max),
				Tag.Tint(Row.bDone ? GoldLight : InkDim));
			EffectRight = R.Right() - 28.f - C.TextWidth(Row.bDone ? BSMenuFormat::Upper(DoneWord(Row)) : FString(TEXT("0 / 0")), Tag) - 16.f;
			if (!Row.bDone && !Row.bBarred) { EffectRight -= PaintPrice(C, EffectRight, R.Y + 80.f, Row); }
		}
		else if (!Row.bDone && !bLocked && !Row.bBarred) { EffectRight -= PaintPrice(C, EffectRight, R.Y + 60.f, Row); }
		else if (Row.bDone)
		{
			C.Text(R.Right() - 28.f, R.Y + 60.f, BSMenuFormat::Upper(DoneWord(Row)), Tag);
			EffectRight -= 110.f;
		}
		// L'effet s'arrête au prix, à toute largeur d'écran
		C.TextFit(X, R.Y + 80.f, EffectRight - 12.f - X, Effect, Body(22.f, InkDim));
	}
	if (bItems)
	{
		C.Paragraph(L.List.X, RowTop + RowStep * static_cast<float>(List.Num()) + 40.f, L.List.W - 20.f, ItemsHint(), Body(20.f, InkDim.WithA(0.85f)), 28.f, 3);
	}
}

void FBSForgeScreen::PaintMutations(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	const bool bFull = Sheet.MutationMax > 0 && Sheet.MutationsHeld >= Sheet.MutationMax;
	for (int32 I = 0; I < Sheet.Mutations.Num(); ++I)
	{
		const FBSForgeSheetRow& Row = Sheet.Mutations[I];
		const FBSMenuItem* Item = Page.Find(FString(TEXT("row:")) + FString::FromInt(I));
		if (Item == nullptr) { continue; }
		const FBSMenuRect& R = Item->Rect;
		const bool bOn = I == Selected;
		const int32 Twin = I ^ 1;
		const bool bLost = !Row.bDone && (bFull || (Sheet.Mutations.IsValidIndex(Twin) && Sheet.Mutations[Twin].bDone));
		const float RowIn = Env.bReduceMotion ? 1.f : Ease(Time, FMath::Max(ChangeAt, 0.f) + 0.03f * static_cast<float>(I), 0.2f);
		const FBSMenuLayer Layer(C, RowIn * (bLost && !bOn ? 0.45f : 1.f), -18.f * (1.f - RowIn));
		if (bOn)
		{
			C.Gradient(R, false, {{0.f, FBSMenuColor{0.16f, 0.13f, 0.09f, 0.94f}}, {1.f, FBSMenuColor{0.09f, 0.085f, 0.08f, 0.9f}}});
			C.Frame(R, 1.f, Gold.WithA(0.6f));
			C.Box({R.X, R.Y, 5.f, R.H}, Gold);
		}
		else
		{
			C.Gradient(R, true, {{0.f, IronDark.WithA(0.42f)}, {1.f, IronDark.WithA(0.08f)}});
			if (Item->Glow > 0.01f) { C.Frame(R, 1.f, Gold.WithA(0.3f * Item->Glow)); }
		}
		const float Hot = Row.Action == StruckAction && !Row.Action.IsEmpty() ? Heat() : 0.f;
		if (Hot > 0.f) { C.Gradient(R, true, {{0.f, Ember.WithA(0.38f * Hot)}, {0.6f, Ember.WithA(0.1f * Hot)}, {1.f, Ember.WithA(0.22f * Hot)}}); }
		if (!Row.bDone && !Row.bBarred && !bLost && Time - UnlockAt < UnlockS) { C.Frame(R, 2.f, Gold.WithA(0.75f * (1.f - (Time - UnlockAt) / UnlockS))); }
		const FBSMenuRect Medal{R.X + 18.f, R.Y + 8.f, 80.f, 80.f};
		DrawMedallion(C, Medal);
		DrawFitted(C, Row.Art, Medal.Grow(-4.f), FBSMenuColor{1.f, 1.f, 1.f, bLost ? 0.5f : 1.f});
		if (Row.bDone) { C.Frame(Medal, 2.f, GoldLight); }
		const float X = R.X + 118.f;
		const FBSMenuTextStyle Tag = (Row.bDone ? Label(18.f, GoldLight) : Body(18.f, Warn)).Aligned(EBSMenuAlign::Right);
		// À droite du nom : la contrepartie tant qu'on choisit, « active » ensuite
		const FString Word = Row.bDone ? BSMenuFormat::Upper(DoneWord(Row)) : Row.Toll;
		const float Room = R.W - 118.f - 28.f;
		C.TextFit(X, R.Y + 38.f, Room - (Word.IsEmpty() ? 0.f : C.TextWidth(Word, Tag) + 16.f), Row.Label, Title(30.f, bOn || Row.bDone ? GoldLight : Ink), 22.f);
		if (!Word.IsEmpty()) { C.Text(R.Right() - 28.f, R.Y + 36.f, Word, Tag); }
		C.Paragraph(X, R.Y + 63.f, Room, Row.Desc, Body(19.f, InkDim), 23.f, 2);
	}
	// La couture dit la règle sans phrase : dans une paire, c'est l'une OU l'autre
	for (int32 I = 0; I + 1 < Sheet.Mutations.Num(); I += 2)
	{
		const FBSMenuRect Top = RowRect(L, I);
		const FBSMenuRect Plate{Top.X + 38.f, Top.Bottom() - 10.f, 40.f, 24.f};
		C.Box(Plate, IronDark);
		C.Frame(Plate, 1.f, Gold.WithA(0.7f));
		C.Text(Plate.X + 20.f, Plate.Y + 18.f, TEXT("OU"), Label(16.f, GoldLight).Aligned(EBSMenuAlign::Center));
	}
}

TArray<FString> FBSForgeScreen::TabKeys() const
{
	const FString& Taken = Env.bPad ? InteractPad : InteractKey;
	TArray<FString> Out;
	const FString Prev = Env.bPad ? FString(TEXT("LB")) : Env.PrevTabKey;
	const FString Next = Env.bPad ? FString(TEXT("RB")) : Env.NextTabKey;
	if (Prev != Taken) { Out.Add(Prev); }
	if (Next != Taken) { Out.Add(Next); }
	return Out;
}

float FBSForgeScreen::PaintPrice(IBSMenuCanvas& C, float Right, float Y, const FBSForgeSheetRow& Row) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	float X = Right;
	for (int32 I = Row.Cost.Num() - 1; I >= 0; --I)
	{
		const FBSForgeCost& Cost = Row.Cost[I];
		const FBSMenuTextStyle Style = Number(22.f, Cost.IsMissing() ? Rust : InkDim);
		const FString Need = FString::FromInt(Cost.Need);
		X -= C.TextWidth(Need, Style);
		C.Text(X, Y, Need, Style);
		X -= 28.f;
		DrawFitted(C, Cost.Icon, {X, Y - 20.f, 22.f, 24.f}, FBSMenuColor{1.f, 1.f, 1.f, Cost.IsMissing() ? 1.f : 0.75f});
		X -= 14.f;
	}
	return Right - X;
}

FString FBSForgeScreen::ItemsHint() const
{
	const FString Key = Sheet.ItemsHint();
	// La phrase de Godot promet un effet plus fort sur un objet rare ; la règle donne la même force à toutes les raretés
	return Key == TEXT("forge.enchant_open") ? FString(TEXT("La sève ajoute un chiffre. La cendre change une carte commune ou rare en geste.")) : T(Key);
}

FString FBSForgeScreen::WeaponImage(const FString& HeroId)
{
	return HeroId == TEXT("demain_9") ? FString(TEXT("v3/weapon_demain_9.png")) : FString(TEXT("../../unreal/BestSlayer/Data/forge/weapon_")) + HeroId + TEXT(".png");
}

void FBSForgeScreen::PaintSparks(IBSMenuCanvas& C, float X, float Y, float Reach) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	const float Age = Time - StrikeAt;
	if (Age < 0.f || Age > StrikeS || Env.bReduceMotion)
	{
		return;
	}
	// Gerbe de forgeron : lancée vers le haut et les côtés, elle retombe ; chaque étincelle est un trait couché sur sa course,
	// long quand elle file, court quand elle ralentit, plus vif à la tête
	for (int32 I = 0; I < 64; ++I)
	{
		const float Life = 0.30f + 0.60f * Scatter(I, 1);
		if (Age > Life) { continue; }
		const float Way = Scatter(I, 2) * 2.f - 1.f;
		const float Vx = Way * 760.f;
		const float Vy = -(300.f + 980.f * Scatter(I, 3)) * (1.f - 0.45f * FMath::Abs(Way));
		const float K = Age / Life;
		const float Size = 1.0f + 1.1f * Scatter(I, 4);
		const FBSMenuColor Tint = K < 0.35f ? Mix(HotWhite, Ember, K / 0.35f) : Ember;
		auto Where = [=](float At) { return FBSMenuPoint{X + Vx * At, Y + Vy * At + 1150.f * At * At}; };
		// Aiguille : renflée derrière la tête, effilée jusqu'au bout de la traîne ; un cœur clair, plus court, par-dessus
		auto Needle = [&](float Back, float Half, const FBSMenuColor& Color)
		{
			const FBSMenuPoint Head = Where(Age);
			const FBSMenuPoint Tail = Where(FMath::Max(Age - Back, 0.f));
			const float Dx = Head.X - Tail.X;
			const float Dy = Head.Y - Tail.Y;
			const float Long = FMath::Sqrt(Dx * Dx + Dy * Dy);
			if (Long < 1.f) { return; }
			const float Nx = -Dy / Long * Half;
			const float Ny = Dx / Long * Half;
			const FBSMenuPoint Belly{Head.X - Dx * 0.18f, Head.Y - Dy * 0.18f};
			C.Poly({Head, {Belly.X + Nx, Belly.Y + Ny}, Tail, {Belly.X - Nx, Belly.Y - Ny}}, Color);
		};
		// Éteinte avant les colonnes voisines : aucune étincelle sur les prix
		const float Seen = (1.f - K * K) * FMath::Clamp((Reach - FMath::Abs(Where(Age).X - X)) / 40.f, 0.f, 1.f);
		if (Seen <= 0.f) { continue; }
		Needle(0.060f, Size, Tint.WithA(0.85f * Seen));
		Needle(0.026f, Size * 0.55f, HotWhite.WithA(Seen * (1.f - 0.6f * K)));
	}
}

void FBSForgeScreen::PaintWeapon(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	const float MidX = L.Show.X + L.Show.W * 0.5f;
	const float Floor = L.Show.Y + 486.f;
	const float Pulse = Env.bReduceMotion ? 0.85f : 0.85f + 0.15f * FMath::Sin(Time * 1.7f);
	const float Hot = Heat();
	// Braise : une nappe basse et large, jamais un disque
	C.Glow({MidX - 130.f, Floor - 30.f, 260.f, 60.f}, 70.f, Ember.WithA(0.34f * Pulse + 0.36f * Hot));
	C.Glow({MidX - 96.f, Floor - 5.f, 192.f, 14.f}, 24.f, Ember.WithA(0.6f * Pulse + 0.4f * Hot));
	C.Glow({MidX - 60.f, Floor - 1.f, 120.f, 5.f}, 9.f, Mix(Ember, HotWhite, 0.45f + 0.5f * Hot).WithA(0.75f * Pulse + 0.25f * Hot));
	const float Float = Env.bReduceMotion ? 0.f : 5.f * FMath::Sin(Time * 0.9f);
	// Le coup de marteau : l'arme s'enfonce et rebondit ; la chaleur se pose par-dessus (teinter une lame bleue la verdirait)
	const float Struck = Time - StrikeAt;
	const float Jolt = Env.bReduceMotion || Struck < 0.f || Struck > StrikeS ? 0.f : 20.f * FMath::Exp(-7.f * Struck) * FMath::Cos(Struck * 26.f);
	const FBSMenuColor Metal{};
	if (Sheet.HeroId == TEXT("demain_9"))
	{
		// Demain-9 frappe avec ses chaussures : illustration peinte du jeu
		DrawFitted(C, WeaponImage(Sheet.HeroId), {L.Show.X, L.Show.Y + 90.f + Float + Jolt, L.Show.W, L.Show.W}, Metal);
	}
	else
	{
		const FString Path = WeaponImage(Sheet.HeroId);
		const int32 Frames = SheetCols * SheetRows;
		const float Turn = Env.bReduceMotion ? 0.5f : 0.5f + 0.5f * FMath::Sin(Time * 3.14159f / SwayS);
		const float At = Turn * static_cast<float>(Frames - 1);
		const int32 First = FMath::Min(FMath::FloorToInt(At), Frames - 1);
		// Fondu bref au milieu : deux poses à moitié mêlées dédoublent le contour
		const float Mid = FMath::Clamp((At - static_cast<float>(First) - 0.3f) / 0.4f, 0.f, 1.f);
		const float Part = Mid * Mid * (3.f - 2.f * Mid);
		const float H = 520.f;
		const float W = H * 340.f / 480.f;
		const FBSMenuRect R{MidX - W * 0.5f, L.Show.Y + 6.f + Float + Jolt, W, H};
		const float Uw = 1.f / static_cast<float>(SheetCols);
		const float Uh = 1.f / static_cast<float>(SheetRows);
		// Deux images voisines fondues : la rotation reste douce avec 24 poses
		for (int32 K = 0; K < 2; ++K)
		{
			const int32 I = First + K;
			if (I < Frames && (K == 0 || Part > 0.02f))
			{
				C.Image(Path, R, {static_cast<float>(I % SheetCols) * Uw, static_cast<float>(I / SheetCols) * Uh, Uw, Uh}, Metal.WithA(K == 0 ? 1.f : Part));
			}
		}
	}
	if (Hot > 0.f)
	{
		C.Glow({MidX - 14.f, L.Show.Y + 210.f + Jolt, 28.f, 250.f}, 54.f, Ember.WithA(0.42f * Hot));
		C.Glow({MidX - 22.f, L.Show.Y + 400.f + Jolt, 44.f, 70.f}, 34.f, Mix(Ember, HotWhite, 0.55f).WithA(0.5f * Hot * Hot));
	}
	PaintSparks(C, MidX, Floor, L.Show.W * 0.5f);
	C.Text(MidX, 846.f, Sheet.Weapon, Title(30.f, Ink).Aligned(EBSMenuAlign::Center));
	C.Text(MidX, 880.f, BSMenuFormat::Upper(Texts.Format(TEXT("forge.sheet.weapon_rank"), {FString::FromInt(Sheet.WeaponRank)})), Label(20.f, Gold).Aligned(EBSMenuAlign::Center));
	const float NW = 32.f * static_cast<float>(Sheet.WeaponMax) - 6.f;
	const bool bTrack = StruckAction.StartsWith(TEXT("track:"));
	DrawNotches(C, MidX - NW * 0.5f, 896.f, {26.f, 8.f}, Sheet.WeaponRank, Sheet.WeaponMax, bTrack ? Sheet.WeaponRank - 1 : -1, Hot);
}

void FBSForgeScreen::PaintItem(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	const FBSForgeSheetItem* Item = ShownItem();
	if (Item == nullptr)
	{
		return;
	}
	const float MidX = L.Show.X + L.Show.W * 0.5f;
	const FBSMenuColor Rarity = ParseHex(Item->RarityColor);
	// Le gris des objets communs se lisait comme un nom désactivé
	const FBSMenuColor NameTint = Mix(Rarity, Ink, 0.35f);
	const float In = Env.bReduceMotion ? 1.f : Ease(Time, ChangeAt, 0.22f);
	const float Side = FMath::Min(300.f, L.Show.W - 40.f);
	const float Float = Env.bReduceMotion ? 0.f : 4.f * FMath::Sin(Time * 0.9f);
	const FBSMenuRect Art{MidX - Side * 0.5f, 400.f + Float, Side, Side};
	C.Glow({MidX - 90.f, 756.f, 180.f, 8.f}, 52.f, Mix(Rarity, HotWhite, 0.5f * Heat()).WithA(0.34f + 0.5f * Heat()));
	{
		const FBSMenuLayer Layer(C, In, 0.f, 14.f * (1.f - In));
		DrawFitted(C, Item->Emblem, Art, FBSMenuColor{});
	}
	PaintSparks(C, MidX, 756.f, L.Show.W * 0.5f);
	const bool bArrows = Sheet.Items.Num() > 1;
	const float NameW = L.Show.W - 116.f;
	FBSMenuTextStyle Name = Title(28.f, NameTint).Aligned(EBSMenuAlign::Center);
	TArray<FString> Lines = C.Wrap(Item->Name, Name, NameW);
	// Un nom long (Uniques) se resserre jusqu'à tenir en deux lignes, jamais coupé
	while (Lines.Num() > 2 && Name.Px > 18.f)
	{
		Name = Name.At(Name.Px - 1.f);
		Lines = C.Wrap(Item->Name, Name, NameW);
	}
	const float First = Lines.Num() > 1 ? 824.f : 846.f;
	for (int32 I = 0; I < FMath::Min(Lines.Num(), 2); ++I) { C.Text(MidX, First + 30.f * static_cast<float>(I), Lines[I], Name); }
	FString Sub = Item->RarityLabel;
	if (Item->Count > 1) { Sub = Sub + FString(TEXT("  ×")) + FString::FromInt(Item->Count); }
	Sub = Sub + FString(TEXT("  ·  ")) + FString::FromInt(ItemIndex + 1) + TEXT(" / ") + FString::FromInt(Sheet.Items.Num());
	C.Text(MidX, 888.f, BSMenuFormat::Upper(Sub), Label(20.f, Gold).Aligned(EBSMenuAlign::Center));
	if (!bArrows)
	{
		return;
	}
	const TCHAR* Ids[2] = {TEXT("prev"), TEXT("next")};
	for (int32 I = 0; I < 2; ++I)
	{
		const FBSMenuItem* Arrow = Page.Find(Ids[I]);
		if (Arrow == nullptr) { continue; }
		C.Box(Arrow->Rect, IronDark.WithA(0.7f));
		C.Frame(Arrow->Rect, 1.f, Gold.WithA(0.4f + 0.5f * FMath::Max(Arrow->Glow, Arrow->Press)));
		C.Text(Arrow->Rect.X + 25.f, Arrow->Rect.Y + 36.f, I == 0 ? FString(TEXT("‹")) : FString(TEXT("›")), Strong(36.f, GoldLight).Aligned(EBSMenuAlign::Center));
	}
}

void FBSForgeScreen::PaintDetail(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	const FBSForgeSheetRow* Row = SelectedRow();
	if (Row == nullptr)
	{
		return;
	}
	const FBSMenuRect& P = L.Detail;
	DrawIronPlate(C, P);
	const float X = P.X + 40.f;
	const float W = P.W - 80.f;
	const bool bLocked = Row->Kind == EBSForgeRowKind::Locked;
	const FString Dot(TEXT("  ·  "));
	const float In = Env.bReduceMotion ? 1.f : Ease(Time, ChangeAt, 0.2f);
	{
		const FBSMenuLayer Layer(C, 0.25f + 0.75f * In, 10.f * (1.f - In));
		C.TextFit(X, P.Y + 74.f, W, bLocked ? T(TEXT("forge.mutations_header")) : Row->Label, Title(44.f, Ink), 28.f);
		FString Sub;
		switch (Row->Kind)
		{
		case EBSForgeRowKind::Track:
			Sub = (Row->bDone ? Texts.Format(TEXT("forge.track_rank"), {FString::FromInt(Row->Rank), FString::FromInt(Row->Max)})
				: Texts.Format(TEXT("forge.sheet.rank_step"), {FString::FromInt(Row->Rank), FString::FromInt(Row->Rank + 1)})) + Dot + Sheet.Weapon;
			break;
		case EBSForgeRowKind::Mutation: Sub = T(TEXT("forge.mutations_header")) + Dot + Sheet.Weapon; break;
		case EBSForgeRowKind::Enchant: Sub = T(TEXT("forge.enchants_header")) + Dot + (ShownItem() != nullptr ? ShownItem()->Name : FString()); break;
		case EBSForgeRowKind::Locked: Sub = Sheet.Weapon; break;
		case EBSForgeRowKind::Debt: Sub = FString(TEXT("Prêt de la Faille")) + Dot + FString::FromInt(Row->Rank) + TEXT(" / ") + FString::FromInt(Row->Max); break;
		case EBSForgeRowKind::Reroll: Sub = FString(TEXT("Achetées")) + Dot + FString::FromInt(Row->Rank); break;
		case EBSForgeRowKind::Burn: Sub = FString(TEXT("Brasier")) + Dot + (ShownItem() != nullptr ? ShownItem()->Name : FString()); break;
		}
		C.TextFit(X, P.Y + 112.f, W, BSMenuFormat::Upper(Sub), Label(20.f, Gold), 18.f);

		float DescY = P.Y + 164.f;
		if (Row->Line.bValid)
		{
			// Au Brasier et à la Dette, le chiffre baisse : il se lit comme une perte, et la règle écrite dessous garde sa place
			const bool bBurn = Row->Kind == EBSForgeRowKind::Burn;
			const bool bLoss = bBurn || Row->Kind == EBSForgeRowKind::Debt;
			const FBSMenuRect Box{X, P.Y + (bBurn ? 130.f : 138.f), W, bBurn ? 122.f : 148.f};
			C.Box(Box, FBSMenuColor{0.025f, 0.024f, 0.022f, 0.75f});
			C.Frame(Box, 1.f, Gold.WithA(0.14f));
			C.TextFit(X + 22.f, Box.Y + (bBurn ? 31.f : 36.f), W - 44.f, bLoss ? FString(TEXT("Tu perds : ")) + Row->Line.Label : Row->Line.Label, Body(22.f, bLoss ? Warn : InkDim));
			const bool bDetail = !bBurn && !(Row->bDone ? Row->Line.DetailBefore : Row->Line.Detail).IsEmpty();
			const float Base = Box.Y + (bDetail || bBurn ? 98.f : 112.f);
			float At = X + 22.f;
			const float Pop = Env.bReduceMotion ? 1.f : 1.f + 0.16f * FMath::Clamp(1.f - (Time - StrikeAt) / 0.28f, 0.f, 1.f);
			if (Row->bDone)
			{
				C.Text(At, Base, Row->Line.Before, Number(60.f, Mix(Ink, HotWhite, Heat())), Pop);
			}
			else
			{
				const FBSMenuTextStyle Was = Body(36.f, Ink.WithA(0.55f));
				const FBSMenuTextStyle Arrow = Strong(32.f, Gold);
				FBSMenuTextStyle Next = Number(60.f, Ink);
				FBSMenuTextStyle Gap = Number(24.f, bLoss ? Warn : GoldLight);
				// Tout tient sur la ligne, même un pourcentage à quatre chiffres
				const float Fixed = C.TextWidth(Row->Line.Before, Was) + C.TextWidth(TEXT("→"), Arrow) + 54.f + C.TextWidth(Row->Line.Delta, Gap);
				const float Free = W - 44.f - Fixed;
				const float Full = C.TextWidth(Row->Line.After, Next);
				if (Full > Free && Full > 0.f) { Next.Px = FMath::Max(60.f * Free / Full, 34.f); }
				C.Text(At, Base, Row->Line.Before, Was);
				At += C.TextWidth(Row->Line.Before, Was) + 18.f;
				C.Text(At, Base, TEXT("→"), Arrow);
				At += C.TextWidth(TEXT("→"), Arrow) + 18.f;
				C.Text(At, Base, Row->Line.After, Next, Pop);
				At += C.TextWidth(Row->Line.After, Next) * Pop + 18.f;
				C.Text(At, Base, Row->Line.Delta, Gap);
			}
			if (bDetail) { C.TextFit(X + 22.f, Box.Y + 132.f, W - 44.f, Row->bDone ? Row->Line.DetailBefore : Row->Line.Detail, Body(20.f, InkDim)); }
			DescY = P.Y + (bBurn ? 282.f : 332.f);
		}
		else if (!bLocked)
		{
			// Sans chiffre à comparer, l'illustration parle : c'est un geste, pas une statistique
			const float Side = 172.f;
			const FBSMenuRect Art{X + (W - Side) * 0.5f, P.Y + 136.f, Side, Side};
			C.Glow({Art.X + 30.f, Art.Bottom() - 18.f, Side - 60.f, 8.f}, 34.f, Ember.WithA(0.32f + 0.4f * Heat()));
			DrawFitted(C, Row->Art, Art, FBSMenuColor{});
			DescY = P.Y + 344.f;
		}
		FString Desc = Row->Desc;
		if (bLocked) { Desc = Texts.Format(TEXT("forge.mutations_locked"), {FString::FromInt(Row->Required), FString::FromInt(Sheet.WeaponRank)}); }
		const float NoteY = C.Paragraph(X, DescY, W, Desc, Body(22.f, Ink), 32.f, 3);
		if (!Row->Note.IsEmpty() && !Row->bDone)
		{
			const bool bRule = Row->Kind == EBSForgeRowKind::Burn;
			C.Paragraph(X, NoteY + 2.f, W, Row->Note, Body(bRule ? 19.f : 20.f, Warn), bRule ? 25.f : 28.f, bRule ? 3 : 2);
		}
	}
	if (bLocked)
	{
		return;
	}
	Rule(C, X, P.Y + 424.f, W, 0.35f);
	if (Row->bDone)
	{
		C.Text(X + W * 0.5f, P.Y + 556.f, BSMenuFormat::Upper(DoneWord(*Row)),
			Label(24.f, GoldLight).Aligned(EBSMenuAlign::Center));
		return;
	}
	// Prix : ce qu'il faut, et ce que le joueur a. Sans prochain rang, pas de prix
	if (Row->Cost.Num() > 0) { C.Text(X, P.Y + 475.f, BSMenuFormat::Upper(T(TEXT("forge.sheet.cost"))), Label(20.f, InkDim)); }
	float At = X + 96.f;
	for (const FBSForgeCost& Cost : Row->Cost)
	{
		const FBSMenuColor Tint = Cost.IsMissing() ? Rust : Ink;
		const FString Need = FString::FromInt(Cost.Need);
		const FString Held = FString(TEXT("/ ")) + BSMenuFormat::GroupDigits(Cost.Held);
		const float NeedW = C.TextWidth(Need, Number(28.f));
		const float PillW = 12.f + 30.f + 8.f + NeedW + 10.f + C.TextWidth(Held, Body(20.f)) + 14.f;
		const FBSMenuRect Pill{At, P.Y + 444.f, PillW, 46.f};
		C.Box(Pill, IronDark.WithA(0.9f));
		C.Frame(Pill, 1.f, (Cost.IsMissing() ? Rust : Gold).WithA(Cost.IsMissing() ? 0.9f : 0.45f));
		DrawFitted(C, Cost.Icon, {At + 12.f, P.Y + 450.f, 30.f, 34.f}, FBSMenuColor{});
		C.Text(At + 50.f, P.Y + 477.f, Need, Number(28.f, Tint));
		C.Text(At + 60.f + NeedW, P.Y + 476.f, Held, Body(20.f, InkDim));
		At += PillW + 10.f;
	}
	const FBSMenuItem* Button = Page.Find(TEXT("pay"));
	if (Button == nullptr)
	{
		return;
	}
	const FBSMenuRect& B = Button->Rect;
	const bool bCan = Row->CanBuy();
	// Au clavier ou à la manette le bouton est toujours prêt ; à la souris il s'allume au survol
	const float Burnt = HoldAction.IsEmpty() ? 0.f : FMath::Clamp(HoldS / BurnHoldS, 0.f, 1.f);
	const float Lit = bCan && Burnt <= 0.f ? FMath::Max(Page.FocusId() == TEXT("pay") ? Button->Glow : 0.f, Heat()) : 0.f;
	C.Box(B, bCan ? Iron.WithA(0.95f) : IronDark.WithA(0.9f));
	if (Lit > 0.f) { C.Gradient(B, false, {{0.f, GoldLight.WithA(Lit)}, {1.f, Gold.WithA(Lit)}}); }
	if (Button->Press > 0.f && bCan && Burnt <= 0.f) { C.Box(B, HotWhite.WithA((Env.bPhotosensitive ? 0.1f : 0.35f) * Button->Press)); }
	if (Burnt > 0.f)
	{
		// Le feu gagne le bouton de gauche à droite, sa crête vive en tête
		const FBSMenuRect Fire{B.X, B.Y, B.W * Burnt, B.H};
		C.Gradient(Fire, true, {{0.f, CoalDark}, {1.f, Coal}});
		C.Box({Fire.Right() - 3.f, B.Y, 3.f, B.H}, HotWhite.WithA(Env.bPhotosensitive ? 0.5f : 0.9f));
	}
	C.Frame(B, bCan ? 2.f : 1.f, bCan ? Mix(Gold, GoldLight, Lit) : Ink.WithA(0.18f));
	const FString KeyName = Env.bPad ? TEXT("A") : TEXT("Entrée");
	Key(C, B.X + 18.f, B.Y + 42.f, KeyName);
	C.Text(B.X + B.W * 0.5f, B.Y + 47.f, BSMenuFormat::Upper(Verb()), Title(32.f, bCan ? (Burnt > 0.f ? HotWhite : Mix(GoldLight, FBSMenuColor::Hex(0x1C160E), Lit)) : Ink.WithA(0.4f)).Aligned(EBSMenuAlign::Center));
	if (!Row->Refusal.IsEmpty())
	{
		// Un refus répété secoue la phrase au lieu de la répéter
		const float Shake = !bStatusOk && !Env.bReduceMotion ? FMath::Clamp(1.f - (Time - StatusAt) / 0.3f, 0.f, 1.f) : 0.f;
		C.TextFit(X + 7.f * Shake * FMath::Sin(Time * 60.f), P.Y + 621.f, W, Row->Refusal, Body(20.f, Warn));
	}
}

void FBSForgeScreen::PaintFooter(IBSMenuCanvas& C, const FLayout& L) const
{
	using namespace BSForgeScreenDetail;
	using namespace BSMenuDraw;
	Rule(C, L.Left, 990.f, L.Right - L.Left, 0.3f);
	float X = KeyHintRight(C, L.Right, 1030.f, Env.bPad ? FString(TEXT("B")) : InteractKey, T(TEXT("forge.sheet.resume")));
	if (const FBSForgeSheetRow* Row = SelectedRow(); Row != nullptr && Row->CanBuy())
	{
		X = KeyHintRight(C, X - 36.f, 1030.f, Env.bPad ? TEXT("A") : TEXT("Entrée"), Verb());
	}
	if (bItems && Sheet.Items.Num() > 1)
	{
		X = KeyHintRight(C, X - 36.f, 1030.f, Env.bPad ? TEXT("Croix ← →") : TEXT("← →"), TEXT("Changer d’objet"));
	}
	// Un refus déjà écrit sous le bouton ne se répète pas ici
	const FBSForgeSheetRow* Shown = SelectedRow();
	if (!Status.IsEmpty() && (bStatusOk || Shown == nullptr || Shown->Refusal.IsEmpty()))
	{
		const float In = Env.bReduceMotion ? 1.f : Ease(Time, StatusAt, 0.18f);
		const FBSMenuLayer Layer(C, In, 0.f, 8.f * (1.f - In));
		C.TextFit(L.Left, 1030.f, X - L.Left - 40.f, Status, Body(22.f, bStatusOk ? GoldLight : Warn));
	}
}

void FBSForgeScreen::OnPaint(IBSMenuCanvas& C) const
{
	// Le jeu reste derrière, flouté par UBSForgeBackdrop, sombre et froid pour que l'or et la braise portent seuls la couleur
	const FBSMenuLayer Whole(C, Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.16f));
	const float W = C.Width();
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, FBSMenuColor{0.02f, 0.025f, 0.035f, 0.76f});
	C.Gradient({0.f, 0.f, W, 300.f}, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.5f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.f}}});
	C.Gradient({0.f, 780.f, W, 300.f}, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f}}});
	const FLayout L = Layout();
	PaintHeader(C, L);
	if (bItems) { PaintItem(C, L); }
	else { PaintWeapon(C, L); }
	PaintRows(C, L);
	PaintDetail(C, L);
	PaintFooter(C, L);
}
