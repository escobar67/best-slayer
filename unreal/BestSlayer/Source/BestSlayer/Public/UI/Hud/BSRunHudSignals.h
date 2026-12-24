#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Signaux de coop à l'écran (hud_signals.gd > _process et _draw), SANS moteur ni réseau : l'appelant choisit la cible,
 * tient la liste et donne chaque point vu de la caméra ; ce code place les marques et les dessine. Rien au sol : ces
 * formes sont réservées aux attaques ennemies.
 */
enum class EBSRunHudSignal : uint8
{
	/** « Attaquez-le » : croc pointé vers le bas, cadre de quatre équerres autour du corps. */
	Enemy,
	/** Autel, marchand, portail, stèle, butin : losange évidé. */
	Object,
	/** « Par ici » : fanion planté sur le point visé. */
	Rally
};

/** Réglages de dessin (hud.json > team_signal), en pixels d'une image de 720 px de haut comme dans les données. */
struct BESTSLAYER_API FBSRunHudSignalTuning
{
	float LifetimeS = 5.f;
	float FadeS = 0.6f;
	float GlyphPx = 19.f;
	float BracketAspect = 0.8f;
	float Pop = 1.f;
	float PopS = 0.35f;
	float ShowDistanceFromM = 8.f;
	float DistanceFontPx = 17.f;
	float EdgeRadiusPx = 24.f;
	float EdgeInsetPx = 60.f;

	void Load(const FBSFlatJson& Hud);
	/** Opacité à cet âge : pleine, puis fondu sur les dernières secondes ; 0 : à retirer. */
	float AlphaAt(float AgeS) const;
};

/** Un signal posé, vu de la caméra. */
struct FBSRunHudSignalMark
{
	/** Joueur qui l'a posé (1 à 4). */
	int32 Slot = 1;
	/** Nom choisi par ce joueur ; vide : « J2 ». */
	FString Name;
	/** Numéro du signal, unique et gardé toute sa vie : sa marque glisse d'une image à l'autre au lieu de sauter. */
	int32 Id = 0;
	/** Signal posé par le joueur de cet écran : « Toi » au lieu de « J2 ». */
	bool bMine = false;
	EBSRunHudSignal Kind = EBSRunHudSignal::Rally;
	float AgeS = 0.f;
	/** Distance affichée (m). */
	float DistM = 0.f;
	/** Repère de la caméra (X devant, Y droite, Z haut ; cm) : point au-dessus de la cible, et pied de la cible. */
	FVector Anchor = FVector::ZeroVector;
	FVector Feet = FVector::ZeroVector;
};

/** Caméra de jeu : tangente du demi-angle horizontal, et tangage (degrés, positif vers le haut). */
struct FBSRunHudSignalEye
{
	float TanHalf = 1.f;
	float PitchDeg = 0.f;
	/** Ce que le HUD montre en haut au centre : aucune marque ne s'y pose. Vrais d'office : un appelant qui les oublie ne cache rien. */
	bool bBossBar = true;
	bool bBanner = true;
	/** Taille du HUD choisie par le joueur. */
	float HudScale = 1.f;
};

/** Marque placée (pixels de la base 1080). */
struct FBSRunHudSignalSpot
{
	/** Indice dans la liste reçue. */
	int32 Mark = 0;
	FBSMenuPoint At;
	/** Place qu'elle aurait seule à l'écran ; At s'en écarte pour ne rien recouvrir. */
	FBSMenuPoint Free;
	/** Côté choisi pour s'écarter (0 à 7), repris à l'image suivante. */
	int32 Side = 0;
	/** Haut de la cible, et haut de son cadre : descendu sous la barre de boss et l'annonce. */
	float HeadTop = 0.f;
	float FrameTop = 0.f;
	/** Même ennemi déjà montré par un autre joueur : place (dans la liste) de la marque commune, qui porte tous les noms ; -1 : la sienne. */
	int32 Lead = -1;
	/** Joueurs ajoutés à cette marque commune, et longueur de leurs noms. */
	int32 Mates = 0;
	int32 MateLetters = 0;
	/** Pied de la cible à l'écran ; bFeet faux : hors de vue. */
	FBSMenuPoint Feet;
	bool bFeet = false;
	/** Hors de l'image : pastille au bord, Way pointe vers la cible. */
	bool bOff = false;
	FBSMenuPoint Way;
};

namespace BSRunHudSignals
{
	/**
	 * Place les signaux encore visibles. Hors de l'image, la direction est celle du sol vue de la caméra (devant = haut),
	 * sur une ellipse un cran à l'intérieur de celle des portes ; deux marques ne se recouvrent jamais, et aucune ne se pose sur
	 * la barre de boss, une annonce ou le viseur. Before : places de l'image précédente, pour garder les mêmes côtés.
	 */
	BESTSLAYER_API TArray<FBSRunHudSignalSpot> Place(const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const FBSRunHudSignalEye& Eye, float Width,
		const TArray<FBSRunHudSignalSpot>& Before = TArray<FBSRunHudSignalSpot>(), const TArray<int32>& BeforeIds = TArray<int32>());
	/** Zones interdites : barre de boss, annonce, viseur. */
	BESTSLAYER_API TArray<FBSMenuRect> KeptClear(const FBSRunHudSignalEye& Eye, float Width);
	/** Place prise par une marque et sa légende. */
	BESTSLAYER_API FBSMenuRect Footprint(const FBSRunHudSignalSpot& Spot, const FBSRunHudSignalMark& Mark, const FBSRunHudSignalTuning& Tuning, float Width);
	/** Colors : couleur de J1 à J4 (FBSMenuCatalog::PlayerColors). */
	BESTSLAYER_API void Paint(IBSMenuCanvas& C, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning,
		const TArray<FBSMenuColor>& Colors, const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion);
	/** Même dessin à des places déjà choisies (FBSRunHudSignalGlide). */
	BESTSLAYER_API void PaintSpots(IBSMenuCanvas& C, const TArray<FBSRunHudSignalSpot>& Spots, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning,
		const TArray<FBSMenuColor>& Colors, const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion);
	/** Bas de la zone que le HUD occupe en haut au centre (base 1080) : barre de boss, annonce ; 0 sinon. */
	BESTSLAYER_API float TopTaken(const FBSRunHudSignalEye& Eye);
	/** « Toi », le nom du joueur, ou « J2 ». */
	BESTSLAYER_API FString Who(const FBSRunHudSignalMark& Mark);
	/** « J2 · 14 m », ou « J2 » tout près. */
	BESTSLAYER_API FString Caption(const FBSRunHudSignalMark& Mark, const FBSRunHudSignalTuning& Tuning);
}

/**
 * Marques d'une image à l'autre : chacune garde son côté et glisse vers sa place au lieu d'y sauter quand deux cibles se
 * croisent ou qu'une annonce arrive. À garder par le HUD : Update une fois par image, puis Paint.
 */
class BESTSLAYER_API FBSRunHudSignalGlide
{
public:
	void Update(const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const FBSRunHudSignalEye& Eye, float Width, float Dt);
	/** Marks : la liste donnée au dernier Update. */
	void Paint(IBSMenuCanvas& C, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const TArray<FBSMenuColor>& Colors,
		const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion) const;
	const TArray<FBSRunHudSignalSpot>& GetSpots() const { return Shown; }

private:
	/** Écart gardé entre la place libre d'une marque et la place montrée. */
	struct FTrail
	{
		int32 Id = 0;
		bool bOff = false;
		/** Pour ne rien recouvrir ; et reste d'un passage entre l'image et son bord. */
		FBSMenuPoint Gap;
		FBSMenuPoint Leap;
		FBSMenuPoint Free;
		float Top = 0.f;
	};
	TArray<FTrail> Trails;
	/** Places visées (côtés choisis) et places montrées. */
	TArray<FBSRunHudSignalSpot> Goals;
	TArray<int32> GoalIds;
	TArray<FBSRunHudSignalSpot> Shown;
};
