#include "UI/Menus/BSMenuOnline.h"

#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuHeroStage.h"

namespace BSMenuOnlineDetail
{
	using namespace BSMenuTint;

	constexpr float DoorX = 132.f;
	constexpr float DoorW = 660.f;
	constexpr float SlideS = 0.42f;
	constexpr float CrossS = 0.26f;
	/** Défilement arrêté depuis ce temps : le héros regardé est annoncé à l'équipe. */
	constexpr float TellAfterS = 0.25f;
	/** Un second appui trop rapide ne défait pas le choix qui vient d'être validé. */
	constexpr float StepGuardS = 0.45f;
	constexpr float CopiedS = 2.5f;
	/** Attente la plus longue d'une réponse avant de rendre la main. */
	constexpr float AnswerS = 2.f;
	constexpr int32 MaxAddress = 60;
	/** Liaison lente à partir de là (ms). */
	constexpr int32 SlowPing = 120;

	FBSMenuItem Make(const TCHAR* Id, const FString& Label, EBSMenuItemKind Kind, const FBSMenuRect& R)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Kind = Kind;
		It.Rect = R;
		return It;
	}

	FString Tail(const FString& Text, int32 From)
	{
		return Text.Mid(From, Text.Len() - From);
	}

	FString SlotTag(int32 Slot)
	{
		return FString(TEXT("J")) + FString::FromInt(Slot);
	}
}

FString BSMenuOnline::Fill(const FString& Template, const TArray<FBSMenuOnlineArg>& Args)
{
	FString Out = Template;
	for (const FBSMenuOnlineArg& A : Args)
	{
		const FString Mark = FString(TEXT("{")) + A.Name + FString(TEXT("}"));
		Out = Out.Replace(*Mark, *A.Value);
	}
	return Out;
}

FString BSMenuOnline::NoticeText(const FBSMenuTexts& Texts, const FBSMenuOnlineNotice& Notice)
{
	if (Notice.Key.IsEmpty())
	{
		return FString();
	}
	if (Notice.Key == FString(TEXT("fail.silent")))
	{
		return FString(TEXT("Pas de réponse. Réessaie."));
	}
	if (Notice.Key == FString(TEXT("notice.launch_dropped")) && !Texts.Has(TEXT("net.notice.launch_dropped")))
	{
		return FString(TEXT("Tous les invités sont partis : départ annulé."));
	}
	const FString Net = FString(TEXT("net."));
	FString Key = Net + Notice.Key;
	TArray<FBSMenuOnlineArg> Args = Notice.Args;
	if (Notice.Key == FString(TEXT("notice.host_left")) && Args.Num() >= 3)
	{
		Key = Net + FString(TEXT("notice.host_left_summary")); // en partie : bilan et gains gardés
	}
	for (FBSMenuOnlineArg& A : Args)
	{
		if (A.Name == FString(TEXT("result")))
		{
			A.Value = Texts.Get(Net + FString(TEXT("result.")) + A.Value);
		}
	}
	// Motif inconnu de ce jeu (hôte plus récent) : une phrase vraie plutôt qu'une clé
	if (!Texts.Has(Key))
	{
		Key = Net + (Notice.Key.StartsWith(TEXT("refuse")) ? FString(TEXT("notice.refused")) : FString(TEXT("notice.connect_failed")));
	}
	return Fill(Texts.Get(Key), Args);
}

bool BSMenuOnline::IsFailure(const FBSMenuOnlineNotice& Notice)
{
	return Notice.Key.StartsWith(TEXT("refuse")) || Notice.Key.StartsWith(TEXT("fail")) || Notice.Key == FString(TEXT("status.host_failed"))
		|| (Notice.Key.StartsWith(TEXT("notice")) && !(Notice.Key == FString(TEXT("notice.match_over"))) && !(Notice.Key == FString(TEXT("notice.host_left"))));
}

FString BSMenuOnline::Shown(const FBSMenuOnlineAddress& Address, bool bRevealed)
{
	return Address.Reach == EBSMenuOnlineReach::Public && !bRevealed ? FString(TEXT("••• ••• ••• •••")) : Address.Text;
}

const FBSMenuOnlinePlayer* BSMenuOnline::PlayerAt(const FBSMenuOnlineView& View, int32 Slot)
{
	for (const FBSMenuOnlinePlayer& P : View.Players)
	{
		if (P.Slot == Slot)
		{
			return &P;
		}
	}
	return nullptr;
}

FBSMenuOnline::FBSMenuOnline(const FBSMenuCatalog& InCatalog, const FBSMenuOnlineView& InView)
	: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog)
{
	SetView(InView);
	StepT = 0.f;
	Sounds.Reset();
}

FBSMenuColor FBSMenuOnline::SlotColor(int32 Slot) const
{
	const TArray<FBSMenuColor>& All = Catalog.PlayerColors;
	return All.Num() > 0 && Slot > 0 ? All[(Slot - 1) % All.Num()] : BSMenuTint::Steel;
}

// --- État reçu -----------------------------------------------------------------------------------------------------

void FBSMenuOnline::SetView(const FBSMenuOnlineView& NewView)
{
	const FBSMenuOnlineView Old = View;
	const bool bWasLobby = InLobby();
	const bool bNews = NewView.Stage != Old.Stage || NewView.Notice.Serial != Old.Notice.Serial || !(NewView.Notice.Key == Old.Notice.Key);
	View = NewView;
	View.MaxPlayers = FMath::Clamp(View.MaxPlayers, 1, 8);
	while (SlotAge.Num() < View.MaxPlayers)
	{
		SlotAge.Add(100.f);
	}
	const FBSMenuOnlinePlayer* Me = BSMenuOnline::PlayerAt(View, View.MySlot);
	const FBSMenuOnlinePlayer* MeBefore = bWasLobby ? BSMenuOnline::PlayerAt(Old, Old.MySlot) : nullptr;
	if (!View.Address.IsEmpty() && !bTyping && !(View.Address == Old.Address))
	{
		Address = View.Address;
	}
	if (bNews)
	{
		Local = FBSMenuOnlineNotice();
		bRead = false;
	}
	if (View.Stage != Old.Stage)
	{
		bTyping = false;
		Copied = FString();
		if (Confirm.bOpen && !InLobby())
		{
			Confirm.bOpen = false; // la question « Quitter le salon ? » n'a plus d'objet
		}
	}

	if (bNews || (Me != nullptr && MeBefore != nullptr && Me->bReady != MeBefore->bReady))
	{
		WaitS = 0.f; // la réponse est là
		Pending = FString();
		Local = FBSMenuOnlineNotice();
	}
	if (Me == nullptr || MeBefore == nullptr || !InLobby())
	{
		AskedHeroes.Reset();
	}
	else if (!(Me->Hero == MeBefore->Hero))
	{
		// Réponse à une demande : elle et les précédentes sont réglées ; un héros jamais demandé vient de l'hôte, il l'emporte
		TArray<FString> Left;
		bool bFound = false;
		for (const FString& Asked : AskedHeroes)
		{
			if (bFound) { Left.Add(Asked); }
			bFound = bFound || Asked == Me->Hero;
		}
		AskedHeroes = Left;
	}

	if (InLobby() && !bWasLobby)
	{
		// L'hôte qui revient d'une partie retrouve son équipe ; un invité revalide toujours son héros
		bTeam = View.bHost ? View.Notice.Key == FString(TEXT("status.back_in_lobby")) : Me != nullptr && Me->bReady;
		StepT = Env.bReduceMotion ? 10.f : 0.f;
		Slide = bTeam ? 1.f : 0.f;
		TellHeroT = -1.f;
		bCombos = false;
		Sound(EBSMenuSound::Open);
	}
	else if (!InLobby() && bWasLobby)
	{
		bTeam = false;
		Slide = 0.f;
		StepT = Env.bReduceMotion ? 10.f : 0.f;
	}
	else if (InLobby() && !View.bHost && Me != nullptr && MeBefore != nullptr && Me->bReady != MeBefore->bReady)
	{
		GoTeam(Me->bReady);
	}
	if (View.Stage == EBSMenuOnlineStage::Loading && !bTeam)
	{
		GoTeam(true);
	}
	else if (View.Stage == EBSMenuOnlineStage::Lobby && Old.Stage == EBSMenuOnlineStage::Loading)
	{
		GoTeam(View.bHost || (Me != nullptr && Me->bReady)); // lancement annulé : chacun revient à son étape
	}

	// Mon héros vu par l'hôte, sauf pendant que je fais défiler la liste
	if (InLobby() && Me != nullptr && (MeBefore == nullptr || (TellHeroT < 0.f && AskedHeroes.Num() == 0 && !(Me->Hero == CurrentHero().Id))))
	{
		const int32 Index = Catalog.HeroIndex(Me->Hero);
		if (Index >= 0)
		{
			ShowHero(Index, false);
			if (!bTeam) { Page.SetFocus(FString(TEXT("hero:")) + Me->Hero); }
		}
	}
	if (bWasLobby && InLobby())
	{
		bool bCame = false;
		bool bLeft = false;
		bool bLocked = false;
		for (int32 Slot = 1; Slot <= View.MaxPlayers; ++Slot)
		{
			const FBSMenuOnlinePlayer* Now = BSMenuOnline::PlayerAt(View, Slot);
			const FBSMenuOnlinePlayer* Was = BSMenuOnline::PlayerAt(Old, Slot);
			if ((Now == nullptr) != (Was == nullptr) || (Now != nullptr && (Now->bReady != Was->bReady || !(Now->Hero == Was->Hero))))
			{
				SlotAge[Slot - 1] = 0.f;
			}
			bCame = bCame || (Now != nullptr && Was == nullptr);
			bLeft = bLeft || (Now == nullptr && Was != nullptr);
			bLocked = bLocked || (Now != nullptr && Was != nullptr && Slot != View.MySlot && Now->bReady && !Was->bReady);
		}
		if (bCame) { Sound(EBSMenuSound::Open); }
		else if (bLeft) { Sound(EBSMenuSound::Back); }
		else if (bLocked) { Sound(EBSMenuSound::HeroLock); }
	}
	Rebuild();
	if (InLobby() != bWasLobby)
	{
		Page.Focus = -1;
		Rebuild();
	}
}

// --- Éléments ------------------------------------------------------------------------------------------------------

TArray<const FBSMenuChoice*> FBSMenuOnline::Offered(const FString& Row) const
{
	const bool bMap = Row == FString(TEXT("map"));
	const bool bMode = Row == FString(TEXT("mode"));
	const TArray<FBSMenuChoice>& All = bMap ? Catalog.Maps : (bMode ? Catalog.Modes : Catalog.Difficulties);
	const TArray<FString> Allowed = bMap ? View.Maps : (bMode ? View.Modes : TArray<FString>());
	TArray<const FBSMenuChoice*> Out;
	for (const FBSMenuChoice& C : All)
	{
		if (!C.bLocked && (Allowed.Num() == 0 || Allowed.Contains(C.Id)))
		{
			Out.Add(&C);
		}
	}
	return Out;
}

const FBSMenuChoice* FBSMenuOnline::Chosen(const FString& Row) const
{
	const bool bMap = Row == FString(TEXT("map"));
	const bool bMode = Row == FString(TEXT("mode"));
	const TArray<FBSMenuChoice>& All = bMap ? Catalog.Maps : (bMode ? Catalog.Modes : Catalog.Difficulties);
	const FString& Id = bMap ? View.Map : (bMode ? View.Mode : View.Difficulty);
	for (const FBSMenuChoice& C : All)
	{
		if (C.Id == Id)
		{
			return &C;
		}
	}
	return nullptr;
}

void FBSMenuOnline::Rebuild()
{
	TArray<FBSMenuItem> Items;
	FString Default;
	if (!InLobby())
	{
		BuildDoor(Items);
		Default = View.Stage == EBSMenuOnlineStage::Joining ? TEXT("leave") : (Address.IsEmpty() ? TEXT("host") : TEXT("join"));
	}
	else if (!bTeam)
	{
		BuildHero(Items);
		Default = FString(TEXT("hero:")) + CurrentHero().Id;
	}
	else
	{
		BuildTeam(Items);
		Default = View.Stage == EBSMenuOnlineStage::Loading ? TEXT("leave") : (View.bHost ? TEXT("start") : TEXT("unready"));
	}
	Page.Set(Items, Default);
}

void FBSMenuOnline::BuildDoor(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuOnlineDetail;
	if (View.Stage == EBSMenuOnlineStage::Joining)
	{
		Out.Add(Make(TEXT("leave"), IsWaiting(TEXT("leave")) ? FString(TEXT("Départ…")) : T(TEXT("confirm.cancel")), EBSMenuItemKind::Button, {DoorX, 588.f, DoorW, 62.f}));
		return;
	}
	if (bKeypad && bTyping)
	{
		// Pavé pour la manette, à la place des autres entrées : on ne peut pas s'y perdre
		static const TCHAR* const Keys[] = {TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"), TEXT("."), TEXT("0"), TEXT(":")};
		constexpr float KeyW = 104.f;
		constexpr float KeyH = 62.f;
		for (int32 I = 0; I < 12; ++I)
		{
			FBSMenuItem Key = Make(TEXT(""), FString(Keys[I]), EBSMenuItemKind::Segment,
				{DoorX + (KeyW + 10.f) * static_cast<float>(I % 3), 588.f + (KeyH + 10.f) * static_cast<float>(I / 3), KeyW, KeyH});
			Key.Id = FString(TEXT("key:")) + FString(Keys[I]);
			Out.Add(Key);
		}
		const float X = DoorX + 3.f * (KeyW + 10.f) + 14.f;
		const float W = DoorX + DoorW - X;
		Out.Add(Make(TEXT("paste"), FString(TEXT("Coller")), EBSMenuItemKind::Button, {X, 588.f, W, KeyH}));
		Out.Add(Make(TEXT("clear"), FString(TEXT("Tout effacer")), EBSMenuItemKind::Button, {X, 588.f + KeyH + 10.f, W, KeyH}));
		FBSMenuItem Erase = Make(TEXT("erase"), FString(TEXT("Effacer")), EBSMenuItemKind::Button, {X, 588.f + 2.f * (KeyH + 10.f), W, KeyH});
		Out.Add(Erase);
		Out.Add(Make(TEXT("join"), T(TEXT("net.connect")), EBSMenuItemKind::Primary, {X, 588.f + 3.f * (KeyH + 10.f), W, KeyH}));
		return;
	}
	FBSMenuItem Host = Make(TEXT("host"), FString(TEXT("Ouvrir un salon")), EBSMenuItemKind::Entry, {DoorX - 24.f, 330.f, DoorW + 24.f, 84.f});
	Host.Note = IsWaiting(TEXT("host")) ? TEXT("Ouverture du salon…") : TEXT("Tu choisis le mode, la difficulté et la carte. Tes amis te rejoignent.");
	Out.Add(Host);
	FBSMenuItem Field = Make(TEXT("address"), FString(), EBSMenuItemKind::Field, {DoorX, 516.f, DoorW, 56.f});
	Field.Value = Address;
	Field.Note = T(TEXT("net.address_hint"));
	Field.bOn = bTyping;
	Out.Add(Field);
	// Sans adresse, le cuivre n'attire pas vers un échec
	Out.Add(Make(TEXT("join"), IsWaiting(TEXT("join")) ? FString(TEXT("Connexion…")) : T(TEXT("net.connect")), Address.IsEmpty() ? EBSMenuItemKind::Button : EBSMenuItemKind::Primary, {DoorX, 588.f, DoorW, 62.f}));
}

void FBSMenuOnline::BuildHero(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuOnlineDetail;
	BSMenuHeroStage::BuildTiles(Out, Catalog, CurrentHero().Id, Width);
	const FBSMenuRect S = BSMenuHeroStage::SheetRect(Width);
	FBSMenuItem Choose = Make(TEXT("choose"), FString(View.bHost ? TEXT("Choisir") : TEXT("Choisir et se dire prêt")), EBSMenuItemKind::Primary, {S.X + 32.f, 948.f, S.W - 64.f, 68.f});
	if (IsWaiting(TEXT("ready"))) { Choose.Label = TEXT("L'hôte est prévenu…"); }
	if (CurrentHero().bLocked)
	{
		Choose.Label = CurrentHero().LockText;
		Choose.bEnabled = false;
	}
	Out.Add(Choose);
	Out.Add(Make(TEXT("leave"), IsWaiting(TEXT("leave")) ? FString(TEXT("Départ…")) : T(TEXT("net.cancel")), EBSMenuItemKind::Button, {72.f, 992.f, 240.f, 52.f}));
}

void FBSMenuOnline::BuildTeam(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuOnlineDetail;
	const float W = BSMenuHeroStage::SetupWidth(Width);
	const float X = Width - 72.f - W;
	const bool bLoading = View.Stage == EBSMenuOnlineStage::Loading;
	if (bLoading)
	{
		Out.Add(Make(TEXT("leave"), IsWaiting(TEXT("leave")) ? FString(TEXT("Départ…")) : T(TEXT("net.cancel")), EBSMenuItemKind::Button, {X, 948.f, W, 62.f}));
		return;
	}
	if (!View.bHost)
	{
		Out.Add(Make(TEXT("unready"), FString(IsWaiting(TEXT("unready")) ? TEXT("L'hôte est prévenu…") : TEXT("Changer de héros")), EBSMenuItemKind::Button, {X, 948.f, W, 62.f}));
		return;
	}
	const TArray<FString> Rows = {FString(TEXT("mode")), FString(TEXT("difficulty")), FString(TEXT("map"))};
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		FBSMenuItem Row = Make(*Rows[I], T(FString(TEXT("menu.")) + Rows[I]), EBSMenuItemKind::Option, {X, 566.f + 50.f * static_cast<float>(I), W, 48.f});
		const FBSMenuChoice* Now = Chosen(Rows[I]);
		Row.Value = Now != nullptr ? Now->Label : FString();
		Out.Add(Row);
	}
	const TArray<int32> Shared = SharedAddresses();
	const float Cell = (W - 14.f * 2.f) / 3.f;
	for (int32 Place = 0; Place < Shared.Num(); ++Place)
	{
		const int32 I = Shared[Place];
		FBSMenuItem A = Make(TEXT(""), View.Addresses[I].Text, EBSMenuItemKind::Custom, {X + (Cell + 14.f) * static_cast<float>(Place), 806.f, Cell, 72.f});
		A.Id = FString(TEXT("address:")) + FString::FromInt(I);
		A.bEnabled = View.Addresses[I].Reach != EBSMenuOnlineReach::Public || !IsPublicDead();
		Out.Add(A);
	}
	FBSMenuItem Start = Make(TEXT("start"), FString(), EBSMenuItemKind::Primary, {X, 948.f, W, 68.f});
	int32 Ready = 0;
	for (const FBSMenuOnlinePlayer& P : View.Players)
	{
		Ready += P.bReady || P.Slot == 1 ? 1 : 0;
	}
	Start.bEnabled = View.bCanStart;
	const FString Count = FString::FromInt(View.Players.Num());
	Start.Label = View.bCanStart ? BSMenuOnline::Fill(T(TEXT("net.start")), {{FString(TEXT("count")), Count}})
								 : BSMenuOnline::Fill(T(TEXT("net.lobby.wait_ready")), {{FString(TEXT("ready")), FString::FromInt(Ready)}, {FString(TEXT("count")), Count}});
	if (IsWaiting(TEXT("start"))) { Start.Label = TEXT("Lancement…"); }
	Start.Note = Start.Label; // bouton en attente : il garde le focus et dit pourquoi
	Out.Add(Start);
}

// --- Commandes -----------------------------------------------------------------------------------------------------

TArray<int32> FBSMenuOnline::SharedAddresses() const
{
	TArray<int32> Out;
	for (const EBSMenuOnlineReach Reach : {EBSMenuOnlineReach::Local, EBSMenuOnlineReach::Tunnel, EBSMenuOnlineReach::Public})
	{
		for (int32 I = 0; I < View.Addresses.Num(); ++I)
		{
			if (View.Addresses[I].Reach == Reach)
			{
				Out.Add(I);
				break;
			}
		}
	}
	for (int32 I = 0; I < View.Addresses.Num() && Out.Num() < 3; ++I)
	{
		if (!Out.Contains(I)) { Out.Add(I); }
	}
	return Out;
}

void FBSMenuOnline::AskAndWait(const FString& Id, const FString& Arg, const TCHAR* Name)
{
	if (Pending == FString(TEXT("host")) || Pending == FString(TEXT("join")))
	{
		Ask(TEXT("leave")); // demande précédente restée muette : sa réponse tardive ne doit pas ouvrir un autre salon
	}
	bTyping = false;
	Pending = Name != nullptr ? FString(Name) : Id;
	WaitS = BSMenuOnlineDetail::AnswerS;
	Local = FBSMenuOnlineNotice();
	bRead = true;
	Rebuild();
	Ask(Id, Arg);
}

void FBSMenuOnline::GoTeam(bool bNext)
{
	if (bTeam == bNext)
	{
		return;
	}
	bTeam = bNext;
	TellHeroT = -1.f;
	bCombos = false;
	StepT = Env.bReduceMotion ? 10.f : 0.f;
	Page.Items.Reset();
	Page.Focus = -1;
	Rebuild();
}

void FBSMenuOnline::ShowHero(int32 Index, bool bTell)
{
	if (Index == HeroIndex || !Catalog.Heroes.IsValidIndex(Index))
	{
		return;
	}
	LastHeroIndex = HeroIndex;
	HeroIndex = Index;
	HeroT = Env.bReduceMotion ? 1.f : 0.f;
	if (bTell)
	{
		TellHeroT = 0.f;
		Sound(EBSMenuSound::HeroFocus);
	}
	Rebuild();
}

void FBSMenuOnline::TellHero()
{
	TellHeroT = -1.f;
	const FBSMenuOnlinePlayer* Me = BSMenuOnline::PlayerAt(View, View.MySlot);
	const FString Known = AskedHeroes.Num() > 0 ? AskedHeroes.Last() : (Me != nullptr ? Me->Hero : FString());
	if (!CurrentHero().bLocked && !(Known == CurrentHero().Id))
	{
		AskedHeroes.Add(CurrentHero().Id);
		AskedHeroS = 0.f;
		Ask(TEXT("hero"), CurrentHero().Id);
	}
}

void FBSMenuOnline::OnTick(float Dt)
{
	StepT = Env.bReduceMotion ? 10.f : StepT + Dt;
	CopiedT += Dt;
	if (WaitS > 0.f)
	{
		WaitS -= Dt;
		if (WaitS <= 0.f)
		{
			Local = FBSMenuOnlineNotice();
			Local.Key = TEXT("fail.silent");
			Sound(EBSMenuSound::Refuse);
			Rebuild();
		}
	}
	AskedHeroS += Dt;
	if (AskedHeroes.Num() > 0 && AskedHeroS > BSMenuOnlineDetail::AnswerS)
	{
		// Demande perdue ou refusée : l'écran revient à ce que l'équipe voit
		AskedHeroes.Reset();
		const FBSMenuOnlinePlayer* Me = BSMenuOnline::PlayerAt(View, View.MySlot);
		if (Me != nullptr && TellHeroT < 0.f && Catalog.HeroIndex(Me->Hero) >= 0)
		{
			ShowHero(Catalog.HeroIndex(Me->Hero), false);
			if (!bTeam) { Page.SetFocus(FString(TEXT("hero:")) + Me->Hero); }
		}
	}
	HeroT = FMath::Min(HeroT + Dt / BSMenuOnlineDetail::CrossS, 1.f);
	const float Goal = bTeam ? 1.f : 0.f;
	const float Step = Env.bReduceMotion ? 1.f : Dt / BSMenuOnlineDetail::SlideS;
	Slide = Slide < Goal ? FMath::Min(Slide + Step, Goal) : FMath::Max(Slide - Step, Goal);
	for (float& Age : SlotAge)
	{
		Age += Dt;
	}
	if (TellHeroT >= 0.f)
	{
		TellHeroT += Dt;
		if (TellHeroT >= BSMenuOnlineDetail::TellAfterS && View.Stage == EBSMenuOnlineStage::Lobby)
		{
			TellHero();
		}
	}
}

void FBSMenuOnline::OnFocus(const FBSMenuItem& Item)
{
	if (Item.Id.StartsWith(TEXT("hero:")))
	{
		ShowHero(Catalog.HeroIndex(BSMenuOnlineDetail::Tail(Item.Id, 5)), true);
		return;
	}
	if (bTyping && !bKeypad && !(Item.Id == FString(TEXT("address"))))
	{
		Type(false);
	}
	Sound(EBSMenuSound::Focus);
}

void FBSMenuOnline::Type(bool bOn)
{
	bTyping = bOn;
	bKeypad = bOn && Env.bPad;
	if (!bOn)
	{
		Rebuild();
		return;
	}
	Local = FBSMenuOnlineNotice();
	bRead = true;
	Rebuild();
	if (bKeypad) { Page.SetFocus(TEXT("key:1")); }
}

void FBSMenuOnline::Typed(const FString& Text)
{
	if (!bTyping)
	{
		return;
	}
	// Une adresse n'a ni espace ni retour à la ligne : un texte collé en traîne souvent
	const FString Clean = Text.Replace(TEXT(" "), TEXT("")).Replace(TEXT("\n"), TEXT("")).Replace(TEXT("\r"), TEXT("")).Replace(TEXT("\t"), TEXT(""));
	if (bKeypad && !Env.bPad) { Type(true); } // passé au clavier : le pavé se referme
	Address = (Address + Clean).Mid(0, BSMenuOnlineDetail::MaxAddress);
	Rebuild();
}

void FBSMenuOnline::Pasted(const FString& Text)
{
	if (WantsPaste() && !Text.IsEmpty())
	{
		if (!bTyping) { Type(true); }
		Address = FString();
		Typed(Text);
	}
}

bool FBSMenuOnline::OnInput(EBSMenuInput In)
{
	if (WaitS > 0.f)
	{
		if (In == EBSMenuInput::Back) { OnBack(); }
		return true;
	}
	if (bTyping)
	{
		if (bKeypad && !Env.bPad)
		{
			Type(true);
			Page.SetFocus(TEXT("address"));
		}
		if (In == EBSMenuInput::Erase || (bKeypad && In == EBSMenuInput::Details))
		{
			Address = Address.Mid(0, FMath::Max(Address.Len() - 1, 0));
			Rebuild();
			return true;
		}
		if (In == EBSMenuInput::Back)
		{
			Type(false);
			Page.SetFocus(TEXT("address"));
			Sound(EBSMenuSound::Back);
			return true;
		}
		if (bKeypad)
		{
			return false;
		}
		if (In == EBSMenuInput::Accept)
		{
			Join();
			return true;
		}
		if (In == EBSMenuInput::Up || In == EBSMenuInput::Down)
		{
			Type(false);
			return false;
		}
		return true;
	}
	if (InLobby() && !bTeam && In == EBSMenuInput::Details)
	{
		bCombos = !bCombos;
		Sound(EBSMenuSound::Mode);
		return true;
	}
	return false;
}

void FBSMenuOnline::Join()
{
	bTyping = false;
	if (Address.IsEmpty())
	{
		Local.Key = TEXT("fail.empty");
		Sound(EBSMenuSound::Refuse);
		Rebuild();
		Page.SetFocus(TEXT("address"));
		return;
	}
	Local = FBSMenuOnlineNotice();
	Sound(EBSMenuSound::Accept);
	AskAndWait(TEXT("join"), Address);
}

void FBSMenuOnline::OnAdjust(const FBSMenuItem& Item, int32 Step)
{
	const TArray<const FBSMenuChoice*> List = Offered(Item.Id);
	const FBSMenuChoice* Now = Chosen(Item.Id);
	int32 At = 0;
	for (int32 I = 0; I < List.Num(); ++I)
	{
		At = List[I] == Now ? I : At;
	}
	if (List.Num() < 2)
	{
		Sound(EBSMenuSound::Refuse);
		return;
	}
	Sound(EBSMenuSound::Mode);
	Ask(Item.Id, List[(At + Step + List.Num()) % List.Num()]->Id);
}

void FBSMenuOnline::OnAccept(const FBSMenuItem& Item)
{
	using namespace BSMenuOnlineDetail;
	const FString& Id = Item.Id;
	if (Id.StartsWith(TEXT("key:")))
	{
		Sound(EBSMenuSound::Focus);
		Typed(Tail(Id, 4));
	}
	else if (Id == FString(TEXT("erase")))
	{
		OnInput(EBSMenuInput::Erase);
	}
	else if (Id == FString(TEXT("clear")))
	{
		Sound(EBSMenuSound::Back);
		Address = FString();
		Rebuild();
	}
	else if (Id == FString(TEXT("paste")))
	{
		Sound(EBSMenuSound::Accept);
		Emit(TEXT("paste"));
	}
	else if (Id == FString(TEXT("host")))
	{
		Sound(EBSMenuSound::Accept);
		AskAndWait(TEXT("host"));
	}
	else if (Id == FString(TEXT("address")))
	{
		Sound(EBSMenuSound::Accept);
		Type(true);
	}
	else if (Id == FString(TEXT("join")))
	{
		Join();
	}
	else if (Id == FString(TEXT("leave")))
	{
		AskLeave();
	}
	else if (Id.StartsWith(TEXT("hero:")) || Id == FString(TEXT("choose")))
	{
		if (Id.StartsWith(TEXT("hero:")) && Catalog.HeroIndex(Tail(Id, 5)) != HeroIndex)
		{
			// Un clic sur un autre héros le montre ; un second clic le choisit
			ShowHero(Catalog.HeroIndex(Tail(Id, 5)), true);
			return;
		}
		if (CurrentHero().bLocked)
		{
			Sound(EBSMenuSound::Refuse);
			return;
		}
		if (StepT < StepGuardS && !Env.bReduceMotion)
		{
			return;
		}
		Sound(EBSMenuSound::HeroLock);
		TellHero();
		if (View.bHost) { GoTeam(true); }
		else
		{
			AskAndWait(TEXT("ready"), TEXT("1")); // l'étape suivante s'ouvre quand l'hôte l'a enregistré
		}
	}
	else if (Id == FString(TEXT("unready")))
	{
		if (StepT >= StepGuardS)
		{
			Sound(EBSMenuSound::Back);
			AskAndWait(TEXT("ready"), TEXT("0"), TEXT("unready"));
		}
	}
	else if (Id.StartsWith(TEXT("address:")))
	{
		for (int32 I = 0; I < View.Addresses.Num(); ++I)
		{
			if (Tail(Id, 8) == FString::FromInt(I))
			{
				Copied = View.Addresses[I].Text;
				CopiedT = 0.f;
				Sound(EBSMenuSound::Accept);
				Emit(TEXT("copy"), View.Addresses[I].Text);
			}
		}
	}
	else if (Id == FString(TEXT("start")))
	{
		if (StepT >= StepGuardS)
		{
			Sound(EBSMenuSound::HeroLock);
			AskAndWait(TEXT("start"));
		}
	}
	else
	{
		OnAdjust(Item, 1);
	}
}

void FBSMenuOnline::OnBack()
{
	if (Pending == FString(TEXT("host")) || Pending == FString(TEXT("join")))
	{
		// Une réponse en retard ne doit pas ouvrir un salon que le joueur ne voit plus
		const bool bStay = WaitS > 0.f;
		Pending = FString();
		WaitS = 0.f;
		Ask(TEXT("leave"));
		if (bStay || View.Stage != EBSMenuOnlineStage::Offline)
		{
			Sound(EBSMenuSound::Back);
			Rebuild();
			return;
		}
	}
	if (IsWaiting(TEXT("ready")))
	{
		Pending = FString();
		WaitS = 0.f;
		Sound(EBSMenuSound::Back);
		Rebuild();
		Ask(TEXT("ready"), TEXT("0"));
		return;
	}
	if (IsWaiting(TEXT("start")) || IsWaiting(TEXT("leave")) || IsWaiting(TEXT("unready")))
	{
		return; // la demande est partie : la réponse arrive
	}
	if (InLobby() && bTeam && View.Stage != EBSMenuOnlineStage::Loading)
	{
		Sound(EBSMenuSound::Back);
		if (View.bHost) { GoTeam(false); }
		else { AskAndWait(TEXT("ready"), TEXT("0"), TEXT("unready")); }
		return;
	}
	if (View.Stage == EBSMenuOnlineStage::Offline)
	{
		Sound(EBSMenuSound::Back);
		Emit(TEXT("close"));
		return;
	}
	AskLeave();
}

void FBSMenuOnline::AskLeave()
{
	if (InLobby() && !IsAlone())
	{
		FBSMenuScreen::Ask(FString(TEXT("Quitter le salon ?")),
			FString(View.bHost ? TEXT("Tu es l'hôte : le salon se ferme et tes amis sont renvoyés à l'accueil.") : View.Stage == EBSMenuOnlineStage::Loading ? TEXT("La partie se lance sans toi. Tu ne pourras pas la rejoindre en cours.") : TEXT("Ta place redevient libre. Tu pourras revenir par la même adresse.")),
			T(TEXT("net.cancel")), T(TEXT("confirm.cancel")), {FString(BSMenuOnline::Prefix()) + FString(TEXT("leave")), FString()});
		return;
	}
	Sound(EBSMenuSound::Back);
	AskAndWait(TEXT("leave"));
}

void FBSMenuOnline::OnConfirmed(const FBSMenuEvent&)
{
	AskAndWait(TEXT("leave")); // seule question posée ici
}

FString FBSMenuOnline::Setup() const
{
	FString Out;
	for (const TCHAR* Row : {TEXT("mode"), TEXT("difficulty"), TEXT("map")})
	{
		if (const FBSMenuChoice* Now = Chosen(FString(Row)))
		{
			Out = Out + (Out.IsEmpty() ? FString() : FString(TEXT("  ·  "))) + Now->Label;
		}
	}
	return Out;
}

// --- Dessin --------------------------------------------------------------------------------------------------------

void FBSMenuOnline::OnPaint(IBSMenuCanvas& C) const
{
	if (!InLobby())
	{
		PaintDoor(C);
	}
	else
	{
		FBSMenuHeroStage Stage;
		Stage.Hero = &CurrentHero();
		Stage.Last = LastHeroIndex >= 0 ? &Catalog.Heroes[LastHeroIndex] : nullptr;
		Stage.HeroT = HeroT;
		Stage.Slide = Slide;
		BSMenuHeroStage::PaintArt(C, Stage);
		if (bTeam) { PaintTeam(C); }
		else { PaintHero(C); }
		// Avis reçu au salon ; le retour de partie a déjà sa phrase en haut
		if (!(ShownNotice().Key == FString(TEXT("status.back_in_lobby")))) { PaintNotice(C, 72.f, bTeam ? 740.f : 870.f, BSMenuHeroStage::IsNarrow(Width) ? 340.f : 420.f); }
	}
	PaintHints(C);
}

void FBSMenuOnline::PaintNotice(IBSMenuCanvas& C, float X, float Y, float W) const
{
	using namespace BSMenuTint;
	const FString Text = BSMenuOnline::NoticeText(Texts, ShownNotice());
	if (Text.IsEmpty())
	{
		return;
	}
	const FBSMenuTextStyle Style = BSMenuDraw::Body(20.f, Ink);
	const float H = 28.f + 27.f * static_cast<float>(C.Wrap(Text, Style, W - 52.f).Num());
	BSMenuDraw::Panel(C, {X, Y, W, H}, (BSMenuOnline::IsFailure(ShownNotice()) ? Red : Steel).WithA(0.9f), 0.82f);
	C.Paragraph(X + 28.f, Y + 34.f, W - 52.f, Text, Style, 27.f);
}

/** Va-et-vient lent : l'attente vit, sans promettre une avancée. */
void FBSMenuOnline::PaintSweep(IBSMenuCanvas& C, float X, float Y, float W) const
{
	using namespace BSMenuTint;
	const float Share = Env.bReduceMotion ? 0.5f : 0.5f - 0.5f * FMath::Cos(Time * 2.2f);
	C.Box({X, Y, W, 2.f}, Steel.WithA(0.16f));
	C.Gradient({X + (W - 180.f) * Share, Y, 180.f, 2.f}, true, {{0.f, SteelLight.WithA(0.f)}, {0.5f, SteelLight}, {1.f, SteelLight.WithA(0.f)}});
}

void FBSMenuOnline::PaintDoor(IBSMenuCanvas& C) const
{
	using namespace BSMenuOnlineDetail;
	const float W = C.Width();
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround);
	C.ImageCover(TEXT("astral/bg_hub.jpg"), {0.f, 0.f, W, IBSMenuCanvas::Height}, {0.5f, 0.5f}, FBSMenuColor{1.f, 1.f, 1.f, 0.9f});
	C.Gradient({0.f, 0.f, FMath::Min(W, 1240.f), IBSMenuCanvas::Height}, true, {{0.f, InkGround.WithA(0.94f)}, {0.62f, InkGround.WithA(0.82f)}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({0.f, 860.f, W, 220.f}, false, {{0.f, InkGround.WithA(0.f)}, {1.f, InkGround.WithA(0.8f)}});
	const float A = BSMenuDraw::Ease(StepT, 0.02f, 0.3f);
	const FBSMenuLayer Layer(C, A, -24.f * (1.f - A));
	C.Text(DoorX, 196.f, FString(TEXT("Coop en ligne")), BSMenuDraw::Title(76.f));
	C.Paragraph(DoorX, 244.f, DoorW, TEXT("Jusqu'à quatre joueurs contre les mêmes vagues. L'un ouvre le salon, les autres le rejoignent par son adresse."), BSMenuDraw::Body(21.f, Soft), 30.f, 3);
	BSMenuDraw::Section(C, DoorX, 484.f, DoorW, FString(TEXT("Rejoindre un ami")));
	if (Page.Find(TEXT("address")) == nullptr)
	{
		// Connexion en cours, ou pavé : l'adresse reste lisible, sans être un choix
		FBSMenuItem Field;
		Field.Kind = EBSMenuItemKind::Field;
		Field.Rect = {DoorX, 516.f, DoorW, 56.f};
		Field.Value = Address;
		Field.Note = T(TEXT("net.address_hint"));
		Field.bOn = bTyping;
		BSMenuDraw::Item(C, Field, false, Time);
	}
	if (View.Stage == EBSMenuOnlineStage::Joining)
	{
		C.TextFit(DoorX, 700.f, DoorW, BSMenuOnline::Fill(T(TEXT("net.status.connecting")), {{FString(TEXT("address")), Address}}), BSMenuDraw::Body(21.f, Ink));
		PaintSweep(C, DoorX, 722.f, DoorW);
		if (!Local.Key.IsEmpty()) { PaintNotice(C, DoorX, 748.f, DoorW); } // annulation sans réponse
	}
	else if (!(bKeypad && bTyping))
	{
		PaintNotice(C, DoorX, 684.f, DoorW);
	}
	if (const FBSMenuItem* Host = Page.Find(TEXT("host")))
	{
		// Cadre au repos : sans lui, l'entrée se lirait comme un titre
		C.Box(Host->Rect, InkGround.WithA(0.4f * (1.f - Host->Glow)));
		C.Frame(Host->Rect, 1.f, Steel.WithA(0.2f * (1.f - Host->Glow)));
	}
	DrawItems(C);
}

void FBSMenuOnline::PaintHero(IBSMenuCanvas& C) const
{
	using namespace BSMenuOnlineDetail;
	const float A = BSMenuDraw::Ease(StepT, 0.05f, 0.3f);
	{
		const FBSMenuLayer Layer(C, A, -24.f * (1.f - A));
		C.Text(72.f, 118.f, FString(TEXT("Choix du héros")), BSMenuDraw::Title(52.f));
		const FString Count = FString::FromInt(View.Players.Num()) + FString(TEXT(" sur ")) + FString::FromInt(View.MaxPlayers);
		C.Text(72.f, 158.f, FString(View.bHost ? TEXT("Ton salon") : TEXT("Salon rejoint")) + FString(TEXT("  ·  joueurs : ")) + Count, BSMenuDraw::Body(20.f, Soft));
		if (!View.bHost)
		{
			C.TextFit(72.f, 192.f, 460.f, Setup(), BSMenuDraw::Body(19.f, SteelLight));
		}
		else if (IsAlone())
		{
			C.Text(72.f, 192.f, FString(TEXT("L'adresse à donner à tes amis est à l'étape suivante.")), BSMenuDraw::Body(19.f, Dim));
		}
		if (View.Notice.Key == FString(TEXT("status.back_in_lobby")))
		{
			C.Paragraph(72.f, 220.f, 420.f, FString(View.bHost ? TEXT("Partie finie. Change de héros si tu veux, puis relance.") : TEXT("Partie finie. Change de héros si tu veux, puis redis-toi prêt.")), BSMenuDraw::Body(19.f, Dim), 26.f, 3);
		}
		for (const FBSMenuItem& It : Page.Items)
		{
			if (It.Kind != EBSMenuItemKind::Custom)
			{
				continue;
			}
			const FString Id = Tail(It.Id, 5);
			BSMenuHeroStage::PaintTile(C, It, Catalog.Heroes[Catalog.HeroIndex(Id)]);
			// Qui l'a déjà pris : une pastille par joueur, à sa couleur (le même héros peut servir à plusieurs)
			float X = It.Rect.Right() - 10.f;
			const float Top = BSMenuHeroStage::IsNarrow(Width) ? It.Rect.Y + 10.f : It.Rect.Bottom() - 36.f; // jamais sur le nom
			for (int32 Slot = View.MaxPlayers; Slot >= 1; --Slot)
			{
				const FBSMenuOnlinePlayer* P = Slot == View.MySlot ? nullptr : BSMenuOnline::PlayerAt(View, Slot);
				if (P != nullptr && P->Hero == Id)
				{
					const float Seen = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(SlotAge[Slot - 1], 0.f, 0.25f);
					const float Pill = P->bReady ? 56.f : 34.f;
					X -= Pill + 4.f;
					C.Box({X, Top, Pill, 26.f}, InkGround.WithA(0.9f * Seen));
					C.Frame({X, Top, Pill, 26.f}, 1.f, SlotColor(Slot).WithA((P->bReady ? 1.f : 0.45f) * Seen));
					if (P->bReady)
					{
						// Coche : son choix est fait
						C.Stroke({FBSMenuPoint{X + 36.f, Top + 13.5f}, FBSMenuPoint{X + 40.5f, Top + 18.f}, FBSMenuPoint{X + 48.5f, Top + 8.5f}}, 2.5f, SlotColor(Slot).WithA(Seen));
					}
					C.Text(X + 17.f, Top + 19.5f, SlotTag(Slot), BSMenuDraw::Number(18.f, SlotColor(Slot).WithA(Seen)).Aligned(EBSMenuAlign::Center));
				}
			}
		}
	}
	const float S = BSMenuDraw::Ease(StepT, 0.12f, 0.32f);
	const FBSMenuLayer Layer(C, S, 36.f * (1.f - S));
	BSMenuHeroStage::PaintSheet(C, BSMenuHeroStage::SheetRect(Width), CurrentHero(), Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(HeroT, 0.f, 1.f), bCombos, Texts);
	DrawItems(C);
}

void FBSMenuOnline::PaintSlot(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Slot) const
{
	using namespace BSMenuOnlineDetail;
	const FBSMenuOnlinePlayer* P = BSMenuOnline::PlayerAt(View, Slot);
	const FBSMenuColor Mine = SlotColor(Slot);
	const float Mid = R.Y + R.H * 0.5f;
	if (P == nullptr)
	{
		C.Box(R, InkGround.WithA(0.4f));
		C.Frame(R, 1.f, Steel.WithA(0.12f));
		C.Text(R.X + 24.f, Mid + 7.f, SlotTag(Slot), BSMenuDraw::Number(20.f, Dim.WithA(0.7f)));
		C.Text(R.X + R.H + 24.f, Mid + 7.f, FString(TEXT("Place libre")), BSMenuDraw::Body(20.f, Dim));
		return;
	}
	const bool bLocked = P->bReady || Slot == 1 || View.Stage == EBSMenuOnlineStage::Loading; // lancé : plus personne ne choisit
	const FBSMenuHero* H = Catalog.Hero(P->Hero);
	C.Box(R, InkGround.WithA(0.72f));
	C.Gradient(R, true, {{0.f, Mine.WithA(bLocked ? 0.2f : 0.08f)}, {0.7f, Mine.WithA(0.f)}, {1.f, Mine.WithA(0.f)}});
	C.Frame(R, 1.f, Mine.WithA(bLocked ? 0.45f : 0.2f));
	C.Box({R.X, R.Y, 4.f, R.H}, Mine.WithA(bLocked ? 1.f : 0.5f));
	if (H != nullptr)
	{
		const float Lit = bLocked ? 1.f : 0.6f;
		C.Image(H->Art, {R.X + 4.f, R.Y + 1.f, R.H - 2.f, R.H - 2.f}, H->FaceUv, FBSMenuColor{Lit, Lit, Lit, 1.f});
	}
	const float X = R.X + R.H + 24.f;
	const FBSMenuTextStyle Tag = BSMenuDraw::Number(22.f, Mine);
	C.Text(X, Mid + 8.f, SlotTag(Slot), Tag);
	const float NameX = X + 44.f;
	const bool bMe = Slot == View.MySlot;
	FString State = Slot == 1 ? T(TEXT("lobby.state.host")) : (bLocked ? FString(TEXT("PRÊT")) : T(TEXT("lobby.state.choosing")));
	const FBSMenuTextStyle StateStyle = BSMenuDraw::Label(18.f, bLocked ? SteelLight : Dim);
	const float StateW = C.TextWidth(State, StateStyle);
	const FBSMenuTextStyle Name = BSMenuDraw::Title(33.f, Ink.WithA(bLocked ? 1.f : 0.78f));
	const FString Hero = H != nullptr ? H->Name : FString(TEXT("Héros inconnu"));
	const float Room = R.Right() - 24.f - StateW - 24.f - NameX - 64.f;
	C.TextFit(NameX, Mid + 10.f, Room, Hero, Name, 24.f);
	if (bMe || P->bBot)
	{
		C.Text(NameX + FMath::Min(C.TextWidth(Hero, Name), Room) + 14.f, Mid + 9.f, bMe ? T(TEXT("lobby.you")) : FString(TEXT("bot")), BSMenuDraw::Body(19.f, Dim));
	}
	C.Text(R.Right() - 24.f - StateW, Mid + 7.f, State, StateStyle);
	// Arrivée, héros changé, choix verrouillé : la ligne s'éclaire une fois
	const float Age = SlotAge[Slot - 1];
	if (Age < 0.5f && !Env.bPhotosensitive)
	{
		C.Box(R, Mine.WithA(0.22f * (1.f - Age / 0.5f)));
	}
}

void FBSMenuOnline::PaintShare(IBSMenuCanvas& C, float X, float W) const
{
	using namespace BSMenuOnlineDetail;
	BSMenuDraw::Section(C, X, 790.f, W, FString(TEXT("À donner à tes amis")));
	for (const FBSMenuItem& It : Page.Items)
	{
		if (!It.Id.StartsWith(TEXT("address:")))
		{
			continue;
		}
		int32 At = 0;
		while (!(FString::FromInt(At) == Tail(It.Id, 8)))
		{
			++At;
		}
		const FBSMenuOnlineAddress& Item = View.Addresses[At];
		const FBSMenuRect& R = It.Rect;
		const bool bJust = Copied == Item.Text && CopiedT < CopiedS;
		C.Box(R, InkGround.WithA(0.72f));
		C.Box(R, Steel.WithA(0.03f + 0.13f * It.Glow + 0.12f * It.Press));
		C.Frame(R, 1.f, (It.Glow > 0.5f ? SteelLight : Steel).WithA(0.24f + 0.55f * It.Glow));
		C.TextFit(R.X + 16.f, R.Y + 31.f, R.W - 32.f, BSMenuOnline::Shown(Item, bJust), BSMenuDraw::Number(21.f, It.bEnabled ? Ink : Dim.WithA(0.6f)), 18.f);
		const TCHAR* Where = Item.Reach == EBSMenuOnlineReach::Local ? TEXT("Même réseau")
			: (Item.Reach == EBSMenuOnlineReach::Tunnel ? TEXT("Réseau privé") : (It.bEnabled ? TEXT("Internet") : TEXT("Internet : injoignable")));
		const FString Under = bJust ? FString(TEXT("Copiée")) : (It.bEnabled && It.Glow > 0.5f ? FString(TEXT("Copier l'adresse")) : FString(Where));
		C.TextFit(R.X + 16.f, R.Y + 57.f, R.W - 32.f, Under, BSMenuDraw::Body(18.f, bJust ? SteelLight : Soft));
	}
	if (View.Addresses.Num() == 0)
	{
		C.Paragraph(X, 830.f, W, T(TEXT("net.lobby.share_none")), BSMenuDraw::Body(19.f, Soft), 26.f, 2);
		return;
	}
	if (!View.Nat.IsEmpty() && Texts.Has(FString(TEXT("net.nat.")) + View.Nat))
	{
		C.Paragraph(X, 904.f, W, T(FString(TEXT("net.nat.")) + View.Nat), BSMenuDraw::Body(18.f, Soft), 24.f, 2);
	}
}

void FBSMenuOnline::PaintTeam(IBSMenuCanvas& C) const
{
	using namespace BSMenuOnlineDetail;
	const float A = BSMenuDraw::Ease(StepT, 0.08f, 0.34f);
	{
		const FBSMenuLayer Name(C, A);
		BSMenuHeroStage::PaintName(C, CurrentHero());
	}
	const FBSMenuLayer Layer(C, A, 40.f * (1.f - A));
	const float W = BSMenuHeroStage::SetupWidth(C.Width());
	const float X = C.Width() - 72.f - W;
	C.Text(X, 118.f, FString(TEXT("L'équipe")), BSMenuDraw::Title(52.f));
	FString Count = FString::FromInt(View.Players.Num()) + FString(TEXT(" / ")) + FString::FromInt(View.MaxPlayers);
	C.Text(X + W, 116.f, Count, BSMenuDraw::Number(28.f, Soft).Aligned(EBSMenuAlign::Right));
	if (View.bHost && !IsAlone() && View.Notice.Key == FString(TEXT("status.back_in_lobby")))
	{
		C.Text(X + W - 90.f, 115.f, FString(TEXT("Partie finie, l'équipe est toujours là.")), BSMenuDraw::Body(19.f, Soft).Aligned(EBSMenuAlign::Right));
	}
	if (!View.bHost && View.PingMs >= 0)
	{
		const bool bSlow = View.PingMs >= SlowPing;
		C.Text(X + W - 90.f, 115.f, FString(bSlow ? TEXT("Liaison lente, ") : TEXT("Liaison ")) + FString::FromInt(View.PingMs) + FString(TEXT(" ms")),
			BSMenuDraw::Body(19.f, bSlow ? Copper : Dim).Aligned(EBSMenuAlign::Right));
	}
	const float Gap = 8.f;
	const float RowH = (366.f - Gap * static_cast<float>(View.MaxPlayers - 1)) / static_cast<float>(FMath::Max(View.MaxPlayers, 4));
	for (int32 Slot = 1; Slot <= View.MaxPlayers; ++Slot)
	{
		PaintSlot(C, {X, 144.f + (RowH + Gap) * static_cast<float>(Slot - 1), W, RowH}, Slot);
	}
	BSMenuDraw::Section(C, X, 550.f, W, FString(TEXT("La partie")));
	const TArray<FString> Rows = {FString(TEXT("mode")), FString(TEXT("difficulty")), FString(TEXT("map"))};
	FString Row = TEXT("map");
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		if (Page.FocusId() == Rows[I]) { Row = Rows[I]; }
		if (Page.Find(Rows[I]) == nullptr)
		{
			// Invité, ou lancement en cours : mêmes lignes, sans flèches
			const FBSMenuChoice* Now = Chosen(Rows[I]);
			const FBSMenuRect R{X, 566.f + 50.f * static_cast<float>(I), W, 48.f};
			C.Box({R.X, R.Bottom() - 1.f, R.W, 1.f}, Steel.WithA(0.12f));
			C.Text(R.X + 24.f, R.Y + 31.f, T(FString(TEXT("menu.")) + Rows[I]), BSMenuDraw::Body(21.f, Soft));
			const FBSMenuRect Track = BSMenuDraw::SliderTrack(R);
			C.Text(Track.X + Track.W * 0.5f, R.Y + 31.f, Now != nullptr ? Now->Label : FString(), BSMenuDraw::Strong(21.f).Aligned(EBSMenuAlign::Center));
		}
	}
	if (const FBSMenuChoice* Now = Chosen(Row))
	{
		C.TextFit(X + 24.f, 746.f, W - 48.f, Now->Sub, BSMenuDraw::Body(19.f, Dim));
	}
	if (View.Stage == EBSMenuOnlineStage::Loading)
	{
		C.Text(X, 906.f, T(TEXT("net.status.loading")), BSMenuDraw::Title(34.f));
		PaintSweep(C, X, 926.f, W);
	}
	else if (View.bHost)
	{
		PaintShare(C, X, W);
	}
	else
	{
		C.Text(X, 872.f, FString(TEXT("Tu es prêt")), BSMenuDraw::Title(40.f));
		C.Text(X, 908.f, FString(TEXT("L'hôte lance la partie quand toute l'équipe a choisi.")), BSMenuDraw::Body(20.f, Soft));
	}
	DrawItems(C);
}

void FBSMenuOnline::PaintHints(IBSMenuCanvas& C) const
{
	if (Confirm.bOpen)
	{
		return; // les touches répondent à la question, pas à l'écran
	}
	const float Y = 1080.f - 26.f;
	const bool bHeroStep = InLobby() && !bTeam;
	float X = bHeroStep ? BSMenuHeroStage::SheetRect(Width).Right() - 32.f : C.Width() - 72.f;
	const FString BackKey = FString(Env.bPad ? TEXT("B") : TEXT("Échap"));
	const FBSMenuItem* On = Page.Find(Page.FocusId());
	if (On == nullptr || On->bEnabled)
	{
		X = BSMenuDraw::KeyHintRight(C, X, Y, T(Env.bPad ? TEXT("menu.hint_key_pad") : TEXT("menu.hint_key_keyboard")),
			bTyping && !bKeypad ? T(TEXT("net.connect")) : T(TEXT("menu.hint_confirm"))) - 28.f;
	}
	X = BSMenuDraw::KeyHintRight(C, X, Y, BackKey, bHeroStep || View.Stage == EBSMenuOnlineStage::Loading ? T(TEXT("net.cancel")) : (View.Stage == EBSMenuOnlineStage::Joining ? T(TEXT("confirm.cancel")) : (InLobby() && !View.bHost ? FString(TEXT("Changer de héros")) : T(TEXT("menu.back"))))) - 28.f;
	if (bHeroStep)
	{
		BSMenuDraw::KeyHintRight(C, X, Y, FString(Env.bPad ? TEXT("Y") : TEXT("Tab")), bCombos ? FString(TEXT("Kit")) : T(TEXT("pause.combos")));
	}
	else if (bTyping && bKeypad)
	{
		BSMenuDraw::KeyHintRight(C, X, Y, FString(TEXT("Y")), FString(TEXT("Effacer")));
	}
	else if (!Env.bPad && WantsPaste())
	{
		BSMenuDraw::KeyHintRight(C, X, Y, FString(TEXT("Ctrl V")), FString(TEXT("Coller")));
	}
}

// --- Reconnexion ---------------------------------------------------------------------------------------------------

void FBSMenuReconnect::SetSeconds(float NewSeconds)
{
	Seconds = FMath::Max(NewSeconds, 0.f);
	Total = FMath::Max(Total, Seconds);
}

void FBSMenuReconnect::Rebuild()
{
	FBSMenuItem Quit;
	Quit.Id = TEXT("quit");
	Quit.Label = TEXT("Quitter la partie");
	Quit.Kind = EBSMenuItemKind::Button;
	Quit.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
	Quit.Rect = {Width * 0.5f - 170.f, 600.f, 340.f, 58.f};
	if (LeavingS > 0.f)
	{
		Page.Set({});
		return;
	}
	Page.Set({Quit}, TEXT("quit"));
}

FString FBSMenuReconnect::Stakes() const
{
	const int32 Left = ShownSeconds();
	const FString Place = Left > 0 ? FString(TEXT("Ta place est gardée encore ")) + FString::FromInt(Left) + FString(TEXT(" s.")) : FString(TEXT("Le délai est passé : l'hôte peut libérer ta place."));
	return Place + FString(TEXT(" Si tu quittes, tes gains de cette partie restent acquis."));
}

void FBSMenuReconnect::OnTick(float Dt)
{
	Seconds = FMath::Max(Seconds - Dt, 0.f);
	if (Confirm.bOpen) { Confirm.Text = Stakes(); }
	if (LeavingS > 0.f)
	{
		LeavingS -= Dt;
		if (LeavingS <= 0.f) { Rebuild(); } // toujours là : le joueur peut redemander
	}
	if (Env.bPad != bPadShown)
	{
		bPadShown = Env.bPad;
		Rebuild();
	}
}

void FBSMenuReconnect::OnConfirmed(const FBSMenuEvent& E)
{
	Emit(E.Id, E.Arg);
	LeavingS = 5.f;
	Rebuild();
}

void FBSMenuReconnect::OnBack()
{
	// La coupure tombe en plein combat : un appui destiné au jeu ne doit pas faire perdre la place
	if (Time < 0.5f || LeavingS > 0.f)
	{
		return;
	}
	Ask(FString(TEXT("Quitter la partie ?")), Stakes(),
		FString(TEXT("Quitter la partie")), FString(TEXT("Attendre")), {FString(BSMenuOnline::Prefix()) + FString(TEXT("give_up")), FString()});
}

void FBSMenuReconnect::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuTint;
	const float W = C.Width();
	const float A = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.25f);
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, 0.55f * A});
	const FBSMenuLayer Layer(C, A);
	if (Confirm.bOpen)
	{
		return; // la question porte le décompte : rien ne transparaît derrière elle
	}
	const float Mid = W * 0.5f;
	// Bande pleine largeur : le combat reste visible au-dessus et au-dessous
	const auto Band = [&C, W](float Y, float H, float Share)
	{
		const FBSMenuColor Full = InkGround.WithA(0.86f * Share);
		C.Gradient({0.f, Y, W, H}, true, {{0.f, InkGround.WithA(0.f)}, {0.25f, Full}, {0.75f, Full}, {1.f, InkGround.WithA(0.f)}});
	};
	Band(388.f, 304.f, 1.f);
	for (int32 I = 0; I < 12; ++I)
	{
		// Bords fondus : la bande n'a pas d'arête
		const float Share = 1.f - (static_cast<float>(I) + 0.5f) / 12.f;
		Band(384.f - 4.f * static_cast<float>(I), 4.f, Share * Share);
		Band(692.f + 4.f * static_cast<float>(I), 4.f, Share * Share);
	}
	C.Text(Mid, 452.f, FString(TEXT("Connexion perdue")), BSMenuDraw::Title(60.f).Aligned(EBSMenuAlign::Center));
	const int32 Left = ShownSeconds();
	C.Text(Mid, 500.f, LeavingS > 0.f ? FString(TEXT("Retour à l'accueil…")) : Left > 0 ? FString(TEXT("Reconnexion à l'hôte. Ta place est gardée encore ")) + FString::FromInt(Left) + FString(TEXT(" s.")) : FString(TEXT("Reconnexion à l'hôte…")),
		BSMenuDraw::Body(22.f, Soft).Aligned(EBSMenuAlign::Center));
	const float BarW = 520.f;
	const float K = Total > 0.f ? FMath::Clamp(Seconds / Total, 0.f, 1.f) : 0.f;
	C.Box({Mid - BarW * 0.5f, 536.f, BarW, 4.f}, Steel.WithA(0.2f));
	C.Box({Mid - BarW * 0.5f * K, 536.f, BarW * K, 4.f}, SteelLight);
	DrawItems(C);
}
