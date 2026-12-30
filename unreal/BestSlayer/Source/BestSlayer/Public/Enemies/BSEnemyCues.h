#pragma once

#include "CoreMinimal.h"

class AActor;
class ABSEnemyBase;

/** Moments visibles des ennemis que la présentation (Vfx/, UI/, caméra) peut suivre. */
enum class EBSEnemyCue : uint8
{
	/** Projeté contre le décor et étourdi. At : contact (cm) ; Dir : normale du mur ; Speed : choc (m/s) ; Seconds : étourdissement ; TopCm : hauteur de l'obstacle au-dessus des pieds, 0 = grand mur. */
	WallSlam,
	/** Le Tank arme son coup. At : pieds ; Dir : axe ; LengthCm : portée ; HalfAngleDeg ; Seconds : préparation. */
	SlamConeOpen,
	/** Le cône du Tank disparaît (coup porté, interrompu ou mort). */
	SlamConeClose,
	/** Fissureur : la terre se fend. At : départ de la fissure ; Dir : axe ; LengthCm, WidthCm ; Seconds : préparation ; Zone : numéro. */
	FissureWarn,
	/** La fissure s'ouvre. Seconds : brûlure. */
	FissureOpen,
	FissureEnd,
	/** Il plonge sous terre, puis il en sort. */
	Dig,
	Emerge,
	/** Soigneur : il commence à canaliser. Seconds : préparation. */
	HealOpen,
	/** Les soins partent. */
	HealPulse,
	HealClose,
	/** Volant : il vise. Seconds : préparation. */
	DiveAim,
	/** Il pique. At : départ ; Dir : axe du piqué ; LengthCm : trajet ; Speed : m/s. */
	Dive,
	/** Il s'écrase au sol après un piqué. */
	DiveLand,
	/** Deuxième attaque : il la prépare. At, Dir : départ et axe ; Seconds : préparation ; Other : allié du fil du Soigneur. */
	LateOpen,
	/** Une entaille annoncée là où il a frappé (Élite Rémanent). At, Dir, LengthCm, WidthCm ; Seconds : alerte. */
	Echo,
	/** Jauge de rupture vidée : il s'ouvre. Seconds : étourdissement. */
	PoiseBreak,
	/** Élite Permutant : il a pris la place d'un allié. At : d'où il part ; Dir : vecteur jusqu'où il arrive (cm). Other : l'allié. */
	Swap,
	/** Il meurt, quelle qu'en soit la cause. At : ses pieds. */
	Died,
	/** Bestiaire : un coup se prépare. At, Dir, LengthCm : sa zone ; Seconds : préparation ; Zone : EBSBestiaryAttack. */
	BestiaryOpen,
	/** Bestiaire : jauge du Bourdon ou charge du Glaneur. Zone : valeur ; At et Seconds : pièce qui vole vers lui (Seconds nul : aucune). */
	BestiaryGauge
};

/** Un moment d'un ennemi. Longueurs et positions en cm ; les champs inutiles à un moment restent à zéro. */
struct BESTSLAYER_API FBSEnemyCue
{
	EBSEnemyCue Kind = EBSEnemyCue::WallSlam;
	TWeakObjectPtr<ABSEnemyBase> Enemy;
	/** Héros à l'origine (choc au mur) ; nul sinon. */
	TWeakObjectPtr<AActor> Source;
	/** Autre ennemi concerné (bout du fil du Soigneur). */
	TWeakObjectPtr<ABSEnemyBase> Other;
	FVector At = FVector::ZeroVector;
	FVector Dir = FVector::ZeroVector;
	float LengthCm = 0.f;
	float WidthCm = 0.f;
	float HalfAngleDeg = 0.f;
	float Seconds = 0.f;
	float Speed = 0.f;
	float TopCm = 0.f;
	int32 Zone = 0;
};

/**
 * Annonces des ennemis : `BSEnemyCues::OnCue().AddWeakLambda(this, [this](const FBSEnemyCue& Cue) { … })`. Le délégué est
 * commun à tous les mondes : filtrer par `Cue.Enemy->GetWorld()`. Rien ici ne change une règle.
 */
namespace BSEnemyCues
{
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnemyCue, const FBSEnemyCue&);

	BESTSLAYER_API FOnEnemyCue& OnCue();

	/** Secousse d'un gros impact ennemi (feedback.json > shake_near > Key) ressentie par le joueur local : trauma × (1 − distance / rayon)². */
	BESTSLAYER_API void ShakeNear(const UObject* Context, FName Key, const FVector& At);
}
