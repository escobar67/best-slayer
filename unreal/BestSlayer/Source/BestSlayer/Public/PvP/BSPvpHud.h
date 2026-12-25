#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpCanvas.h"
#include "PvP/BSPvpMatch.h"
#include "UI/Menus/BSMenuTexts.h"

/**
 * HUD du Débordement, sans moteur (portage de `debordement_hud.gd`, `pvp_hud_model.gd`, `pvp_message_feed.gd` et
 * `pvp_guide_model.gd` ; GDD multijoueur-pvp.md D2, D5, D6). FBSPvpHud suit la partie et tient l'état affiché ;
 * BSPvpHudView le dessine. Affichage seul : il n'agit sur la partie que par RequestSend et ConfirmSend.
 */

/** Zone de messages à l'écran (`messages.zones`). */
struct BESTSLAYER_API FBSPvpZoneConfig
{
	FString Name;
	int32 MaxVisible = 1;
	int32 MaxPending = 2;
	float TopPx = 200.f;
	float BottomPx = 152.f;
	float LeftPx = 58.f;
	float RightPx = 20.f;
	float TitlePx = 24.f;
	float SubPx = 18.f;
	float LinePx = 40.f;
	float WidthPx = 900.f;
};

/** Genre de message (`messages.kinds`). */
struct BESTSLAYER_API FBSPvpKindConfig
{
	FString Name;
	FString Zone;
	int32 Priority = 0;
	float Seconds = 2.5f;
};

/** Consigne de première partie (`guide.hints`). */
struct BESTSLAYER_API FBSPvpHintConfig
{
	FString Id;
	FString When;
	FString Text;
	float AfterS = 0.f;
	float At = 1.f;
	float Seconds = 0.f;
};

/** Réglages `hud.json > pvp_hud` (px à 1080p). */
struct BESTSLAYER_API FBSPvpHudConfig
{
	FBSPvpPalette Pal;
	float TopPx = 16.f;
	float VeilAlpha = 0.35f;
	struct FGauge
	{
		float WidthPx = 280.f, GapPx = 150.f, ShapePx = 26.f, ValuePx = 30.f, BarTopPx = 38.f, BarHPx = 26.f, NotchHPx = 16.f;
		float HitFlashS = 0.3f, OverPulseHz = 2.f, WarnRatio = 0.75f, BeatRatio = 0.9f, BeatHz = 1.f;
	} Gauge;
	struct FPlayers { float HeightPx = 28.f, GapYPx = 8.f, GapPx = 8.f, TextPx = 18.f, ShapePx = 16.f, CompactMinPx = 260.f; } Players;
	struct FClock
	{
		float SizePx = 44.f, BreachPx = 30.f, BreachOpenPx = 56.f, ClockSmallPx = 24.f, LabelPx = 20.f, IconPx = 30.f, SuddenPx = 28.f;
		float WarnPulseHz = 2.f, HeightPx = 136.f;
	} Clock;
	struct FShare { float WidthPx = 560.f, HeightPx = 14.f, TextPx = 20.f; } Share;
	struct FRancune
	{
		float AmountPx = 40.f, GainPx = 26.f;
		float GainS = 1.2f, GainRisePx = 46.f, PulseS = 0.35f, KeyPx = 18.f, WaitPx = 20.f;
	} Rancune;
	struct FCurses { float SpacingPx = 8.f, HeightPx = 30.f, TextPx = 18.f; } Curses;
	/** Menu d'envois en deux temps (`sends`, propre à Unreal) : la famille, puis l'envoi. Sans familles : une seule grille. */
	struct FMenuSize
	{
		float LeftPx = 48.f, BottomPx = 40.f, WidthPx = 696.f, CellHPx = 150.f, GapPx = 8.f, IconPx = 80.f, HeadHPx = 42.f, DetailHPx = 98.f;
		float PricePx = 28.f, NamePx = 20.f, TitlePx = 26.f, EffectPx = 20.f, KeyPx = 18.f, OpenS = 0.18f, IdleAlpha = 0.86f, WaitingAlpha = 0.65f;
	};
	struct FMenu : FMenuSize
	{
		/** Au plus quatre envois par famille : une direction de la croix chacun. */
		struct FFamily { FString Id; TArray<FString> Kinds; };
		TArray<FFamily> Families;
		/** Écran plus étroit que NarrowBelowPx (4:3) : un menu bas, qui passe sous les pieds du héros. */
		FMenuSize Narrow;
		float NarrowBelowPx = 0.f;
		const FMenuSize& At(float W) const { return W < NarrowBelowPx ? Narrow : *this; }
	} Menu;
	struct FMarkers { float HeightM = 2.55f, IconPx = 22.f, TextPx = 20.f, MarginPx = 48.f, RefreshS = 0.1f, EdgePadPx = 12.f, BarWPx = 72.f, BarHPx = 5.f; } Markers;
	struct FCompact
	{
		float BossHalfPx = 380.f, GaugeGapPx = 8.f, LeftReservePx = 300.f, GaugeMinPx = 110.f, GaugeMaxPx = 300.f, GaugeTopPx = 30.f, ShapePx = 22.f;
		float ValuePx = 24.f, BarTopPx = 30.f, BarHPx = 20.f, NotchHPx = 12.f, ShareTopPx = 136.f, LineTopPx = 158.f, LinePx = 30.f;
	} Compact;
	struct FConfirm { float WidthPx = 540.f, HeightPx = 46.f, TextPx = 22.f, KeyPx = 18.f; } Confirm;
	float FadeS = 0.35f;
	float OverflowRearmS = 12.f;
	/** Repos entre deux alertes « Votre Fanal est attaqué » (propre à Unreal, DECISIONS V-39). */
	float FanalAlertS = 10.f;
	float AnnounceSlidePxS = 400.f;
	TArray<FBSPvpZoneConfig> Zones;
	TArray<FBSPvpKindConfig> Kinds;
	bool bGuide = true;
	float GuideMinGapS = 10.f;
	float MinibossWindowS = 6.f;
	FString GuideSound;
	TArray<FBSPvpHintConfig> Hints;
	FString SendInSound;
	FString DangerSound;
	/** Un adversaire mis à terre par le joueur : gong bref (hud.json n'a pas encore cette ligne). */
	FString KoSound = TEXT("stage_start");
	float DangerRepeatS = 6.f;
	float DangerHpRatio = 0.25f;

	static FBSPvpHudConfig Load(const IBSPvpNumbers& Hud);
	const FBSPvpZoneConfig& Zone(const FString& Name) const;
};

/** Calculs purs du HUD. */
namespace BSPvpHudModel
{
	/** « m:ss ». */
	BESTSLAYER_API FString ClockText(float Seconds);
	/** Prochain envoi : le moins cher des ouverts, sinon celui qui ouvre le premier. */
	struct FNext { bool bValid = false; int32 Price = 0; FString Kind; float WaitS = 0.f; float UnlockS = 0.f; };
	BESTSLAYER_API FNext NextCost(const TArray<FBSPvpMenuEntry>& Entries, float Now);
	/** Part encore voilée du secteur d'attente (1 → 0). */
	BESTSLAYER_API float WaitRatio(const FNext& Next);
	/** Part de MES dégâts au boss commun ; 0,5 tant que personne ne l'a touché. */
	BESTSLAYER_API float BossShare(float Mine, float Theirs);
	BESTSLAYER_API int32 Cycle(int32 Index, int32 Step, int32 Count);
	/** Suffixe des clés pvp.refuse.* et pvp.tag.* ; vide si permis. */
	BESTSLAYER_API FString ReasonId(EBSPvpRefusal Reason);
	/** Secondes à côté du motif : ouverture ou recharge, sinon 0. */
	BESTSLAYER_API float ReasonWait(const FBSPvpMenuEntry& Entry, float Now);
	/** La ligne « notre moitié déborde » est due : la moitié SE MET à déborder et la dernière annonce date. */
	BESTSLAYER_API bool OverflowLineDue(bool bOver, bool bWasOver, float Now, float LastShown, float RearmS);
	/** Pastilles rangées depuis le bord extérieur, rétrécies à parts égales si elles ne tiennent pas. */
	BESTSLAYER_API TArray<FBSMenuRect> PlayersLayout(const TArray<float>& Widths, const FBSMenuRect& R, bool bFromRight, float Gap);
	BESTSLAYER_API float MarkerLeft(float CenterX, float Total, float ViewW, float Pad);
	BESTSLAYER_API float MarkerY(float Y, float Half, float StackBottom, float ViewH, float Pad);
	/** 0 calme, 1 alerte (rouge), 2 battement, 3 déborde. */
	BESTSLAYER_API int32 PressureLevel(const FBSPressureNotches& N, const FBSPvpHudConfig::FGauge& G);
}

/** Teinte d'un message : encre, allié, adversaire ou alerte. */
enum class EBSPvpTone : uint8 { Ink, Ally, Enemy, Alert };

/** Files de messages, une par zone : jamais deux messages au même endroit (`pvp_message_feed.gd`, `hud_announce_queue.gd`). */
class BESTSLAYER_API FBSPvpFeed
{
public:
	struct FEntry
	{
		FString Kind;
		FString Title;
		FString Sub;
		EBSPvpTone Tone = EBSPvpTone::Ink;
		int32 Priority = 0;
		/** Négatif : tant que l'état dure. */
		float Seconds = 2.5f;
		float Left = 2.5f;
		float Age = 0.f;
		int32 Serial = 0;
	};
	void Configure(const FBSPvpHudConfig& InCfg);
	/** Faux si le genre est inconnu ou la file pleine de plus prioritaires. Seconds > 0 remplace la durée du genre. */
	bool Push(const FString& Kind, const FString& Title, const FString& Sub = FString(), EBSPvpTone Tone = EBSPvpTone::Ink, float Seconds = 0.f);
	/** Message tenu : posé s'il manque, texte mis à jour sinon. */
	void Hold(const FString& Kind, const FString& Title, EBSPvpTone Tone);
	void RemoveKind(const FString& Kind);
	void Tick(float Dt);
	void Clear();
	const TArray<FEntry>& Lines(const FString& Zone) const;
	int32 WaitingCount(const FString& Zone) const;
	float AlphaOf(const FEntry& E) const;

private:
	struct FQueue
	{
		FString Zone;
		int32 MaxVisible = 1;
		int32 MaxPending = 0;
		TArray<FEntry> Visible;
		TArray<FEntry> Pending;
	};
	const FBSPvpKindConfig* KindOf(const FString& Kind) const;
	FQueue* QueueOf(const FString& Zone);
	static void Insert(TArray<FEntry>& List, const FEntry& E);
	static void Refill(FQueue& Q);
	TArray<FQueue> Queues;
	TArray<FBSPvpKindConfig> Kinds;
	TArray<FEntry> None;
	float FadeS = 0.35f;
	int32 NextSerial = 0;
};

/** Première partie guidée : chaque consigne une seule fois par profil (`pvp_guide_model.gd`). */
class BESTSLAYER_API FBSPvpGuide
{
public:
	struct FContext
	{
		float Clock = 0.f;
		float Pressure = 0.f;
		bool bAffordable = false, bForge = false, bBreachOpen = false, bMinibossIn = false, bBoss = false, bSudden = false, bBusy = false;
	};
	/** SeenFlags : drapeaux du profil (« pvp.debordement.<id> »). */
	void Configure(const FBSPvpHudConfig& InCfg, const TArray<FString>& SeenFlags);
	/** Consigne à montrer maintenant, ou nul ; elle est notée montrée. */
	const FBSPvpHintConfig* Tick(float Dt, const FContext& Ctx);
	static FString FlagOf(const FString& Id) { return FString(TEXT("pvp.debordement.")) + Id; }
	bool IsDone() const;

private:
	static bool Triggered(const FBSPvpHintConfig& H, const FContext& Ctx);
	TArray<FBSPvpHintConfig> Hints;
	TArray<FString> Seen;
	bool bEnabled = true;
	float MinGapS = 10.f;
	float SinceS = 1.0e9f;
};

class FBSPvpCards;

/** Ce que l'écran sait et que la partie ne sait pas (relevé par l'acteur à chaque image). */
struct BESTSLAYER_API FBSPvpHudFrame
{
	struct FPlayer
	{
		int32 Slot = 0;
		/** Nom du héros (« Fantassin »). */
		FString Name;
		/** Repère à l'écran (base 1080p), au-dessus de sa tête ; bOnScreen faux : derrière la caméra ou caché par un mur. */
		bool bOnScreen = false;
		FBSMenuPoint Screen;
	};
	int32 LocalSlot = 1;
	TArray<FPlayer> Players;
	/** Manette ou clavier : choisit le libellé des touches. */
	bool bPad = false;
	FString MenuKey = TEXT("B");
	/** Touche qui valide un envoi quand Entrée sert au héros ; vide : la touche habituelle. */
	FString SendKey;
	/** Libellés d'affixe (enemies.json > elite.affixes.<id>.label). */
	TArray<FBSPvpArg> AffixLabels;
	FString BossName;
	/** Cartes du Débordement : noms et parades des objets adverses ; nul tant que les cartes ne sont pas lues. */
	const FBSPvpCards* Cards = nullptr;
	/** Touche tenue : liste des objets adverses et de leurs parades ; et son nom à l'écran. */
	bool bFoeItems = false;
	FString FoeItemsKey = TEXT("Tab");
	float AnnounceBottom = 0.f;
	/** Direction de son Fanal vue de la caméra (rad, 0 : devant, positif : à droite) ; bFanalWay faux : inconnue. */
	bool bFanalWay = false;
	float FanalRad = 0.f;
	/** Un achat est à portée à la forge, et sa touche : la consigne de première partie en parle. */
	bool bForge = false;
	FString ForgeKey = TEXT("F");
};

/** Une ligne du menu, prête à dessiner. */
struct BESTSLAYER_API FBSPvpMenuCell
{
	FBSPvpMenuEntry Entry;
	FString Name;
	FString Effect;
	/** Motif du refus ; et secondes avant l'ouverture. */
	FString Why;
	float OpensInS = 0.f;
	TArray<FString> AffixLabels;
};

/** État affiché du HUD : suit la partie, reçoit ses évènements, répond aux touches. */
class BESTSLAYER_API FBSPvpHud
{
public:
	struct FSide
	{
		float Ratio = 1.f;
		FBSPressureNotches Notches;
		float Flash = 0.f;
	};
	struct FRosterRow { FString Name; bool bAlly = false; bool bDown = false; float Ratio = 1.f; };
	struct FMarker { FBSMenuPoint At; FString Name; bool bAlly = false; float Ratio = 1.f; };
	struct FGain { float Amount = 0.f; float Age = 0.f; };
	struct FChip { FString Kind; FString Text; };
	/** Un objet adverse : qui l'a, ce qu'il est, comment y répondre. */
	struct FFoeItem { FString Name; FString Who; FString Answer; FString Emblem; };

	FBSPvpHud(const FBSPvpHudConfig& InCfg, const FBSMenuTexts& InTexts, const FBSMenuColor& InAlly, const FBSMenuColor& InEnemy, const TArray<FString>& SeenGuides);

	/** Avance l'affichage. Events : ceux de ce pas (`FBSPvpMatch::TakeEvents`). */
	void Update(float Dt, const FBSPvpMatch& Match, const TArray<FBSPvpEvent>& Events, const FBSPvpHudFrame& Frame);

	// Touches
	void OpenMenu(bool bOpen);
	bool IsMenuOpen() const { return bMenuOpen; }
	void MoveCursor(int32 Step);
	void CycleAffix(int32 Step);
	/** Touche d'envoi : ouvre la famille choisie, puis envoie la case choisie ; ou confirme la demande d'un allié. */
	void SendSelected(FBSPvpMatch& Match);
	/** Chiffre : la famille de ce rang, puis l'envoi de ce rang. */
	void PressDigit(FBSPvpMatch& Match, int32 Index);
	/** Croix de la manette (0 gauche, 1 haut, 2 droite, 3 bas) : la famille dans cette direction, puis l'envoi ; la même direction encore l'envoie. */
	void PressWay(FBSPvpMatch& Match, int32 Way);
	/** Recule des envois aux familles ; faux : rien à reculer, le menu se ferme. */
	bool StepBack();
	void SendIndex(FBSPvpMatch& Match, int32 Index);
	/** La liste des objets adverses couvre le menu d'envois : aucune touche n'y envoie rien à l'aveugle. */
	bool IsListing() const { return FoeItemsAmount > 0.01f; }
	/** Un allié attend notre accord : Entrée / A répond, menu fermé aussi. */
	bool IsAskedByAlly(const FBSPvpMatch& Match) const;

	/** Sons à jouer depuis le dernier appel (clés d'audio.json). */
	TArray<FString> TakeSounds();
	/** Drapeaux de consignes à inscrire au profil depuis le dernier appel. */
	TArray<FString> TakeSeenGuides();

	FString Tr(const FString& Key) const { return Texts->Get(Key); }
	FString TrF(const FString& Key, const TArray<FBSPvpArg>& Args) const { return BSPvpText::Fill(Texts->Get(Key), Args); }
	/** Nom du héros de cet emplacement, vide pour le joueur local. */
	static FString NameOf(const FBSPvpHudFrame& Frame, int32 InSlot);
	FString SendName(const FString& Kind) const { return Tr(FString(TEXT("pvp.send.")) + Kind); }

	// État lu par la vue
	FBSPvpHudConfig Cfg;
	FBSMenuColor Ally;
	FBSMenuColor Enemy;
	FBSPvpFeed Feed;
	/** « Mouvements réduits » : la flèche se pose sans grandir. */
	bool bReduceMotion = false;
	/** Direction de son Fanal, recopiée de la vue : flèche des alertes qui le concernent. */
	bool bFanalWay = false;
	float FanalRad = 0.f;
	float TimeS = 0.f;
	float Clock = 0.f;
	bool bSudden = false;
	bool bBreachOpen = false;
	bool bBreachWarn = false;
	float BreachLeft = 0.f;
	int32 NextBoss = -1;
	bool bBoss = false;
	float BossShare = 0.5f;
	bool bBossTouched = false;
	/** 0 : nous, 1 : eux. */
	FSide Sides[2];
	TArray<FRosterRow> Roster;
	TArray<FMarker> Markers;
	TArray<FChip> CurseChips;
	/** Objets spéciaux de l'équipe adverse, dans l'ordre où elle les a pris. */
	TArray<FFoeItem> FoeItems;
	/** 0 : liste fermée ; 1 : ouverte. */
	float FoeItemsAmount = 0.f;
	float Rancune = 0.f;
	BSPvpHudModel::FNext Next;
	bool bAffordable = false;
	TArray<FGain> Gains;
	float Pulse = 0.f;
	/** Tous les envois, puis ceux de chaque famille (places dans Cells). */
	TArray<FBSPvpMenuCell> Cells;
	struct FFamily { FString Id; FString Name; TArray<int32> Cells; };
	TArray<FFamily> Families;
	/** Famille ouverte (−1 : on la choisit) et famille choisie. */
	int32 Family = -1;
	int32 FamilyCursor = 0;
	int32 Cursor = 0;
	/** Recharge commune à toute l'équipe (s) : elle s'écrit une fois, pas sur chaque case. */
	float TeamWaitS = 0.f;
	bool bPad = false;
	FString Affix;
	float MenuAmount = 0.f;
	float PendingLeft = 0.f;
	bool bConfirm = false;
	FString ConfirmText;
	FString ConfirmKey;
	float ConfirmRatio = 0.f;
	FString MenuKey;
	FString SendKey;
	/** Haut et bas changent l'affixe ; faux si le joueur les a réglés sur son héros : le clic de la molette les remplace. */
	bool bAffixKeys = true;
	/** Le clic de la molette est libre ; sinon, avec haut et bas déjà pris, aucune touche n'est annoncée. */
	bool bAffixClick = true;
	/** Numéros des cases ; faux si le joueur a réglé ce chiffre sur son héros. */
	bool bPickKeys[9] = {true, true, true, true, true, true, true, true, true};
	float AnnounceBottom = 0.f;
	/** Haut de la bande de cartes ouverte (FBSPvpOfferBand) ; 0 : fermée. Les messages du bas passent au-dessus. */
	float BandTop = 0.f;
	/** Haut de l'étal de la forge quand il monte sous le fil (4:3) ; 0 : le fil garde toutes ses lignes. */
	float FeedBottom = 0.f;

private:
	void OnEvent(const FBSPvpEvent& E, const FBSPvpMatch& Match, const FBSPvpHudFrame& Frame);
	void UpdateCells(const FBSPvpMatch& Match, const FBSPvpHudFrame& Frame);
	/** Désigne un envoi ; désigné une deuxième fois, il part. Chiffre et croix suivent la même règle : rien ne part d'un double appui. */
	void AimAt(FBSPvpMatch& Match, int32 Index);
	void OpenFamily(int32 Index);
	void UpdateFoeItems(float Dt, const FBSPvpMatch& Match, const FBSPvpHudFrame& Frame);
	void UpdateOverflow();
	void UpdateDanger(float Dt);
	FString AffixLabel(const FBSPvpHudFrame& Frame, const FString& Id) const;

	const FBSMenuTexts* Texts;
	FBSPvpGuide Guide;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	int32 Slot = 1;
	bool bMenuOpen = false;
	/** La croix a déjà désigné la case choisie : la même direction l'envoie. */
	bool bAimedCell = false;
	bool bOver[2] = {false, false};
	float OverShown[2] = {-1.0e9f, -1.0e9f};
	float DangerT = 0.f;
	bool bLowWarned = false;
	/** Dernière alerte « Fanal attaqué » (s). */
	float FanalAlertAt = -1000.f;
	float MinibossAt = -1.0e9f;
	float MinibossDue = -1.f;
	TArray<FString> Sounds;
	TArray<FString> SeenNow;
	struct FTaken { int32 By = 0; FString Id; int32 Count = 1; };
	TArray<FTaken> FoeTaken;
};

/** Dessin et places du HUD (portage de `pvp_top_bar.gd`, `pvp_overlay.gd`, `pvp_sends_menu.gd`). */
namespace BSPvpHudView
{
	BESTSLAYER_API void Draw(IBSPvpCanvas& C, const FBSPvpHud& Hud);
	/** « Victoire », « Défaite » ou « Égalité » : à part, car il reste seul quand le reste du HUD s'efface. */
	BESTSLAYER_API void DrawVerdict(IBSPvpCanvas& C, const FBSPvpHud& Hud);
	// Places, lues par les tests de chevauchement. Side : 0 nous, 1 eux
	BESTSLAYER_API FBSMenuRect GaugeRect(float W, const FBSPvpHud& Hud, int32 Side);
	BESTSLAYER_API FBSMenuRect PlayersRect(float W, const FBSPvpHud& Hud, int32 Side);
	BESTSLAYER_API FBSMenuRect ClockRect(float W, const FBSPvpHud& Hud);
	BESTSLAYER_API float StackBottom(float W, const FBSPvpHud& Hud);
	BESTSLAYER_API FBSMenuRect RancuneRect(float W, const FBSPvpHud& Hud);
	BESTSLAYER_API FBSMenuRect MenuBounds(float W, const FBSPvpHud& Hud);
	/** Place d'une famille, ou d'un envoi dans la famille ouverte. */
	BESTSLAYER_API FBSMenuRect MenuCell(float W, const FBSPvpHud& Hud, int32 Index);
	BESTSLAYER_API FBSMenuRect ZoneRect(const IBSPvpCanvas& C, const FBSPvpHud& Hud, const FString& Zone, int32 Row);
	BESTSLAYER_API FBSMenuRect ConfirmRect(const IBSPvpCanvas& C, const FBSPvpHud& Hud);
	/** Panneau des objets adverses, et la place de chacun. */
	BESTSLAYER_API FBSMenuRect FoeItemsRect(float W, const FBSPvpHud& Hud);
	BESTSLAYER_API FBSMenuRect FoeItemRow(float W, const FBSPvpHud& Hud, int32 Index);
}
