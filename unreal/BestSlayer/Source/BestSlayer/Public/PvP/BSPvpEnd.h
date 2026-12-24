#pragma once

// Écran de fin du Débordement (portage de `pvp_end_model.gd` et `pvp_end_screen.gd`) : résultat, raison, les deux
// équipes côte à côte, trois boutons. Sans moteur : dessin par IBSPvpCanvas, touches par des appels.

#include "CoreMinimal.h"
#include "PvP/BSPvpCanvas.h"
#include "PvP/BSPvpConfig.h"
#include "PvP/BSPvpMatch.h"
#include "UI/Menus/BSMenuTexts.h"

/** Résultat vu du poste. */
enum class EBSPvpEndResult : uint8 { Won, Lost, Draw };

/** Colonnes chiffrées d'un joueur, dans l'ordre affiché. */
enum class EBSPvpEndColumn : uint8 { HeroDamage, Kos, Deaths, FanalDamage, Kills, Count };

/** Un joueur au tableau de fin. */
struct BESTSLAYER_API FBSPvpEndPlayer
{
	static constexpr int32 Columns = static_cast<int32>(EBSPvpEndColumn::Count);
	int32 Slot = 0;
	FString Name;
	bool bLocal = false;
	bool bBot = false;
	int32 Values[Columns] = {0, 0, 0, 0, 0};
	/** Meilleure valeur de la colonne, toutes équipes confondues. */
	bool bBest[Columns] = {false, false, false, false, false};
};

/** Une équipe au tableau de fin ; la mienne est la première. */
struct BESTSLAYER_API FBSPvpEndTeam
{
	bool bWon = false;
	float Fanal = 0.f;
	FString FanalText;
	int32 Spent = 0;
	int32 Sends = 0;
	int32 Bosses = 0;
	TArray<FBSPvpEndPlayer> Players;
};

/** Bilan d'une partie. */
struct BESTSLAYER_API FBSPvpEndData
{
	EBSPvpEndResult Result = EBSPvpEndResult::Draw;
	/** « fanal », « timeout », « abandoned »… (FBSPvpMatch::GetEndReason). */
	FString ReasonId;
	bool bSudden = false;
	float TimeS = 0.f;
	FBSPvpEndTeam Teams[2];
	bool CanReplay() const { return ReasonId != TEXT("abandon") && ReasonId != TEXT("abandoned"); }
};

/** Règles pures du bilan. */
namespace BSPvpEndModel
{
	BESTSLAYER_API EBSPvpEndResult ResultFor(EBSPvpWinner Winner, EBSPvpTeam Local);
	BESTSLAYER_API FString TitleKey(EBSPvpEndResult Result);
	BESTSLAYER_API FString ReasonKey(EBSPvpEndResult Result, const FString& Reason);
	/** Pourcentages des deux Fanaux : jamais « 0 » s'il reste des PV, une décimale si les entiers se confondent. */
	BESTSLAYER_API void FanalTexts(float RatioA, float RatioB, FString& OutA, FString& OutB);
	/** Marque la meilleure valeur de chaque colonne ; K.O. subis : la plus basse. Colonne toute à 0 : aucune. */
	BESTSLAYER_API void MarkBest(TArray<FBSPvpEndPlayer>& Players);
	/** Nom et monstres tués viennent de l'appelant (Players), le reste de la partie. */
	BESTSLAYER_API FBSPvpEndData Gather(const FBSPvpMatch& Match, const TArray<FBSPvpEndPlayer>& Players, int32 LocalSlot);
	/** Ralenti de fin de partie : vitesse du monde, durée réelle (s). */
	inline constexpr float SlowK = 0.3f;
	inline constexpr float SlowS = 1.5f;
	/** Attente réelle avant l'écran (s) : au moins DelayS ; Fanal abattu, sa chute entière (CollapseS, ralenti compris) et un souffle. */
	BESTSLAYER_API float OpenDelay(const FString& Reason, float DelayS, float CollapseS);
	/** Boutons actifs : verrou passé et calme depuis le dernier appui, ou délai maximal atteint. */
	BESTSLAYER_API bool Unlocked(float Age, float SincePress, float Lock, float Quiet, float MaxLock);
}

/** Réglages (`hud.json > pvp_menus > end`, `end_screen_lock*`). */
struct BESTSLAYER_API FBSPvpEndConfig
{
	float DelayS = 2.f, FadeS = 0.4f, TitleRisePx = 12.f, PanelsDelayS = 0.25f, VeilAlpha = 0.9f;
	float TitlePx = 96.f, ReasonPx = 26.f, TeamPx = 26.f, FanalPx = 22.f, GaugeH = 8.f, RowPx = 20.f, LabelPx = 18.f;
	float PanelW = 720.f, ColW = 84.f, ColGapPx = 10.f, TeamGapPx = 32.f, GapPx = 18.f, HintGapPx = 36.f, ButtonW = 300.f, ButtonH = 58.f;
	/** Couleurs des équipes en partie (pvp.json). */
	FBSMenuColor Ally = FBSMenuColor::Hex(0xBCD0E6), Enemy = FBSMenuColor::Hex(0xE8A25A);
	float LockS = 0.8f, LockQuietS = 0.35f, LockMaxS = 2.5f;
	FString SoundWon = TEXT("victory"), SoundLost = TEXT("pvp_defeat"), SoundDraw = TEXT("pvp_draw");
	static FBSPvpEndConfig Load(const IBSPvpNumbers& Hud);
};

/** Demande du joueur. */
enum class EBSPvpEndAnswer : uint8 { None, Replay, Lobby, Menu };

/** Un héros de la scène de fin : son signe d'équipe et son nom, au-dessus de sa tête. */
struct BESTSLAYER_API FBSPvpEndName
{
	/** X depuis le centre de l'image, Y depuis le haut (base 1080p). */
	FBSMenuPoint At;
	FString Name;
	bool bMine = false;
	bool bLocal = false;
};

/** État et dessin de l'écran de fin. */
class BESTSLAYER_API FBSPvpEndScreen
{
public:
	FBSPvpEndScreen(const FBSPvpEndConfig& InCfg, const FBSMenuTexts& InTexts, const FBSPvpEndData& InData);

	void Update(float Dt);
	void Draw(IBSPvpCanvas& C) const;

	/** Tout appui, avant son effet : pendant le verrou, il le prolonge. */
	void AnyPress();
	void Move(int32 Step);
	void Confirm() { Choose(Focus); }
	/** Échap / B : retour à l'accueil. */
	void Cancel();
	/** Souris : bouton sous le pointeur (−1 : aucun). */
	int32 ButtonAt(const IBSPvpCanvas& C, const FBSMenuPoint& P) const;
	void Hover(int32 Button) { if (Button >= 0 && bUnlocked) { Focus = Button; } }
	void Choose(int32 Button);
	void SetPad(bool bInPad) { bPad = bInPad; }
	/** Une scène est derrière (ABSPvpEndStage) : des dégradés sous les textes au lieu du voile. */
	void SetStaged(bool bInStaged) { bStaged = bInStaged; }
	/** Tableau après TableS de scène nue ; un appui le fait venir tout de suite. */
	void HoldTable(float TableS) { TableAt = TableS; }
	/** Titre et noms après TitleS : la scène se lit d'abord seule. */
	void HoldTitle(float TitleS) { TitleAt = TitleS; }
	/** L'appelant a déjà laissé passer DelayS (chute du Fanal) : l'écran paraît maintenant. */
	void OpenNow() { Age = 0.f; }
	/** Part du tableau entrée (0 à 1). */
	float TableK() const;
	void SetNames(const TArray<FBSPvpEndName>& InNames) { Names = InNames; }

	bool IsUnlocked() const { return bUnlocked; }
	/** Une seule réponse par écran. */
	EBSPvpEndAnswer GetAnswer() const { return Answer; }
	/** Son du résultat, une fois, quand l'écran apparaît ; vide sinon. */
	FString TakeSound();
	const FBSPvpEndData& GetData() const { return Data; }
	FBSMenuRect ButtonRect(const IBSPvpCanvas& C, int32 Button) const;

private:
	struct FButton { EBSPvpEndAnswer Id; FString Text; };
	struct FPlaces { float Left = 0.f, TitleW = 0.f, Panels = 0.f, PanelH = 0.f, PanelW = 0.f, Buttons = 0.f, Hints = 0.f; };
	FPlaces Places(const IBSPvpCanvas& C) const;
	void DrawBackdrop(IBSPvpCanvas& C, const FPlaces& P) const;
	/** Résultat, raison et durée, à gauche des héros. */
	void DrawHeading(IBSPvpCanvas& C, const FPlaces& P, float K) const;
	void DrawNames(IBSPvpCanvas& C) const;
	void DrawTeam(IBSPvpCanvas& C, const FBSMenuRect& R, int32 Side) const;
	float RowH(const FBSPvpEndPlayer& P) const;
	FString Who(const FBSPvpEndPlayer& P) const;

	FBSPvpEndConfig Cfg;
	const FBSMenuTexts* Texts;
	FBSPvpEndData Data;
	TArray<FButton> Buttons;
	float Age = 0.f;
	float SincePress = 1.0e9f;
	int32 Focus = 0;
	bool bUnlocked = false;
	/** Entrée du tableau (s après l'ouverture) ; négatif : panels_delay_s. */
	float TableAt = -1.f;
	/** Entrée du titre et des noms (s après l'ouverture). */
	float TitleAt = 0.f;
	/** Appui pendant le verrou : le tableau viendra dès qu'il se lève. */
	bool bHurry = false;
	TArray<FBSPvpEndName> Names;
	bool bPad = false;
	bool bStaged = false;
	bool bSoundDue = true;
	EBSPvpEndAnswer Answer = EBSPvpEndAnswer::None;
};
