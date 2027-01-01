#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

struct FBSItemCue;

/** Où se porte la forme d'une transformation (formes_armes.json > formes > <id> > anchor). */
enum class EBSFormAnchor : uint8
{
	/** L'épée du Fantassin : garde et pointe lues sur le modèle. */
	Weapon,
	/** Une couronne derrière les épaules. */
	Crown,
	/** Les deux remparts de Brèche. */
	Walls,
	/** Les deux talons. */
	Heels,
	/** Au-dessus de l'épaule, quel que soit le héros. */
	Shoulder
};

/** Ce dont une pièce est faite (formes_armes.json > pieces > matter). */
enum class EBSFormMatter : uint8
{
	/** « acier » : lame à pans, la lumière sort d'une gouttière. */
	Steel,
	/** « braise » : métal noir craquelé, cœur incandescent. */
	Ember,
	/** « pierre » : maçonnerie ; length est sa hauteur. */
	Stone,
	/** « aiguille » : aiguille d'horloge ajourée. */
	Hand,
	/** « cristal » : prisme à six pans, sombre au pied. */
	Crystal
};

/**
 * Une pièce de la forme, opaque et éclairée par la scène (Vfx/BSFormMatter.h). Longueurs en cm, dans le repère du porteur
 * (X le long de l'arme, Y à plat, Z vers l'œil).
 */
struct BESTSLAYER_API FBSFormPiece
{
	EBSFormMatter Matter = EBSFormMatter::Steel;
	FVector At = FVector::ZeroVector;
	/** Direction à plat (degrés depuis X vers Y), puis hors du plan. */
	float Angle = 0.f, Tilt = 0.f;
	float Length = 100.f, Width = 10.f, Thick = 4.f;
	/** Écart de la pointe par rapport à l'axe : une lame courbe. */
	float Bend = 0.f;
	/** Largeur du pied, en part de la largeur. */
	float Root = 0.6f;
	/** Part de la longueur où commence la pointe d'une vraie lame, aux bords droits ; 0 : feuille ou flamme. */
	float Tip = 0.f;
	bool bMirror = false;
	/** Exemplaires, écartés de Fan degrés et de Step, chacun Grow fois plus long que le précédent. */
	int32 Count = 1;
	float Fan = 0.f;
	FVector Step = FVector::ZeroVector;
	float Grow = 1.f;
	/** Part de l'ouverture où elle commence à sortir (0 à 1). */
	float Delay = 0.f;
	/** Force de la lumière intérieure ; 0 : matière nue. */
	float Light = 1.f;
	/** Acier : place de la gouttière en travers, −1 à 1. */
	float Core = 0.f;
	/** Pierre : créneaux au sommet. */
	int32 Merlons = 0;
	/** Flottement (cm) autour de sa place. */
	float Drift = 0.f;
};

/** La forme d'une transformation : son arme, son coup, son geste. */
struct BESTSLAYER_API FBSFormDef
{
	FString Id;
	EBSFormAnchor Anchor = EBSFormAnchor::Weapon;
	/** Vrai : couleur du héros, lue dans vfx.json > colors ; sinon Color, celle de la transformation. */
	bool bHeroTint = true;
	FString Color = TEXT("#ffffff");
	/** Part de la couleur dans la matière, et clarté de cette matière. */
	float Tint = 0.3f, Steel = 0.2f;
	/** L'arme se forge en OpenS secondes. */
	float OpenS = 0.8f;
	TArray<FBSFormPiece> Pieces;
	/** Coup : « aube », « ailes », « muraille », « aiguilles », « prismes » ; vide : le coup d'origine. */
	FString Stroke;
	/** Le coup remplace l'arc d'origine (sinon il s'y ajoute). */
	bool bReplaces = false;
	float StrokeS = 0.32f;
	/** Geste de la transformation (loot_items.json > gestes) et image qui le montre : « soleil », « retour », « muraille », « horloge », « lances ». */
	FString Gesture, Flight;
	float FlightS = 0.4f;
};

/** Toutes les formes (Data/formes_armes.json). */
struct BESTSLAYER_API FBSFormBook
{
	TArray<FBSFormDef> Forms;
	bool Load(const FBSFlatJson& Json, TArray<FString>& OutErrors);
	const FBSFormDef* Find(const FString& Id) const;
};

/** Repère d'un porteur, en cm dans le monde. */
struct BESTSLAYER_API FBSFormHold
{
	FVector At = FVector::ZeroVector;
	FVector Along = FVector(1, 0, 0);
	FVector Side = FVector(0, 1, 0);
	float Scale = 1.f;
	/** La face large se tourne vers l'œil autour de Along : la silhouette se lit de partout. */
	bool bFaceEye = false;
};

struct BESTSLAYER_API FBSFormPalette
{
	FLinearColor Core = FLinearColor(1.f, 1.f, 1.f), Body = FLinearColor(1.f, 1.f, 1.f), Deep = FLinearColor(0.2f, 0.2f, 0.2f), Matter = FLinearColor(0.2f, 0.2f, 0.2f);
};

/** Un coup porté, tel que le jeu le connaît (cm, degrés). */
struct BESTSLAYER_API FBSFormSwing
{
	FVector Center = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	float ReachCm = 280.f;
	float HalfDeg = 70.f;
	float Side = 1.f;
	float TiltDeg = 0.f;
	bool bFinisher = false;
	float Weight = 1.f;
	/** Hauteur du sol sous le héros. */
	float FloorZ = 0.f;
};

namespace BSBuildForms
{
	/** Couleurs d'une forme. Le violet reste à la Faille : une teinte du héros qui y tombe est ramenée hors de lui. */
	BESTSLAYER_API FBSFormPalette PaletteOf(const FBSFormDef& Def, const FBSVfxConfig& Cfg, const FString& HeroId, const FLinearColor& Own);
	/** Teinte (degrés) dans le violet réservé à la Faille. */
	BESTSLAYER_API bool IsRiftViolet(const FLinearColor& C);
	/**
	 * Transformation nommée par une source de stats (« transfo:<id> », FBSTransformationDef::Source), vide pour un objet. Solo, reprise,
	 * hôte, invité et duel posent tous une transformation avec cette source : la forme se voit donc sur les mêmes écrans qu'elle.
	 */
	BESTSLAYER_API FString FormOf(const FString& SourceId);
	/** Lame de lumière, étincelles et lampe au moment où l'arme se forge. */
	BESTSLAYER_API void Forge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const TArray<FBSFormHold>& Holds, const FBSFormPalette& Colors);
	/** Étincelles et lampe d'un geste. */
	BESTSLAYER_API void Trail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FBSFormPalette& Colors);
}

/** D'où l'on regarde une forme, et ce qui la fait céder. */
struct BESTSLAYER_API FBSFormView
{
	FVector Eye = FVector::ZeroVector;
	float EnergyRef = 4.f;
	/** 0 à 1 : un danger est annoncé tout près, les coups s'effacent. */
	float Calm = 0.f;
	/** Faux : corps caché, l'arme aussi. */
	bool bBody = true;
	/** Part des flammèches gardées. La matière reste entière : c'est elle qu'on lit. */
	float Density = 1.f;
	/** Règle d'effacement près de la caméra (vfx.json > clear_view) ; nul : aucune. */
	const FBSVfxSim* Sim = nullptr;
};

/**
 * Les transformations d'un héros, telles qu'on les voit : l'arme changée, la forme de ses coups et de ses gestes. Sans moteur ;
 * UBSBuildFormComponent l'avance et la dessine dans les couches d'ABSVfxWorld, chez soi comme sur le corps d'un allié.
 */
class BESTSLAYER_API FBSFormShow
{
public:
	/** Porte la forme ; faux si elle l'était déjà. */
	bool Wear(const FBSFormDef& Def, const FBSFormPalette& Colors);
	bool IsEmpty() const { return Worn.Num() == 0; }
	int32 Num() const { return Worn.Num(); }
	const FBSFormDef& Def(int32 I) const { return Worn[I].Def; }
	const FBSFormPalette& Colors(int32 I) const { return Worn[I].Colors; }
	void Place(int32 I, const TArray<FBSFormHold>& Holds) { Worn[I].Holds = Holds; }
	/** Avancement de la forge de cette forme, 0 à 1. */
	float Opened(int32 I) const;

	/** Un coup part : vrai si une forme le remplace, l'arc d'origine ne se dessine alors plus. */
	bool Swing(const FBSFormSwing& S);
	/** Vrai si une forme portée remplace les coups. */
	bool Replaces() const;
	/** Le geste d'une forme : vrai s'il est à elle, l'image commune des objets ne se joue alors plus. */
	bool Cue(const FBSItemCue& Cue, FVector& OutFrom, FVector& OutTo, int32& OutForm);
	void Tick(float Dt);
	/** Glow.Stone reçoit la matière qui s'échauffe ; sans elle, tout passe dans Solid. Veil : le corps translucide des cristaux. */
	void Draw(const FBSFormView& View, FBSVfxMesh& Glow, FBSVfxMesh& Solid, FBSVfxMesh* Veil = nullptr) const;

	/** Plus de coups, puis de gestes, en vol à la fois : le plus vieux cède. Un coup dure moins d'une demi-seconde, trois se croisent au plus. */
	static constexpr int32 MaxStrokes = 3;
	static constexpr int32 MaxFlights = 4;

private:
	struct FWorn
	{
		FBSFormDef Def;
		FBSFormPalette Colors;
		TArray<FBSFormHold> Holds;
		float Age = 0.f;
	};
	struct FStroke
	{
		int32 Form = 0;
		FBSFormSwing S;
		float Age = 0.f, Life = 0.3f;
		int32 Seed = 0;
	};
	struct FFlight
	{
		int32 Form = 0;
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
		float Radius = 100.f;
		float Age = 0.f, Life = 0.4f;
		int32 Seed = 0;
	};
	/** La forme dont on voit les coups ; −1 : aucune. */
	int32 Speaker() const;
	TArray<FWorn> Worn;
	TArray<FStroke> Strokes;
	TArray<FFlight> Flights;
	float Clock = 0.f;
	int32 Serial = 0;
	/** Temps depuis le départ du geste d'épaule : les lances tirées repoussent. */
	float Regrow = 10.f;
};
