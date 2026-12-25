#include "UI/Menus/BSMenuOnline.h"

#include "Net/BSNetCode.h"
#include "UI/Menus/BSMenuAddress.h"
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
	constexpr int32 MaxName = 24;
	/** Avis au salon : s'efface seul. */
	constexpr float NoticeS = 8.f;
	/** Réglage changé par l'hôte : phrase, et ligne éclairée. */
	constexpr float ChangeS = 4.f;
	constexpr float LitS = 2.5f;
	/** Reconnexion : attente après la fin du délai, puis temps de lire la raison. */
	constexpr float GraceS = 0.8f;
	constexpr float ReasonS = 1.6f;
	/** Hauts des blocs de la porte. */
	constexpr float NameY = 292.f;
	constexpr float HostY = 384.f;
	constexpr float FieldY = 540.f;
	constexpr float JoinY = 612.f;
	/** Colonne de droite : place à reprendre, puis salons du réseau local. */
	constexpr float FoundX = DoorX + DoorW + 72.f;
	constexpr float FoundRowH = 80.f;
	constexpr float FoundTop = 292.f;
	constexpr int32 FoundRows = 6;
	const TCHAR* const RowIds[3] = {TEXT("mode"), TEXT("difficulty"), TEXT("map")};
	/** Hauteur laissée au mot « contre » entre les deux camps du Débordement. */
	constexpr float VersusGap = 42.f;
	const TCHAR* const RowNames[4] = {TEXT("le mode"), TEXT("la difficulté"), TEXT("la carte"), TEXT("les épreuves")};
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
	// Phrases propres à cette version, absentes de fr.po
	static const TCHAR* const Own[][2] = {{TEXT("fail.silent"), TEXT("Pas de réponse. Réessaie.")},
		{TEXT("fail.paste"), TEXT("Le presse-papiers ne contient ni code ni adresse.")},
		{TEXT("fail.empty"), TEXT("Écris d'abord le code de ton ami.")},
		{TEXT("fail.bad_address"), TEXT("Ce n'est ni un code de salon, ni une adresse lisible.")},
		{TEXT("fail.code_typo"), TEXT("Ce code a une erreur : un signe mal lu, ou deux inversés. Relis-le avec ton ami.")},
		{TEXT("fail.code_letters"), TEXT("Un code n'utilise ni 0, ni 1, ni I, L ou O. Relis-le avec ton ami.")},
		{TEXT("fail.code_length"), TEXT("Un code a huit signes, comme K7MP-4R2X.")},
		{TEXT("fail.code_silent"), TEXT("Personne ne répond à ce code. Ton ami a peut-être fermé son salon : son code change alors parfois. Par Internet, son écran doit dire « Port ouvert ».")},
		{TEXT("fail.name_silent"), TEXT("Personne ne répond : nom de PC mal écrit, ou code mal recopié. Relis-le avec ton ami.")},
		{TEXT("fail.found_full"), TEXT("Le salon de {name} est complet.")},
		{TEXT("fail.found_playing"), TEXT("{name} a déjà lancé sa partie. Demande-lui de t'attendre à la prochaine.")},
		{TEXT("fail.found_old_me"), TEXT("Ton jeu est plus ancien que celui de {name}. Mets-le à jour pour le rejoindre.")},
		{TEXT("fail.found_old_host"), TEXT("Le jeu de {name} est plus ancien que le tien. C'est à lui de le mettre à jour.")},
		{TEXT("fail.found_files"), TEXT("{name} et toi avez la même version, mais pas les mêmes fichiers. Réinstallez le même jeu.")},
		{TEXT("news.left"), TEXT("{name} est parti.")},
		{TEXT("notice.kicked"), TEXT("L'hôte t'a retiré du salon.")},
		{TEXT("notice.launch_dropped"), TEXT("Tous les invités sont partis : départ annulé.")},
		{TEXT("notice.connection_lost"), TEXT("La liaison avec l'hôte est perdue. Tes gains de cette partie sont gardés.")}};
	for (const auto& Line : Own)
	{
		if (Notice.Key == FString(Line[0])) { return Fill(FString(Line[1]), Notice.Args); }
	}
	if (Notice.Key == FString(TEXT("refuse.protocol")) && Notice.Args.Num() >= 2)
	{
		// Qui doit mettre à jour, plutôt que deux numéros que personne ne connaît
		const FString& Mine = Notice.Args[0].Value;
		const FString& Theirs = Notice.Args[1].Value;
		const bool bMine = Mine.Len() != Theirs.Len() ? Mine.Len() < Theirs.Len() : Mine < Theirs;
		return FString(bMine ? TEXT("Ton jeu est plus ancien que celui de l'hôte. Mets-le à jour, puis reviens avec le même code.") : TEXT("Le jeu de l'hôte est plus ancien que le tien. C'est à lui de le mettre à jour."));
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
	// Un code contient l'adresse : celui d'Internet se cache comme elle, l'écran est peut-être diffusé
	if (Address.Reach == EBSMenuOnlineReach::Public && !bRevealed) { return FString(Address.Code.IsEmpty() ? TEXT("••• ••• ••• •••") : TEXT("••••-••••")); }
	return Address.Given();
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

FString BSMenuOnline::CleanName(const FString& Text)
{
	FString Out;
	for (int32 I = 0; I < Text.Len() && Out.Len() < BSMenuOnlineDetail::MaxName; ++I)
	{
		// En Unreal, TCHAR est signé ou non selon la machine : seuls les caractères de commande sont écartés
		const TCHAR Code = (*Text)[I];
		const FString One = Text.Mid(I, 1);
		const bool bBlank = Code == TEXT(' ') || Code == TEXT('\t') || Code == TEXT('\n') || Code == TEXT('\r');
		if (bBlank) { Out = Out.IsEmpty() || Out.EndsWith(TEXT(" ")) ? Out : Out + FString(TEXT(" ")); }
		else if (!(Code > 0 && Code < 32) && Code != 127 && Code != TEXT('{') && Code != TEXT('}')) { Out = Out + One; }
	}
	return Out.EndsWith(TEXT(" ")) ? Out.Mid(0, Out.Len() - 1) : Out;
}

FString BSMenuOnline::NameOf(const FBSMenuOnlinePlayer& Player)
{
	const FString Name = CleanName(Player.Name);
	return Name.IsEmpty() ? BSMenuOnlineDetail::SlotTag(Player.Slot) : Name;
}

FBSMenuOnline::FBSMenuOnline(const FBSMenuCatalog& InCatalog, const FBSMenuOnlineView& InView)
	: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog)
{
	SetView(InView);
	StepT = 0.f;
	Sounds.Reset();
}

void FBSMenuOnline::SetHearth(const FBSMenuHearth& InHearth)
{
	Hearth = InHearth;
	Rebuild();
}

FBSMenuBench FBSMenuOnline::Bench() const
{
	FBSMenuBench Out(Catalog, Hearth, View.Trials, View.Mode, View.Difficulty);
	Out.bTeam = true;
	Out.bReadOnly = !View.bHost;
	return Out;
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
		bSureCode = false;
	}
	if (!(bTyping && bNaming) && !View.Name.IsEmpty() && !(View.Name == Old.Name)) // vide : le réseau ne sait pas encore
	{
		MyName = BSMenuOnline::CleanName(View.Name);
	}
	if (bNews)
	{
		Local = FBSMenuOnlineNotice();
		bRead = false;
		NoticeT = 0.f;
	}
	if (View.Stage != Old.Stage)
	{
		StopTyping();
		bBench = false;
		Copied = FString();
		bReveal = false;
		KickSlots.Reset();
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
		FString Gone;
		for (int32 Slot = 1; Slot <= View.MaxPlayers; ++Slot)
		{
			const FBSMenuOnlinePlayer* Now = BSMenuOnline::PlayerAt(View, Slot);
			const FBSMenuOnlinePlayer* Was = BSMenuOnline::PlayerAt(Old, Slot);
			if ((Now == nullptr) != (Was == nullptr) || (Now != nullptr && (Now->bReady != Was->bReady || !(Now->Hero == Was->Hero))))
			{
				SlotAge[Slot - 1] = 0.f;
			}
			bCame = bCame || (Now != nullptr && Was == nullptr);
			if (Now == nullptr && Was != nullptr)
			{
				bLeft = true;
				if (Slot == AskedKick) { Confirm.bOpen = Confirm.bOpen && !(Confirm.OnYes.Id == FString(TEXT("kick"))); } // déjà parti : la place peut servir à un autre
				if (KickSlots.Contains(Slot)) { KickSlots.RemoveAll([Slot](int32 Asked) { return Asked == Slot; }); } // retrait demandé : rien à apprendre à l'hôte
				else { Gone = BSMenuOnline::NameOf(*Was); }
			}
			bLocked = bLocked || (Now != nullptr && Was != nullptr && Slot != View.MySlot && Now->bReady && !Was->bReady);
		}
		if (bCame) { Sound(EBSMenuSound::Open); }
		else if (bLeft) { Sound(EBSMenuSound::Back); }
		else if (bLocked) { Sound(EBSMenuSound::HeroLock); }
		if (!Gone.IsEmpty() && !bNews) { Say(TEXT("news.left"), Gone); }
		if (!View.bHost)
		{
			bool bTrials = View.Trials.Num() != Old.Trials.Num();
			for (int32 I = 0; !bTrials && I < View.Trials.Num(); ++I) { bTrials = !(View.Trials[I] == Old.Trials[I]); }
			const bool bRow[4] = {!(View.Mode == Old.Mode), !(View.Difficulty == Old.Difficulty), !(View.Map == Old.Map), bTrials && HasBench()};
			FString Which;
			for (int32 I = 0; I < 4; ++I)
			{
				if (!bRow[I]) { continue; }
				RowAge[I] = 0.f;
				Which = Which + (Which.IsEmpty() ? FString() : FString(TEXT(" et "))) + FString(BSMenuOnlineDetail::RowNames[I]);
			}
			if (!Which.IsEmpty())
			{
				Changed = Which;
				ChangedT = 0.f;
				Sound(EBSMenuSound::Mode);
			}
		}
	}
	if (bBench && !CanBench()) { GoBench(false); } // plus d'épreuve à lire, ou le Débordement : la feuille n'a plus d'objet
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
	if (!bMode && IsVersus())
	{
		Out.Add(Chosen(Row)); // imposées par le mode
		return Out;
	}
	for (const FBSMenuChoice& C : All)
	{
		if (!C.bLocked && (Allowed.Num() == 0 || Allowed.Contains(C.Id)))
		{
			Out.Add(&C);
		}
	}
	if (bMode && View.Modes.Contains(Catalog.Versus.Id)) { Out.Add(&Catalog.Versus); }
	return Out;
}

bool FBSMenuOnline::IsVersus() const { return !View.Mode.IsEmpty() && View.Mode == Catalog.Versus.Id; }

const FBSMenuChoice* FBSMenuOnline::Chosen(const FString& Row) const
{
	const bool bMap = Row == FString(TEXT("map"));
	const bool bMode = Row == FString(TEXT("mode"));
	const TArray<FBSMenuChoice>& All = bMap ? Catalog.Maps : (bMode ? Catalog.Modes : Catalog.Difficulties);
	if (IsVersus()) { return bMap ? &Catalog.VersusMap : (bMode ? &Catalog.Versus : &Catalog.VersusLevel); }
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
		Default = View.Stage == EBSMenuOnlineStage::Joining ? TEXT("leave") : View.ResumeS > 0 ? TEXT("resume") : (Address.IsEmpty() ? TEXT("host") : TEXT("join"));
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
		Out.Add(Make(TEXT("leave"), IsWaiting(TEXT("leave")) ? FString(TEXT("Départ…")) : T(TEXT("confirm.cancel")), EBSMenuItemKind::Button, {DoorX, JoinY, DoorW, 62.f}));
		return;
	}
	if (bKeypad && bTyping)
	{
		BuildKeypad(Out);
		return;
	}
	FBSMenuItem Who = Make(TEXT("name"), FString(), EBSMenuItemKind::Field, {DoorX, NameY, DoorW, 52.f});
	Who.Value = MyName;
	Who.Note = TEXT("Facultatif. Sans nom, tu es J1, J2, J3 ou J4.");
	Who.bOn = bTyping && bNaming;
	Out.Add(Who);
	FBSMenuItem Host = Make(TEXT("host"), FString(TEXT("Ouvrir un salon")), EBSMenuItemKind::Entry, {DoorX - 24.f, HostY, DoorW + 24.f, 84.f});
	Host.Note = IsWaiting(TEXT("host")) ? TEXT("Ouverture du salon…") : TEXT("Tu choisis la partie, tes amis te rejoignent.");
	Out.Add(Host);
	const bool bTypingHere = bTyping && !bNaming;
	const bool bSecret = !bTypingHere && IsSecret();
	const float ShowW = bSecret ? 148.f : 0.f;
	FBSMenuItem Field = Make(TEXT("address"), FString(), EBSMenuItemKind::Field, {DoorX, FieldY, DoorW - ShowW, 56.f});
	Field.Value = bSecret && !bReveal ? Masked() : Written();
	Field.Note = DoorNote();
	Field.bOn = bTypingHere;
	Out.Add(Field);
	if (bSecret)
	{
		Out.Add(Make(TEXT("show"), FString(bReveal ? TEXT("Masquer") : TEXT("Afficher")), EBSMenuItemKind::Button, {DoorX + DoorW - 136.f, FieldY, 136.f, 56.f}));
	}
	// Sans adresse, le cuivre n'attire pas vers un échec
	Out.Add(Make(TEXT("join"), IsWaiting(TEXT("join")) ? FString(TEXT("Connexion…")) : T(TEXT("net.connect")), Address.IsEmpty() ? EBSMenuItemKind::Button : EBSMenuItemKind::Primary, {DoorX, JoinY, DoorW, 62.f}));
	BuildFound(Out);
}

FString FBSMenuOnline::Written() const
{
	// En train de s'écrire, un début de code prend déjà son tiret ; un nom de machine fini reste comme il est
	const bool bCode = bSureCode || BSNetCode::IsMeant(Address) || (bTyping && Address.Len() < BSNetCode::Len && BSNetCode::IsPartial(Address));
	return bCode ? BSNetCode::Pretty(Address) : Address;
}

FString FBSMenuOnline::WrongAddress() const
{
	if (!bSureCode) { return BSMenuAddress::Fault(Address); }
	const BSNetCode::FRead Code = BSNetCode::Read(Address);
	return Code.IsOk() ? FString() : FString(TEXT("fail.")) + Code.Error;
}

bool FBSMenuOnline::IsSecret() const
{
	return BSMenuAddress::IsPublic(Address) || (bSureCode && !BSNetCode::Read(Address).IsOk());
}

FString FBSMenuOnline::Masked() const
{
	const bool bCode = bSureCode || BSNetCode::IsMeant(Address) || BSNetCode::IsDoubtful(Address);
	return BSMenuOnline::Shown({bCode ? FString() : Address, EBSMenuOnlineReach::Public, bCode ? Address : FString()}, false);
}

void FBSMenuOnline::BuildFound(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuOnlineDetail;
	const float W = FMath::Min(Width - 72.f - FoundX, 640.f);
	float Y = FoundTop;
	if (View.ResumeS > 0)
	{
		const FString Label = FString(TEXT("Reprendre ta partie, encore ")) + FString::FromInt(View.ResumeS) + TEXT(" s");
		Out.Add(Make(TEXT("resume"), IsWaiting(TEXT("join")) ? FString(TEXT("Connexion…")) : Label, EBSMenuItemKind::Primary, {FoundX, Y, W, 62.f}));
		Y += 62.f + 78.f;
	}
	for (int32 I = 0; I < View.Found.Num() && I < FoundRows; ++I)
	{
		FBSMenuItem Row = Make(TEXT(""), View.Found[I].Name, EBSMenuItemKind::Custom, {FoundX, Y + (FoundRowH + 10.f) * static_cast<float>(I), W, FoundRowH});
		if (Row.Rect.Bottom() > 980.f) { break; }
		Row.Id = FString(TEXT("found:")) + View.Found[I].Address; // l'adresse, pas le rang : la liste bouge pendant qu'on la lit
		Out.Add(Row);
	}
}

/** Pavé pour la manette, à la place des autres entrées : on ne peut pas s'y perdre. Chiffres d'abord, lettres pour un nom ou une IPv6. */
void FBSMenuOnline::BuildKeypad(TArray<FBSMenuItem>& Out) const
{
	using namespace BSMenuOnlineDetail;
	constexpr float PadW = 332.f;
	constexpr float PadH = 278.f;
	const auto Key = [&Out](const FString& Char, const FString& Label, const FBSMenuRect& R)
	{
		FBSMenuItem It = Make(TEXT(""), Label, EBSMenuItemKind::Segment, R);
		It.Id = FString(TEXT("key:")) + Char;
		Out.Add(It);
	};
	const bool bCode = bCodePad && !bNaming;
	if (bCode)
	{
		const FString Signs = BSNetCode::Alphabet();
		constexpr float W = (PadW - 6.f * 6.f) / 7.f;
		constexpr float H = (PadH - 4.f * 8.f) / 5.f;
		for (int32 I = 0; I < Signs.Len(); ++I)
		{
			Key(Signs.Mid(I, 1), Signs.Mid(I, 1), {DoorX + (W + 6.f) * static_cast<float>(I % 7), JoinY + (H + 8.f) * static_cast<float>(I / 7), W, H});
		}
	}
	else if (bLetters)
	{
		// Majuscule en tête de mot pour un nom ; une adresse s'écrit en minuscules
		const bool bBig = bNaming && (MyName.IsEmpty() || MyName.EndsWith(TEXT(" ")) || MyName.EndsWith(TEXT("-")));
		const FString Letters = bBig ? TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ") : TEXT("abcdefghijklmnopqrstuvwxyz");
		const FString Signs = bNaming ? TEXT("-' ") : TEXT("-.[]");
		constexpr float W = (PadW - 5.f * 8.f) / 6.f;
		constexpr float H = (PadH - 4.f * 8.f) / 5.f;
		for (int32 I = 0; I < 26 + Signs.Len(); ++I)
		{
			const FString Char = I < 26 ? Letters.Mid(I, 1) : Signs.Mid(I - 26, 1);
			const bool bSpace = Char == FString(TEXT(" ")); // deux cases de large, comme sur un clavier
			Key(Char, bSpace ? FString(TEXT("espace")) : Char, {DoorX + (W + 8.f) * static_cast<float>(I % 6), JoinY + (H + 8.f) * static_cast<float>(I / 6), bSpace ? 2.f * W + 8.f : W, H});
		}
	}
	else
	{
		const FString Digits = bNaming ? TEXT("123456789-0.") : TEXT("123456789.0:");
		constexpr float W = 104.f;
		constexpr float H = 62.f;
		for (int32 I = 0; I < 12; ++I)
		{
			Key(Digits.Mid(I, 1), Digits.Mid(I, 1), {DoorX + (W + 10.f) * static_cast<float>(I % 3), JoinY + (H + 10.f) * static_cast<float>(I / 3), W, H});
		}
	}
	const float X = DoorX + PadW + 24.f;
	const float W = DoorX + DoorW - X;
	constexpr float H = (PadH - 4.f * 8.f) / 5.f;
	const auto Side = [X, W](int32 Row) { return FBSMenuRect{X, JoinY + (H + 8.f) * static_cast<float>(Row), W, H}; };
	Out.Add(Make(TEXT("page"), FString(bLetters ? TEXT("Chiffres") : TEXT("Lettres et crochets")), EBSMenuItemKind::Button, Side(0)));
	if (bNaming) { Out[Out.Num() - 1].Label = bLetters ? TEXT("Chiffres") : TEXT("Lettres"); }
	else if (bCode) { Out[Out.Num() - 1].Label = TEXT("Écrire une adresse IP"); }
	else if (bLetters) { Out[Out.Num() - 1].Label = TEXT("Écrire un code"); }
	Out.Add(Make(TEXT("paste"), FString(TEXT("Coller")), EBSMenuItemKind::Button, Side(1)));
	Out.Add(Make(TEXT("clear"), FString(TEXT("Tout effacer")), EBSMenuItemKind::Button, Side(2)));
	Out.Add(Make(TEXT("erase"), FString(TEXT("Effacer")), EBSMenuItemKind::Button, Side(3)));
	if (bNaming) { Out.Add(Make(TEXT("named"), FString(TEXT("Valider")), EBSMenuItemKind::Primary, Side(4))); }
	else { Out.Add(Make(TEXT("join"), T(TEXT("net.connect")), EBSMenuItemKind::Primary, Side(4))); }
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
	if (bBench && !bLoading)
	{
		Bench().Build(Out, X, W);
		return;
	}
	FBSMenuItem Trials = Make(TEXT("bench"), Hearth.bWon || !View.bHost ? Bench().Tally() : FString(TEXT("Après ta première victoire")), EBSMenuItemKind::Custom, RowRect(3));
	Trials.bEnabled = CanBench();
	if (bLoading)
	{
		Out.Add(Make(TEXT("leave"), IsWaiting(TEXT("leave")) ? FString(TEXT("Départ…")) : T(TEXT("net.cancel")), EBSMenuItemKind::Button, {X, 948.f, W, 62.f}));
		return;
	}
	if (!View.bHost)
	{
		if (CanBench()) { Out.Add(Trials); }
		Out.Add(Make(TEXT("unready"), FString(IsWaiting(TEXT("unready")) ? TEXT("L'hôte est prévenu…") : TEXT("Changer de héros")), EBSMenuItemKind::Button, {X, 948.f, W, 62.f}));
		return;
	}
	TArray<const FBSMenuOnlinePlayer*> Seated; // de haut en bas, comme à l'écran
	for (const int32 Rest : {1, 0})
	{
		for (const FBSMenuOnlinePlayer& P : View.Players) { if (IsVersus() ? P.Slot % 2 == Rest : Rest == 1) { Seated.Add(&P); } }
	}
	for (const FBSMenuOnlinePlayer* Who : Seated)
	{
		const FBSMenuOnlinePlayer& P = *Who;
		// Ligne d'un joueur : l'hôte peut le retirer
		if (P.Slot == View.MySlot || P.Slot > View.MaxPlayers || KickSlots.Contains(P.Slot)) { continue; }
		FBSMenuItem Line = Make(TEXT(""), FString(), EBSMenuItemKind::Custom, SlotRect(P.Slot));
		Line.Id = FString(TEXT("player:")) + FString::FromInt(P.Slot);
		Out.Add(Line);
	}
	const TArray<FString> Rows = {FString(TEXT("mode")), FString(TEXT("difficulty")), FString(TEXT("map"))};
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		if (I > 0 && IsVersus()) { break; } // la difficulté et la carte vont avec le mode : dites, pas proposées
		FBSMenuItem Row = Make(*Rows[I], T(FString(TEXT("menu.")) + Rows[I]), EBSMenuItemKind::Option, RowRect(I));
		const FBSMenuChoice* Now = Chosen(Rows[I]);
		Row.Value = Now != nullptr ? Now->Label : FString();
		Out.Add(Row);
	}
	if (HasBench()) { Out.Add(Trials); }
	const TArray<int32> Shared = SharedAddresses();
	// Le premier code est celui qu'on dicte : il est grand
	const float Lead = Shared.Num() == 1 ? W : Shared.Num() == 2 ? (W - 14.f) * 0.58f : (W - 28.f) * 0.44f;
	const float Cell = Shared.Num() < 2 ? 0.f : (W - Lead - 14.f * static_cast<float>(Shared.Num() - 1)) / static_cast<float>(Shared.Num() - 1);
	bool bHidden = false;
	for (int32 Place = 0; Place < Shared.Num(); ++Place)
	{
		const int32 I = Shared[Place];
		FBSMenuItem A = Make(TEXT(""), View.Addresses[I].Given(), EBSMenuItemKind::Custom, {Place == 0 ? X : X + Lead + 14.f + (Cell + 14.f) * static_cast<float>(Place - 1), 806.f, Place == 0 ? Lead : Cell, 72.f});
		A.Id = FString(TEXT("address:")) + FString::FromInt(I);
		A.bEnabled = View.Addresses[I].Reach != EBSMenuOnlineReach::Public || !IsPublicDead();
		bHidden = bHidden || (A.bEnabled && View.Addresses[I].Reach == EBSMenuOnlineReach::Public);
		Out.Add(A);
	}
	if (bHidden)
	{
		// Copier ne montre rien ; voir l'adresse est un autre geste
		Out.Add(Make(TEXT("show"), FString(bReveal ? TEXT("Masquer le code Internet") : TEXT("Afficher le code Internet")), EBSMenuItemKind::Custom, {X + W - 290.f, 762.f, 290.f, 38.f}));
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
	// Celle qui sert au plus de monde d'abord : sur le même réseau, le salon s'affiche sans code
	for (const EBSMenuOnlineReach Reach : {EBSMenuOnlineReach::Public, EBSMenuOnlineReach::Tunnel, EBSMenuOnlineReach::Local})
	{
		if (Reach == EBSMenuOnlineReach::Public && IsPublicDead()) { continue; }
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
	StopTyping();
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
	bBench = false;
	TellHeroT = -1.f;
	bCombos = false;
	StepT = Env.bReduceMotion ? 10.f : 0.f;
	Page.Items.Reset();
	Page.Focus = -1;
	Rebuild();
}

void FBSMenuOnline::GoBench(bool bOpen)
{
	if (bBench == bOpen) { return; }
	bBench = bOpen;
	StepT = Env.bReduceMotion ? 10.f : 0.f;
	Page.Items.Reset();
	Page.Focus = -1;
	Rebuild();
	Page.SetFocus(bOpen ? (View.bHost ? FString(TEXT("trial:")) + Catalog.Trials[0].Id : FString(TEXT("bench.done"))) : FString(TEXT("bench")));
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
	ChangedT += Dt;
	for (float& Age : RowAge) { Age += Dt; }
	NoticeT += Dt;
	if (InLobby() && NoticeT > BSMenuOnlineDetail::NoticeS && WaitS <= 0.f) { Dismiss(); }
	KickT += Dt;
	if (KickSlots.Num() > 0 && KickT > BSMenuOnlineDetail::AnswerS)
	{
		KickSlots.Reset();
		Say(TEXT("fail.silent"));
		Sound(EBSMenuSound::Refuse);
		Rebuild();
	}
	if (WaitS > 0.f)
	{
		WaitS -= Dt;
		if (WaitS <= 0.f)
		{
			Say(TEXT("fail.silent"));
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
	if (bTyping && !bKeypad && !(Item.Id == FString(bNaming ? TEXT("name") : TEXT("address"))))
	{
		Type(false);
	}
	Sound(EBSMenuSound::Focus);
}

void FBSMenuOnline::Say(const TCHAR* Key, const FString& Value)
{
	Local = FBSMenuOnlineNotice();
	Local.Key = Key;
	if (!Value.IsEmpty()) { Local.Args.Add(FBSMenuOnlineArg{FString(TEXT("name")), Value}); }
	NoticeT = 0.f;
}

void FBSMenuOnline::Dismiss()
{
	Local = FBSMenuOnlineNotice();
	bRead = true;
}

FString FBSMenuOnline::ChangeText() const
{
	return Changed.IsEmpty() || ChangedT > BSMenuOnlineDetail::ChangeS ? FString() : FString(TEXT("L'hôte a changé ")) + Changed + FString(TEXT("."));
}

void FBSMenuOnline::StopTyping()
{
	if (bTyping && bNaming)
	{
		MyName = BSMenuOnline::CleanName(MyName);
		if (!(MyName == BSMenuOnline::CleanName(View.Name)))
		{
			View.Name = MyName;
			Ask(TEXT("name"), MyName);
		}
	}
	bTyping = false;
	bNaming = false;
	bKeypad = false;
}

void FBSMenuOnline::Type(bool bOn, bool bName)
{
	if (!bOn)
	{
		StopTyping();
		Rebuild();
		return;
	}
	const bool bWasPad = bKeypad && bNaming == bName;
	bTyping = true;
	bNaming = bName;
	bKeypad = Env.bPad;
	bLetters = bWasPad ? bLetters : bName;
	bCodePad = bWasPad ? bCodePad : !bName && (Address.IsEmpty() || BSNetCode::IsMeant(Address) || (Address.Len() < BSNetCode::Len && BSNetCode::IsPartial(Address)));
	Dismiss();
	Rebuild();
	if (bKeypad && !bWasPad) { Page.SetFocus(Page.Items[0].Id); }
}

void FBSMenuOnline::Typed(const FString& Text)
{
	if (!bTyping)
	{
		return;
	}
	if (bKeypad && !Env.bPad) { Type(true, bNaming); } // passé au clavier : le pavé se referme
	Dismiss();
	if (bNaming)
	{
		// L'espace tapé en fin de nom attend la suite : le nettoyage complet vient à la validation
		const FString Next = MyName + Text;
		MyName = Text == FString(TEXT(" ")) ? (MyName.IsEmpty() || MyName.EndsWith(TEXT(" ")) || MyName.Len() >= BSMenuOnlineDetail::MaxName ? MyName : Next) : BSMenuOnline::CleanName(Next);
	}
	else if (bKeypad && bCodePad && BSNetCode::Pretty(Address).Len() > BSNetCode::Len) { Sound(EBSMenuSound::Refuse); } // huit signes : c'est complet
	else if (const FString Clean = Text.Replace(TEXT(" "), TEXT("")); (Address + Clean).Len() <= BSMenuAddress::MaxLen)
	{
		Address = Address + Clean;
		bSureCode = bKeypad && bCodePad;
	}
	Rebuild();
	// Dernier signe d'un code juste au pavé : le bouton vient sous le pouce
	if (bKeypad && bCodePad && !bNaming && BSNetCode::Read(Address).IsOk()) { Page.SetFocus(TEXT("join")); }
}

void FBSMenuOnline::Pasted(const FString& Text)
{
	if (!WantsPaste()) { return; }
	if (bTyping ? bNaming : Page.FocusId() == FString(TEXT("name")))
	{
		const bool bWas = bTyping;
		bTyping = true;
		bNaming = true;
		MyName = BSMenuOnline::CleanName(Text);
		if (!bWas) { StopTyping(); }
		Rebuild();
		return;
	}
	const FString Found = BSMenuAddress::Find(Text);
	Dismiss();
	if (Found.IsEmpty())
	{
		Say(TEXT("fail.paste"));
		Sound(EBSMenuSound::Refuse);
		return;
	}
	Address = Found;
	bSureCode = false;
	bReveal = false;
	const FString Wrong = BSMenuAddress::Fault(Address);
	if (!Wrong.IsEmpty()) { Say(*Wrong); }
	// Collée, elle est complète : la saisie se referme, l'adresse reste discrète et « Se connecter » attend
	StopTyping();
	Rebuild();
	Page.SetFocus(Wrong.IsEmpty() ? TEXT("join") : TEXT("address"));
	Sound(Wrong.IsEmpty() ? EBSMenuSound::Accept : EBSMenuSound::Refuse);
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
			Type(true, bNaming);
			Page.SetFocus(bNaming ? TEXT("name") : TEXT("address"));
		}
		if (In == EBSMenuInput::Erase || (bKeypad && In == EBSMenuInput::Details))
		{
			FString& Line = Edited();
			Line = Line.Mid(0, FMath::Max(Line.Len() - 1, 0));
			bSureCode = bSureCode && !Address.IsEmpty();
			Dismiss();
			Rebuild();
			return true;
		}
		if (In == EBSMenuInput::Back)
		{
			const bool bWasName = bNaming;
			Type(false);
			Page.SetFocus(bWasName ? TEXT("name") : TEXT("address"));
			Sound(EBSMenuSound::Back);
			return true;
		}
		if (bKeypad)
		{
			return false;
		}
		if (In == EBSMenuInput::Accept)
		{
			if (bNaming)
			{
				Type(false);
				Sound(EBSMenuSound::Accept);
			}
			else { Join(); }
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
	const FString Wrong = WrongAddress();
	if (!Wrong.IsEmpty())
	{
		// À corriger tout de suite, sauf un champ vide : il n'y a encore rien à relire
		if (Address.IsEmpty()) { StopTyping(); }
		else if (!bTyping && !IsSecret()) { Type(true); } // publique : elle ne se montre pas toute seule
		Say(*Wrong);
		Sound(EBSMenuSound::Refuse);
		Rebuild();
		Page.SetFocus(TEXT("address"));
		return;
	}
	Local = FBSMenuOnlineNotice();
	Sound(EBSMenuSound::Accept);
	AskAndWait(TEXT("join"), Address);
}

void FBSMenuOnline::JoinFound(const FString& Where)
{
	for (const FBSMenuOnlineFound& Host : View.Found)
	{
		if (!(Host.Address == Where)) { continue; }
		if (!Host.Why.IsEmpty())
		{
			Say(*(FString(TEXT("fail.found_")) + Host.Why), Host.Name.IsEmpty() ? FString(TEXT("Cet hôte")) : BSMenuOnline::CleanName(Host.Name));
			Sound(EBSMenuSound::Refuse);
			Rebuild();
			return;
		}
		Sound(EBSMenuSound::Accept);
		AskAndWait(TEXT("join"), Where);
		return;
	}
	Sound(EBSMenuSound::Refuse); // parti pendant l'appui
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
	Dismiss();
	Sound(EBSMenuSound::Mode);
	Ask(Item.Id, List[(At + Step + List.Num()) % List.Num()]->Id);
}

void FBSMenuOnline::OnAccept(const FBSMenuItem& Item)
{
	using namespace BSMenuOnlineDetail;
	const FString& Id = Item.Id;
	if (InLobby()) { Dismiss(); } // premier choix : l'avis a été lu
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
		Edited() = FString();
		bSureCode = bSureCode && !Address.IsEmpty();
		Dismiss();
		Rebuild();
	}
	else if (Id == FString(TEXT("page")))
	{
		Sound(EBSMenuSound::Mode);
		if (bNaming) { bLetters = !bLetters; }
		else
		{
			// Code, chiffres d'une adresse, lettres d'une adresse, puis code
			const bool bWasCode = bCodePad;
			bCodePad = bLetters;
			bLetters = !bWasCode && !bLetters;
			bSureCode = bCodePad && !Address.IsEmpty() && BSNetCode::IsPartial(Address);
		}
		Rebuild();
	}
	else if (Id == FString(TEXT("named")))
	{
		Sound(EBSMenuSound::Accept);
		Type(false);
		Page.SetFocus(TEXT("name"));
	}
	else if (Id == FString(TEXT("name")))
	{
		Sound(EBSMenuSound::Accept);
		Type(true, true);
	}
	else if (Id == FString(TEXT("show")))
	{
		Sound(EBSMenuSound::Mode);
		bReveal = !bReveal;
		Rebuild();
	}
	else if (Id.StartsWith(TEXT("player:")))
	{
		for (const FBSMenuOnlinePlayer& P : View.Players)
		{
			if (!(Tail(Id, 7) == FString::FromInt(P.Slot))) { continue; }
			AskedKick = P.Slot;
			FBSMenuScreen::Ask(FString(TEXT("Retirer ")) + BSMenuOnline::NameOf(P) + FString(TEXT(" ?")), FString(TEXT("Sa place redevient libre. Le code du salon ne change pas : un retour reste possible.")),
				FString(TEXT("Retirer du salon")), T(TEXT("confirm.cancel")), {FString(TEXT("kick")), FString::FromInt(P.Slot)});
			break;
		}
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
	else if (Id == FString(TEXT("resume")))
	{
		Sound(EBSMenuSound::Accept);
		AskAndWait(TEXT("join"), View.ResumeAddress);
	}
	else if (Id.StartsWith(TEXT("found:")))
	{
		JoinFound(Tail(Id, 6));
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
	else if (Id == FString(TEXT("bench")) || Id == FString(TEXT("bench.done")))
	{
		if (Id == FString(TEXT("bench")) && !CanBench())
		{
			Sound(EBSMenuSound::Refuse);
			return;
		}
		Sound(EBSMenuSound::Accept);
		GoBench(!bBench);
	}
	else if (Id.StartsWith(TEXT("trial:")))
	{
		// La liste entière part : l'hôte range et répond, l'équipe voit la même chose que lui
		const FString Picked = Tail(Id, 6);
		FString All;
		for (const FBSMenuTrial& Trial : Catalog.Trials)
		{
			if (View.Trials.Contains(Trial.Id) != (Trial.Id == Picked)) { All = All.IsEmpty() ? Trial.Id : All + FString(TEXT(",")) + Trial.Id; }
		}
		Sound(EBSMenuSound::Mode);
		Ask(TEXT("trials"), All);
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
				Copied = View.Addresses[I].Given();
				CopiedT = 0.f;
				Sound(EBSMenuSound::Accept);
				Emit(TEXT("copy"), View.Addresses[I].Given());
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
	if (IsOnBench())
	{
		Sound(EBSMenuSound::Back);
		GoBench(false);
		return;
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
			FString(View.bHost ? TEXT("Tu es l'hôte : le salon se ferme et tes amis sont renvoyés à l'accueil.") : View.Stage == EBSMenuOnlineStage::Loading ? TEXT("La partie se lance sans toi. Tu ne pourras pas la rejoindre en cours.") : TEXT("Ta place redevient libre. Tu pourras revenir avec le même code.")),
			T(TEXT("net.cancel")), T(TEXT("confirm.cancel")), {FString(BSMenuOnline::Prefix()) + FString(TEXT("leave")), FString()});
		return;
	}
	Sound(EBSMenuSound::Back);
	AskAndWait(TEXT("leave"));
}

void FBSMenuOnline::OnConfirmed(const FBSMenuEvent& E)
{
	if (E.Id == FString(TEXT("kick")))
	{
		KickSlots.Add(AskedKick);
		KickT = 0.f;
		Ask(TEXT("kick"), E.Arg);
		Rebuild();
		return;
	}
	AskAndWait(TEXT("leave"));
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
	const FBSMenuTextStyle Style = BSMenuDraw::Body(22.f, Ink);
	const float H = 28.f + 29.f * static_cast<float>(C.Wrap(Text, Style, W - 52.f).Num());
	BSMenuDraw::Panel(C, {X, Y, W, H}, (BSMenuOnline::IsFailure(ShownNotice()) ? Red : Steel).WithA(0.9f), 0.82f);
	C.Paragraph(X + 28.f, Y + 35.f, W - 52.f, Text, Style, 29.f);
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
	C.Text(DoorX, 146.f, FString(TEXT("Coop en ligne")), BSMenuDraw::Title(76.f));
	C.Paragraph(DoorX, 194.f, DoorW, TEXT("Jusqu'à quatre joueurs contre les mêmes vagues. L'un ouvre le salon et donne son code. Sur le même réseau, pas besoin de code."), BSMenuDraw::Body(22.f, Soft), 30.f, 3);
	const bool bNamePad = bKeypad && bTyping && bNaming;
	const bool bAddressPad = bKeypad && bTyping && !bNaming;
	// Au pavé, il ne reste que le champ qu'on écrit, son titre juste au-dessus
	if (!bAddressPad) { BSMenuDraw::Section(C, DoorX, bNamePad ? JoinY - 98.f : NameY - 16.f, DoorW, FString(TEXT("Ton nom"))); }
	const auto Still = [this, &C](const FBSMenuRect& R, const FString& Value, const FString& Note, bool bOn)
	{
		FBSMenuItem Field;
		Field.Kind = EBSMenuItemKind::Field;
		Field.Rect = R;
		Field.Value = Value;
		Field.Note = Note;
		Field.bOn = bOn;
		BSMenuDraw::Item(C, Field, false, Time);
	};
	if (bNamePad) { Still({DoorX, JoinY - 72.f, DoorW, 56.f}, MyName, FString(), true); }
	else if (Page.Find(TEXT("name")) == nullptr && !bAddressPad) { C.TextFit(DoorX, NameY + 34.f, DoorW, MyName.IsEmpty() ? FString(TEXT("Sans nom")) : MyName, BSMenuDraw::Strong(22.f, MyName.IsEmpty() ? Dim : Ink)); }
	if (!bNamePad) { BSMenuDraw::Section(C, DoorX, FieldY - 26.f, DoorW, FString(TEXT("Rejoindre un ami"))); }
	if (Page.Find(TEXT("address")) == nullptr && !bNamePad)
	{
		// Pavé : l'adresse se relit en s'écrivant. Connexion en cours : une adresse publique reste masquée
		const bool bClear = bTyping || !IsSecret();
		Still({DoorX, FieldY, DoorW, 56.f}, bClear ? Written() : Masked(), DoorNote(), bTyping);
	}
	if (View.Stage == EBSMenuOnlineStage::Joining)
	{
		C.Text(DoorX, JoinY + 112.f, FString(TEXT("Connexion à l'hôte…")), BSMenuDraw::Body(22.f, Ink));
		PaintSweep(C, DoorX, JoinY + 134.f, DoorW);
		if (!Local.Key.IsEmpty()) { PaintNotice(C, DoorX, JoinY + 160.f, DoorW); } // annulation sans réponse
	}
	else
	{
		PaintNotice(C, DoorX, bKeypad && bTyping ? JoinY + 298.f : JoinY + 94.f, DoorW);
	}
	if (const FBSMenuItem* Host = Page.Find(TEXT("host")))
	{
		// Cadre au repos : sans lui, l'entrée se lirait comme un titre
		C.Box(Host->Rect, InkGround.WithA(0.4f * (1.f - Host->Glow)));
		C.Frame(Host->Rect, 1.f, Steel.WithA(0.2f * (1.f - Host->Glow)));
	}
	if (!(bKeypad && bTyping) && View.Stage == EBSMenuOnlineStage::Offline) { PaintFound(C); }
	DrawItems(C);
}

void FBSMenuOnline::PaintFound(IBSMenuCanvas& C) const
{
	using namespace BSMenuOnlineDetail;
	const float W = FMath::Min(Width - 72.f - FoundX, 640.f);
	const float Top = FoundTop + (View.ResumeS > 0 ? 62.f + 78.f : 0.f);
	// Voile sous la colonne : le portail du décor est clair juste derrière ces textes
	float Low = Top + (View.bSearching ? 122.f : 76.f);
	for (const FBSMenuItem& It : Page.Items) { if (It.Id.StartsWith(TEXT("found:"))) { Low = FMath::Max(Low, It.Rect.Bottom()); } }
	C.Box({FoundX - 24.f, FoundTop - 48.f, W + 48.f, Low + 24.f - (FoundTop - 48.f)}, InkGround.WithA(0.66f));
	if (View.ResumeS > 0) { BSMenuDraw::Section(C, FoundX, FoundTop - 16.f, W, FString(TEXT("Ta place est gardée"))); }
	BSMenuDraw::Section(C, FoundX, Top - 16.f, W, FString(TEXT("Salons sur ton réseau")));
	if (View.Found.Num() == 0)
	{
		C.Paragraph(FoundX, Top + 34.f, W, FString(View.bSearching ? TEXT("Aucun pour l'instant. Quand un ami en ouvre un chez toi, il apparaît ici tout seul.") : TEXT("La recherche n'a pas pu démarrer. Le code marche quand même.")), BSMenuDraw::Body(22.f, Soft), 30.f, 3);
		if (View.bSearching) { PaintSweep(C, FoundX, Top + 104.f, W); }
		return;
	}
	for (const FBSMenuItem& It : Page.Items)
	{
		if (!It.Id.StartsWith(TEXT("found:"))) { continue; }
		const FString Where = Tail(It.Id, 6);
		const FBSMenuOnlineFound* Host = nullptr;
		for (const FBSMenuOnlineFound& One : View.Found) { if (One.Address == Where) { Host = &One; } }
		if (Host == nullptr) { continue; }
		const bool bOpen = Host->Why.IsEmpty();
		const FBSMenuRect& R = It.Rect;
		C.Box(R, InkGround.WithA(0.72f));
		C.Box(R, Steel.WithA(0.03f + 0.13f * It.Glow + 0.12f * It.Press));
		C.Frame(R, 1.f, (It.Glow > 0.5f ? SteelLight : Steel).WithA((bOpen ? 0.34f : 0.16f) + 0.5f * It.Glow));
		if (bOpen) { C.Box({R.X, R.Y, 4.f, R.H}, SteelLight.WithA(0.9f)); }
		const FString State = bOpen ? FString::FromInt(Host->Players) + TEXT(" sur ") + FString::FromInt(Host->MaxPlayers)
			: FString(Host->Why == FString(TEXT("full")) ? TEXT("Complet") : Host->Why == FString(TEXT("playing")) ? TEXT("En partie") : TEXT("Autre version"));
		const FBSMenuTextStyle StateStyle = bOpen ? BSMenuDraw::Number(24.f, Ink) : BSMenuDraw::Body(22.f, Dim);
		const float Room = R.W - 72.f - C.TextWidth(State, StateStyle);
		const FString Name = BSMenuOnline::CleanName(Host->Name);
		C.TextFit(R.X + 24.f, R.Y + 34.f, R.W - 48.f, Name.IsEmpty() ? FString(TEXT("Salon sans nom")) : Name, BSMenuDraw::Strong(26.f, bOpen ? Ink : Soft), 22.f);
		FString Mode;
		for (const FBSMenuChoice& One : Catalog.Modes) { if (One.Id == Host->Mode) { Mode = One.Label; } }
		if (Host->Mode == Catalog.Versus.Id) { Mode = Catalog.Versus.Label; }
		C.TextFit(R.X + 24.f, R.Y + 64.f, Room, Mode, BSMenuDraw::Body(22.f, bOpen ? Soft : Dim), 22.f);
		C.Text(R.Right() - 24.f, R.Y + 64.f, State, StateStyle.Aligned(EBSMenuAlign::Right));
	}
}

void FBSMenuOnline::PaintHero(IBSMenuCanvas& C) const
{
	using namespace BSMenuOnlineDetail;
	const float A = BSMenuDraw::Ease(StepT, 0.05f, 0.3f);
	{
		const FBSMenuLayer Layer(C, A, -24.f * (1.f - A));
		C.Text(72.f, 118.f, FString(TEXT("Choix du héros")), BSMenuDraw::Title(52.f));
		const FString Count = FString::FromInt(View.Players.Num()) + FString(TEXT(" sur ")) + FString::FromInt(View.MaxPlayers);
		C.Text(72.f, 158.f, FString(View.bHost ? TEXT("Ton salon") : TEXT("Salon rejoint")) + FString(TEXT("  ·  joueurs : ")) + Count, BSMenuDraw::Body(22.f, Soft));
		if (!View.bHost)
		{
			const FString News = ChangeText();
			const float Lit = Env.bPhotosensitive ? 0.f : 1.f - BSMenuDraw::Ease(ChangedT, 0.2f, LitS);
			if (!News.IsEmpty()) { C.Gradient({56.f, 169.f, 480.f, 34.f}, true, {{0.f, SteelLight.WithA(0.1f + 0.18f * Lit)}, {1.f, SteelLight.WithA(0.f)}}); }
			C.TextFit(72.f, 192.f, 510.f, News.IsEmpty() ? Setup() : News, News.IsEmpty() ? BSMenuDraw::Body(22.f, SteelLight) : BSMenuDraw::Strong(22.f, Ink), 22.f);
		}
		else if (IsAlone())
		{
			C.Text(72.f, 192.f, FString(TEXT("Le code à donner à tes amis est à l'étape suivante.")), BSMenuDraw::Body(22.f, Dim));
		}
		if (View.Notice.Key == FString(TEXT("status.back_in_lobby")))
		{
			C.Paragraph(72.f, 226.f, 460.f, FString(View.bHost ? TEXT("Partie finie. Change de héros si tu veux, puis relance.") : TEXT("Partie finie. Change de héros si tu veux, puis redis-toi prêt.")), BSMenuDraw::Body(22.f, Dim), 29.f, 3);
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

FBSMenuRect FBSMenuOnline::RowRect(int32 Row) const
{
	const float W = BSMenuHeroStage::SetupWidth(Width);
	const float Step = HasBench() ? 42.f : 50.f;
	return {Width - 72.f - W, (HasBench() ? 558.f : 566.f) + Step * static_cast<float>(Row), W, Step - 2.f};
}

void FBSMenuOnline::PaintBenchRow(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuItem* Item) const
{
	using namespace BSMenuTint;
	const float Glow = Item != nullptr ? Item->Glow : 0.f;
	const FBSMenuBench Sheet = Bench();
	const int32 Stamps = Sheet.Kept();
	C.Box({R.X, R.Bottom() - 1.f, R.W, 1.f}, Steel.WithA(0.12f));
	C.Box(R, Steel.WithA(0.14f * Glow));
	C.Box({R.X, R.Y, 3.f, R.H}, SteelLight.WithA(Glow));
	const float Y = R.Y + R.H * 0.5f + 7.f;
	C.Text(R.X + 24.f, Y, FString(TEXT("Épreuves")), BSMenuDraw::Body(22.f, Glow > 0.5f ? Ink : Soft));
	const FBSMenuRect Track = BSMenuDraw::SliderTrack(R);
	const FString Said = Item != nullptr ? Item->Label : Sheet.Tally();
	C.TextFit(Track.X + Track.W * 0.5f, Y, Track.W, Said, BSMenuDraw::Strong(22.f, Stamps > 0 ? SteelLight : (Item != nullptr && Item->bEnabled ? Ink : Dim)).Aligned(EBSMenuAlign::Center), 18.f);
	// Les poinçons déjà frappés, à lire d'un coup d'œil sans ouvrir la feuille
	for (int32 I = 0; I < FMath::Min(Stamps, 12); ++I) { BSMenuDraw::Punch(C, {R.X + 138.f + 14.f * static_cast<float>(I), R.Y + R.H * 0.5f}, 20.f, 1.f); }
	// Elle s'ouvre : une flèche au bout, là où les autres lignes se règlent sur place
	if (Item != nullptr && Item->bEnabled) { C.Text(R.Right() - 24.f, Y, FString(TEXT("›")), BSMenuDraw::Strong(26.f, Glow > 0.5f ? Ink : Soft).Aligned(EBSMenuAlign::Right)); }
}

FBSMenuRect FBSMenuOnline::SlotRect(int32 Slot) const
{
	constexpr float Gap = 8.f;
	const float W = BSMenuHeroStage::SetupWidth(Width);
	if (IsVersus())
	{
		// Chacun à côté de son allié : J1 et J3, « contre », J2 et J4
		const int32 Row = Slot > 4 ? Slot - 1 : (Slot % 2 != 0 ? Slot / 2 : 1 + Slot / 2);
		constexpr float H = (366.f - 2.f * Gap - BSMenuOnlineDetail::VersusGap) / 4.f;
		return {Width - 72.f - W, 144.f + (H + Gap) * static_cast<float>(Row) + (Row > 1 ? BSMenuOnlineDetail::VersusGap - Gap : 0.f), W, H};
	}
	const float RowH = (366.f - Gap * static_cast<float>(View.MaxPlayers - 1)) / static_cast<float>(FMath::Max(View.MaxPlayers, 4));
	return {Width - 72.f - W, 144.f + (RowH + Gap) * static_cast<float>(Slot - 1), W, RowH};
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
		C.Text(R.X + 24.f, Mid + 7.f, SlotTag(Slot), BSMenuDraw::Number(22.f, Dim.WithA(0.7f)));
		C.Text(R.X + R.H + 24.f, Mid + 7.f, FString(IsVersus() ? TEXT("Place libre, tenue par un bot") : TEXT("Place libre")), BSMenuDraw::Body(22.f, Dim));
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
	const FBSMenuItem* const Line = Page.Find(FString(TEXT("player:")) + FString::FromInt(Slot));
	const float Glow = Line != nullptr ? Line->Glow : 0.f;
	if (Glow > 0.f)
	{
		C.Box(R, Steel.WithA(0.12f * Glow));
		C.Frame(R, 1.f, SteelLight.WithA(0.8f * Glow));
	}
	FString State = Slot == 1 ? T(TEXT("lobby.state.host")) : (bLocked ? FString(TEXT("PRÊT")) : T(TEXT("lobby.state.choosing")));
	const bool bOffer = Glow > 0.5f || KickSlots.Contains(Slot);
	if (bOffer) { State = KickSlots.Contains(Slot) ? TEXT("Retrait…") : TEXT("Retirer du salon"); }
	const FBSMenuTextStyle StateStyle = bOffer ? BSMenuDraw::Strong(22.f, Ink) : BSMenuDraw::Label(22.f, bLocked ? SteelLight : Dim);
	const float StateW = C.TextWidth(State, StateStyle);
	const FBSMenuTextStyle Name = BSMenuDraw::Title(33.f, Ink.WithA(bLocked ? 1.f : 0.78f));
	const FString Hero = H != nullptr ? H->Name : FString(TEXT("Héros inconnu"));
	const FString Person = BSMenuOnline::CleanName(P->Name);
	const float Room = R.Right() - 24.f - StateW - 24.f - NameX - 64.f;
	const FString Aside = bMe ? T(TEXT("lobby.you")) : (P->bBot ? FString(TEXT("bot")) : FString());
	if (Person.IsEmpty())
	{
		C.TextFit(NameX, Mid + 10.f, Room, Hero, Name, 24.f);
		C.Text(NameX + FMath::Min(C.TextWidth(Hero, Name), Room) + 14.f, Mid + 9.f, Aside, BSMenuDraw::Body(22.f, Dim));
	}
	else
	{
		// Le joueur d'abord, à sa couleur ; son héros dessous
		const FBSMenuTextStyle Who = BSMenuDraw::Strong(26.f, Mine);
		C.TextFit(NameX, Mid - 6.f, Room, Person, Who, 22.f);
		C.Text(NameX + FMath::Min(C.TextWidth(Person, Who), Room) + 14.f, Mid - 6.f, Aside, BSMenuDraw::Body(22.f, Dim));
		C.TextFit(NameX, Mid + 26.f, Room, Hero, BSMenuDraw::Title(27.f, Ink.WithA(bLocked ? 0.95f : 0.75f)), 22.f);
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
	const FBSMenuItem* const Show = Page.Find(TEXT("show"));
	BSMenuDraw::Section(C, X, 790.f, Show != nullptr ? W - 310.f : W, FString(TEXT("À donner à tes amis")));
	if (Show != nullptr)
	{
		C.Box(Show->Rect, Steel.WithA(0.14f * Show->Glow));
		C.Frame(Show->Rect, 1.f, SteelLight.WithA(0.7f * Show->Glow));
		C.Text(Show->Rect.Right() - 12.f, Show->Rect.Y + 27.f, Show->Label, BSMenuDraw::Body(22.f, Show->Glow > 0.5f ? Ink : Soft).Aligned(EBSMenuAlign::Right));
	}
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
		const bool bLead = R.X <= X + 1.f;
		const bool bJust = Copied == Item.Given() && CopiedT < CopiedS;
		C.Box(R, InkGround.WithA(0.72f));
		C.Box(R, Steel.WithA(0.03f + 0.13f * It.Glow + 0.12f * It.Press));
		C.Frame(R, 1.f, (It.Glow > 0.5f ? SteelLight : Steel).WithA(0.24f + 0.55f * It.Glow));
		C.TextFit(R.X + 14.f, R.Y + (bLead ? 36.f : 31.f), R.W - 24.f, BSMenuOnline::Shown(Item, bReveal && It.bEnabled), BSMenuDraw::Number(bLead ? 34.f : 22.f, It.bEnabled ? Ink : Dim.WithA(0.6f)), 22.f);
		const TCHAR* Where = Item.Reach == EBSMenuOnlineReach::Local ? TEXT("Même réseau")
			: (Item.Reach == EBSMenuOnlineReach::Tunnel ? TEXT("Réseau privé") : (It.bEnabled ? TEXT("Par Internet") : TEXT("Internet injoignable")));
		const FString Under = bJust ? FString(TEXT("Copié")) : (It.bEnabled && It.Glow > 0.5f ? FString(Item.Code.IsEmpty() ? TEXT("Copier l'adresse") : TEXT("Copier le code")) : FString(Where));
		C.TextFit(R.X + 14.f, R.Y + (bLead ? 63.f : 60.f), R.W - 24.f, Under, BSMenuDraw::Body(22.f, bJust ? SteelLight : Soft), 22.f);
	}
	if (View.Addresses.Num() == 0)
	{
		C.Paragraph(X, 830.f, W, T(TEXT("net.lobby.share_none")), BSMenuDraw::Body(22.f, Soft), 29.f, 2);
		return;
	}
	// Sur un code : de quoi le dicter au téléphone sans confondre B, D et P
	if (Page.FocusId().StartsWith(TEXT("address:")))
	{
		for (int32 I = 0; I < View.Addresses.Num(); ++I)
		{
			const FBSMenuOnlineAddress& On = View.Addresses[I];
			if (!(Tail(Page.FocusId(), 8) == FString::FromInt(I)) || On.Code.IsEmpty()) { continue; }
			const bool bSeen = On.Reach != EBSMenuOnlineReach::Public || bReveal;
			C.Paragraph(X, 908.f, W, bSeen ? FString(TEXT("À dicter : ")) + BSNetCode::Spoken(On.Code) + TEXT(".") : FString(TEXT("Il contient l'adresse de ta box. Copie-le sans le montrer, ou affiche-le pour le dicter.")), BSMenuDraw::Body(22.f, Ink), 28.f, 2);
			return;
		}
	}
	// Ce qui marche et ce qui ne marche pas, sans promettre un relais que le jeu n'a pas
	static const TCHAR* const NatText[][2] = {{TEXT("searching"), TEXT("Ouverture du port sur ta box… Sur ton réseau, tes amis te voient déjà.")},
		{TEXT("open"), TEXT("Port ouvert sur ta box : ce code marche par Internet. Sur ton réseau, ton salon s'affiche sans code.")},
		{TEXT("cgnat"), TEXT("Par Internet, impossible : ton opérateur partage ton adresse. Il faut Tailscale ou ZeroTier chez chacun.")},
		{TEXT("double_nat"), TEXT("Par Internet, impossible : deux box se suivent. Il faut Tailscale ou ZeroTier chez chacun.")},
		{TEXT("no_upnp"), TEXT("Sur ton réseau seulement. Par Internet, ouvre le port UDP sur ta box, ou prenez tous Tailscale ou ZeroTier.")},
		{TEXT("failed"), TEXT("Sur ton réseau seulement. Par Internet, ouvre le port UDP sur ta box, ou prenez tous Tailscale ou ZeroTier.")}};
	for (const auto& Line : NatText)
	{
		if (View.Nat == FString(Line[0])) { C.Paragraph(X, 908.f, W, FString(Line[1]), BSMenuDraw::Body(22.f, Soft), 28.f, 2); }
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
	if (bBench)
	{
		Bench().Paint(C, Page, Time);
		return;
	}
	const float W = BSMenuHeroStage::SetupWidth(C.Width());
	const float X = C.Width() - 72.f - W;
	C.Text(X, 118.f, FString(IsVersus() ? TEXT("Les deux camps") : TEXT("L'équipe")), BSMenuDraw::Title(52.f));
	FString Count = FString::FromInt(View.Players.Num()) + FString(TEXT(" / ")) + FString::FromInt(View.MaxPlayers);
	C.Text(X + W, 116.f, Count, BSMenuDraw::Number(28.f, Soft).Aligned(EBSMenuAlign::Right));
	if (View.bHost && !IsAlone() && View.Notice.Key == FString(TEXT("status.back_in_lobby")))
	{
		C.Text(X + W - 90.f, 115.f, FString(TEXT("Partie finie, l'équipe est toujours là.")), BSMenuDraw::Body(22.f, Soft).Aligned(EBSMenuAlign::Right));
	}
	if (!View.bHost && View.PingMs >= 0)
	{
		const bool bSlow = View.PingMs >= SlowPing;
		C.Text(X + W - 90.f, 115.f, FString(bSlow ? TEXT("Liaison lente, ") : TEXT("Liaison ")) + FString::FromInt(View.PingMs) + FString(TEXT(" ms")),
			BSMenuDraw::Body(22.f, bSlow ? Copper : Dim).Aligned(EBSMenuAlign::Right));
	}
	for (int32 Slot = 1; Slot <= View.MaxPlayers; ++Slot)
	{
		PaintSlot(C, SlotRect(Slot), Slot);
	}
	if (IsVersus()) { BSMenuDraw::Section(C, X, SlotRect(2).Y - 14.f, W, FString(TEXT("Contre"))); }
	BSMenuDraw::Section(C, X, HasBench() ? 542.f : 550.f, W, FString(TEXT("La partie")));
	const TArray<FString> Rows = {FString(TEXT("mode")), FString(TEXT("difficulty")), FString(TEXT("map"))};
	FString Row = IsVersus() ? TEXT("mode") : TEXT("map"); // au Débordement, qui joue avec qui passe d'abord
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		if (Page.FocusId() == Rows[I]) { Row = Rows[I]; }
		if (Page.Find(Rows[I]) == nullptr)
		{
			// Invité, ou lancement en cours : mêmes lignes, sans flèches
			const FBSMenuChoice* Now = Chosen(Rows[I]);
			const FBSMenuRect R = RowRect(I);
			C.Box({R.X, R.Bottom() - 1.f, R.W, 1.f}, Steel.WithA(0.12f));
			if (RowAge[I] < LitS)
			{
				// Changé par l'hôte : la ligne reste éclairée le temps d'être vue, puis s'éteint
				const float Lit = 1.f - BSMenuDraw::Ease(RowAge[I], LitS - 0.5f, 0.5f);
				C.Box(R, SteelLight.WithA(0.16f * Lit));
				C.Box({R.X, R.Y, 3.f, R.H}, SteelLight.WithA(Lit));
			}
			C.Text(R.X + 24.f, R.Y + R.H * 0.5f + 7.f, T(FString(TEXT("menu.")) + Rows[I]), BSMenuDraw::Body(22.f, Soft));
			const FBSMenuRect Track = BSMenuDraw::SliderTrack(R);
			C.Text(Track.X + Track.W * 0.5f, R.Y + R.H * 0.5f + 7.f, Now != nullptr ? Now->Label : FString(), BSMenuDraw::Strong(22.f).Aligned(EBSMenuAlign::Center));
		}
	}
	if (HasBench())
	{
		const FBSMenuRect R = RowRect(3);
		if (RowAge[3] < LitS) { C.Box(R, SteelLight.WithA(0.16f * (1.f - BSMenuDraw::Ease(RowAge[3], LitS - 0.5f, 0.5f)))); }
		PaintBenchRow(C, R, Page.Find(TEXT("bench")));
	}
	// Un invité lit toujours les épreuves qu'il va subir ; l'hôte, quand il est sur leur ligne
	const FString Trials = HasBench() && (!View.bHost || Page.FocusId() == FString(TEXT("bench"))) ? Bench().Names() : FString();
	if (const FString News = ChangeText(); !News.IsEmpty())
	{
		C.TextFit(X + 24.f, HasBench() ? 750.f : 746.f, W - 48.f, News, BSMenuDraw::Strong(22.f, SteelLight), 22.f);
	}
	else if (!Trials.IsEmpty())
	{
		C.TextFit(X + 24.f, 750.f, W - 48.f, Trials, BSMenuDraw::Body(22.f, Soft), 18.f);
	}
	else if (const FBSMenuChoice* Now = Chosen(Row))
	{
		C.TextFit(X + 24.f, HasBench() ? 750.f : 746.f, W - 48.f, Now->Sub, BSMenuDraw::Body(22.f, Dim), 20.f);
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
		C.Text(X, 908.f, FString(TEXT("L'hôte lance la partie quand toute l'équipe a choisi.")), BSMenuDraw::Body(22.f, Soft));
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
			bTyping && !bKeypad && !bNaming ? T(TEXT("net.connect")) : T(TEXT("menu.hint_confirm"))) - 28.f;
	}
	X = BSMenuDraw::KeyHintRight(C, X, Y, BackKey, bHeroStep || View.Stage == EBSMenuOnlineStage::Loading ? T(TEXT("net.cancel")) : (View.Stage == EBSMenuOnlineStage::Joining ? T(TEXT("confirm.cancel")) : (InLobby() && !View.bHost && !bBench ? FString(TEXT("Changer de héros")) : T(TEXT("menu.back"))))) - 28.f;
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
	OverS = NewSeconds > 0.f ? 0.f : OverS;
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
	if (LeavingS > 0.f || HasEnded())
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

void FBSMenuReconnect::Fail(const FString& Why, bool bInHostLeft)
{
	if (HasEnded()) { return; }
	bHostLeft = bInHostLeft;
	// Départ déjà demandé par le joueur : rien à lui apprendre, il part tout de suite
	EndedT = LeavingS > 0.f ? BSMenuOnlineDetail::ReasonS : 0.f;
	Reason = LeavingS > 0.f ? FString(TEXT("Retour à l'accueil…")) : Why;
	Confirm.bOpen = false;
	Sound(EBSMenuSound::Refuse);
	Rebuild();
}

void FBSMenuReconnect::OnTick(float Dt)
{
	if (HasEnded())
	{
		EndedT += Dt;
		if (EndedT >= BSMenuOnlineDetail::ReasonS && !bSentHome)
		{
			bSentHome = true;
			Emit(TEXT("home"));
		}
		return;
	}
	Seconds = FMath::Max(Seconds - Dt, 0.f);
	OverS = Seconds > 0.f ? 0.f : OverS + Dt;
	// Durée jamais donnée : une minute, pour ne pas attendre sans fin
	if (OverS > (Total > 0.f ? BSMenuOnlineDetail::GraceS : 60.f) && LeavingS <= 0.f)
	{
		Emit(FString(BSMenuOnline::Prefix()) + FString(TEXT("give_up")));
		Fail(FString(TEXT("Le délai est passé, ta place est libérée. Tes gains sont gardés.")));
		return;
	}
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
	if (Time < 0.5f || LeavingS > 0.f || HasEnded())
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
	C.Text(Mid, 452.f, FString(bHostLeft ? TEXT("Partie terminée") : TEXT("Connexion perdue")), BSMenuDraw::Title(60.f).Aligned(EBSMenuAlign::Center));
	const int32 Left = ShownSeconds();
	if (HasEnded())
	{
		C.TextFit(Mid, 510.f, FMath::Min(W - 160.f, 1100.f), Reason, BSMenuDraw::Body(24.f, Ink).Aligned(EBSMenuAlign::Center), 22.f);
		C.Text(Mid, 560.f, FString(TEXT("Retour à l'accueil…")), BSMenuDraw::Body(22.f, Soft).Aligned(EBSMenuAlign::Center));
		return;
	}
	C.Text(Mid, 500.f, LeavingS > 0.f ? FString(TEXT("Retour à l'accueil…")) : Left > 0 ? FString(TEXT("Reconnexion à l'hôte. Ta place est gardée encore ")) + FString::FromInt(Left) + FString(TEXT(" s.")) : FString(TEXT("Reconnexion à l'hôte…")),
		BSMenuDraw::Body(22.f, Soft).Aligned(EBSMenuAlign::Center));
	const float BarW = 520.f;
	const float K = Total > 0.f ? FMath::Clamp(Seconds / Total, 0.f, 1.f) : 0.f;
	C.Box({Mid - BarW * 0.5f, 536.f, BarW, 4.f}, Steel.WithA(0.2f));
	C.Box({Mid - BarW * 0.5f * K, 536.f, BarW * K, 4.f}, SteelLight);
	DrawItems(C);
}

namespace BSMenuOnlineNote
{
	/** Quelques mots sur une bande fondue, sous les annonces et au-dessus du viseur. */
	void Band(IBSMenuCanvas& C, const FString& Text, float Size)
	{
		using namespace BSMenuTint;
		const float W = C.Width();
		constexpr float Y = 330.f; // sous les annonces, au-dessus du viseur
		const auto Strip = [&C, W](float Top, float H, float Share)
		{
			const FBSMenuColor Full = InkGround.WithA(0.72f * Share);
			C.Gradient({W * 0.5f - 300.f, Top, 600.f, H}, true, {{0.f, InkGround.WithA(0.f)}, {0.3f, Full}, {0.7f, Full}, {1.f, InkGround.WithA(0.f)}});
		};
		Strip(Y, 62.f, 1.f);
		for (int32 I = 0; I < 8; ++I)
		{
			// Bords fondus, comme l'écran de reconnexion
			const float Share = 1.f - (static_cast<float>(I) + 0.5f) / 8.f;
			Strip(Y - 3.f * static_cast<float>(I + 1), 3.f, Share * Share);
			Strip(Y + 62.f + 3.f * static_cast<float>(I), 3.f, Share * Share);
		}
		C.Text(W * 0.5f, Y + 44.f, Text, BSMenuDraw::Title(Size).Aligned(EBSMenuAlign::Center));
	}
}

void BSMenuOnline::PaintBack(IBSMenuCanvas& C, float T, bool bReduceMotion)
{
	if (T < 0.f || T >= BackS) { return; }
	const float W = C.Width();
	// Le voile de la coupure se lève d'abord : le combat est déjà rendu au joueur
	C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, 0.4f * (1.f - BSMenuDraw::Ease(T, 0.f, 0.25f))});
	const FBSMenuLayer Layer(C, bReduceMotion ? 1.f : 1.f - BSMenuDraw::Ease(T, BackS - 0.35f, 0.35f));
	BSMenuOnlineNote::Band(C, FString(TEXT("Reconnecté")), 40.f);
}

void BSMenuOnline::PaintNote(IBSMenuCanvas& C, float T, const FString& Text, bool bReduceMotion)
{
	if (T < 0.f || T >= NoteS || Text.IsEmpty()) { return; }
	const FBSMenuLayer Layer(C, bReduceMotion ? 1.f : BSMenuDraw::Ease(T, 0.f, 0.12f) * (1.f - BSMenuDraw::Ease(T, NoteS - 0.35f, 0.35f)));
	BSMenuOnlineNote::Band(C, Text, 32.f);
}
