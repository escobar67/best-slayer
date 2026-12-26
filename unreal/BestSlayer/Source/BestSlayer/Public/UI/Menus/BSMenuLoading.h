#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuHome.h"

class FBSFlatJson;

/** Réglages du passage d'un écran à l'autre (`hud.json > loading_screen`). */
struct BESTSLAYER_API FBSMenuLoadTuning
{
	/** Durée minimale de l'écran de chargement une fois montré : jamais un éclair de texte illisible. */
	float MinShowS = 1.6f;
	float FadeInS = 0.2f;
	float FadeOutS = 0.45f;
	/** Images laissées au nouveau monde avant de le découvrir (le premier rendu est le plus lourd). */
	int32 SettleFrames = 4;
	float TipSeconds = 5.f;
	int32 TipCount = 9;
	float MaxShowS = 120.f;
	/** Un chargement plus court reste un simple fondu ; au-delà, l'écran de chargement apparaît. */
	float RevealAfterS = 1.f;

	void Load(const FBSFlatJson& Hud);
};

/** Ce que l'écran de chargement montre : la destination. */
struct FBSMenuLoadCard
{
	/** Image d'assets/ui, plein écran. */
	FString Art;
	FString Title;
	/** « Sévère  ·  Partie complète  ·  Normal ». */
	FString Sub;
	/** Vrai : montré tout de suite (lancer une partie) ; faux : seulement si le chargement dure. */
	bool bShowNow = false;
	/** Première astuce (1 à TipCount) : hasard d'affichage, choisi par l'appelant. */
	int32 FirstTip = 1;
	bool bReduceMotion = false;
	/** Départ vers une partie à vagues : la leçon de LastFoe y a sa place, pas au retour à l'accueil. */
	bool bRun = false;
	/** Ce qui a fini la dernière partie perdue (« tireur ») : sa leçon passe avant les astuces. Vide : astuces seules. */
	FString LastFoe;
};

/**
 * Passage d'une carte à l'autre, sans moteur : fondu au noir, ouverture, écran de chargement si l'attente dure, puis fondu
 * d'arrivée. Les temps passés à Paint sont absolus : pendant que le chargement bloque le jeu, un autre fil peut continuer
 * de dessiner, l'image ne se fige jamais.
 *
 *   Pass.Start(Card, Now); … à chaque image : if (Pass.Tick(Now)) { ouvrir la carte } ; carte prête : Pass.Arrive(Now)
 */
class BESTSLAYER_API FBSMenuPassage
{
public:
	enum class EStage : uint8 { Idle, Cover, Load, Settle, Reveal };

	FBSMenuLoadTuning Tuning;

	void Start(const FBSMenuLoadCard& InCard, double Now);
	/** Une image du jeu. Vrai une seule fois : l'écran est couvert et dessiné, la nouvelle carte peut s'ouvrir. */
	bool Tick(double Now);
	/** La nouvelle carte est ouverte et a démarré. */
	void Arrive(double Now);

	/** La nouvelle carte charge encore ses modèles, sons et effets : le voile attend. Share : part faite (0 à 1), négative si inconnue. */
	void Hold(bool bInHeld, float InShare) { bHeld = bInHeld; LoadShare = InShare; }

	EStage GetStage() const { return Stage; }
	bool IsActive() const { return Stage != EStage::Idle; }
	/** L'écran d'où l'on part est encore dessous : toute autre demande de départ est ignorée. */
	bool IsLeaving() const { return Stage == EStage::Cover || Stage == EStage::Load; }
	/** Opacité du voile (0 à 1). */
	float Veil(double Now) const;
	/** Opacité du contenu de l'écran de chargement (0 à 1), sur le voile. */
	float CardAlpha(double Now) const;
	/** Astuce montrée (1 à TipCount), et son opacité. */
	int32 Tip(double Now, float& OutAlpha) const;
	/** Portraits que ce passage peut montrer, à charger avant de partir. */
	TArray<FString> Faces() const;
	void Paint(IBSMenuCanvas& C, const FBSMenuTexts& Texts, double Now) const;

private:
	/** Portrait de l'astuce de ce tour ; vide : elle ne parle d'aucun ennemi. */
	FString FaceAt(int32 Turn) const;

	FBSMenuLoadCard Card;
	EStage Stage = EStage::Idle;
	double StartAt = 0.0;
	double LastTick = 0.0;
	/** Instant où le contenu apparaît ; négatif : jamais. */
	double CardAt = -1.0;
	/** Images dessinées depuis que l'écran est couvert, puis depuis l'arrivée. */
	int32 Frames = 0;
	/** Temps de jeu écoulé dans l'étape, par pas bornés : une image longue n'avale pas un fondu. */
	float StageT = 0.f;
	bool bHeld = false;
	float LoadShare = -1.f;
};

namespace BSMenuLoading
{
	/** Carte de chargement d'une partie : son arène, le héros, le mode et la difficulté. */
	BESTSLAYER_API FBSMenuLoadCard ForLaunch(const FBSMenuCatalog& Catalog, const FBSMenuLaunch& Launch, const FString& HeroId);
	/** Astuce propre à Unreal (la Frappe au rebond) : elle sort quand `reglages/hud.json > loading_screen.tip_count` l'atteint. */
	constexpr int32 ReboundTip = 10;
	/** Suivante, propre à Unreal aussi : le verrouillage de cible. */
	constexpr int32 LockTip = 11;
	/** Une astuce par ennemi, à la suite, son portrait à côté. */
	constexpr int32 FoeTip = 12;
	constexpr int32 LastTip = 21;
	/** La leçon de Card.LastFoe, rendue par FBSMenuPassage::Tip à la place de la première astuce. */
	constexpr int32 FoeLesson = 100;
	/** Ligne d'une astuce ; Kind : « tip » (le conseil) ou « quip » (la petite phrase). */
	BESTSLAYER_API FString TipLine(const FBSMenuTexts& Texts, const TCHAR* Kind, int32 No);
	/** L'ennemi dont parle une astuce (« tank ») ; vide pour les autres. */
	BESTSLAYER_API FString FoeOf(int32 No);
	/** Astuce à montrer d'abord, tirée par Roll : une qui se lit en un coup d'œil, l'écran peut ne durer que MinShowS. */
	BESTSLAYER_API int32 QuickTip(const FBSMenuTexts& Texts, int32 TipCount, int32 Roll);
	/** Retour à l'accueil ou au parvis : la peinture du jeu et le nom du lieu. */
	BESTSLAYER_API FBSMenuLoadCard ForPlace(const FString& Title);
}
