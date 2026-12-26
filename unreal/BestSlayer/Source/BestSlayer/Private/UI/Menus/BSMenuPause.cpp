#include "UI/Menus/BSMenuPause.h"
#include "Core/BSLangue.h"

#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuPauseDetail
{
	using namespace BSMenuTint;

	constexpr float Left = 112.f;
	constexpr float MenuW = 440.f;
	// La trousse déroulée derrière les textes
	constexpr float RollX = 44.f;
	constexpr float RollTop = 34.f;
	constexpr float RollMost = 984.f;

	struct FRarity
	{
		const TCHAR* Id;
		const TCHAR* Name;
		FBSMenuColor Color;
	};

	const FRarity* Table(int32& OutNum)
	{
		// Teintes de loot_items.json > rarities, du plus rare au plus commun. Super rare clair, Rare foncé : sans rouge ou sans vert, seule la clarté les sépare
		static const FRarity Rows[] = {
			{TEXT("unique"), BS_N("Unique"), {0.957f, 0.933f, 1.000f, 1.f}},
			{TEXT("legendaire"), BS_N("Légendaire"), {1.000f, 0.788f, 0.235f, 1.f}},
			{TEXT("epique"), BS_N("Épique"), {1.000f, 0.247f, 0.643f, 1.f}},
			{TEXT("super_rare"), BS_N("Super rare"), {0.800f, 0.620f, 1.000f, 1.f}},
			{TEXT("rare"), BS_N("Rare"), {0.239f, 0.482f, 1.000f, 1.f}},
			{TEXT("commun"), BS_N("Commun"), {0.604f, 0.627f, 0.651f, 1.f}},
		};
		OutNum = 6;
		return Rows;
	}

	const FRarity& Find(const FString& Id)
	{
		int32 N = 0;
		const FRarity* Rows = Table(N);
		for (int32 I = 0; I < N; ++I)
		{
			if (Id == Rows[I].Id)
			{
				return Rows[I];
			}
		}
		return Rows[N - 1];
	}

	// Liste dense : fenêtre de rangées, puis le détail de la case choisie
	constexpr float ListTop = 372.f;
	constexpr float RowStep = 46.f;
	constexpr int32 RowsShown = 10;
	constexpr float DetailTop = 850.f;
	constexpr float DetailH = 150.f;
	constexpr float NoteH = 78.f;
	// Vue ouverte ; colonnes étroites (4:3) : une ligne d'effet de plus
	constexpr float ObjStep(bool bNarrow) { return bNarrow ? 90.f : 66.f; }
	constexpr float AugStep(bool bNarrow) { return bNarrow ? 150.f : 126.f; }

	/** Lignes que prendra un effet, estimées sans la police : large, pour ne jamais couper une phrase. */
	int32 LinesFor(const FString& Text, float W) { return FMath::CeilToInt(static_cast<float>(Text.Len()) * 8.8f / FMath::Max(W, 1.f)); }

	FString Titled(const FString& Name, int32 Count)
	{
		return Count > 1 ? Name + FString(TEXT(" ×")) + FString::FromInt(Count) : Name;
	}

	/** Carte dont tous les exemplaires ont brûlé : la cendre remplace la couleur de rareté. */
	/** Le prix d'une mutation, comme à la forge. */
	const FBSMenuColor PriceTint{0.91f, 0.81f, 0.85f, 1.f};
	const FBSMenuColor AshTint = FBSMenuColor::Hex(0x9A8F88u);

	const FString& EmblemOf(const FBSMenuCatalog& Catalog, const FBSMenuPicked& P)
	{
		return P.Emblem.IsEmpty() ? Catalog.CardFallback : P.Emblem;
	}
}

FBSMenuColor BSMenuRarity::Color(const FString& Rarity)
{
	return BSMenuPauseDetail::Find(Rarity).Color;
}

FString BSMenuRarity::Name(const FString& Rarity)
{
	return BSLangue::Tr(FString(BSMenuPauseDetail::Find(Rarity).Name));
}

int32 BSMenuRarity::Order(const FString& Rarity)
{
	int32 N = 0;
	const BSMenuPauseDetail::FRarity* Rows = BSMenuPauseDetail::Table(N);
	for (int32 I = 0; I < N; ++I)
	{
		if (Rarity == Rows[I].Id)
		{
			return I;
		}
	}
	return N;
}

FBSMenuPause::FBSMenuPause(const FBSMenuCatalog& InCatalog, const FBSMenuRun& InRun) : FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Run(InRun)
{
	// Du plus rare au plus courant, comme la fiche ; à rareté égale, l'ordre où les cartes ont été prises
	for (int32 A = 1; A < Run.Picked.Num(); ++A)
	{
		for (int32 K = A; K > 0 && BSMenuRarity::Order(Run.Picked[K].Rarity) < BSMenuRarity::Order(Run.Picked[K - 1].Rarity); --K)
		{
			const FBSMenuPicked Swap = Run.Picked[K];
			Run.Picked[K] = Run.Picked[K - 1];
			Run.Picked[K - 1] = Swap;
		}
	}
}

/** Vrai si tous les effets tiennent en clair sous le bandeau, sans rien couper. */
bool FBSMenuPause::FitsOpen() const
{
	using namespace BSMenuPauseDetail;
	const float ColW = (SheetW() - 20.f) * 0.5f;
	const bool bNarrow = ColW < 440.f;
	int32 Objects = 0;
	int32 Augments = 0;
	for (const FBSMenuPicked& P : Run.Picked)
	{
		++(P.bAugment ? Augments : Objects);
		const int32 Lines = P.bAugment ? (bNarrow ? 3 : 2) : (bNarrow ? 2 : 1);
		if (LinesFor(P.Told(), ColW - (P.bAugment ? 126.f : 82.f)) > Lines) { return false; }
	}
	for (const TArray<FBSMenuNote>* Notes : {&Run.Forge, &Run.Forms, &Run.Mutators})
	{
		for (const FBSMenuNote& N : *Notes)
		{
			if (LinesFor(N.Effect, ColW - (N.Emblem.IsEmpty() ? 26.f : 90.f)) > 2) { return false; }
			// Le prix tient à droite du nom, ou tout passe en liste
			if (!N.Toll.IsEmpty() && static_cast<float>(N.Name.Len() + N.Toll.Len()) * 10.5f + 24.f > ColW - 90.f) { return false; }
		}
	}
	const auto Rows = [](int32 N) { return static_cast<float>((N + 1) / 2); };
	const int32 Notes = Run.Forms.Num() + Run.Mutators.Num();
	const float Need = (Augments > 0 ? Rows(Augments) * AugStep(bNarrow) + 52.f : 90.f) + (Objects > 0 ? Rows(Objects) * ObjStep(bNarrow) + 54.f : 90.f) + (Notes > 0 ? Rows(Notes) * NoteH + 14.f : 0.f)
		+ (Run.Forge.Num() > 0 ? Rows(Run.Forge.Num()) * NoteH + 54.f : 0.f);
	return Need <= 606.f;
}

/** Exemplaires portés, comme la fiche les compte. */
int32 FBSMenuPause::TotalOf(bool bAugment) const
{
	int32 Total = 0;
	for (const FBSMenuPicked& P : Run.Picked) { Total += P.bAugment == bAugment ? P.Count : 0; }
	return Total;
}

void FBSMenuPause::BuildTiles()
{
	using namespace BSMenuPauseDetail;
	Tiles.Reset();
	Heads.Reset();
	RowTotal = 0;
	const int32 Wide = Columns();
	int32 Column = 0;
	const auto Head = [&](const FString& Title)
	{
		RowTotal += Column > 0 ? 1 : 0;
		Column = 0;
		Heads.Add(FHead{Title, RowTotal++});
	};
	const auto Put = [&](FTile Tile)
	{
		Tile.Row = RowTotal;
		Tile.Column = Column;
		Tiles.Add(Tile);
		if (++Column == Wide)
		{
			Column = 0;
			++RowTotal;
		}
	};
	for (const bool bAugment : {true, false})
	{
		const int32 Total = TotalOf(bAugment);
		if (Total == 0) { continue; }
		Head(bAugment ? Texts.Format(TEXT("pause.sheet.augments"), {FString::FromInt(Total)}) : T(TEXT("pause.sheet.items")) + FString(TEXT(" · ")) + FString::FromInt(Total));
		for (const FBSMenuPicked& P : Run.Picked)
		{
			if (P.bAugment != bAugment) { continue; }
			FTile Tile;
			Tile.Name = P.Name;
			Tile.Effect = P.Told();
			Tile.Emblem = EmblemOf(Catalog, P);
			Tile.Kind = BSMenuRarity::Name(P.Rarity) + FString(TEXT("  ·  ")) + (bAugment ? BS_TR("Augment") : BS_TR("Objet"));
			Tile.Tint = P.IsAsh() ? AshTint : BSMenuRarity::Color(P.Rarity);
			Tile.Count = P.Count;
			Put(Tile);
		}
	}
	if (Run.Forge.Num() > 0) { Head(BS_TR("Forge")); }
	for (const FBSMenuNote& N : Run.Forge)
	{
		FTile Tile;
		Tile.Name = N.Name;
		Tile.Effect = N.Effect;
		Tile.Emblem = N.Emblem;
		Tile.Kind = N.Kind;
		Tile.Toll = N.Toll;
		Tile.Tint = N.Color;
		Put(Tile);
	}
	for (const bool bForm : {true, false})
	{
		const TArray<FBSMenuNote>& Notes = bForm ? Run.Forms : Run.Mutators;
		if (Notes.Num() == 0) { continue; }
		Head((bForm ? BS_TR("Transformations") : BS_TR("Mutateurs")));
		for (const FBSMenuNote& N : Notes)
		{
			FTile Tile;
			Tile.Name = N.Name;
			Tile.Effect = N.Effect;
			Tile.Emblem = N.Emblem;
			Tile.Kind = (bForm ? BS_TR("Transformation") : BS_TR("Mutateur de la partie"));
			Tile.Tint = N.Color;
			Put(Tile);
		}
	}
	RowTotal += Column > 0 ? 1 : 0;
	Chosen = FMath::Clamp(Chosen, 0, FMath::Max(Tiles.Num() - 1, 0));
	TopRow = FMath::Clamp(TopRow, 0, FMath::Max(RowTotal - RowsShown, 0));
	if (Wide != LaidWide)
	{
		LaidWide = Wide;
		Reveal(Chosen);
	}
}

FBSMenuRect FBSMenuPause::TileRect(int32 Index) const
{
	using namespace BSMenuPauseDetail;
	const FTile& Tile = Tiles[Index];
	const float Cell = (SheetW() - 12.f * static_cast<float>(Columns() - 1)) / static_cast<float>(Columns());
	return FBSMenuRect{SheetX() + (Cell + 12.f) * static_cast<float>(Tile.Column), ListTop + RowStep * static_cast<float>(Tile.Row - TopRow), Cell, RowStep - 6.f};
}

bool FBSMenuPause::TileVisible(int32 Index) const
{
	return Tiles.IsValidIndex(Index) && Tiles[Index].Row >= TopRow && Tiles[Index].Row < TopRow + BSMenuPauseDetail::RowsShown;
}

int32 FBSMenuPause::TileOf(const FString& Id) const
{
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		if (Id == FString(TEXT("tile:")) + FString::FromInt(I)) { return I; }
	}
	return -1;
}

/** Fait défiler juste assez pour voir la case. */
void FBSMenuPause::Reveal(int32 Index)
{
	using namespace BSMenuPauseDetail;
	if (!Tiles.IsValidIndex(Index)) { return; }
	const int32 Row = Tiles[Index].Row;
	// Le titre de section reste visible au-dessus de sa première rangée
	bool bUnderHead = false;
	for (const FHead& Head : Heads) { bUnderHead = bUnderHead || Head.Row == Row - 1; }
	TopRow = FMath::Clamp(TopRow, FMath::Max(Row - RowsShown + 1, 0), bUnderHead ? Row - 1 : Row);
}

/** Choisit une case, l'amène à l'écran et lui donne le focus. */
void FBSMenuPause::Choose(int32 Index)
{
	if (!Tiles.IsValidIndex(Index)) { return; }
	Chosen = Index;
	Reveal(Index);
	Rebuild();
	Page.SetFocus(FString(TEXT("tile:")) + FString::FromInt(Index));
	Sound(EBSMenuSound::Focus);
}

/** Flèches et stick en liste dense : le menu et la liste se parcourent chacun de leur côté. Vrai si consommé. */
bool FBSMenuPause::MoveInList(EBSMenuInput In)
{
	const int32 At = TileOf(Page.FocusId());
	const bool bUp = In == EBSMenuInput::Up;
	const bool bVertical = bUp || In == EBSMenuInput::Down;
	if (At < 0)
	{
		if (In == EBSMenuInput::Right)
		{
			MenuFocus = Page.FocusId();
			Choose(Chosen);
			return true;
		}
		if (!bVertical) { return true; }
		// Haut et bas restent dans le menu, avec retour à l'autre bout
		int32 Entries = 0;
		for (const FBSMenuItem& It : Page.Items) { Entries += TileOf(It.Id) < 0 ? 1 : 0; }
		int32 Next = Page.Focus;
		for (int32 I = 0; I < Entries; ++I)
		{
			Next = (Next + (bUp ? Entries - 1 : 1)) % Entries;
			if (FBSMenuPage::Reachable(Page.Items[Next])) { break; }
		}
		if (Next != Page.Focus)
		{
			Page.Focus = Next;
			Sound(EBSMenuSound::Focus);
		}
		return true;
	}
	if (!bVertical)
	{
		const int32 Next = At + (In == EBSMenuInput::Right ? 1 : -1);
		if (Tiles.IsValidIndex(Next) && Tiles[Next].Row == Tiles[At].Row) { Choose(Next); }
		else if (In == EBSMenuInput::Left)
		{
			if (Page.SetFocus(MenuFocus.IsEmpty() ? FString(TEXT("resume")) : MenuFocus)) { Sound(EBSMenuSound::Focus); }
		}
		return true;
	}
	// Rangée suivante, à la colonne la plus proche ; les titres se sautent
	int32 Best = -1;
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		const int32 Far = bUp ? Tiles[At].Row - Tiles[I].Row : Tiles[I].Row - Tiles[At].Row;
		if (Far <= 0) { continue; }
		const int32 Was = Best < 0 ? 0 : (bUp ? Tiles[At].Row - Tiles[Best].Row : Tiles[Best].Row - Tiles[At].Row);
		if (Best < 0 || Far < Was || (Far == Was && FMath::Abs(Tiles[I].Column - Tiles[At].Column) < FMath::Abs(Tiles[Best].Column - Tiles[At].Column))) { Best = I; }
	}
	if (Best >= 0) { Choose(Best); }
	return true;
}

void FBSMenuPause::OnFocus(const FBSMenuItem& Item)
{
	if (const int32 I = TileOf(Item.Id); I >= 0) { Chosen = I; }
	FBSMenuScreen::OnFocus(Item);
}

void FBSMenuPause::OnWheel(float Delta)
{
	if (!bDense || bCombos || Confirm.bOpen || Delta == 0.f) { return; }
	const int32 Was = TopRow;
	const bool bInList = TileOf(Page.FocusId()) >= 0;
	TopRow = FMath::Clamp(TopRow + (Delta > 0.f ? -1 : 1), 0, FMath::Max(RowTotal - BSMenuPauseDetail::RowsShown, 0));
	if (TopRow == Was) { return; }
	Rebuild();
	// Sans Choose : il ferait revenir le titre de section et bloquerait la molette
	const auto Take = [this](int32 I)
	{
		Chosen = I;
		Page.SetFocus(FString(TEXT("tile:")) + FString::FromInt(I));
	};
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		// Une autre case vient de passer sous le pointeur
		if (TileVisible(I) && TileRect(I).Contains(LastPointer))
		{
			Take(I);
			return;
		}
	}
	if (!bInList || TileVisible(Chosen)) { return; }
	// La case choisie vient de sortir de l'écran : la plus proche encore visible prend sa place
	int32 Near = -1;
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		if (TileVisible(I) && (Near < 0 || FMath::Abs(I - Chosen) < FMath::Abs(Near - Chosen))) { Near = I; }
	}
	if (Near >= 0) { Take(Near); }
}

void FBSMenuPause::SetCombos(bool bOpen)
{
	if (bOpen) { bFromList = TileOf(Page.FocusId()) >= 0; }
	bCombos = bOpen;
	bLeaving = false;
	if (!bOpen && bFromList) { Reveal(Chosen); }
	Rebuild();
	if (bOpen) { Page.SetFocus(TEXT("combos")); } // le curseur suit la fiche ouverte
	else if (bFromList) { Page.SetFocus(FString(TEXT("tile:")) + FString::FromInt(Chosen)); }
	bFromList = bFromList && bOpen;
}

void FBSMenuPause::Rebuild()
{
	using namespace BSMenuPauseDetail;
	TArray<FBSMenuItem> Items;
	float Y = 236.f;
	const bool bSuspend = Run.bSuspendExists && !Run.bTraining && !Run.bOnline;
	const bool bReport = !Catalog.BugUrl.IsEmpty();
	constexpr float EntryH = 58.f;
	auto Entry = [&](const TCHAR* Id, const FString& Label, const FString& Note = FString(), bool bEnabled = true)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Note = Note;
		It.bEnabled = bEnabled;
		It.Rect = {Left - 24.f, Y, MenuW, Note.IsEmpty() ? EntryH : EntryH + 20.f};
		Y += It.Rect.H + 2.f;
		Items.Add(It);
	};
	Entry(TEXT("resume"), T(TEXT("pause.resume")));
	Entry(TEXT("combos"), T(TEXT("pause.combos")));
	Entry(TEXT("options"), T(TEXT("pause.options")));
	if (bSuspend)
	{
		Entry(TEXT("suspend"), T(TEXT("pause.suspend")), Run.bSuspendNow ? BS_TR("Partie gardée, à reprendre depuis l'accueil") : Run.SuspendWhy, Run.bSuspendNow);
	}
	if (bReport) { Entry(TEXT("bug"), T(TEXT("menu.report_bug"))); }
	Entry(TEXT("leave"), BS_TR("Quitter la partie"));
	LossY = 0.f;
	if (bLeaving)
	{
		// Les sorties remplacent le menu : aucune ne se touche en visant Options
		Items.Reset();
		Y = 262.f;
		LossY = Run.bTraining ? 0.f : Y;
		Y += LossY > 0.f ? 20.f : 0.f;
		if (Run.bOnline) { Entry(TEXT("home"), BS_TR("Quitter la partie")); }
		else
		{
			if (!Run.bTraining) { Entry(TEXT("abandon"), T(TEXT("pause.abandon"))); }
			if (Run.bHub) { Entry(TEXT("hub"), T(TEXT("hub.retour_au_hub"))); }
			Entry(TEXT("home"), T(TEXT("pause.back_home")));
		}
		Entry(TEXT("quit"), T(TEXT("pause.quit")));
		Y += 22.f;
		Entry(TEXT("stay"), T(TEXT("menu.back")));
	}
	RunY = Y + 52.f;
	bDense = !FitsOpen();
	BuildTiles();
	for (int32 I = 0; bDense && !bCombos && I < Tiles.Num(); ++I)
	{
		if (!TileVisible(I)) { continue; }
		FBSMenuItem It;
		It.Id = FString(TEXT("tile:")) + FString::FromInt(I);
		It.Kind = EBSMenuItemKind::Custom;
		It.Rect = TileRect(I);
		Items.Add(It);
	}
	Page.Set(Items, bLeaving ? TEXT("stay") : TEXT("resume"));
}

void FBSMenuPause::SetLeaving(bool bOpen)
{
	bLeaving = bOpen;
	bCombos = false;
	Rebuild();
	Page.SetFocus(bOpen ? TEXT("stay") : TEXT("leave"));
}

void FBSMenuPause::OnAccept(const FBSMenuItem& Item)
{
	auto Is = [&Item](const TCHAR* Id) { return Item.Id == FString(Id); };
	if (Is(TEXT("combos")))
	{
		SetCombos(!bCombos);
		Sound(EBSMenuSound::Mode);
	}
	else if (Is(TEXT("leave")) || Is(TEXT("stay")))
	{
		SetLeaving(Is(TEXT("leave")));
		Sound(bLeaving ? EBSMenuSound::Accept : EBSMenuSound::Back);
	}
	else if (TileOf(Item.Id) >= 0)
	{
		Chosen = TileOf(Item.Id); // l'effet se lit déjà dessous : rien à valider
	}
	else if (Run.bOnline && (Is(TEXT("home")) || Is(TEXT("quit"))))
	{
		const bool bGame = Is(TEXT("quit"));
		Ask((bGame ? BS_TR("Quitter le jeu ?") : BS_TR("Quitter la partie ?")),
			(Run.bHost ? BS_TR("Tu es l'hôte : la partie s'arrête pour toute l'équipe.") : BS_TR("L'équipe continue sans toi. Tes gains de cette partie restent acquis.")),
			bGame ? T(TEXT("pause.quit_yes")) : BS_TR("Quitter la partie"), BS_TR("Rester"), {Item.Id, FString()});
	}
	else if (Is(TEXT("suspend")) && !Run.SuspendLoss.IsEmpty())
	{
		Ask(BS_TR("Suspendre la partie ?"), Run.SuspendLoss, BS_TR("Suspendre"), BS_TR("Rester"), {TEXT("suspend"), FString()});
	}
	else if (Is(TEXT("abandon")))
	{
		Ask(BS_TR("Abandonner ?"), T(TEXT("pause.abandon_warning")), T(TEXT("pause.abandon_yes")), T(TEXT("pause.abandon_no")), {TEXT("abandon"), FString()});
	}
	else if (Is(TEXT("hub")) && !Run.bTraining)
	{
		Ask(BS_TR("Retourner au hub ?"), T(TEXT("pause.abandon_warning")), T(TEXT("pause.hub_yes")), T(TEXT("pause.abandon_no")), {TEXT("hub"), FString()});
	}
	else if (Is(TEXT("home")))
	{
		Ask(BS_TR("Revenir à l'accueil ?"), Run.bTraining ? BS_TR("Tu quittes la séance en cours.") : T(TEXT("pause.abandon_warning")), T(TEXT("pause.home_yes")),
			T(TEXT("pause.abandon_no")), {TEXT("home"), FString()});
	}
	else if (Is(TEXT("quit")))
	{
		Ask(BS_TR("Quitter le jeu ?"), (Run.bTraining ? BS_TR("Tu quittes la séance en cours.") : BS_TR("La partie en cours sera perdue.")), T(TEXT("pause.quit_yes")), T(TEXT("pause.abandon_no")), {TEXT("quit"), FString()});
	}
	else
	{
		Sound(Is(TEXT("resume")) ? EBSMenuSound::Back : EBSMenuSound::Accept);
		Emit(Item.Id);
	}
}

void FBSMenuPause::OnConfirmed(const FBSMenuEvent& E)
{
	if (Run.bOnline) { Emit(TEXT("online.leave")); } // seules les sorties se confirment en ligne
	Emit(E.Id, E.Arg);
}

void FBSMenuPause::OnBack()
{
	Sound(EBSMenuSound::Back);
	if (bCombos)
	{
		SetCombos(false);
		return;
	}
	if (bLeaving)
	{
		SetLeaving(false);
		return;
	}
	Emit(TEXT("resume"));
}

bool FBSMenuPause::OnInput(EBSMenuInput In)
{
	if (In == EBSMenuInput::Start)
	{
		Sound(EBSMenuSound::Back);
		Emit(TEXT("resume"));
		return true;
	}
	if (In == EBSMenuInput::Details)
	{
		SetCombos(!bCombos);
		Sound(EBSMenuSound::Mode);
		return true;
	}
	if (bDense && !bCombos && (In == EBSMenuInput::Up || In == EBSMenuInput::Down || In == EBSMenuInput::Left || In == EBSMenuInput::Right))
	{
		return MoveInList(In);
	}
	return false;
}

EBSMatter FBSMenuPause::Stuff() const { return EBSMatter::Leather; }

void FBSMenuPause::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuPauseDetail;
	const float W = C.Width();
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.18f);
	// L'arène figée reste visible autour de la trousse du héros, déroulée par-dessus
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround.WithA(0.26f * K));
	C.Gradient({0.f, 940.f, W, 140.f}, false, {{0.f, InkGround.WithA(0.f)}, {0.55f, InkGround.WithA(0.72f * K)}, {1.f, InkGround.WithA(0.86f * K)}});
	PaintRoll(C, K);
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	{
		const FBSMenuLayer Layer(C, K, -18.f * (1.f - K));
		C.Text(Left, 142.f, (Run.bOnline ? BS_TR("Menu") : BS_TR("Pause")), BSMenuDraw::Title(84.f));
		FString Sub;
		if (Run.Wave > 0)
		{
			Sub = Run.FinalWave > 0 ? Texts.Format(TEXT("end.sub_wave"), {FString::FromInt(Run.Wave), FString::FromInt(Run.FinalWave)})
									: Texts.Format(TEXT("end.sub_wave_only"), {FString::FromInt(Run.Wave)});
			Sub = Sub + FString(TEXT("  ·  "));
		}
		if (Run.bOnline) { C.Text(Left, 184.f, BS_TR("La partie continue pendant ce temps."), BSMenuDraw::Strong(22.f, SteelLight)); }
		else if (!Run.Away.IsEmpty()) { C.Text(Left, 184.f, Run.Away, BSMenuDraw::Strong(22.f, SteelLight)); }
		else { C.Text(Left, 184.f, Sub + BSMenuFormat::Clock(Run.Time), BSMenuDraw::Body(22.f)); }
		BSMenuDraw::Rule(C, Left, 208.f, MenuW, Steel.WithA(0.45f));
		if (const FBSMenuItem* Combos = bCombos && Page.FocusId() != FString(TEXT("combos")) ? Page.Find(TEXT("combos")) : nullptr)
		{
			// Fiche des combos ouverte : un filet sous son entrée, le surlignage reste au focus
			C.Box({Combos->Rect.X + 24.f, Combos->Rect.Bottom() - 6.f, C.TextWidth(Combos->Label, BSMenuDraw::Title(34.f)), 1.f}, SteelLight);
		}
		DrawItems(C);
		if (LossY > 0.f) { BSMenuDraw::Section(C, Left, LossY, MenuW, Run.bOnline ? BS_TR("Quitter") : BS_TR("Quitter sans garder la partie")); }
		PaintRun(C);
	}
	if (H != nullptr)
	{
		const FBSMenuLayer Layer(C, K, 18.f * (1.f - K));
		const float X = SheetX();
		if (bCombos)
		{
			PaintCombos(C, *H, X, SheetW());
		}
		else
		{
			PaintSheet(C, *H, X, SheetW());
		}
	}
	float HX = SheetX() + FMath::Min(W - 96.f - SheetX(), 1080.f); // sous la fiche, aussi en 21:9
	const bool bInList = bDense && !bCombos && TileOf(Page.FocusId()) >= 0;
	// Dans la liste il n'y a rien à valider : l'effet se lit déjà
	HX = bInList ? BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(TEXT("Gauche")), BS_TR("Menu")) - 28.f
		: BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(Env.bPad ? TEXT("A") : TEXT("Entrée")), T(TEXT("pause.sheet.validate"))) - 28.f;
	HX = BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(Env.bPad ? TEXT("B") : TEXT("Échap")), bCombos || bLeaving ? T(TEXT("menu.back")) : T(TEXT("pause.sheet.back"))) - 28.f;
	HX = BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(Env.bPad ? TEXT("Y") : TEXT("Tab")), bCombos ? BS_TR("Objets et augments") : T(TEXT("pause.combos"))) - 28.f;
	if (bDense && !bCombos && !bInList) { BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(TEXT("Droite")), BS_TR("Lire les effets")); }
}

float FBSMenuPause::SheetBottom() const
{
	using namespace BSMenuPauseDetail;
	if (bCombos)
	{
		const FBSMenuHero* H = Catalog.Hero(Run.Hero);
		const int32 N = FMath::Max(H != nullptr ? H->Combos.Num() : 0, 1);
		return 200.f + FMath::Min(790.f / static_cast<float>(N), 128.f) * static_cast<float>(N);
	}
	if (bDense) { return DetailTop + DetailH; }
	const bool bNarrow = (SheetW() - 20.f) * 0.5f < 440.f;
	int32 Objects = 0;
	int32 Augments = 0;
	for (const FBSMenuPicked& P : Run.Picked) { ++(P.bAugment ? Augments : Objects); }
	const int32 Notes = Run.Forms.Num() + Run.Mutators.Num();
	const float Aug = Augments > 0 ? 52.f + AugStep(bNarrow) * static_cast<float>((Augments + 1) / 2) : 90.f;
	const float Obj = Objects > 0 ? 54.f + ObjStep(bNarrow) * static_cast<float>((Objects + 1) / 2) : 90.f;
	return 394.f + Aug + Obj + (Notes > 0 ? 14.f + NoteH * static_cast<float>((Notes + 1) / 2) : -30.f);
}

/** La trousse de cuir, coupée à la mesure de son contenu : le rabat du menu à gauche, la fiche à droite, deux sangles bouclées entre elles ; l'arène vit autour. */
void FBSMenuPause::PaintRoll(IBSMenuCanvas& C, float K) const
{
	using namespace BSMenuPauseDetail;
	const float Slide = 26.f * (1.f - K);
	int32 Lines = 0;
	for (const int64 Told : {static_cast<int64>(Run.Kills), static_cast<int64>(Run.Dealt), static_cast<int64>(Run.Taken), static_cast<int64>(Run.Gold)}) { Lines += Told >= 0 ? 1 : 0; }
	const float FlapEnd = Lines > 0 ? RunY + 98.f * static_cast<float>((Lines + 1) / 2) + 44.f : RunY;
	const FBSMenuRect Flap{RollX - Slide, RollTop, Left - 24.f + MenuW + 22.f - RollX, FMath::Clamp(FlapEnd - RollTop, 520.f, RollMost)};
	const FBSMenuRect Long{SheetX() - 46.f + Slide, RollTop, SheetW() + 92.f, FMath::Clamp(SheetBottom() + 40.f - RollTop, 520.f, RollMost)};
	const float Low = RollTop + FMath::Min(Flap.H, Long.H) - 176.f;
	const FBSMenuColor Shadow{0.f, 0.f, 0.f, 0.7f * K};
	C.Glow(Flap.Grow(-10.f), 34.f, Shadow);
	C.Glow(Long.Grow(-10.f), 34.f, Shadow);
	for (const float Y : {RollTop + 132.f, Low})
	{
		const FBSMenuRect Strap{Flap.Right() - 58.f, Y, Long.X - Flap.Right() + 104.f, 46.f};
		C.Glow(Strap.Grow(-6.f), 14.f, Shadow);
		BSMenuDraw::Matter(C, Strap, EBSMatter::Leather, 0.62f, K);
	}
	BSMenuDraw::Matter(C, Flap, EBSMatter::Leather, 0.84f, K);
	BSMenuDraw::Matter(C, Long, EBSMatter::Leather, 0.84f, K);
	for (const float Y : {RollTop + 132.f, Low})
	{
		// La boucle, sur le bord de la partie longue : un cadre d'acier et son ardillon
		const FBSMenuRect Tongue{Long.X - 14.f, Y + 3.f, 30.f, 40.f};
		BSMenuDraw::Matter(C, {Long.X - 20.f, Y, 38.f, 46.f}, EBSMatter::Leather, 0.62f, K);
		const auto Ring = [&C, &Tongue](float Down, float T, const FBSMenuColor& Tint)
		{
			C.Stroke({{Tongue.X, Tongue.Y + Down}, {Tongue.Right(), Tongue.Y + Down}, {Tongue.Right(), Tongue.Bottom() + Down}, {Tongue.X, Tongue.Bottom() + Down}, {Tongue.X, Tongue.Y + Down}}, T, Tint);
		};
		Ring(2.f, 7.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f * K});
		Ring(0.f, 5.f, FBSMenuColor{0.36f, 0.39f, 0.42f, K});
		Ring(-1.f, 1.5f, FBSMenuColor{0.74f, 0.80f, 0.84f, 0.8f * K});
		C.Stroke({{Tongue.X - 3.f, Y + 23.f}, {Tongue.Right() + 1.f, Y + 23.f}}, 4.f, FBSMenuColor{0.52f, 0.56f, 0.6f, K});
	}
}

/** Une poche cousue sur la trousse : creux sombre, lèvre haute éclairée. */
void FBSMenuPause::PaintPocket(IBSMenuCanvas& C, const FBSMenuRect& R, bool bEmpty) const
{
	C.Gradient(R, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, bEmpty ? 0.3f : 0.62f}}, {0.18f, FBSMenuColor{0.f, 0.f, 0.f, bEmpty ? 0.16f : 0.48f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, bEmpty ? 0.1f : 0.4f}}});
	C.Box({R.X, R.Y, R.W, 2.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	C.Box({R.X, R.Bottom(), R.W, 1.f}, FBSMenuColor{0.72f, 0.84f, 1.f, 0.14f});
	// Couture : des points écartés, sur les trois côtés fermés de la poche
	const FBSMenuColor Thread{0.40f, 0.44f, 0.48f, 0.7f};
	const int32 Rows = FMath::FloorToInt((R.H - 10.f) / 15.f);
	for (int32 I = 0; I < Rows; ++I)
	{
		const float Y = R.Y + 8.f + 15.f * static_cast<float>(I);
		for (const float X : {R.X + 4.f, R.Right() - 6.f}) { C.Box({X, Y, 2.f, 9.f}, Thread); }
	}
	if (R.H < 70.f && !bEmpty) { return; } // une poche basse : son texte va jusqu'au bord
	const int32 Along = FMath::FloorToInt((R.W - 16.f) / 15.f);
	for (int32 I = 0; I < Along; ++I) { C.Box({R.X + 9.f + 15.f * static_cast<float>(I), R.Bottom() - 6.f, 9.f, 2.f}, Thread); }
}

void FBSMenuPause::PaintRun(IBSMenuCanvas& C) const
{
	using namespace BSMenuPauseDetail;
	struct FFigure
	{
		const TCHAR* Key;
		int64 Value;
	};
	const FFigure Figures[] = {{TEXT("pause.sheet.kills"), Run.Kills}, {TEXT("pause.sheet.dealt"), Run.Dealt}, {TEXT("pause.sheet.taken"), Run.Taken}, {TEXT("pause.sheet.gold"), Run.Gold}};
	int32 Shown = 0;
	for (const FFigure& Tile : Figures)
	{
		Shown += Tile.Value >= 0 ? 1 : 0;
	}
	if (Shown == 0)
	{
		return;
	}
	BSMenuDraw::Section(C, Left, RunY, MenuW, T(TEXT("pause.sheet.run")));
	int32 I = 0;
	for (const FFigure& Tile : Figures)
	{
		if (Tile.Value < 0)
		{
			continue;
		}
		const float X = Left + 222.f * static_cast<float>(I % 2);
		const float Y = RunY + 62.f + 98.f * static_cast<float>(I / 2);
		C.TextFit(X, Y, 208.f, BSMenuFormat::GroupDigits(Tile.Value), BSMenuDraw::Number(42.f), 26.f);
		C.TextFit(X, Y + 28.f, 212.f, T(Tile.Key), BSMenuDraw::Body(19.f, Dim));
		++I;
	}
}

void FBSMenuPause::PaintSheet(IBSMenuCanvas& C, const FBSMenuHero& H, float X, float W) const
{
	using namespace BSMenuPauseDetail;
	// Portrait cadré sur le visage, nom, niveau et rôle
	const FBSMenuRect Face{X, 72.f, 132.f, 132.f};
	C.Box(Face, H.Ground);
	C.Image(H.Art, Face, H.FaceUv, FBSMenuColor{});
	C.Frame(Face, 1.f, H.Color.WithA(0.7f));
	C.TextFit(X + 160.f, 140.f, W - 160.f, H.Name, BSMenuDraw::Title(62.f), 40.f);
	C.Text(X + 162.f, 180.f, Run.Level > 0 ? Texts.Format(TEXT("pause.sheet.level_role"), {FString::FromInt(Run.Level), H.Role}) : H.Role, BSMenuDraw::Body(22.f));
	// Bandeau : la vie d'abord, puis les trois multiplicateurs de la partie
	const FBSMenuRect Band{X, 238.f, W, 104.f};
	for (const float Edge : {Band.Y, Band.Bottom()}) { BSMenuDraw::Groove(C, X, Edge, W); }
	const float First = Run.Headline.Num() > 0 ? W * 0.27f : W;
	const float HpRatio = Run.MaxHealth > 0.f ? FMath::Clamp(Run.Health / Run.MaxHealth, 0.f, 1.f) : 0.f;
	C.Text(X, Band.Y + 34.f, T(TEXT("pause.sheet.health")), BSMenuDraw::Body(19.f, Dim));
	const FBSMenuTextStyle Big = BSMenuDraw::Number(34.f);
	const FString Hp = FString::FromInt(FMath::CeilToInt(Run.Health));
	C.Text(X, Band.Y + 70.f, Hp, Big);
	C.Text(X + C.TextWidth(Hp, Big) + 8.f, Band.Y + 70.f, FString(TEXT("/ ")) + FString::FromInt(FMath::RoundToInt(Run.MaxHealth)), BSMenuDraw::Body(22.f, Dim));
	BSMenuDraw::Bar(C, {X, Band.Y + 82.f, First - 28.f, 7.f}, HpRatio, HpRatio < 0.3f ? Red : (HpRatio < 0.6f ? Ink : FBSMenuColor{0.62f, 0.86f, 0.58f, 1.f}));
	// Mêmes libellés et mêmes valeurs que la fiche (Tab en jeu) ; le premier est court, sa case aussi
	const float Edges[] = {0.f, 0.22f, 0.61f, 1.f};
	const FBSMenuTextStyle Says = BSMenuDraw::Body(18.f, Dim);
	bool bFold = false;
	for (int32 I = 0; I < Run.Headline.Num() && I < 3; ++I) { bFold = bFold || C.TextWidth(Run.Headline[I].Label, Says) > (W - First) * (Edges[I + 1] - Edges[I]) - 32.f; }
	for (int32 I = 0; I < Run.Headline.Num() && I < 3; ++I)
	{
		const FBSMenuStat& S = Run.Headline[I];
		const float CX = X + First + (W - First) * Edges[I];
		const float CellW = (W - First) * (Edges[I + 1] - Edges[I]);
		C.Box({CX, Band.Y + 20.f, 1.f, Band.H - 40.f}, Steel.WithA(0.2f));
		(void)C.Paragraph(CX + 20.f, Band.Y + (bFold ? 27.f : 34.f), CellW - 28.f, S.Label, Says, 20.f, bFold ? 2 : 1);
		const FBSMenuColor Tint = S.Sign > 0 ? FBSMenuColor{0.62f, 0.86f, 0.58f, 1.f} : (S.Sign < 0 ? FBSMenuColor{0.95f, 0.5f, 0.42f, 1.f} : Ink);
		C.TextFit(CX + 20.f, Band.Y + (bFold ? 84.f : 74.f), CellW - 28.f, S.Value, BSMenuDraw::Number(bFold ? 30.f : 34.f, Tint), 22.f);
	}
	if (bDense)
	{
		PaintDense(C, X, W);
		return;
	}
	// Objets et augments : emblème, nom et effet en clair
	TArray<const FBSMenuPicked*> Objects;
	TArray<const FBSMenuPicked*> Augments;
	for (const FBSMenuPicked& P : Run.Picked)
	{
		(P.bAugment ? Augments : Objects).Add(&P);
	}
	// Même ordre que la liste d'une longue partie
	float Head = 394.f;
	const float ColW = (W - 20.f) * 0.5f;
	const bool bNarrow = ColW < 440.f;
	const float AugH = AugStep(bNarrow);
	const float ObjH = ObjStep(bNarrow);
	BSMenuDraw::Section(C, X, Head, W, Texts.Format(TEXT("pause.sheet.augments"), {FString::FromInt(TotalOf(true))}));
	if (Augments.Num() == 0)
	{
		// Poches vides : la place attend, et le dit
		for (int32 I = 0; I < 2; ++I) { PaintPocket(C, {X + (ColW + 20.f) * static_cast<float>(I), Head + 18.f, ColW, 58.f}, true); }
		C.TextFit(X + 22.f, Head + 53.f, ColW - 40.f, T(TEXT("pause.sheet.no_augments")), BSMenuDraw::Body(20.f, Soft), 18.f);
	}
	for (int32 I = 0; I < Augments.Num(); ++I)
	{
		const FBSMenuPicked& P = *Augments[I];
		const FBSMenuRect R{X + (ColW + 20.f) * static_cast<float>(I % 2), Head + 22.f + AugH * static_cast<float>(I / 2), ColW, AugH - 12.f};
		const FBSMenuColor Tint = P.IsAsh() ? AshTint : BSMenuRarity::Color(P.Rarity);
		PaintPocket(C, R);
		// La carte dépasse de sa poche
		const float Side = FMath::Min(R.H - 8.f, 108.f);
		const FBSMenuRect Icon{R.X + 16.f, R.Y - 8.f, Side, Side};
		C.Glow(Icon.Grow(-6.f), 12.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
		C.Box(Icon.Grow(2.f), InkGround);
		C.Image(EmblemOf(Catalog, P), Icon, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{}.WithA(P.IsAsh() ? 0.35f : 1.f));
		C.Frame(Icon.Grow(2.f), 2.f, Tint.WithA(0.85f));
		const float TX = Icon.Right() + 18.f;
		const FString Title = Titled(P.Name, P.Count);
		C.TextFit(TX, R.Y + 37.f, R.Right() - 18.f - TX, Title, BSMenuDraw::Strong(22.f, Tint), 18.f);
		C.Paragraph(TX, R.Y + 65.f, R.Right() - 18.f - TX, P.Told(), BSMenuDraw::Body(18.f, Soft), 24.f, bNarrow ? 3 : 2);
	}
	Head += Augments.Num() > 0 ? 52.f + AugH * static_cast<float>((Augments.Num() + 1) / 2) : 90.f;
	BSMenuDraw::Section(C, X, Head, W, Objects.Num() > 0 ? T(TEXT("pause.sheet.items")) + FString(TEXT(" · ")) + FString::FromInt(TotalOf(false)) : T(TEXT("pause.sheet.items")));
	if (Objects.Num() == 0)
	{
		for (int32 I = 0; I < 2; ++I) { PaintPocket(C, {X + (ColW + 20.f) * static_cast<float>(I), Head + 18.f, ColW, 58.f}, true); }
		C.TextFit(X + 22.f, Head + 53.f, ColW - 40.f, T(TEXT("pause.sheet.no_items")), BSMenuDraw::Body(20.f, Soft), 18.f);
	}
	for (int32 I = 0; I < Objects.Num(); ++I)
	{
		const FBSMenuPicked& P = *Objects[I];
		const FBSMenuRect R{X + (ColW + 20.f) * static_cast<float>(I % 2), Head + 16.f + ObjH * static_cast<float>(I / 2), ColW, ObjH - 8.f};
		const FBSMenuColor Tint = P.IsAsh() ? AshTint : BSMenuRarity::Color(P.Rarity);
		const FBSMenuRect Icon{R.X, R.Y, 58.f, 58.f};
		PaintPocket(C, R);
		C.Box(Icon, InkGround);
		C.Gradient(Icon, false, {{0.f, Tint.WithA(0.04f)}, {1.f, Tint.WithA(0.26f)}});
		C.Image(EmblemOf(Catalog, P), Icon.Grow(-4.f), {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{}.WithA(P.IsAsh() ? 0.35f : 1.f));
		C.Frame(Icon, 1.f, Tint.WithA(0.55f));
		C.Box({Icon.X, Icon.Bottom() - 3.f, Icon.W, 3.f}, Tint);
		const float TX = Icon.Right() + 14.f;
		const FString Title = Titled(P.Name, P.Count);
		C.TextFit(TX, R.Y + 23.f, R.Right() - 10.f - TX, Title, BSMenuDraw::Strong(21.f, Tint), 18.f);
		C.Paragraph(TX, R.Y + 48.f, R.Right() - 10.f - TX, P.Told(), BSMenuDraw::Body(18.f, Soft), 23.f, bNarrow ? 2 : 1);
	}
	Head += Objects.Num() > 0 ? 54.f + ObjH * static_cast<float>((Objects.Num() + 1) / 2) : 90.f;
	PaintNotes(C, X, Head, W);
}

/** Transformations puis mutateurs, nom et effet . */
void FBSMenuPause::PaintNotes(IBSMenuCanvas& C, float X, float Y, float W) const
{
	using namespace BSMenuPauseDetail;
	const float ColW = (W - 20.f) * 0.5f;
	const auto Block = [&](const FString& Title, const TArray<const FBSMenuNote*>& Notes)
	{
		if (Notes.Num() == 0) { return; }
		BSMenuDraw::Section(C, X, Y, W, Title);
		for (int32 I = 0; I < Notes.Num(); ++I)
		{
			const FBSMenuNote& N = *Notes[I];
			const float Nx = X + (ColW + 20.f) * static_cast<float>(I % 2);
			const float Ny = Y + 14.f + NoteH * static_cast<float>(I / 2);
			const float Side = N.Emblem.IsEmpty() ? 0.f : NoteH - 18.f;
			if (Side > 0.f) { C.Image(N.Emblem, {Nx, Ny + 4.f, Side, Side}, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{}); }
			const float Tx = Nx + (Side > 0.f ? Side + 14.f : 0.f);
			const FBSMenuTextStyle Cost = BSMenuDraw::Strong(18.f, PriceTint);
			const float TollW = N.Toll.IsEmpty() ? 0.f : C.TextWidth(N.Toll, Cost) + 16.f;
			if (TollW > 0.f) { C.Text(Nx + ColW - 4.f, Ny + 20.f, N.Toll, BSMenuDraw::Strong(18.f, PriceTint).Aligned(EBSMenuAlign::Right)); }
			C.TextFit(Tx, Ny + 20.f, ColW - 20.f - Side - TollW, N.Name, BSMenuDraw::Strong(20.f, N.Color));
			(void)C.Paragraph(Tx, Ny + 43.f, ColW - 20.f - Side, N.Effect, BSMenuDraw::Body(18.f, Soft), 21.f, 2);
		}
		Y += 14.f + NoteH * static_cast<float>((Notes.Num() + 1) / 2) + 40.f;
	};
	TArray<const FBSMenuNote*> Forge, Notes;
	for (const FBSMenuNote& N : Run.Forge) { Forge.Add(&N); }
	for (const FBSMenuNote& N : Run.Forms) { Notes.Add(&N); }
	for (const FBSMenuNote& N : Run.Mutators) { Notes.Add(&N); }
	Block(BS_TR("Forge"), Forge);
	Block(Run.Forms.Num() == 0 ? BS_TR("Mutateurs") : (Run.Mutators.Num() == 0 ? BS_TR("Transformations") : BS_TR("Transformations et mutateurs")), Notes);
}

/** Longue partie : cases nommées qui défilent, et l'effet entier de la case choisie. */
void FBSMenuPause::PaintDense(IBSMenuCanvas& C, float X, float W) const
{
	using namespace BSMenuPauseDetail;
	for (const FHead& Head : Heads)
	{
		if (Head.Row < TopRow || Head.Row >= TopRow + RowsShown) { continue; }
		BSMenuDraw::Section(C, X, ListTop + RowStep * static_cast<float>(Head.Row - TopRow) + 28.f, W, Head.Title);
	}
	const auto Picture = [&C](const FTile& Tile, const FBSMenuRect& R)
	{
		C.Box(R, InkGround.WithA(0.8f));
		C.Gradient(R, false, {{0.f, Tile.Tint.WithA(0.04f)}, {1.f, Tile.Tint.WithA(0.26f)}});
		if (!Tile.Emblem.IsEmpty()) { C.Image(Tile.Emblem, R.Grow(-2.f), {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{}); }
		C.Frame(R, 1.f, Tile.Tint.WithA(0.55f));
		C.Box({R.X, R.Bottom() - 3.f, R.W, 3.f}, Tile.Tint);
	};
	for (int32 I = 0; I < Tiles.Num(); ++I)
	{
		if (!TileVisible(I)) { continue; }
		const FTile& Tile = Tiles[I];
		const FBSMenuRect R = TileRect(I);
		const bool bOn = I == Chosen;
		C.Gradient(R, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.66f}}, {0.2f, FBSMenuColor{0.f, 0.f, 0.f, 0.5f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.42f}}});
		C.Box({R.X, R.Bottom(), R.W, 1.f}, FBSMenuColor{0.72f, 0.84f, 1.f, 0.12f});
		if (bOn) { C.Box(R, Steel.WithA(0.2f)); }
		if (bOn) { C.Frame(R, 1.f, TileOf(Page.FocusId()) >= 0 ? Ink : Steel.WithA(0.7f)); }
		float Tx = R.X + 14.f;
		if (!Tile.Emblem.IsEmpty())
		{
			Picture(Tile, {R.X, R.Y, R.H, R.H});
			Tx = R.X + R.H + 12.f;
		}
		const FBSMenuTextStyle Ms = BSMenuDraw::Number(18.f, Ink);
		const FString Many = Tile.Count > 1 ? FString(TEXT("×")) + FString::FromInt(Tile.Count) : FString();
		const float Mw = Many.IsEmpty() ? 0.f : C.TextWidth(Many, Ms) + 10.f;
		C.TextFit(Tx, R.Y + 26.f, R.Right() - 10.f - Mw - Tx, Tile.Name, BSMenuDraw::Strong(19.f, bOn ? Ink : Tile.Tint));
		if (Mw > 0.f) { C.Text(R.Right() - 10.f, R.Y + 26.f, Many, Ms.Aligned(EBSMenuAlign::Right)); }
	}
	if (RowTotal > RowsShown)
	{
		// Curseur de défilement : la part visible et sa place
		const FBSMenuRect Rail{X + W + 12.f, ListTop, 4.f, RowStep * static_cast<float>(RowsShown) - 6.f};
		C.Box(Rail, FBSMenuColor{0.f, 0.f, 0.f, 0.5f});
		const float Unit = Rail.H / static_cast<float>(RowTotal);
		C.Box({Rail.X, Rail.Y + Unit * static_cast<float>(TopRow), Rail.W, Unit * static_cast<float>(RowsShown)}, Steel);
	}
	if (!Tiles.IsValidIndex(Chosen)) { return; }
	const FTile& Tile = Tiles[Chosen];
	const FBSMenuRect Card{X, DetailTop, W, DetailH};
	PaintPocket(C, Card);
	float Tx = Card.X + 26.f;
	if (!Tile.Emblem.IsEmpty())
	{
		const FBSMenuRect Icon{Card.X + 22.f, Card.Y + 25.f, 100.f, 100.f};
		Picture(Tile, Icon);
		Tx = Icon.Right() + 24.f;
	}
	const float Tw = Card.Right() - 22.f - Tx;
	C.TextFit(Tx, Card.Y + 35.f, Tw, Titled(Tile.Name, Tile.Count), BSMenuDraw::Strong(24.f, Tile.Tint), 20.f);
	C.Text(Tx, Card.Y + 58.f, Tile.Kind, BSMenuDraw::Body(18.f, Dim));
	(void)C.Paragraph(Tx, Card.Y + 85.f, Tw, Tile.Effect, BSMenuDraw::Body(20.f, Ink), 24.f, 3);
	if (!Tile.Toll.IsEmpty())
	{
		// Le prix, à droite du genre : jamais sous l'effet, qui peut prendre trois lignes
		C.Text(Card.Right() - 22.f, Card.Y + 58.f, BS_SAY("En échange : %s.", Tile.Toll), BSMenuDraw::Body(18.f, PriceTint).Aligned(EBSMenuAlign::Right));
	}
}

void FBSMenuPause::PaintCombos(IBSMenuCanvas& C, const FBSMenuHero& H, float X, float W) const
{
	using namespace BSMenuPauseDetail;
	C.TextFit(X, 140.f, W, T(TEXT("pause.combos")) + FString(TEXT("  ·  ")) + H.Name, BSMenuDraw::Title(56.f), 36.f);
	BSMenuDraw::Rule(C, X, 172.f, W, H.Color.WithA(0.7f));
	if (H.Combos.Num() == 0)
	{
		C.Text(X, 220.f, T(TEXT("pause.combos_none")), BSMenuDraw::Body(20.f, Dim));
	}
	const float Mid = X + FMath::Min(W * 0.605f, FMath::Max(W * 0.42f, 420.f));
	const float EffectW = X + W - Mid;
	const float RowH = FMath::Min(790.f / static_cast<float>(FMath::Max(H.Combos.Num(), 1)), 128.f);
	// Une phrase longue serre toute la liste : jamais deux tailles de texte dans la même colonne
	bool bTight = false;
	for (const FBSMenuCombo& Combo : H.Combos) { bTight = bTight || C.Wrap(Combo.Effect, BSMenuDraw::Body(19.f), EffectW).Num() > FMath::FloorToInt((RowH - 32.f) / 25.f); }
	for (int32 I = 0; I < H.Combos.Num(); ++I)
	{
		const FBSMenuCombo& Combo = H.Combos[I];
		const float Y = 200.f + RowH * static_cast<float>(I);
		if (I > 0) { BSMenuDraw::Groove(C, X, Y - 6.f, W); }
		C.TextFit(X, Y + 38.f, Mid - X - 24.f, Combo.Name, BSMenuDraw::Title(29.f), 22.f);
		BSMenuDraw::Keyed(C, X, Y + 71.f, Mid - X - 30.f, BSMenuDraw::WithKeys(BSLangue::Tr(Combo.Input), Run.AttackKey[Env.bPad ? 1 : 0], Run.JumpKey[Env.bPad ? 1 : 0]), BSMenuDraw::Strong(19.f, SteelLight), 22.f, 2);
		C.Paragraph(Mid, Y + (bTight ? 27.f : 36.f), EffectW, Combo.Effect, BSMenuDraw::Body(bTight ? 18.f : 19.f), bTight ? 22.f : 25.f, 3);
	}
}
