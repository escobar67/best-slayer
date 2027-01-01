#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

class FBSVfxFlashGate;

/** Nature d'une particule. Spark, Ember, Flare et Shard : lumière additive ; Dust : bouffée ; Chunk : débris solide. */
enum class EBSVfxPart : uint8 { Spark, Ember, Flare, Dust, Chunk, Shard };

/**
 * Étage de lecture d'une pièce (audit V9). Danger : ce qui va toucher ou vient de toucher le héros, jamais baissé ni évincé par
 * le reste. Strike : le geste du héros. Ambient : zones posées, objets, mutations de forge, traînes ; près d'un danger, il baisse.
 */
enum class EBSVfxTier : uint8 { None, Danger, Strike, Ambient };

/** Gerbe type (vfx.json > bursts, portée de `fx_bursts.gd`). Tailles et vitesses en cm. */
struct BESTSLAYER_API FBSVfxBurst
{
	EBSVfxPart Kind = EBSVfxPart::Spark;
	int32 Amount = 10;
	float Life = 0.5f;
	float Speed0 = 0.f, Speed1 = 0.f;
	float Gravity = 0.f;
	float SpreadDeg = 40.f;
	float Size0 = 5.f, Size1 = 5.f;
	float Damp = 0.f;
	float Grow0 = 1.f, Grow1 = 1.f;
	float Alpha = 1.f;
};

/** Variantes d'une gerbe au moment de l'émettre. */
struct BESTSLAYER_API FBSVfxEmit
{
	int32 Count = 0;
	float Speed = 1.f;
	float Size = 1.f;
	float Life = 1.f;
	/** Opacité (bouffées) ou intensité (lumières). */
	float Alpha = 1.f;
	/** Naissance dispersée dans un disque de ce rayon (cm). */
	float Radius = 0.f;
	float DelayS = 0.f;
};

/** Forme d'un morceau d'ennemi : on reconnaît le corps à ce qui en tombe. Block : la pierre taillée des autres débris. */
enum class EBSVfxPiece : uint8 { Block, Bone, Cloth, Plate, Glass, Ring, Rod, Stud };

/** Une sorte de morceaux (vfx.json > remains > <ennemi> > <forme>). */
struct BESTSLAYER_API FBSVfxPieceLook
{
	EBSVfxPiece Shape = EBSVfxPiece::Block;
	FLinearColor Color = FLinearColor(0.2f, 0.2f, 0.2f);
	/** Morceaux d'une mort ordinaire. */
	int32 Count = 4;
	float Size0 = 8.f, Size1 = 16.f;
};

/** Ce dont un ennemi est fait. */
struct BESTSLAYER_API FBSVfxRemains
{
	FString Id;
	TArray<FBSVfxPieceLook> Pieces;
	/** Ce qui coule ou s'échappe de lui : sang noir, vapeur, encre ; jamais une couleur de danger. */
	FLinearColor Spill = FLinearColor(0.05f, 0.044f, 0.05f);
};

/** Langue de flamme en volume : base au sol, elle jaillit, culmine et se déchire. */
struct BESTSLAYER_API FBSVfxTongue
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	FVector Base = FVector::ZeroVector;
	/** Feu ennemi : il ne cède jamais la place à un autre. Posé par FBSVfxFoeStones. */
	bool bFoe = false;
	float HeightCm = 100.f;
	float RadiusCm = 20.f;
	/** Penchant du sommet, en part de la hauteur. */
	FVector Lean = FVector::ZeroVector;
	float Life = 0.5f;
	float Energy = 2.f;
	float DelayS = 0.f;
	FBSVfxRamp Ramp;
	/** Marque d'une alerte (identifiant de sa zone) ; 0 = effet ordinaire. Une alerte n'est jamais évincée par un effet ordinaire. */
	int32 Omen = 0;
	/** Groupe d'un effet de héros qu'on peut éteindre ensemble (EndOmen aussi) ; évincé comme un effet ordinaire. 0 = aucun. */
	int32 Group = 0;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	int32 Seed = 0;
};

/** Croissant d'énergie en volume (`fx_meshes.gd > crescent_volume`), balayé d'un bout à l'autre puis dissous par la queue. */
struct BESTSLAYER_API FBSVfxBlade
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	FVector Center = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	/** Rayon de départ et d'arrivée (front d'onde qui grandit) ; égaux = lame fixe. */
	float R0 = 100.f, R1 = 100.f;
	float HalfDeg = 50.f;
	float WidthCm = 30.f;
	float ThickCm = 15.f;
	/** Sens du balayage ; 0 = les deux bouts en même temps (front). */
	float Side = 1.f;
	/** Roulis autour de Dir. */
	float TiltDeg = 0.f;
	float Life = 0.25f;
	/** Coup ennemi : il ne cède jamais la place à un autre. Posé par FBSVfxFoeStones. */
	/** Pièce maîtresse d'un ultime ou geste armé : bornée par DriftMaxS au lieu de SwingMaxS. */
	bool bStays = false;
	bool bFoe = false;
	float Sweep = 0.3f;
	/** Atténuée en deçà de cette distance de l'œil (cm) ; 0 = jamais. */
	float NearCm = 0.f;
	float Energy = 2.f;
	/** Course du centre vers Dir, atteinte en TravelS. */
	float TravelCm = 0.f;
	float TravelS = 0.2f;
	float DelayS = 0.f;
	FBSVfxRamp Ramp;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	int32 Seed = 0;
};

/** Lance d'énergie dans un axe : la pointe court jusqu'au bout, la queue s'efface. */
struct BESTSLAYER_API FBSVfxSpear
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	FVector From = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	float LengthCm = 200.f;
	float WidthCm = 30.f;
	float Life = 0.3f;
	/** Pièce maîtresse d'un ultime ou geste armé : bornée par DriftMaxS au lieu de SwingMaxS. */
	bool bStays = false;
	/** Coup ennemi : il ne cède jamais la place à un autre. Posé par FBSVfxFoeStones. */
	bool bFoe = false;
	/** Lance d'un cadran dressé autour de RingAt : celle qui se dresse entre ce point et l'œil s'efface, le héros n'est jamais barré. */
	bool bRing = false;
	FVector RingAt = FVector::ZeroVector;
	float Sweep = 0.25f;
	float Energy = 2.f;
	float DelayS = 0.f;
	FBSVfxRamp Ramp;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	int32 Seed = 0;
	/** Plus près de l'œil que ceci (cm), elle s'affine et s'efface ; 0 : jamais. */
	float NearCm = 0.f;
	/** Fin effilée : sur ses derniers TipCm, sa largeur et sa force tombent à TipThin ; 0 : non. */
	float TipCm = 0.f;
	float TipThin = 1.f;
};

/** Pointe qui jaillit du sol, tient, puis se rétracte (éclats de temps du Talon, ivoires de Brèche). */
struct BESTSLAYER_API FBSVfxSpike
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	FVector Base = FVector::ZeroVector;
	FVector Dir = FVector(0, 0, 1);
	float HeightCm = 100.f;
	float WidthCm = 15.f;
	float Rise = 0.08f;
	float Hold = 0.15f;
	float Fall = 0.13f;
	float DelayS = 0.f;
	float Energy = 2.f;
	/** Pierre éclairée par la scène au lieu d'une lumière. */
	bool bSolid = false;
	FLinearColor Color = FLinearColor(1.f, 1.f, 1.f);
	/** Marque d'une alerte (identifiant de sa zone) ; 0 = effet ordinaire. Une alerte n'est jamais évincée par un effet ordinaire. */
	int32 Omen = 0;
	/** Pierre d'un coup ennemi : une pierre du héros ne l'évince jamais. Posé par FBSVfxFoeStones. */
	bool bFoe = false;
	/** Née loin de l'œil : dessinée allégée toute sa vie, jamais de changement à l'écran. */
	bool bFar = false;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	int32 Seed = 0;
	/** Pièce ouvrée au lieu d'une pierre cassée (bSolid) : sa grande face regarde Face ; nul = pierre. */
	FVector Face = FVector::ZeroVector;
	float ThickCm = 0.f;
	/** Largeur du sommet, en part de celle du pied. */
	float TopRatio = 1.f;
	/** Monument d'un ultime : garde sa hauteur vue de loin ; il ne s'efface que collé à l'œil. */
	bool bMonument = false;
};

/** Ce que le joueur doit voir derrière un grand décor : ennemis (à la poitrine) et dangers (au sol), depuis l'œil. Relevé au départ d'un ultime. Vide : rien à garder. */
struct BESTSLAYER_API FBSVfxSight
{
	FVector Eye = FVector::ZeroVector;
	TArray<FVector> Points;

	/** Plus bas passage de la vue au-dessus de cette pierre (cm depuis son pied) ; négatif si elle ne gêne personne. */
	float LowestOver(const FBSVfxSpike& Stone) const;
	/** Cette pierre, debout, cache-t-elle ce point ? */
	bool Hides(const FBSVfxSpike& Stone, const FVector& Point) const;
	/** Rabaisse la pierre à 1,4 m au plus, et plus bas s'il le faut, quand elle cache un de ces points. */
	void Clear(FBSVfxSpike& Stone) const;
	/** Une lueur de A à B, large de WidthCm, passe-t-elle devant l'un d'eux ? */
	bool Veils(const FVector& A, const FVector& B, float WidthCm) const;
};

/** Limite au sol d'un coup : aucune pierre posée pendant qu'elle vaut n'en sort de plus de 15 cm, pointe comprise. ReachCm nul : aucune limite. */
struct BESTSLAYER_API FBSVfxFence
{
	FVector Feet = FVector::ZeroVector;
	FVector Fwd = FVector(1, 0, 0);
	float ReachCm = 0.f;
	/** Demi-ouverture ; 180 = disque. */
	float HalfDeg = 180.f;
};

/** Lumière brève (énergie Godot ; l'acteur la convertit en candelas). */
struct BESTSLAYER_API FBSVfxLight
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	FVector At = FVector::ZeroVector;
	FLinearColor Color = FLinearColor(1.f, 1.f, 1.f);
	float Energy = 1.f;
	float RangeCm = 400.f;
	float Rise = 0.f;
	float Life = 0.2f;
	float DelayS = 0.f;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	/** Énergie à cet instant : montée brève, puis chute douce. */
	float Now() const;
};

/** Marque d'impact au sol : tache sombre irrégulière qui tient puis s'efface. */
struct BESTSLAYER_API FBSVfxCrater
{
	int32 Id = 0;
	FVector At = FVector::ZeroVector;
	float RadiusCm = 100.f;
	/** Temps (s) pour s'étaler jusqu'à RadiusCm (0 = d'un coup, pour un impact). */
	float GrowS = 0.f;
	float YawDeg = 0.f;
	float Life = 8.f;
	float Alpha = 0.75f;
	FLinearColor Color = FLinearColor(0.02f, 0.02f, 0.02f);
	/** Chaleur qui rougeoie au cœur, puis s'éteint (0 = pierre froide). */
	float Heat = 0.f;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	/** Tient 60 % de sa vie, puis s'efface. */
	float Opacity() const;
	/** Rayon à cet âge : vite d'abord, puis de plus en plus lentement. */
	float Radius() const;
};

/** Matière d'une onde ou d'un impact de boss (feedback.json > boss_impacts > signatures). */
struct BESTSLAYER_API FBSVfxSignature
{
	FLinearColor Stone = FLinearColor(0.f, 0.f, 0.f), Rim = FLinearColor(0.f, 0.f, 0.f), Ember = FLinearColor(0.f, 0.f, 0.f), DebrisColor = FLinearColor(0.f, 0.f, 0.f), Dust = FLinearColor(0.f, 0.f, 0.f), Flash = FLinearColor(0.f, 0.f, 0.f), Light = FLinearColor(0.f, 0.f, 0.f);
	float EmberEnergy = 3.5f;
	float LightEnergy = 3.f;
	float HeightMult = 1.f;
	/** Taille des bouffées d'un secteur : sous 1, la poussière rase le sol et laisse voir le corps qui frappe. */
	float Haze = 1.f;
	float Sparks = 0.f;
	float Molten = 0.f;
	/** Débris : debris, scrap, embers ou smoke. */
	FString Debris = TEXT("debris");
	FString Sound;
};

/** Onde de choc d'un boss : les dalles du sol sautent là où la bande qui touche passe (BSBrokenGround), à sa largeur EXACTE. */
struct BESTSLAYER_API FBSVfxWave
{
	int32 Id = 0;
	FVector Center = FVector::ZeroVector;
	float R0 = 100.f, R1 = 1000.f;
	float Dur = 1.f;
	float WidthCm = 100.f;
	float CrestCm = 50.f;
	FBSVfxSignature Look;
	float DebrisPerS = 60.f;
	float DustPerS = 28.f;
	float SparksPerS = 0.f;
	float FadeOutS = 0.15f;
	float Age = 0.f;
	/** Temps depuis la retombée ; < 0 tant que l'onde court. */
	float Retired = -1.f;
	float DebrisDebt = 0.f, DustDebt = 0.f, SparkDebt = 0.f;
	int32 Emitted = 0;
	/** Densité au départ de l'onde : un effet lointain qui suit ne la change pas. */
	float Density = 1.f;

	/** Côté de ses dalles (cm), choisi au départ (FBSVfxSim::StartWave) : il ne change jamais en route. */
	float SideCm = 60.f;

	/** Débord d'une dalle entière hors de la bande : au plus quelques centièmes de seconde de course, et sans lui le front serait un cercle. */
	static constexpr float SlabOverCm = 44.f;

	float Radius() const;
	/** Opacité et hauteur : naissance en 4 % de la course, retombée en FadeOutS. */
	float Strength() const;
	/** Force de la vague dans cette direction (degrés) : six pans inégaux, et entre eux un simple remous de gravats. */
	float Lane(float Deg) const;
	/** Hauteur relative du profil en travers (−1 = bord intérieur, 1 = front). */
	static float Profile(float Across);
};

/** Couche d'une zone au sol (feedback.json > zones > kinds > <nature> > layers). */
struct BESTSLAYER_API FBSVfxZoneLayer
{
	/** flame, ember, smoke, arc ou bubble. */
	FString Mode;
	float PerM2 = 1.f;
	int32 Min = 1, Max = 8;
	float Life0 = 1.f, Life1 = 1.f;
	float Size0 = 1.f, Size1 = 1.f;
	float Ring0 = 0.f, Ring1 = 1.f;
	float Speed0 = 0.f, Speed1 = 0.f;
	float SpreadDeg = 10.f;
	float Gravity = 0.f;
	float Damp = 0.f;
	float Grow0 = 1.f, Grow1 = 1.f;
	float Energy = 1.f;
	float Alpha = 1.f;
	float Tall = 1.5f;
	float Up = 0.f;
	bool bOnBurst = false;
	FLinearColor Hot = FLinearColor(0.f, 0.f, 0.f), Edge = FLinearColor(0.f, 0.f, 0.f);

	/** Nombre visé pour cette surface (m²), borné par Min et Max. */
	int32 Amount(float AreaM2) const;
};

/** Nature d'une zone : feu, foudre ou acide. */
struct BESTSLAYER_API FBSVfxZoneKind
{
	FLinearColor Color = FLinearColor(1.f, 0.4f, 0.05f);
	FLinearColor Hot = FLinearColor(1.f, 0.8f, 0.3f);
	float BirthS = 0.3f;
	float DeathS = 0.8f;
	float LightEnergy = 2.f;
	float LightRangeMult = 2.f;
	float LightHeightM = 0.7f;
	float Flicker = 0.3f;
	float FlickerHz = 9.f;
	TArray<FBSVfxZoneLayer> Layers;
};

/** Zone vivante : disque (B = 0, rayon A) ou couloir (longueur A, largeur B, à partir de At vers Dir). */
struct BESTSLAYER_API FBSVfxZone
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	int32 Id = 0;
	FBSVfxZoneKind Kind;
	FVector At = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	float A = 100.f, B = 0.f;
	/** Durée (s) ; < 0 = jusqu'à StopZone. */
	float Duration = -1.f;
	/** Temps que met la coulée pour gagner le bout du couloir. */
	float FlowS = 0.f;
	float Intensity = 1.f;
	float Age = 0.f;
	float Kick = 0.f;
	float Density = 1.f;
	TArray<float> Debt;

	/** Présence 0 à 1 : naissance puis extinction (`fx_ground_zone.gd > envelope`). */
	static float Envelope(float InAge, float InDuration, float Birth, float Death);
	static float FlickerAt(float T);
	float AreaM2() const;
};

/** Traîne lumineuse qui suit un point (clé stable). Non nourrie, elle finit sa course seule. */
struct BESTSLAYER_API FBSVfxTrail
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	struct FPoint { FVector At = FVector::ZeroVector; float Age = 0.f; };
	int32 Key = 0;
	TArray<FPoint> Points;
	float RadiusCm = 15.f;
	float Life = 0.25f;
	/** Part de la longueur où la tête s'effile en pointe ; 0 = tête franche. */
	float HeadTaper = 0.f;
	float Energy = 1.f;
	FBSVfxRamp Ramp;
	bool bFed = false;
	/** Plus près de l'œil que ceci (cm), elle s'affine et s'efface ; 0 : jamais. */
	float NearCm = 0.f;
};

/** Filament qui s'arrache d'un corps, monte, puis plonge vers un point qui bouge (Emprise bue par le héros). */
struct BESTSLAYER_API FBSVfxWisp
{
	/** Étage de lecture ; None : celui de la recette en cours (FBSVfxTierScope). */
	EBSVfxTier Tier = EBSVfxTier::None;
	FVector From = FVector::ZeroVector;
	/** Arrivée ; suit le héros par FBSVfxSim::AimWisps. */
	FVector To = FVector::ZeroVector;
	/** Sommet de la courbe, à partir de From (cm). */
	FVector Lift = FVector(0, 0, 100);
	float Life = 0.42f;
	/** Longueur de la queue, en part de la course. */
	float Tail = 0.3f;
	float RadiusCm = 10.f;
	float Energy = 2.f;
	/** Taille de l'éclat à l'arrivée (m) ; 0 = aucun. */
	float EndFlareM = 0.f;
	/** Goutte ou lambeau à trajectoire propre : AimWisps ne la détourne pas vers le héros. */
	bool bFree = false;
	float DelayS = 0.f;
	FBSVfxRamp Ramp;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	int32 Seed = 0;

	/** Place sur la courbe (0 = corps, 1 = arrivée). */
	FVector Path(float T) const;
};

/** Losanges au-dessus d'une cible, tenus une image : Count pleins, les autres vides. */
struct BESTSLAYER_API FBSVfxPips
{
	FVector At = FVector::ZeroVector;
	int32 Count = 0;
	int32 Max = 3;
	/** Demi-hauteur d'un losange (cm). */
	float SizeCm = 9.f;
	float Energy = 2.f;
	FLinearColor Color = FLinearColor(1.f, 1.f, 1.f);
};

/** Éclats de temps en orbite autour de l'ancre de Demain-9. */
struct BESTSLAYER_API FBSVfxAnchor
{
	int32 Id = 0;
	FVector At = FVector::ZeroVector;
	float Age = 0.f;
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
	/** Part du temps qui reste, 0 à 1 : les éclats s'éteignent un à un. */
	float Left = 1.f;
};

/** Deux aiguilles d'horloge au-dessus d'une cible marquée. */
struct BESTSLAYER_API FBSVfxClock
{
	FVector At = FVector::ZeroVector;
	float Life = 0.7f;
	float Age = 0.f;
	/** Tenu par l'arrêt sur image. */
	bool bStill = false;
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
};

/** Plafonds et échelles (vfx.json > budget). */
struct BESTSLAYER_API FBSVfxBudget
{
	int32 Particles = 900;
	int32 Tongues = 72;
	int32 Blades = 28;
	int32 Spears = 28;
	int32 Spikes = 48;
	int32 Craters = 6;
	int32 Lights = 6;
	float EnergyRef = 4.f;
	/** Tout effet du héros et du décor s'efface entre 0,4 fois cette distance (cm) à l'œil et cette distance : rien ne passe en grand devant le combat. */
	float EyeCm = 330.f;
	/** Même règle, plus courte, pour un effet d'ennemi : il dit où l'on est frappé et ne cède que collé à l'œil. */
	float FoeEyeCm = 150.f;
	/** Durée la plus longue d'une lame ou d'une lance du héros, puis d'une volute (s) : le coup se lit, la vue se dégage. */
	float SwingMaxS = 0.55f;
	float DriftMaxS = 1.1f;
	/** Près d'un danger, part de lumière gardée par l'étage Ambient ; 1 = règle éteinte. */
	float QuietShare = 1.f;
	/** Distance (cm) au bord d'un danger en deçà de laquelle l'étage Ambient est baissé. */
	float QuietCm = 400.f;
};

/**
 * Simulation de tous les effets du module Vfx/, sans moteur : les recettes (BSVfxRecipes) y ajoutent des pièces,
 * ABSVfxWorld l'avance et affiche les trois couches. Rien ici ne touche au jeu ni à son hasard.
 */
class BESTSLAYER_API FBSVfxSim
{
public:
	FBSVfxBudget Budget;
	/** Part des particules gardée (budget de lisibilité, distance) ; éclats, lames et zones ne sont jamais coupés. */
	float Density = 1.f;
	/** Limite de flashs (mode photosensible), demandée au premier éclat de l'effet et gardée jusqu'à sa fin ; nul = aucune. */
	FBSVfxFlashGate* FlashGate = nullptr;
	/** Ouvre un nouvel effet : le prochain éclat demandera son accord à NowS. */
	void OpenFlash(double NowS) { FlashNowS = NowS; bFlashAsked = false; }
	/** Sol sous l'effet en cours (cm) : les débris y rebondissent. */
	float FloorZ = -1.0e6f;

	void Burst(const FBSVfxBurst& Preset, const FBSVfxEmit& Emit, const FVector& At, const FVector& Dir, const FLinearColor& Color);
	/** Morceaux d'un ennemi. Share : part du nombre d'une mort ; Way : sens du coup ; SpreadCm : hauteur d'où ils partent. Plafonné (PiecesMax) : une foule ne remplit pas le sol. */
	void Shed(const FBSVfxRemains& From, const FVector& At, const FVector& Way, float Share, float SpreadCm, float SpeedM);
	static constexpr int32 PiecesMax = 150;
	/** Morceaux d'ennemis encore visibles. */
	int32 CountPieces() const;
	/** Éclats de temps : ils jaillissent en 0,07 s, se figent HangS, puis se rétractent. */
	void TimeShards(const FVector& At, int32 Count, float SpeedM, float HangS, const FLinearColor& Color, const TArray<FLinearColor>* Hues = nullptr);
	void Add(const FBSVfxTongue& T);
	void Add(const FBSVfxBlade& B);
	void Add(const FBSVfxSpear& S);
	void Add(const FBSVfxSpike& S);
	void Add(const FBSVfxLight& L);
	void Add(const FBSVfxCrater& C);
	void Add(const FBSVfxClock& C);
	void Add(const FBSVfxWisp& W);
	/** Arrivée des filaments en vol : la poitrine du héros, à chaque image. */
	void AimWisps(const FVector& To);
	void StartWave(const FBSVfxWave& W);
	/** L'onde s'arrête : elle retombe en poussière. */
	void EndWave(int32 Id);
	void StartZone(const FBSVfxZone& Z);
	void MoveZone(int32 Id, const FVector& At, float RadiusCm);
	/** Pulsation : gerbe des couches « on_burst » et sursaut de lumière. */
	void KickZone(int32 Id);
	void StopZone(int32 Id);
	/** Les zones vivantes de la nature Old prennent l'aspect New (option daltonienne changée en pleine partie). */
	void Repaint(const FBSVfxZoneKind& Old, const FBSVfxZoneKind& New);
	/** Éteint en 0,1 s les marques d'alerte de cette zone, ou les flammes de ce groupe. */
	void EndOmen(int32 Id);
	void SetAnchor(int32 Id, const FVector& At, const FLinearColor& Color);
	bool HasAnchor(int32 Id) const;
	bool ClearAnchor(int32 Id, FVector& OutAt);
	/** Temps restant de l'ancre, 0 à 1 : montré par le nombre d'éclats encore allumés. */
	void SetAnchorLeft(int32 Id, float Left);
	/** Avance la traîne Key jusqu'à At ; à appeler à chaque image tant que l'objet vole. */
	void FeedTrail(int32 Key, const FVector& At, float RadiusCm, float LifeS, float Energy, const FBSVfxRamp& Ramp, float BornS = 0.f, float NearCm = 0.f);
	/** Lame tenue une seule image (croissants de Sévère, bouclier de Brèche) : dessinée telle quelle, sans vie propre. */
	void Hold(const FBSVfxBlade& B);
	/** Flamme tenue une seule image, à l'âge donné : elle suit la main qui la porte au lieu de rester sur place. */
	void Hold(const FBSVfxTongue& T);
	void Hold(const FBSVfxPips& P);
	/** Lance tenue une seule image (ruée de Demain-9) : Age et Seed donnés sont gardés. */
	void Hold(const FBSVfxSpear& S);
	/** Lueur tenue une seule image : une lampe continue, hors du compte des flashs. */
	void Hold(const FBSVfxLight& L);

	/** Vide les pièces tenues : à appeler avant de nourrir l'image. */
	void BeginFrame()
	{
		Held.Reset();
		HeldSpears.Reset();
		HeldLights.Reset();
		HeldTongues.Reset();
		Pips.Reset();
	}
	/**
	 * Arrêt sur image (`fx_freeze.gd`) : ce qui est déjà né se fige, l'éclat du coup qui gèle joue quand même. Les zones,
	 * les ondes et les alertes ne s'arrêtent jamais : elles disent ce qui touche.
	 */
	void SetFrozen(bool bOn);
	/** 0 à 1 : un danger est annoncé tout près. Les lames gardent leur tranchant, puis s'amincissent et s'effacent. */
	void SetBladeCalm(float K) { BladeCalm = K; }
	float GetBladeCalm() const { return BladeCalm; }
	/** Place du héros : une flamme à lui, née entre la caméra et son corps, pâlit pour le laisser voir. */
	void SetHeroAt(const FVector& Feet) { HeroAt = Feet; bHeroAt = true; }
	void ForgetHero() { bHeroAt = false; }
	/** Part de force (1 : entière) d'une lueur de héros posée ici, quand elle passe devant lui. */
	float BeforeHero(const FVector& At, float RadiusCm, const FVector& Camera) const;
	/** Même règle pour un débris ou une dalle sans danger, qui ne peut pas s'éclaircir : 0 devant le héros, 1 ailleurs. */
	float SolidBeforeHero(const FVector& At, float RadiusCm, const FVector& Camera) const;
	/**
	 * Dangers de cette image : InGap rend la distance à plat (cm) d'un point au danger le plus proche, 0 dedans. Vide : aucun danger ;
	 * l'étage Ambient remonte alors en douceur.
	 */
	/** Ennemis et dangers à garder visibles : une pierre du héros qui les cacherait naît plus basse, une lueur plus fine et plus pâle. */
	FBSVfxSight Sight;
	void SetDangers(const TFunction<float(const FVector&)>& InGap);
	/** Part de lumière gardée en At par une pièce de cet étage (1 = pleine). */
	float Quiet(EBSVfxTier InTier, const FVector& At) const;
	/** Étage des pièces en train de se poser. */
	EBSVfxTier NowTier = EBSVfxTier::Strike;
	void Step(float Dt);
	/** Tout s'arrête (changement de partie). */
	void Clear();

	/** Glow : additif ; Dust : bouffées triées de loin en près ; Solid : pierre et métal éclairés. */
	/** Dessine aussi les faces de pierre cachées (mesures des tests). */
	bool bShowBacks = false;
	void Build(const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust, FBSVfxMesh& Solid) const { Build(Camera, Glow, Dust, Solid, nullptr); }
	/** Marks, s'il est donné, reçoit les marques d'Emprise à part : leur matière passe devant les corps. */
	void Build(const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust, FBSVfxMesh& Solid, FBSVfxMesh* Marks) const;

	bool IsEmpty() const;
	int32 Count(EBSVfxPart Kind) const;
	const TArray<FBSVfxLight>& GetLights() const { return Lights; }
	int32 CountParticles(EBSVfxTier InTier) const
	{
		int32 N = 0;
		for (const FParticle& P : Particles) { N += P.Tier == InTier ? 1 : 0; }
		return N;
	}
	/** Lumières continues de cette image (zones, lumières tenues), à la suite des lumières brèves. */
	void ZoneLights(TArray<FBSVfxLight>& Out) const;
	/** Ordre d'attribution des lampes du monde, en nombre compté : l'étage d'abord (danger, coup, ambiance), puis la force. */
	static void RankLights(TArray<FBSVfxLight>& Lamps);
	const TArray<FBSVfxCrater>& GetCraters() const { return Craters; }
	const TArray<FBSVfxWave>& GetWaves() const { return Waves; }
	const TArray<FBSVfxZone>& GetZones() const { return Zones; }
	const TArray<FBSVfxTongue>& GetTongues() const { return Tongues; }
	const TArray<FBSVfxBlade>& GetHeld() const { return Held; }
	const TArray<FBSVfxTongue>& GetHeldTongues() const { return HeldTongues; }
	const TArray<FBSVfxBlade>& GetBlades() const { return Blades; }
	const TArray<FBSVfxSpear>& GetSpears() const { return Spears; }
	const TArray<FBSVfxSpear>& GetHeldSpears() const { return HeldSpears; }
	const TArray<FBSVfxSpike>& GetSpikes() const { return Spikes; }
	const TArray<FBSVfxTrail>& GetTrails() const { return Trails; }
	const TArray<FBSVfxAnchor>& GetAnchors() const { return Anchors; }
	const TArray<FBSVfxWisp>& GetWisps() const { return Wisps; }
	const TArray<FBSVfxPips>& GetPips() const { return Pips; }

	/** Part d'éclat permise à cette image (quota photosensible) : à demander avant un sursaut tenu, qui n'y passe pas seul. */
	float RequestFlash() { return TakeFlash(); }
	/** Vrai pendant qu'un coup ennemi pose ses effets (FBSVfxFoeStones). */
	bool bFoeStones = false;
	/** Vrai pendant qu'un signal du héros se pose, comme « charge prête » (FBSVfxSignal) : il garde toute sa force. */
	bool bSignal = false;
	/** Un ennemi vient de frapper là : la lumière du héros s'y efface une demi-seconde. */
	void NoteFoeBlow(const FVector& At, float ReachCm);
	/** Effets d'un allié : mêmes coups ennemis que le monde meneur, à redonner avant chaque Build. */
	void FollowFoeBlows(const TArray<FBSVfxFoeBlow>& Blows) { FoeBlows = Blows; }
	const TArray<FBSVfxFoeBlow>& GetFoeBlows() const { return FoeBlows; }
	/** Part de lumière d'un impact du héros en At (plusieurs cibles touchées ensemble). */
	float TakeShare(const FVector& At) { return HitShare.Take(At); }
	/** Limite du coup en train de poser ses pierres (FBSVfxKeepIn). */
	FBSVfxFence Fence;
	/** Redresse puis rentre une pierre dans la limite en cours. Add le fait seul ; à appeler avant de poser une arête sur la pierre. */
	void Fit(FBSVfxSpike& Stone) const;

	/** 1 au loin, 0 contre l'œil. OwnCm : distance propre à la pièce, jamais plus courte que la règle commune. */
	float EyeFade(const FVector& At, const FVector& Camera, float OwnCm, bool bFoe) const;
private:
	float TakeFlash();
	/** Étage d'une pièce qui se pose : un coup ennemi passe devant tout, un signal du héros n'est jamais de l'ambiance. */
	EBSVfxTier Rank(EBSVfxTier Own, bool bDanger) const
	{
		return bDanger || bFoeStones ? EBSVfxTier::Danger : bSignal ? EBSVfxTier::Strike : Own != EBSVfxTier::None ? Own : NowTier;
	}
	TFunction<float(const FVector&)> DangerGap;
	bool bDangers = false;
	/** 0 à 1 : montée et retombée de la baisse, sans saut à l'écran. */
	float QuietNow = 0.f;
	double FlashNowS = 0.0;
	float BladeCalm = 0.f;
	FVector HeroAt = FVector::ZeroVector;
	bool bHeroAt = false;
	float FlashScale = 1.f;
	bool bFlashAsked = false;

	TArray<FBSVfxFoeBlow> FoeBlows;
	FBSVfxShare HitShare;
	/** Œil de la dernière image dessinée ; inconnu tant que rien ne l'a été. */
	mutable FVector LastEye = FVector::ZeroVector;
	mutable bool bLastEye = false;
	bool SeenSmall(const FVector& At, float SizeCm) const;

	bool bFrozen = false;
	struct FParticle
	{
		/** Coup ennemi ou signal du héros : jamais atténué. */
		bool bLoud = false;
		EBSVfxTier Tier = EBSVfxTier::Strike;
		/** Bloc né loin de l'œil : allégé. */
		bool bFar = false;
		EBSVfxPart Kind = EBSVfxPart::Spark;
		EBSVfxPiece Piece = EBSVfxPiece::Block;
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f, Life = 1.f, Size = 5.f, Gravity = 0.f, Damp = 0.f, Grow0 = 1.f, Grow1 = 1.f, Alpha = 1.f, Floor = -1.0e6f;
		float Spin = 0.f, SpinRate = 0.f;
		/** Shard : durée de l'élan avant l'arrêt net. */
		float Dash = 0.f;
		int32 Seed = 0;
		FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
		/** Ambiance d'une zone qui dure : première à céder sa place quand le plafond est atteint. */
		bool bAmbient = false;
		bool bStill = false;
	};

	void EmitWave(FBSVfxWave& W, float Dt);
	void EmitZone(FBSVfxZone& Z, float Dt);
	void AddParticle(const FParticle& P);
	float Alpha(float Energy, float Fade) const;

	void BuildPiece(const FParticle& P, float SizeCm, const FVector& X, const FVector& Y, const FVector& Axis, const FLinearColor& Color, FBSVfxMesh& Solid) const;
	void BuildParticles(const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust, FBSVfxMesh& Solid) const;
	/** 0 seule, 1 au milieu d'un brasier : part de lumière qu'une flamme cède à ses voisines. */
	float FlamePack(const FBSVfxTongue& T) const;
	void BuildTongue(const FBSVfxTongue& T, const FVector& Camera, FBSVfxMesh& Glow) const;
	void BuildBlade(const FBSVfxBlade& B, bool bHeld, const FVector& Camera, FBSVfxMesh& Glow) const;
	void BuildSpear(const FBSVfxSpear& S, const FVector& Camera, FBSVfxMesh& Glow) const;
	void BuildSpike(const FBSVfxSpike& S, FBSVfxMesh& Glow, FBSVfxMesh& Solid) const;
	/** Nappe d'une coulée (zone en couloir avec FlowS) : fond sombre et fonte vive. */
	void BuildMelt(const FBSVfxZone& Z, FBSVfxMesh& Glow, FBSVfxMesh& Solid) const;
	void BuildWave(const FBSVfxWave& W, FBSVfxMesh& Glow) const;
	void BuildTrail(const FBSVfxTrail& T, const FVector& Camera, FBSVfxMesh& Glow) const;
	void BuildWisp(const FBSVfxWisp& W, const FVector& Camera, FBSVfxMesh& Glow) const;
	void BuildPips(const FBSVfxPips& P, const FVector& Camera, FBSVfxMesh& Glow) const;

	TArray<FParticle> Particles;
	TArray<FBSVfxTongue> Tongues;
	TArray<FBSVfxBlade> Blades;
	TArray<FBSVfxBlade> Held;
	TArray<FBSVfxTongue> HeldTongues;
	TArray<FBSVfxSpear> Spears;
	TArray<FBSVfxSpear> HeldSpears;
	TArray<FBSVfxLight> HeldLights;
	TArray<FBSVfxSpike> Spikes;
	TArray<FBSVfxLight> Lights;
	TArray<FBSVfxCrater> Craters;
	TArray<FBSVfxWave> Waves;
	TArray<FBSVfxZone> Zones;
	TArray<FBSVfxTrail> Trails;
	TArray<FBSVfxAnchor> Anchors;
	TArray<FBSVfxClock> Clocks;
	TArray<FBSVfxWisp> Wisps;
	TArray<FBSVfxPips> Pips;
	int32 Serial = 0;
};

/** Le temps d'une recette, les pierres restent dans la forme qui frappe. */
struct FBSVfxKeepIn
{
	FBSVfxKeepIn(FBSVfxSim& InSim, const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg) : Sim(InSim), Before(InSim.Fence)
	{
		Sim.Fence.Feet = Feet;
		Sim.Fence.Fwd = Fwd;
		Sim.Fence.ReachCm = ReachCm;
		Sim.Fence.HalfDeg = HalfDeg;
	}
	~FBSVfxKeepIn() { Sim.Fence = Before; }
	FBSVfxKeepIn(const FBSVfxKeepIn&) = delete;
	FBSVfxKeepIn& operator=(const FBSVfxKeepIn&) = delete;

private:
	FBSVfxSim& Sim;
	FBSVfxFence Before;
};

/** Le temps d'un signal du héros (charge prête) : aucune atténuation. */
struct FBSVfxSignal
{
	explicit FBSVfxSignal(FBSVfxSim& InSim) : Sim(InSim), bBefore(InSim.bSignal) { Sim.bSignal = true; }
	~FBSVfxSignal() { Sim.bSignal = bBefore; }
	FBSVfxSignal(const FBSVfxSignal&) = delete;
	FBSVfxSignal& operator=(const FBSVfxSignal&) = delete;

private:
	FBSVfxSim& Sim;
	bool bBefore;
};

/** Le temps d'une recette, tout ce qui se pose est de cet étage. */
struct FBSVfxTierScope
{
	FBSVfxTierScope(FBSVfxSim& InSim, EBSVfxTier InTier) : Sim(InSim), Before(InSim.NowTier) { Sim.NowTier = InTier; }
	~FBSVfxTierScope() { Sim.NowTier = Before; }
	FBSVfxTierScope(const FBSVfxTierScope&) = delete;
	FBSVfxTierScope& operator=(const FBSVfxTierScope&) = delete;

private:
	FBSVfxSim& Sim;
	EBSVfxTier Before;
};

/** Le temps d'une recette ennemie, tout ce qui se pose porte la marque du coup ennemi. */
struct FBSVfxFoeStones
{
	explicit FBSVfxFoeStones(FBSVfxSim& InSim, bool bFoe = true) : Sim(InSim), bBefore(InSim.bFoeStones) { Sim.bFoeStones = bFoe; }
	~FBSVfxFoeStones() { Sim.bFoeStones = bBefore; }
	FBSVfxFoeStones(const FBSVfxFoeStones&) = delete;
	FBSVfxFoeStones& operator=(const FBSVfxFoeStones&) = delete;

private:
	FBSVfxSim& Sim;
	bool bBefore;
};
