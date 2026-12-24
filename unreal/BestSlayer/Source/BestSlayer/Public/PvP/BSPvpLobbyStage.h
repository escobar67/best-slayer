#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSPvpLobby.h"
#include "PvP/BSPvpLobbyShow.h"
#include "BSPvpLobbyStage.generated.h"

class ABSPvpArena;
class ABSPvpEffects;
class ABSPvpFanal;
class ACameraActor;
class ACharacter;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UPointLightComponent;
class USpotLightComponent;

/**
 * Décor du salon du Débordement (portage de `pvp_lobby_stage.gd`) : la vraie cour, vue au pied de mon Fanal, les quatre
 * héros choisis à leur place, un bot encore tiré au sort en silhouette. Présentation seule : la mise en scène est dans
 * FBSPvpLobbyShow, les choix dans FBSPvpLobby. ABSPvpGameMode le pose au centre de l'arène et le retire au lancement.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpLobbyStage : public AActor
{
	GENERATED_BODY()

public:
	ABSPvpLobbyStage();
	virtual ~ABSPvpLobbyStage() override;

	/** À appeler une fois, après l'apparition. bMotion faux : la caméra ne bouge pas. */
	void Build(ABSPvpArena* InArena, bool bMotion);
	/** Suit l'écran du salon : héros montrés, mise en avant, mèche, lancement. */
	void Follow(const FBSPvpLobby& Lobby);

	/** Projecteur éteint de Holder, places données depuis Origin (partagé avec l'écran de fin). */
	static USpotLightComponent* AddSpot(AActor& Holder, const FVector& Origin, const FBSPvpLobbySpot& Spot, const FLinearColor& Color, bool bShadows);
	/** Héros debout, pieds en Feet (monde), qui pose : ni chute, ni commandes. nullptr s'il est inconnu. */
	static ACharacter* PoseHero(AActor& Holder, const FString& HeroId, const FVector& Feet, const FVector& Facing);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Matière d'un héros mise de côté pendant qu'il est en silhouette. */
	struct FShade
	{
		TWeakObjectPtr<UMeshComponent> Mesh;
		int32 Index = 0;
		TWeakObjectPtr<UMaterialInterface> Before;
		TWeakObjectPtr<UMaterialInterface> Dark;
	};
	struct FPose
	{
		FString HeroId;
		TWeakObjectPtr<ACharacter> Body;
		bool bHidden = false;
		TArray<FShade> Shades;
	};

	void ShowHero(int32 Slot, const FString& HeroId);
	void Darken(FPose& Pose, int32 Slot);
	static void Reveal(FPose& Pose);
	void PlaceCamera();

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<USceneComponent> Center;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> FanalLamps[2];
	UPROPERTY(Transient) TObjectPtr<USpotLightComponent> FocusLamps[4];
	/** Garde en vie les matières de silhouette et les matières d'origine. */
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> Held;

	TUniquePtr<FBSPvpLobbyShow> Show;
	TWeakObjectPtr<ABSPvpArena> Arena;
	TWeakObjectPtr<ABSPvpEffects> Effects;
	TWeakObjectPtr<ABSPvpFanal> Fanals[2];
	TWeakObjectPtr<ACameraActor> Camera;
	FPose Poses[4];
	FLinearColor Ally = FLinearColor::White;
	FLinearColor Enemy = FLinearColor::White;
	FLinearColor Shadow = FLinearColor::Black;
	float CdPerEnergy = 14.f;
	float Charge = 0.f;
	int32 Focused = 1;
	float ShadeWait = 0.f;
};
