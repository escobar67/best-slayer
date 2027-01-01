#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Mesures de la chaîne d'un boss, au repos dans son modèle (cm dans le monde, échelle du boss comprise). */
struct BESTSLAYER_API FBSChainShape
{
	/** Distance de chaque os depuis le premier, le long de la chaîne ; le dernier est le crochet. */
	TArray<double> Offsets;
	/** Longueur du crochet, sous son os. */
	double EndCm = 94.0;
	/** Du crochet (son os) au point visé : la courbe du crochet, pas son anneau, arrive sur la cible. */
	double ReachCm = 94.0;
	/** Du dernier os avant le crochet au premier maillon ajouté : ses anneaux s'arrêtent plus tôt que ceux des autres os ; 0 : un pas. */
	double TailCm = 0.0;

	bool IsValid() const { return Offsets.Num() >= 3 && Offsets.Last() > 1.0; }
	double PitchCm() const { return FMath::Max(Offsets[1] - Offsets[0], 5.0); }
	double LengthCm() const { return Offsets.Last() + EndCm; }
};

/** Segment épais que la chaîne contourne (cuisse, tibia) : cm, monde. */
struct BESTSLAYER_API FBSChainPost
{
	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	double RadiusCm = 60.0;
};

/** Maillon ajouté entre le dernier os et le crochet : place et direction (unitaire), dans le monde. */
struct BESTSLAYER_API FBSChainLink
{
	FVector At = FVector::ZeroVector;
	FVector Dir = FVector(0, 0, -1);
};

/** Ce que le jeu dit de la chaîne à une image. */
struct BESTSLAYER_API FBSChainInput
{
	/** Place du premier maillon, dans le poing. */
	FVector Hand = FVector::ZeroVector;
	FVector Hook = FVector::ZeroVector;
	double FloorZ = 0.0;
	TArray<FBSChainPost> Posts;
	/** La chaîne est lancée : le crochet est où le jeu le dit. */
	bool bThrown = false;
	/** Elle file vers sa cible (elle ondule encore). */
	bool bFlying = false;
	/** Elle tire : tendue. */
	bool bTaut = false;
	/** Le crochet s'est planté : il finit au sol, la chaîne retombe derrière lui. */
	bool bPlanted = false;
	/** Le boss est à terre : elle s'affale avec lui, sans fouetter l'air. */
	bool bCalm = false;
};

/**
 * Chaîne du Contremaître, celle de son modèle (chaine_vivante.gd et grappin_chaine.gd) :
 *  - au repos elle pend du poing, traîne quand il bouge, contourne ses jambes et se couche au sol ;
 *  - lancée, ses propres os filent vers le crochet et des copies d'un de ses maillons comblent le vide ;
 *  - au retour elle se rembobine dans le poing, puis pend de nouveau, sans saut.
 * Calcul pur, en cm dans le monde ; rien ici ne touche au jeu.
 */
class BESTSLAYER_API FBSChainSim
{
public:
	/** Copies au plus : 14 m au pas du modèle en demandent une quinzaine. */
	static constexpr int32 MaxLinks = 32;

	/** Lit `<boss>.chaine_vivante` et `<boss>.grappin_chaine`. */
	void Setup(const FBSChainShape& InShape, const FBSFlatJson& BossJson, const FString& BossId);
	void Tick(const FBSChainInput& In, float Dt);
	/** Remet la chaîne pendue sous le poing. */
	void Hang(const FVector& Hand);

	/** Articulations du poing au crochet, plus le bout du crochet. */
	const TArray<FVector>& GetJoints() const { return Joints; }
	/** Maillons copiés ; vide quand la chaîne est dans le poing. */
	const TArray<FBSChainLink>& GetLinks() const { return Links; }
	/** Ligne de la chaîne lancée, du poing au point visé ; vide au repos. */
	const TArray<FVector>& GetPath() const { return Path; }
	/** Lancée, ou encore en train de revenir. */
	bool IsOut() const { return Mode != EMode::Hanging; }
	/** Vitesse (cm/s) du crochet qui racle le sol ; 0 : il ne racle pas. */
	double GetScrape() const { return ScrapeCm; }

private:
	enum class EMode : uint8 { Hanging, Thrown, Reeling };

	FBSChainShape Shape;
	EMode Mode = EMode::Hanging;
	TArray<FVector> Joints, Speed, Path;
	TArray<FBSChainLink> Links;
	double GravityCm = 600.0, Drag = 0.25, RadiusCm = 5.0, Friction = 0.35, TeleportCm = 600.0;
	double ReelS = 0.32, GripS = 0.08, PlantS = 0.12, WaveCm = 0.0;
	double SlackFly = 0.0, SlackTaut = 0.0, SlackHeld = 0.0;
	double ScrapeCm = 0.0;
	FVector HandWas = FVector::ZeroVector, From = FVector::ZeroVector, Shown = FVector::ZeroVector;
	double ModeS = 0.0, PlantedS = 0.0;
	bool bPlaced = false;

	void Fall(const FBSChainInput& In, double Dt);
	void Substep(const FVector& Hand, const FBSChainInput& In, double Dt);
	/** Pose la chaîne du poing à Hook : elle garde au moins sa longueur, le surplus pend. */
	void Lay(const FVector& Hand, const FVector& Hook, double SagCm, double Wave, double FloorZ);
	void Release();
};
