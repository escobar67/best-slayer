#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Progression/BSPickupLook.h"
#include "Progression/BSPickupMath.h"
#include "Vfx/BSVfxTypes.h"
#include "BSGroundPickup.generated.h"

class UMaterialInterface;
struct FBSPickupTuning;
class UProceduralMeshComponent;

/**
 * Objet au sol attiré par le héros : gemme d'XP ou lot de ressource (`xp_gem.gd`, `loot_pickup.gd`). Simple vue sans
 * tick ni collision : UBSProgressionSubsystem décide de la cible, avance l'objet et crédite le ramassage.
 * Il se montre une fois le corps tombé, repose sur le sol réel (estrades comprises) et s'allume quand un héros l'attire.
 */
UCLASS(NotPlaceable, NotBlueprintable)
class BESTSLAYER_API ABSGroundPickup : public AActor
{
	GENERATED_BODY()

public:
	ABSGroundPickup();

	/** Emplacement du propriétaire ; 0 = au plus proche (XP). */
	int32 OwnerSlot = 0;
	/** Ressource portée ; vide pour l'XP. */
	FString Resource;
	int32 Value = 1;
	FBSMagnet Magnet;
	/** Emplacement du héros qui l'attire (XP). */
	int32 PulledBy = 0;
	/** Déjà crédité : il ne compte plus, seule son image finit son vol. */
	bool bTaken = false;
	/** Tombé d'un boss : la gerbe attend la chute du corps et part de plus loin. */
	bool bBossDrop = false;

	/** Pose l'objet : forme, matière au repos et matière attirée. */
	void Build(const FBSPickupModel& InModel, const FBSPickupTuning& Tuning, UMaterialInterface* InRest, UMaterialInterface* InLit);
	/** Regroupement : nouvelle quantité, nouvelle forme (un tas d'or gagne des pièces), avec un sursaut une fois le corps tombé. */
	void Grow(int32 Amount, const FBSPickupModel& InModel);
	/** Matière d'un objet au sol ; M_Butin absente (matériaux pas encore construits) : matière simple du moteur. */
	static UMaterialInterface* MakePaint(UObject* Owner, const FBSPickupModel& Look, float LitPower, bool bAttracted);
	/** Poitrine du héros qui l'attire, à redonner à chaque image ; sans elle, l'image suspend son vol. */
	void Aim(const FVector& Chest) { Target = Chest; bAimed = true; }
	/** Présentation d'une image : apparition, vol, rotation, flottement. bTrail : traînée permise (elles sont comptées). */
	void Animate(float Dt, bool bTrail = true);
	/** L'image a atteint la poitrine du héros. */
	/** Crédité et arrivé : invisible, il reste le temps que l'hôte l'annonce aux invités, puis s'efface. */
	void Finish();
	bool HasLanded() const { return bLanded; }
	bool IsFlying() const { return Flight.bFlying && !bLanded && !bResting && !IsHidden(); }
	/** Éclat à l'arrivée, à la couleur de l'objet. */
	void Flash() const;
	/** Fin de partie : rétrécit ; vrai quand l'objet a disparu. */
	bool Vanish(float Dt);

private:
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Butin")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Rest;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Lit;

	/** Dessine la forme du modèle et repose l'objet dessus. */
	void Shape();
	/** Sol sous l'image, relatif à l'objet (cm, négatif), et sa pente. Affichage seul : la position de jeu, envoyée aux invités, ne change pas. */
	float FindGround();
	/** Vol montré d'un objet attiré : lance, avance, traîne. */
	void Fly(float Dt, bool bTrail, const FVector& Lying, float Seen);
	/** Braise d'un objet rare au repos. */
	void Glint(float Dt);
	float GlintEvery() const;
	FBSVfxRamp Ramp() const;

	FBSPickupModel Model;
	FBSPickupFlight Flight;
	/** Place de naissance ; l'image d'un objet au sol y reste. */
	FVector Home = FVector::ZeroVector;
	/** Écart de l'image au point de jeu (gemmes), et pente du sol. */
	FVector Aside = FVector::ZeroVector;
	FVector Slope = FVector(0.0, 0.0, 1.0);
	FVector Target = FVector::ZeroVector;
	bool bAimed = false;
	bool bLanded = false;
	/** Son héros est tombé en plein vol : l'image se repose en attendant. */
	bool bResting = false;
	/** Regroupement à montrer quand le corps du nouveau mort sera tombé ; négatif : aucun. */
	float GrowIn = -1.f;
	FBSPickupModel Next;
	float EarlyDelay = 0.3f;
	float BossDelay = 1.f;
	float GlintIn = 0.f;
	/** Forme dessinée ; ne se refait que si elle change. */
	int32 Drawn = -1;
	float Bottom = 0.f;
	float RevealDelay = 0.9f;
	float RevealTime = 0.35f;
	float HoverCm = 10.f;
	float BobCm = 4.f;
	float Ground = 0.f;
	/** Hauteur du centre de la forme au repos, relative à l'objet (cm). */
	float RestZ = 0.f;
	float Yaw = 0.f;
	float Clock = 0.f;
	float Age = 0.f;
	/** Temps depuis le dernier regroupement. */
	float SinceGrow = 1.0e6f;
	bool bLit = false;
	float Shrink = 1.f;
};
