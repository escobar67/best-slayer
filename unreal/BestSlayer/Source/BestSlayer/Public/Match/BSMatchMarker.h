#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSMatchMarker.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Repère de la partie dans l'arène. */
enum class EBSMatchMark : uint8
{
	/** Autel du Pacte : marches, dalle, deux cornes et l'offrande qui flotte. */
	Altar,
	/** Marchand Louche : comptoir, auvent et lanternes. */
	Merchant,
	/** Convoi Écrasé : chariot penché, tourné vers sa destination. */
	Convoy,
	/** Faille Instable encore fermée : roche fendue d'où perce la lueur. */
	Breach,
	/** Portail de la Faille. */
	Rift,
	/** Coffre de la Faille Instable. */
	Chest,
	/** Ennemi annoncé : éclats qui sortent du sol. */
	Spawn,
	/** Porte de la vague : deux montants, dont la lumière monte à l'ouverture. */
	Gate,
	/** Retour du héros : trait de lumière, puis éclats qui tournent autour de lui tant qu'il est protégé. */
	Return
};

/**
 * Repère visible, sans collision ni règle : le directeur le pose, le déplace et le retire. Toujours dressé, jamais un
 * cercle plat au sol. Or pour les récompenses, violet pour la Faille, acier froid pour les événements.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSMatchMarker : public AActor
{
	GENERATED_BODY()

public:
	ABSMatchMarker();

	/** Pose un repère, pieds en Feet. Life > 0 : durée de l'annonce (s), qui règle la montée des éclats. */
	static ABSMatchMarker* Drop(UWorld& World, EBSMatchMark Kind, const FVector& Feet, float YawDeg, float Life = 0.f, bool bRift = false);
	/** Nom affiché au-dessus du repère, tourné vers la caméra. */
	void SetTitle(const FString& Words);

	/** Porte : ouverte, en violet pour une vague de Faille. */
	void SetOpen(bool bInOpen, bool bRift);
	/** Le repère s'efface en FadeS puis se détruit. */
	void Leave(float FadeS = 0.25f);
	EBSMatchMark GetKind() const { return Kind; }

	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();
	/** Trait vers le ciel d'un événement : visible par-dessus la mêlée. */
	void PutBeam();
	UStaticMeshComponent* Put(int32 Form, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& Color, float Glow);
	void Tint(const FLinearColor& Color, float Glow);

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<USceneComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UPointLightComponent> Light;
	/** Parties lumineuses, animées ensemble. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Glowing;

	UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> Title;
	/** Pièce qui flotte et tourne (offrande de l'autel). */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Floating;
	float FloatZ = 0.f;

	EBSMatchMark Kind = EBSMatchMark::Altar;
	FLinearColor Color = FLinearColor::White;
	float Life = 0.f;
	float Age = 0.f;
	float Opening = 0.f;
	bool bOpen = false;
	float FadeLeft = -1.f;
	float FadeTime = 0.25f;
};
