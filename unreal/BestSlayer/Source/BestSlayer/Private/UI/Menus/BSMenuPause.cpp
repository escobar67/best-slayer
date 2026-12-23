#include "UI/Menus/BSMenuPause.h"

#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuPauseDetail
{
	using namespace BSMenuTint;

	constexpr float Left = 112.f;
	constexpr float MenuW = 500.f;

	struct FRarity
	{
		const TCHAR* Id;
		const TCHAR* Name;
		FBSMenuColor Color;
	};

	const FRarity* Table(int32& OutNum)
	{
		// Teintes de loot_items.json > rarities, du plus rare au plus commun
		static const FRarity Rows[] = {
			{TEXT("unique"), TEXT("Unique"), {0.957f, 0.933f, 1.000f, 1.f}},
			{TEXT("legendaire"), TEXT("Légendaire"), {1.000f, 0.788f, 0.235f, 1.f}},
			{TEXT("epique"), TEXT("Épique"), {1.000f, 0.247f, 0.643f, 1.f}},
			{TEXT("super_rare"), TEXT("Super rare"), {0.639f, 0.357f, 1.000f, 1.f}},
			{TEXT("rare"), TEXT("Rare"), {0.239f, 0.482f, 1.000f, 1.f}},
			{TEXT("commun"), TEXT("Commun"), {0.604f, 0.627f, 0.651f, 1.f}},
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

	/** Commande d'un combo en mots simples (« Saut + clic ») dessinée en touches ; faux si c'est une phrase, à écrire telle quelle. */
	bool Keycaps(IBSMenuCanvas& C, const FString& Input, float X, float BaselineY, bool bPad)
	{
		struct FStep { FString Text; bool bKey; };
		TArray<FStep> Steps;
		int32 From = 0;
		for (int32 I = 0; I <= Input.Len(); ++I)
		{
			const FString Ch = I < Input.Len() ? Input.Mid(I, 1) : FString(TEXT(" "));
			if (Ch != FString(TEXT(" ")) && Ch != FString(TEXT(","))) { continue; }
			const FString Word = Input.Mid(From, I - From);
			From = I + 1;
			if (Word.IsEmpty()) { continue; }
			if (Word == FString(TEXT("Clic")) || Word == FString(TEXT("clic"))) { Steps.Add(FStep{FString(bPad ? TEXT("RT") : TEXT("Clic G")), true}); }
			else if (Word == FString(TEXT("Saut")) || Word == FString(TEXT("saut"))) { Steps.Add(FStep{FString(bPad ? TEXT("A") : TEXT("Espace")), true}); }
			else if (Word == FString(TEXT("maintenu")) || Word == FString(TEXT("puis")) || Word == FString(TEXT("+")) || Word == FString(TEXT("pause")) || Word == FString(TEXT("relâcher")))
			{
				Steps.Add(FStep{Word, false});
			}
			else { return false; }
		}
		const FBSMenuTextStyle Say = BSMenuDraw::Strong(19.f, SteelLight);
		for (const FStep& S : Steps)
		{
			if (S.bKey) { BSMenuDraw::Key(C, X, BaselineY, S.Text); }
			else { C.Text(X, BaselineY, S.Text, Say); }
			X += (S.bKey ? BSMenuDraw::KeyWidth(C, S.Text) : C.TextWidth(S.Text, Say)) + 9.f;
		}
		return Steps.Num() > 0;
	}

	FString EmblemOf(const FBSMenuPicked& P)
	{
		return P.Emblem.IsEmpty() ? FString(TEXT("cards/emblem_defaut.png")) : P.Emblem;
	}
}

FBSMenuColor BSMenuRarity::Color(const FString& Rarity)
{
	return BSMenuPauseDetail::Find(Rarity).Color;
}

FString BSMenuRarity::Name(const FString& Rarity)
{
	return BSMenuPauseDetail::Find(Rarity).Name;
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

void FBSMenuPause::Rebuild()
{
	using namespace BSMenuPauseDetail;
	TArray<FBSMenuItem> Items;
	float Y = 236.f;
	auto Entry = [&](const TCHAR* Id, const FString& Label, const FString& Note = FString(), bool bEnabled = true)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Note = Note;
		It.bEnabled = bEnabled;
		It.Rect = {Left - 24.f, Y, MenuW, Note.IsEmpty() ? 54.f : 74.f};
		Y += It.Rect.H + 2.f;
		Items.Add(It);
	};
	Entry(TEXT("resume"), T(TEXT("pause.resume")));
	Entry(TEXT("combos"), T(TEXT("pause.combos")));
	Entry(TEXT("options"), T(TEXT("pause.options")));
	if (Run.bSuspendExists && !Run.bTraining)
	{
		Entry(TEXT("suspend"), T(TEXT("pause.suspend")), Run.bSuspendNow ? FString() : FString(TEXT("Disponible à la fin de la vague")), Run.bSuspendNow);
	}
	// Un écart sépare ce qui garde la partie de ce qui la quitte
	Y += 22.f;
	if (!Run.bTraining)
	{
		Entry(TEXT("abandon"), T(TEXT("pause.abandon")));
	}
	if (Run.bHub)
	{
		Entry(TEXT("hub"), T(TEXT("hub.retour_au_hub")));
	}
	Entry(TEXT("home"), T(TEXT("pause.back_home")));
	Entry(TEXT("quit"), T(TEXT("pause.quit")));
	Page.Set(Items, TEXT("resume"));
}

void FBSMenuPause::OnAccept(const FBSMenuItem& Item)
{
	auto Is = [&Item](const TCHAR* Id) { return Item.Id == FString(Id); };
	if (Is(TEXT("combos")))
	{
		bCombos = !bCombos;
		Sound(EBSMenuSound::Mode);
	}
	else if (Is(TEXT("abandon")))
	{
		Ask(FString(TEXT("Abandonner ?")), T(TEXT("pause.abandon_warning")), T(TEXT("pause.abandon_yes")), T(TEXT("pause.abandon_no")), {TEXT("abandon"), FString()});
	}
	else if (Is(TEXT("hub")) && !Run.bTraining)
	{
		Ask(FString(TEXT("Retourner au hub ?")), T(TEXT("pause.abandon_warning")), T(TEXT("pause.hub_yes")), T(TEXT("pause.abandon_no")), {TEXT("hub"), FString()});
	}
	else if (Is(TEXT("home")))
	{
		Ask(FString(TEXT("Revenir à l'accueil ?")), Run.bTraining ? FString(TEXT("L'entraînement s'arrête ici.")) : T(TEXT("pause.abandon_warning")), T(TEXT("pause.home_yes")),
			T(TEXT("pause.abandon_no")), {TEXT("home"), FString()});
	}
	else if (Is(TEXT("quit")))
	{
		Ask(FString(TEXT("Quitter le jeu ?")), FString(TEXT("La partie en cours sera perdue.")), T(TEXT("pause.quit_yes")), T(TEXT("pause.abandon_no")), {TEXT("quit"), FString()});
	}
	else
	{
		Sound(Is(TEXT("resume")) ? EBSMenuSound::Back : EBSMenuSound::Accept);
		Emit(Item.Id);
	}
}

void FBSMenuPause::OnBack()
{
	Sound(EBSMenuSound::Back);
	if (bCombos)
	{
		bCombos = false;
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
		bCombos = !bCombos;
		if (bCombos) { Page.SetFocus(TEXT("combos")); } // le curseur suit la fiche ouverte
		Sound(EBSMenuSound::Mode);
		return true;
	}
	return false;
}

void FBSMenuPause::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuPauseDetail;
	const float W = C.Width();
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.18f);
	// Le jeu reste visible : voile plus dense sous les textes, plus léger entre les deux colonnes
	C.Gradient({0.f, 0.f, W, IBSMenuCanvas::Height}, true,
		{{0.f, InkGround.WithA(0.93f * K)}, {0.26f, InkGround.WithA(0.84f * K)}, {0.34f, InkGround.WithA(0.78f * K)}, {0.42f, InkGround.WithA(0.86f * K)}, {1.f, InkGround.WithA(0.86f * K)}});
	const FBSMenuHero* H = Catalog.Hero(Run.Hero);
	{
		const FBSMenuLayer Layer(C, K, -18.f * (1.f - K));
		C.Text(Left, 142.f, FString(TEXT("Pause")), BSMenuDraw::Title(84.f));
		FString Sub;
		if (Run.Wave > 0)
		{
			Sub = Run.FinalWave > 0 ? Texts.Format(TEXT("end.sub_wave"), {FString::FromInt(Run.Wave), FString::FromInt(Run.FinalWave)})
									: Texts.Format(TEXT("end.sub_wave_only"), {FString::FromInt(Run.Wave)});
			Sub = Sub + FString(TEXT("  ·  "));
		}
		C.Text(Left, 184.f, Sub + BSMenuFormat::Clock(Run.Time), BSMenuDraw::Body(22.f));
		BSMenuDraw::Rule(C, Left, 208.f, MenuW, Steel.WithA(0.45f));
		if (const FBSMenuItem* Combos = bCombos && Page.FocusId() != FString(TEXT("combos")) ? Page.Find(TEXT("combos")) : nullptr)
		{
			// Fiche des combos ouverte : un filet sous son entrée, le surlignage reste au focus
			C.Box({Combos->Rect.X + 24.f, Combos->Rect.Bottom() - 6.f, C.TextWidth(Combos->Label, BSMenuDraw::Title(34.f)), 1.f}, SteelLight);
		}
		DrawItems(C);
		PaintRun(C);
	}
	if (H != nullptr)
	{
		const FBSMenuLayer Layer(C, K, 18.f * (1.f - K));
		const float X = SheetX();
		const float SheetW = FMath::Min(W - 96.f - X, 1080.f);
		if (bCombos)
		{
			PaintCombos(C, *H, X, SheetW);
		}
		else
		{
			PaintSheet(C, *H, X, SheetW);
		}
	}
	float HX = SheetX() + FMath::Min(W - 96.f - SheetX(), 1080.f); // sous la fiche, aussi en 21:9
	HX = BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(Env.bPad ? TEXT("A") : TEXT("Entrée")), T(TEXT("pause.sheet.validate"))) - 28.f;
	HX = BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(Env.bPad ? TEXT("B") : TEXT("Échap")), bCombos ? T(TEXT("menu.back")) : T(TEXT("pause.sheet.back"))) - 28.f;
	BSMenuDraw::KeyHintRight(C, HX, 1048.f, FString(Env.bPad ? TEXT("Y") : TEXT("Tab")), bCombos ? FString(TEXT("Fiche du héros")) : T(TEXT("pause.combos")));
}

void FBSMenuPause::PaintRun(IBSMenuCanvas& C) const
{
	using namespace BSMenuPauseDetail;
	struct FTile
	{
		const TCHAR* Key;
		int64 Value;
	};
	const FTile Tiles[] = {{TEXT("pause.sheet.kills"), Run.Kills}, {TEXT("pause.sheet.dealt"), Run.Dealt}, {TEXT("pause.sheet.taken"), Run.Taken}, {TEXT("pause.sheet.gold"), Run.Gold}};
	int32 Shown = 0;
	for (const FTile& Tile : Tiles)
	{
		Shown += Tile.Value >= 0 ? 1 : 0;
	}
	if (Shown == 0)
	{
		return;
	}
	BSMenuDraw::Section(C, Left, 770.f, MenuW, T(TEXT("pause.sheet.run")));
	int32 I = 0;
	for (const FTile& Tile : Tiles)
	{
		if (Tile.Value < 0)
		{
			continue;
		}
		const float X = Left + 250.f * static_cast<float>(I % 2);
		const float Y = 832.f + 98.f * static_cast<float>(I / 2);
		C.TextFit(X, Y, 236.f, BSMenuFormat::GroupDigits(Tile.Value), BSMenuDraw::Number(42.f), 26.f);
		C.Text(X, Y + 28.f, T(Tile.Key), BSMenuDraw::Body(19.f, Dim));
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
	BSMenuDraw::Panel(C, Band, H.Color.WithA(0.9f), 0.55f);
	const float First = W * 0.32f;
	const float HpRatio = Run.MaxHealth > 0.f ? FMath::Clamp(Run.Health / Run.MaxHealth, 0.f, 1.f) : 0.f;
	C.Text(X + 26.f, Band.Y + 34.f, T(TEXT("pause.sheet.health")), BSMenuDraw::Body(19.f, Dim));
	const FBSMenuTextStyle Big = BSMenuDraw::Number(34.f);
	const FString Hp = FString::FromInt(FMath::CeilToInt(Run.Health));
	C.Text(X + 26.f, Band.Y + 70.f, Hp, Big);
	C.Text(X + 26.f + C.TextWidth(Hp, Big) + 8.f, Band.Y + 70.f, FString(TEXT("/ ")) + FString::FromInt(FMath::RoundToInt(Run.MaxHealth)), BSMenuDraw::Body(22.f, Dim));
	BSMenuDraw::Bar(C, {X + 26.f, Band.Y + 82.f, First - 52.f, 7.f}, HpRatio, HpRatio < 0.3f ? Red : (HpRatio < 0.6f ? Ink : FBSMenuColor{0.62f, 0.86f, 0.58f, 1.f}));
	struct FCell
	{
		const TCHAR* Key;
		float Mult;
		/** Une recharge plus courte est un gain. */
		bool bLowIsGood;
	};
	const FCell Cells[] = {{TEXT("pause.sheet.damage"), Run.DamageMult, false}, {TEXT("pause.sheet.speed"), Run.SpeedMult, false}, {TEXT("pause.sheet.cooldown"), Run.CooldownMult, true}};
	// « Recharge compétences » est le libellé le plus long : sa case est plus large
	const float Edges[] = {0.f, 0.29f, 0.56f, 1.f};
	for (int32 I = 0; I < 3; ++I)
	{
		const float CX = X + First + (W - First) * Edges[I];
		const float CellW = (W - First) * (Edges[I + 1] - Edges[I]);
		C.Box({CX, Band.Y + 20.f, 1.f, Band.H - 40.f}, Steel.WithA(0.2f));
		const bool bShort = Cells[I].bLowIsGood && C.TextWidth(T(Cells[I].Key), BSMenuDraw::Body(18.f)) > CellW - 30.f;
		C.TextFit(CX + 22.f, Band.Y + 34.f, CellW - 30.f, bShort ? FString(TEXT("Recharge")) : T(Cells[I].Key), BSMenuDraw::Body(19.f, Dim));
		const float Delta = (Cells[I].Mult - 1.f) * (Cells[I].bLowIsGood ? -1.f : 1.f);
		const FBSMenuColor Tint = Delta > 0.005f ? FBSMenuColor{0.62f, 0.86f, 0.58f, 1.f} : (Delta < -0.005f ? FBSMenuColor{0.95f, 0.5f, 0.42f, 1.f} : Ink);
		C.Text(CX + 22.f, Band.Y + 74.f, BSMenuFormat::SignedPercent(Cells[I].Mult), BSMenuDraw::Number(34.f, Tint));
	}
	// Objets et augments : emblème, nom et effet en clair
	TArray<const FBSMenuPicked*> Objects;
	TArray<const FBSMenuPicked*> Augments;
	for (const FBSMenuPicked& P : Run.Picked)
	{
		(P.bAugment ? Augments : Objects).Add(&P);
	}
	BSMenuDraw::Section(C, X, 394.f, W, Objects.Num() > 0 ? T(TEXT("pause.sheet.items")) + FString(TEXT(" · ")) + FString::FromInt(Objects.Num()) : T(TEXT("pause.sheet.items")));
	if (Objects.Num() == 0)
	{
		C.Text(X, 440.f, T(TEXT("pause.sheet.no_items")), BSMenuDraw::Body(20.f, Dim));
	}
	const float ColW = (W - 20.f) * 0.5f;
	// Les deux listes se partagent la hauteur : les augments d'abord (trois rangées au plus), le reste aux objets
	const bool bTight = Objects.Num() > 2 && Augments.Num() > 2;
	const float AugH = bTight ? 104.f : 126.f;
	const int32 AugRows = FMath::Clamp((Augments.Num() + 1) / 2, 0, 3);
	const bool bNarrow = ColW < 440.f; // 4:3 : l'effet prend deux lignes
	const float ObjH = bNarrow ? 90.f : 66.f;
	const float Room = 1000.f - 410.f - 82.f - FMath::Max(AugH * static_cast<float>(AugRows), 40.f);
	const int32 ObjRows = FMath::Clamp((Objects.Num() + 1) / 2, 0, FMath::Max(FMath::FloorToInt(Room / ObjH), 1));
	for (int32 I = 0; I < Objects.Num() && I < ObjRows * 2; ++I)
	{
		const FBSMenuPicked& P = *Objects[I];
		const FBSMenuRect R{X + (ColW + 20.f) * static_cast<float>(I % 2), 410.f + ObjH * static_cast<float>(I / 2), ColW, ObjH - 8.f};
		const FBSMenuColor Tint = BSMenuRarity::Color(P.Rarity);
		const FBSMenuRect Icon{R.X, R.Y, 58.f, 58.f};
		C.Box(R, InkGround.WithA(0.78f));
		C.Box(Icon, InkGround.WithA(0.8f));
		C.Gradient(Icon, false, {{0.f, Tint.WithA(0.04f)}, {1.f, Tint.WithA(0.26f)}});
		C.Image(EmblemOf(P), Icon.Grow(-4.f), {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
		C.Frame(Icon, 1.f, Tint.WithA(0.55f));
		C.Box({Icon.X, Icon.Bottom() - 3.f, Icon.W, 3.f}, Tint);
		const float TX = Icon.Right() + 14.f;
		const FString Title = P.Count > 1 ? P.Name + FString(TEXT(" ×")) + FString::FromInt(P.Count) : P.Name;
		C.TextFit(TX, R.Y + 23.f, R.Right() - 10.f - TX, Title, BSMenuDraw::Strong(21.f, Tint), 18.f);
		C.Paragraph(TX, R.Y + 48.f, R.Right() - 10.f - TX, P.Description, BSMenuDraw::Body(18.f, Soft), 23.f, bNarrow ? 2 : 1);
	}
	if (Objects.Num() > ObjRows * 2)
	{
		C.Text(X + W, 394.f, FString(TEXT("+")) + FString::FromInt(Objects.Num() - ObjRows * 2), BSMenuDraw::Strong(20.f).Aligned(EBSMenuAlign::Right));
	}
	const float AY = Objects.Num() > 0 ? 410.f + ObjH * static_cast<float>(ObjRows) + 44.f : 500.f;
	BSMenuDraw::Section(C, X, AY, W, Texts.Format(TEXT("pause.sheet.augments"), {FString::FromInt(Augments.Num())}));
	if (Augments.Num() == 0)
	{
		C.Text(X, AY + 46.f, T(TEXT("pause.sheet.no_augments")), BSMenuDraw::Body(20.f, Dim));
	}
	const int32 MaxRows = 6;
	for (int32 I = 0; I < Augments.Num() && I < MaxRows; ++I)
	{
		const FBSMenuPicked& P = *Augments[I];
		const FBSMenuRect R{X + (ColW + 20.f) * static_cast<float>(I % 2), AY + 22.f + AugH * static_cast<float>(I / 2), ColW, AugH - 12.f};
		const FBSMenuColor Tint = BSMenuRarity::Color(P.Rarity);
		BSMenuDraw::Panel(C, R, Tint.WithA(0.95f), 0.55f);
		const FBSMenuRect Icon{R.X + 18.f, R.Y + (R.H - 72.f) * 0.5f, 72.f, 72.f};
		C.Image(EmblemOf(P), Icon, {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{});
		const float TX = Icon.Right() + 18.f;
		const FString Title = P.Count > 1 ? P.Name + FString(TEXT(" ×")) + FString::FromInt(P.Count) : P.Name;
		C.TextFit(TX, R.Y + (bTight ? 31.f : 37.f), R.Right() - 18.f - TX, Title, BSMenuDraw::Strong(22.f, Tint), 18.f);
		C.Paragraph(TX, R.Y + (bTight ? 56.f : 65.f), R.Right() - 18.f - TX, P.Description, BSMenuDraw::Body(18.f, Soft), bTight ? 22.f : 24.f, 2);
	}
	if (Augments.Num() > MaxRows)
	{
		C.Text(X + W, AY, FString(TEXT("+")) + FString::FromInt(Augments.Num() - MaxRows), BSMenuDraw::Strong(20.f).Aligned(EBSMenuAlign::Right));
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
	const float EffectW = X + W - 16.f - Mid;
	const float RowH = FMath::Min(790.f / static_cast<float>(FMath::Max(H.Combos.Num(), 1)), 128.f);
	// Une phrase longue serre toute la liste : jamais deux tailles de texte dans la même colonne
	bool bTight = false;
	for (const FBSMenuCombo& Combo : H.Combos) { bTight = bTight || C.Wrap(Combo.Effect, BSMenuDraw::Body(19.f), EffectW).Num() > FMath::FloorToInt((RowH - 32.f) / 25.f); }
	for (int32 I = 0; I < H.Combos.Num(); ++I)
	{
		const FBSMenuCombo& Combo = H.Combos[I];
		const float Y = 200.f + RowH * static_cast<float>(I);
		BSMenuDraw::Panel(C, {X, Y, W, RowH - 10.f}, H.Color.WithA(0.85f), 0.55f);
		const FBSMenuTextStyle Keys = BSMenuDraw::Strong(19.f, SteelLight);
		const bool bLong = C.TextWidth(Combo.Input, Keys) > Mid - X - 56.f; // une commande longue passe sur deux lignes, loin de la phrase
		C.TextFit(X + 26.f, Y + (bLong ? 29.f : 38.f), Mid - X - 46.f, Combo.Name, BSMenuDraw::Title(29.f), 22.f);
		if (!Keycaps(C, Combo.Input, X + 26.f, Y + 69.f, Env.bPad))
		{
			C.Paragraph(X + 26.f, Y + (bLong ? 54.f : 68.f), Mid - X - 56.f, Combo.Input, BSMenuDraw::Strong(bLong ? 18.f : 19.f, SteelLight), 21.f, 2);
		}
		C.Paragraph(Mid, Y + (bTight ? 27.f : 36.f), EffectW, Combo.Effect, BSMenuDraw::Body(bTight ? 18.f : 19.f), bTight ? 22.f : 25.f, 3);
	}
}
