#pragma once

// Salon 2 contre 2 du Débordement, « Veillée d'armes » (portage de `pvp_lobby_model.gd`, `pvp_lobby_screen.gd`,
// `pvp_fuse.gd`) : quatre emplacements, un héros chacun, et la mèche qu'on allume en maintenant la touche.
// Sans moteur ; le décor 3D derrière est posé par ABSPvpLobbyStage, qui lit l'état de cet écran.

#include "CoreMinimal.h"
#include "PvP/BSPvpCanvas.h"
#include "PvP/BSPvpConfig.h"
#include "PvP/BSPvpEnd.h"

/** Héros tel que le salon le montre (rempli depuis FBSMenuCatalog). */
struct BESTSLAYER_API FBSPvpHeroCard
{
	FString Id;
	FString Name;
	FString Role;
	/** Portrait (assets/ui) et zone du buste, en fractions ; vide : initiale du nom. */
	FString Art;
	FBSMenuRect Bust{0.f, 0.f, 1.f, 1.f};
	/** Débloqué pour le joueur local (les bots jouent tous les héros). */
	bool bPlayable = true;
	/** Le même détouré à mi-corps (Data/heros), et sa largeur sur sa hauteur. */
	FString Cut = FString();
	float CutRatio = 0.9f;
};

/** Un joueur de la partie à lancer. */
struct BESTSLAYER_API FBSPvpSeat
{
	int32 Slot = 0;
	FString HeroId;
	bool bLocal = false;
	bool bBot = true;
};

/** Règles pures du salon. Emplacements 1 et 3 contre 2 et 4 ; le joueur local est en 1. */
namespace BSPvpLobbyModel
{
	/** Choix « aléatoire » d'un bot. */
	inline FString Random() { return FString(TEXT("random")); }
	/** Choix possibles : héros débloqués pour le joueur local, aléatoire puis tous les héros pour un bot. */
	BESTSLAYER_API TArray<FString> Options(int32 Slot, const TArray<FString>& Heroes, const TArray<FString>& Playable);
	BESTSLAYER_API FString Cycle(const FString& Current, int32 Slot, int32 Step, const TArray<FString>& Heroes, const TArray<FString>& Playable);
	/** Joueurs de la partie : les « aléatoire » tirés d'après la graine, parmi les héros pas encore pris tant qu'il en reste. */
	BESTSLAYER_API TArray<FBSPvpSeat> Resolve(const TArray<FString>& Choices, int64 Seed, const TArray<FString>& Heroes);
	/** Choix écrits dans une adresse de carte : « fantassin,random,severe,random ». */
	BESTSLAYER_API FString Join(const TArray<FString>& Choices);
	/** Relit Join ; vide si le compte n'est pas de quatre ou si un héros est inconnu. */
	BESTSLAYER_API TArray<FString> Read(const FString& Text, const TArray<FString>& Heroes);
	/**
	 * Partie en ligne : People, emplacements tenus par des joueurs (« 1,3 ») ; Mine, celui de cette machine. Les autres sont à
	 * des bots. Faux, sans rien toucher, si People est illisible ou si Mine n'y est pas.
	 */
	BESTSLAYER_API bool Hold(TArray<FBSPvpSeat>& Seats, const FString& People, int32 Mine);
	/** Tirage stable d'une machine à l'autre. */
	BESTSLAYER_API int32 Pick(int64 Seed, int32 Slot, int32 Count);
}

/** Réglages (`hud.json > pvp_menus > lobby`). */
struct BESTSLAYER_API FBSPvpLobbyConfig
{
	float TitlePx = 60.f, KickerPx = 16.f, RulePx = 21.f, WhoPx = 15.f, NamePx = 56.f, NameSmallPx = 42.f, RolePx = 19.f, LabelPx = 18.f;
	float BustPx = 48.f, MarginPx = 64.f, HoldS = 0.8f, FuseW = 720.f, TeamPx = 20.f;
	/** Durée du plan de lancement (stage.ignite_s). */
	float IgniteS = 0.9f;
	/** Bleu : ma colonne ; rouge : les adversaires (choix de Juan David, 2026-12-19). */
	FBSMenuColor Mine = FBSMenuColor::Hex(0x4F8FDA);
	FBSMenuColor Theirs = FBSMenuColor::Hex(0xC8463C);
	static FBSPvpLobbyConfig Load(const IBSPvpNumbers& Hud);
};

/** État, touches et dessin du salon. */
class BESTSLAYER_API FBSPvpLobby
{
public:
	/** Ordre du parcours : mes deux emplacements, les deux adverses, « Lancer », « Retour ». */
	enum : int32 { FocusLaunch = 4, FocusBack = 5 };

	/** Choices vide : LocalHero et trois bots aléatoires ; sinon le salon rouvre tel quel (emplacements 1 à 4). */
	FBSPvpLobby(const FBSPvpLobbyConfig& InCfg, const FBSMenuTexts& InTexts, const TArray<FBSPvpHeroCard>& InHeroes, const FString& LocalHero,
		int64 InSeed, const TArray<FString>& InChoices = TArray<FString>());

	/** bMotion faux (caméras de cinéma coupées) : le plan de lancement dure 0,25 s. bPhotosensitive : éclair léger. */
	void SetComfort(bool bInMotion, bool bInPhotosensitive) { bMotion = bInMotion; bPhoto = bInPhotosensitive; }
	void SetPad(bool bInPad) { bPad = bInPad; }

	void Update(float Dt);
	void Draw(IBSPvpCanvas& C) const;

	// Touches
	/** Haut (−1), bas (1). */
	void MoveFocus(int32 Step);
	/** Gauche (−1), droite (1) : change le héros, ou passe de « Lancer » à « Retour ». */
	void Side(int32 Step);
	/** Entrée / A enfoncée ou relâchée. bStart : Start, qui vise toujours « Lancer ». */
	void Accept(bool bPressed, bool bStart = false);
	/** Échap / B. */
	void Cancel();
	void Cycle(int32 Slot, int32 Step);

	/** Souris : élément sous le pointeur (0 à 5, −1 : aucun). */
	int32 ItemAt(const IBSPvpCanvas& C, const FBSMenuPoint& P) const;
	void Hover(int32 Item) { if (Item >= 0 && !bIgniting) { Focus = Item; } }
	/** Clic : ce visage, héros d'avant (chevron gauche) ou suivant sur une plaque ; maintien sur la mèche. */
	void Click(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed);

	/** Plan de lancement fini : la partie peut s'ouvrir. */
	bool IsLaunched() const { return bLaunched; }
	bool IsClosed() const { return bClosed; }
	bool IsIgniting() const { return bIgniting; }
	/** Avancée de la mèche, 0 à 1. */
	float GetHold() const { return Hold; }
	int32 GetFocus() const { return Focus; }
	/** Emplacement mis en avant dans le décor (1 si aucun). */
	int32 FocusedSlot() const { return Focus < 4 ? SlotOf(Focus) : 1; }
	/** Joueurs que « Lancer » envoie maintenant. */
	TArray<FBSPvpSeat> Seats() const;
	/** Vrai : bot encore tiré au sort, à montrer en silhouette. */
	bool IsHidden(int32 Slot) const { return Choices[Slot - 1] == BSPvpLobbyModel::Random() && !bIgniting; }
	/** Choix bruts des emplacements 1 à 4 (« random » compris), pour rouvrir le salon. */
	const TArray<FString>& GetChoices() const { return Choices; }
	TArray<FString> TakeSounds();

	/** Zone cliquable de la plaque ouverte, telle que dessinée : un visage (Hero), ou le chevron gauche (Hero vide). */
	struct FSpot
	{
		FBSMenuRect Rect;
		FString Hero;
	};
	const TArray<FSpot>& GetSpots() const { return Spots; }

	FBSMenuRect PlateRect(float W, int32 Item) const;
	FBSMenuRect FuseRect(float W) const;
	FBSMenuRect BackRect(const IBSPvpCanvas& C) const;
	static int32 SlotOf(int32 Item) { return Item == 0 ? 1 : (Item == 1 ? 3 : (Item == 2 ? 2 : 4)); }

private:
	const FBSPvpHeroCard* CardOf(const FString& Id) const;
	void DrawColumn(IBSPvpCanvas& C, bool bRight) const;
	void DrawPlate(IBSPvpCanvas& C, int32 Item) const;
	void DrawFuse(IBSPvpCanvas& C) const;

	FBSPvpLobbyConfig Cfg;
	const FBSMenuTexts* Texts;
	TArray<FBSPvpHeroCard> Heroes;
	TArray<FString> Ids;
	TArray<FString> Playable;
	TArray<FString> Choices;
	int64 Seed = 0;
	int32 Focus = FocusLaunch;
	float Hold = 0.f;
	float FuseTick = 0.f;
	float IgniteAge = 0.f;
	float TimeS = 0.f;
	bool bHolding = false;
	bool bIgniting = false;
	bool bLaunched = false;
	bool bClosed = false;
	bool bPad = false;
	bool bMotion = true;
	bool bPhoto = false;
	TArray<FString> Sounds;
	/** Relevées à chaque dessin : la place des visages dépend de la largeur du nom. */
	mutable TArray<FSpot> Spots;
};
