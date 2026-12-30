#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuBench.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuPage.h"

/**
 * Coop en ligne : porte d'entrée (ouvrir ou rejoindre), salon (choix du héros, puis équipe et réglages), et écran de
 * reconnexion. SANS moteur et SANS réseau : le réseau remplit FBSMenuOnlineView et répond aux demandes de l'écran
 * (lobby_select_screen.gd, net_lobby_panel.gd, reconnect_overlay.gd).
 */
enum class EBSMenuOnlineStage : uint8
{
	/** Aucune liaison : l'écran propose d'ouvrir ou de rejoindre. */
	Offline,
	Joining,
	Lobby,
	Loading,
	/** Partie en cours : l'écran se ferme, et la pause ne fige plus le monde. */
	Playing
};

/** D'où une adresse de l'hôte peut être jointe. */
enum class EBSMenuOnlineReach : uint8 { Local, Tunnel, Public };

struct FBSMenuOnlineAddress
{
	/** « 192.168.1.20:24680 ». */
	FString Text;
	EBSMenuOnlineReach Reach = EBSMenuOnlineReach::Local;
	/** Code à donner à la place de l'adresse (« K7MP-4R2X ») ; vide : l'adresse se donne telle quelle. */
	FString Code = FString();
	const FString& Given() const { return Code.IsEmpty() ? Text : Code; }
};

/** Salon vu sur le réseau local. */
struct FBSMenuOnlineFound
{
	FString Address;
	/** Nom de l'hôte ; vide : il n'en a pas choisi. */
	FString Name;
	FString Mode;
	int32 Players = 1;
	int32 MaxPlayers = 4;
	/** Pourquoi il ne peut pas être rejoint : « full », « playing », « old_me », « old_host », « files » ; vide : il peut. */
	FString Why;
};

/** Valeur d'un texte de fr.po : « {guest} » → Value. */
struct FBSMenuOnlineArg
{
	FString Name;
	FString Value;
};

/** Message du réseau. Key : clé de fr.po sans « net. » (« refuse.full », « fail.connect_timeout », « notice.host_left »). */
struct FBSMenuOnlineNotice
{
	FString Key;
	TArray<FBSMenuOnlineArg> Args;
	/** À augmenter à chaque message : le même échec deux fois de suite est bien une nouvelle réponse. */
	int32 Serial = 0;
};

struct FBSMenuOnlinePlayer
{
	/** Emplacement, à partir de 1 (l'hôte). */
	int32 Slot = 1;
	/** Nom choisi par le joueur ; vide : « J2 ». */
	FString Name;
	FString Hero;
	/** Héros verrouillé ; l'hôte l'est toujours. */
	bool bReady = false;
	bool bBot = false;
};

/** Tout ce que l'écran montre de la session. */
struct FBSMenuOnlineView
{
	EBSMenuOnlineStage Stage = EBSMenuOnlineStage::Offline;
	bool bHost = false;
	int32 MySlot = 1;
	int32 MaxPlayers = 4;
	TArray<FBSMenuOnlinePlayer> Players;
	FString Mode;
	FString Difficulty;
	FString Map;
	/** Épreuves du Banc d'épreuve choisies par l'hôte. */
	TArray<FString> Trials;
	/** Choix jouables en ligne ; vide : tous ceux du catalogue qui ne sont pas verrouillés. */
	TArray<FString> Modes;
	TArray<FString> Maps;
	/** Hôte : tous les invités sont prêts. */
	bool bCanStart = false;
	/** Hôte : adresses à donner, et état de l'ouverture du port (« searching », « open », « cgnat »… ; vide : rien à dire). */
	TArray<FBSMenuOnlineAddress> Addresses;
	FString Nat;
	/** Invité : aller et retour vers l'hôte (ms ; négatif : pas encore mesuré). */
	int32 PingMs = -1;
	/** Salons du réseau local ; bSearching : la recherche tourne. */
	TArray<FBSMenuOnlineFound> Found;
	bool bSearching = false;
	/** Partie quittée par une coupure : secondes pendant lesquelles sa place est encore gardée (0 : aucune), et son adresse. */
	int32 ResumeS = 0;
	FString ResumeAddress;
	/** Adresse en cours de connexion, ou dernière utilisée (préremplit le champ). */
	FString Address;
	/** Nom de ce joueur, gardé d'une fois sur l'autre (préremplit le champ). */
	FString Name;
	FBSMenuOnlineNotice Notice;
};

namespace BSMenuOnline
{
	/** Préfixe des demandes destinées au réseau. */
	inline const TCHAR* Prefix() { return TEXT("online."); }
	/** Remplace « {nom} » par sa valeur. */
	BESTSLAYER_API FString Fill(const FString& Template, const TArray<FBSMenuOnlineArg>& Args);
	/** Phrase d'un message (vide sans message). */
	BESTSLAYER_API FString NoticeText(const FBSMenuTexts& Texts, const FBSMenuOnlineNotice& Notice);
	/** Le message annonce un échec (refus, liaison impossible), et pas une simple nouvelle. */
	BESTSLAYER_API bool IsFailure(const FBSMenuOnlineNotice& Notice);
	/** Adresse montrée à l'écran : une adresse publique reste masquée tant que l'hôte ne la demande pas. */
	BESTSLAYER_API FString Shown(const FBSMenuOnlineAddress& Address, bool bRevealed);
	BESTSLAYER_API const FBSMenuOnlinePlayer* PlayerAt(const FBSMenuOnlineView& View, int32 Slot);
	/** Nom de joueur propre : une ligne, sans blanc au bord, 24 caractères au plus. À appliquer aussi à ce que le réseau reçoit. */
	BESTSLAYER_API FString CleanName(const FString& Text);
	/** « Léa », ou « J2 » sans nom. */
	BESTSLAYER_API FString NameOf(const FBSMenuOnlinePlayer& Player);
	/** Durée de « Reconnecté », par-dessus la partie qui a repris. */
	constexpr float BackS = 1.1f;
	/** Retour de la liaison : le voile se lève et le mot s'efface ; ne prend aucune commande. T : secondes depuis le retour. */
	BESTSLAYER_API void PaintBack(IBSMenuCanvas& C, float T, bool bReduceMotion);
	/** Durée d'un mot dit en pleine partie : le temps de le lire sans quitter le combat des yeux. */
	constexpr float NoteS = 3.2f;
	/** Mot dit en pleine partie, sans voile, au même endroit que « Reconnecté ». */
	BESTSLAYER_API void PaintNote(IBSMenuCanvas& C, float T, const FString& Text, bool bReduceMotion);
}

/**
 * Écran de la coop en ligne.
 * Demandes au réseau (Id « online.… ») : name (texte, vide permis), host, join (adresse), leave, hero (id), ready (0 ou 1), trials (« a,b »), mode, difficulty,
 * map (id), start, kick (emplacement).
 * Demandes au jeu : « copy » (texte à mettre dans le presse-papiers), « paste » (à rendre par Pasted), « close ».
 */
class BESTSLAYER_API FBSMenuOnline : public FBSMenuScreen
{
public:
	FBSMenuOnline(const FBSMenuCatalog& InCatalog, const FBSMenuOnlineView& InView);

	/** État envoyé par le réseau ; le focus, la saisie et les animations continuent. */
	void SetView(const FBSMenuOnlineView& NewView);
	const FBSMenuOnlineView& GetView() const { return View; }
	/** Le message affiché a déjà été lu (écran rouvert) : il ne revient pas. */
	void MarkRead() { bRead = true; }
	void SetHearth(const FBSMenuHearth& InHearth);
	bool IsOnBench() const { return IsOnTeam() && bBench; }
	/** Seconde étape : le héros est choisi, l'équipe et les réglages sont à l'écran. */
	bool IsOnTeam() const { return InLobby() && bTeam; }
	const FBSMenuHero& CurrentHero() const { return Catalog.Heroes[HeroIndex]; }
	const FString& GetAddress() const { return Address; }
	const FString& GetName() const { return MyName; }

	virtual void Typed(const FString& Text) override;
	/** L'adresse trouvée dans le texte collé remplace celle du champ, sans se montrer ; sans adresse, rien ne change et l'écran le dit. */
	virtual void Pasted(const FString& Text) override;
	virtual bool WantsPaste() const override { return AcceptsInput() && !Confirm.bOpen && (bTyping || Page.FocusId() == FString(TEXT("address")) || Page.FocusId() == FString(TEXT("name"))); }
	virtual bool IsTyping() const override { return bTyping; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnAdjust(const FBSMenuItem& Item, int32 Step) override;
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnBack() override;
	virtual void OnFocus(const FBSMenuItem& Item) override;
	virtual bool OnInput(EBSMenuInput In) override;
	/** Une demande est partie : rien ne bouge avant la réponse du réseau, ou un court délai. */
	virtual bool AcceptsInput() const override { return WaitS <= 0.f; }
	virtual bool IgnoresHover() const override { return bTyping && !bKeypad; }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuOnlineView View;
	/** Saisie de l'adresse, ou du nom (bNaming) ; bKeypad : pavé à l'écran, ouvert depuis une manette ; bLetters : sa page de lettres. */
	FString Address;
	FString MyName;
	bool bTyping = false;
	bool bNaming = false;
	bool bKeypad = false;
	bool bLetters = false;
	/** Pavé des 31 signes d'un code, page d'office de la manette. */
	bool bCodePad = false;
	/** Écrite au pavé de code : c'est un code, quelle que soit son allure. */
	bool bSureCode = false;
	/** Adresse publique montrée en clair, à la demande du joueur seulement. */
	bool bReveal = false;
	/** Message propre à l'écran (champ vide), avant celui du réseau. */
	FBSMenuOnlineNotice Local;
	/** Le dernier message du réseau a été lu : une nouvelle saisie ou demande le retire. */
	bool bRead = false;
	bool bTeam = false;
	/** « Ça ne marche pas ? » ouvert : les autres codes, et ce que la box permet. */
	bool bNetHelp = false;
	/** Feuille du Banc d'épreuve ouverte par-dessus l'équipe : l'hôte coche, un invité lit. */
	bool bBench = false;
	/** Foyer de ce joueur : ce que les poinçons lui ouvriraient, à lui. */
	FBSMenuHearth Hearth;
	bool bCombos = false;
	int32 HeroIndex = 0;
	int32 LastHeroIndex = -1;
	float HeroT = 1.f;
	/** ≥ 0 : héros regardé, annoncé à l'équipe quand le défilement s'arrête. */
	float TellHeroT = -1.f;
	/** Héros demandés, pas encore confirmés, dans l'ordre : les réponses en retard ne ramènent pas la liste en arrière. */
	TArray<FString> AskedHeroes;
	float AskedHeroS = 0.f;
	float WaitS = 0.f;
	/** Demande sans réponse (« host », « join », « ready », « start », « leave », « unready ») ; gardée après l'attente : partir l'annule d'abord. */
	FString Pending;
	float StepT = 0.f;
	float Slide = 0.f;
	/** Secondes depuis le dernier changement de chaque place (entrée, héros, prêt). */
	TArray<float> SlotAge;
	/** Adresse copiée, et depuis quand. */
	FString Copied;
	float CopiedT = 0.f;
	/** Invité : réglage changé par l'hôte (« la carte »), et depuis quand ; secondes de chaque ligne (mode, difficulté, carte, épreuves). */
	FString Changed;
	float ChangedT = 0.f;
	float RowAge[4] = {100.f, 100.f, 100.f, 100.f};
	/** Avis affiché au salon depuis ce temps. */
	float NoticeT = 0.f;
	/** Joueur dont le retrait est demandé (0 : aucun), et depuis quand. */
	TArray<int32> KickSlots;
	float KickT = 0.f;
	/** Joueur visé par la question « Retirer… ? ». */
	int32 AskedKick = 0;

	bool InLobby() const { return View.Stage == EBSMenuOnlineStage::Lobby || View.Stage == EBSMenuOnlineStage::Loading; }
	bool IsAlone() const { return View.Players.Num() <= 1; }
	void Ask(const FString& Id, const FString& Arg = FString()) { Emit(FString(BSMenuOnline::Prefix()) + Id, Arg); }
	void GoTeam(bool bNext);
	void ShowHero(int32 Index, bool bTell);
	void TellHero();
	/** Name : nom de l'attente, quand ce n'est pas celui de la demande. */
	void AskAndWait(const FString& Id, const FString& Arg = FString(), const TCHAR* Name = nullptr);
	bool IsWaiting(const TCHAR* Id) const { return WaitS > 0.f && Pending == FString(Id); }
	/** Adresses montrées (3 au plus) : une par portée d'abord. */
	TArray<int32> SharedAddresses() const;
	void PaintSweep(IBSMenuCanvas& C, float X, float Y, float W) const;
	/** Direct par Internet impossible (box derrière une autre, ou adresse partagée par l'opérateur). */
	bool IsPublicDead() const { return View.Nat == FString(TEXT("cgnat")) || View.Nat == FString(TEXT("double_nat")); }
	void Type(bool bOn, bool bName = false);
	/** Fin de saisie : un nom changé part au réseau. */
	void StopTyping();
	FString& Edited() { return bNaming ? MyName : Address; }
	void Dismiss();
	void Say(const TCHAR* Key, const FString& Value = FString());
	/** Changement récent de l'hôte, en toutes lettres ; vide : rien à dire. */
	FString ChangeText() const;
	void BuildKeypad(TArray<FBSMenuItem>& Out) const;
	void Join();
	void AskLeave();
	const FBSMenuOnlineNotice& ShownNotice() const { return Local.Key.IsEmpty() && !bRead ? View.Notice : Local; }
	/** « Partie complète · Normal · Cour des Astres ». */
	FString Setup() const;
	TArray<const FBSMenuChoice*> Offered(const FString& Row) const;
	const FBSMenuChoice* Chosen(const FString& Row) const;
	FBSMenuBench Bench() const;
	/** Le Banc se montre dans ce salon ; bOpen : ce joueur peut en ouvrir la feuille. */
	bool HasBench() const { return !IsVersus() && Catalog.Trials.Num() > 0 && Hearth.bOn; }
	bool CanBench() const { return HasBench() && (View.bHost ? Hearth.bWon : View.Trials.Num() > 0); }
	void GoBench(bool bOpen);
	void PaintBenchRow(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuItem* Item) const;
	/** Lignes « mode, difficulté, carte », puis le Banc : plus serrées quand il est là. */
	FBSMenuRect RowRect(int32 Row) const;
	/** Débordement choisi : difficulté et carte vont avec. */
	bool IsVersus() const;
	FBSMenuColor SlotColor(int32 Slot) const;

	/** Un code s'écrit en majuscules avec son tiret ; une adresse reste comme tapée. */
	FString Written() const;
	/** Clé de la faute, vide si l'adresse est utilisable. */
	FString WrongAddress() const;
	/** À masquer hors saisie : adresse publique, ou code qui en contient une, même mal recopié. */
	bool IsSecret() const;
	/** À la place de l'adresse, ou du code, d'un hôte sur Internet. */
	FString Masked() const;
	void BuildFound(TArray<FBSMenuItem>& Out) const;
	void PaintFound(IBSMenuCanvas& C) const;
	void JoinFound(const FString& Where);
	FString DoorNote() const { return BS_TR("Son code, comme K7MP-4R2X, ou son adresse IP"); }
	void BuildDoor(TArray<FBSMenuItem>& Out) const;
	void BuildHero(TArray<FBSMenuItem>& Out) const;
	void BuildTeam(TArray<FBSMenuItem>& Out) const;
	void PaintDoor(IBSMenuCanvas& C) const;
	void PaintHall(IBSMenuCanvas& C) const;
	void PaintHero(IBSMenuCanvas& C) const;
	void PaintTeam(IBSMenuCanvas& C) const;
	FBSMenuRect SlotRect(int32 Slot) const;
	void PaintSlot(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Slot) const;
	void PaintShare(IBSMenuCanvas& C, float X, float W) const;
	void PaintNotice(IBSMenuCanvas& C, float X, float Y, float W) const;
	void PaintHints(IBSMenuCanvas& C) const;
};

/**
 * Liaison perdue avec l'hôte (reconnect_overlay.gd) : le temps qu'il reste pour revenir, par-dessus la partie.
 * Se ferme seul au retour de la liaison. Sans retour possible (hôte parti, délai passé), dit pourquoi puis demande « home ».
 * Demandes : « online.give_up », « home ».
 */
class BESTSLAYER_API FBSMenuReconnect : public FBSMenuScreen
{
public:
	explicit FBSMenuReconnect(const FBSMenuTexts& InTexts) : FBSMenuScreen(InTexts) {}
	/** Secondes laissées par l'hôte avant d'abandonner la place. */
	void SetSeconds(float NewSeconds);
	int32 ShownSeconds() const { return FMath::Max(FMath::CeilToInt(Seconds - 0.001f), 0); }
	/** Plus de retour possible : la phrase s'affiche un instant, puis l'écran ramène à l'accueil. bInHostLeft : l'hôte a quitté, ce n'est pas une panne. */
	void Fail(const FString& Why, bool bInHostLeft = false);
	bool HasEnded() const { return EndedT >= 0.f; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem&) override { OnBack(); }
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnBack() override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	float Seconds = 0.f;
	/** Délai de départ : la barre se vide de ce temps-là. */
	float Total = 0.f;
	bool bPadShown = false;
	/** > 0 : départ demandé, l'écran attend que le jeu quitte la partie. */
	float LeavingS = 0.f;
	/** Secondes passées après la fin du délai. */
	float OverS = 0.f;
	/** ≥ 0 : la partie est perdue pour ce joueur, depuis ce temps. */
	float EndedT = -1.f;
	bool bSentHome = false;
	/** L'hôte est parti de lui-même : rien n'est « perdu », la partie est finie. */
	bool bHostLeft = false;
	FString Reason;
	FString Stakes() const;
};
