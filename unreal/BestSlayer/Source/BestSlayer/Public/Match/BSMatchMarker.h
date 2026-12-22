#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSMatchMarker.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/** Repère de la partie dans l'arène. */
enum class EBSMatchMark : uint8
{
	/** Point d'intérêt d'un événement : obélisque et colonne de lumière. */
	Poi,
	/** Portail de la Faille. */
	Rift,
	/** Coffre de la Faille Instable. */
	Chest,
	/** Ennemi annoncé : éclats qui sortent du sol. */
	Spawn,
	/** Porte de la vague : deux montants, dont la lumière monte à l'ouverture. */
	Gate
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

	/** Porte : ouverte, en violet pour une vague de Faille. */
	void SetOpen(bool bInOpen, bool bRift);
	/** Le repère s'efface en FadeS puis se détruit. */
	void Leave(float FadeS = 0.25f);
	EBSMatchMark GetKind() const { return Kind; }

	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();
	UStaticMeshComponent* Put(int32 Form, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& Color, float Glow);
	void Tint(const FLinearColor& Color, float Glow);

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<USceneComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UPointLightComponent> Light;
	/** Parties lumineuses, animées ensemble. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Glowing;

	EBSMatchMark Kind = EBSMatchMark::Poi;
	FLinearColor Color = FLinearColor::White;
	float Life = 0.f;
	float Age = 0.f;
	float Opening = 0.f;
	bool bOpen = false;
	float FadeLeft = -1.f;
	float FadeTime = 0.25f;
};
