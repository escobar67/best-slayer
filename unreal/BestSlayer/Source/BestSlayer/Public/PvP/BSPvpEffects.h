#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSPvpFx.h"
#include "BSPvpEffects.generated.h"

class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * Pinceau du mode Débordement : redessine à chaque image les formes de BSPvpFx (Fanaux, bannières, rideaux, cadeaux,
 * jougs, brume) dans trois maillages, un par matériau d'effet. Un seul par monde, sans effet sur les règles. Chaque
 * acteur y pose sa couche ; elle part avec lui.
 *
 * Exemple : ABSPvpEffects::Ensure(*World)->SetLayer(this, [](const FVector& Eye, float Now, FBSVfxMesh& Solid,
 * FBSVfxMesh& Glow, FBSVfxMesh& Dust) { … });
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpEffects : public AActor
{
	GENERATED_BODY()

public:
	ABSPvpEffects();

	/** Now : secondes depuis la naissance de la couche. */
	using FDraw = TFunction<void(const FVector& /*Eye*/, float /*Now*/, FBSVfxMesh& /*Solid*/, FBSVfxMesh& /*Glow*/, FBSVfxMesh& /*Dust*/)>;

	/** L'acteur du monde, créé au besoin ; nul sur un serveur sans affichage. */
	static ABSPvpEffects* Ensure(UWorld& World);

	/** Couche permanente de Holder ; Draw vide : retirée. */
	void SetLayer(const UObject* Holder, FDraw Draw);

	/** Couleur « #RRGGBB » des données, en linéaire. */
	static FLinearColor Tint(const FString& Hex);
	/** Candelas par unité d'énergie de Godot, lues une fois dans arena_render.json. */
	static float CandelasPerEnergy();

	/** Lampe ponctuelle de Holder, éteinte : Glow() lui donne son énergie. */
	static UPointLightComponent* AddLamp(AActor& Holder, const FLinearColor& Color, float RangeM, bool bShadows = false);
	/** Énergie en unités de Godot, convertie comme celles de l'arène (arena_render.json). */
	void Glow(UPointLightComponent* Lamp, float Energy) const;

	/** Faille d'un mini-boss envoyé : la colonne s'ouvre pendant DelayS. */
	void PlayArrival(const FVector& Feet, const FLinearColor& Color, bool bAlly, float DelayS);
	/** Souffle de poussière : tour qui tombe, coffre qui explose. */
	void PlayDust(const FVector& Feet, float RadiusCm, float LifeS);
	/** Étincelles grises d'un coup plafonné (pvp.json > combat > capped_feedback). */
	void PlayCapped(const FVector& At, const FVector& Away);

	/** Partie finie : failles, souffles et étincelles en cours s'arrêtent net, lampes comprises. */
	void ClearMoments();

	/** Malédiction de lourdeur sur Hero : joug et lingots traînés, à la couleur de l'envoyeur. */
	void SetYoke(AActor* Hero, bool bOn, const FLinearColor& Color);
	/** Malédiction de brume sur la vue du joueur de cette machine. */
	void SetFog(bool bOn) { bFog = bOn; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FLayer
	{
		TWeakObjectPtr<const UObject> Owner;
		FDraw Draw;
		float Age = 0.f;
	};
	struct FMoment
	{
		FDraw Draw;
		float Age = 0.f;
		float Life = 1.f;
		TWeakObjectPtr<UPointLightComponent> Lamp;
		/** Énergie de la lampe selon l'âge. */
		TFunction<float(float)> Energy;
	};
	struct FYoke
	{
		TWeakObjectPtr<AActor> Hero;
		FBSPvpYokeLook Look;
		bool bOn = true;
		bool bPlaced = false;
	};

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SolidMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> GlowMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> DustMesh;

	FBSVfxMesh Solid, Shine, Dust;
	int32 SolidTier = 0, GlowTier = 0, DustTier = 0;
	TArray<FLayer> Layers;
	TArray<FMoment> Moments;
	TArray<FYoke> Yokes;
	float FogLevel = 0.f;
	float FogTime = 0.f;
	float CdPerEnergy = 14.f;
	bool bFog = false;

	void DrawYokes(const FVector& Eye, float Dt);
	static void Push(UProceduralMeshComponent& Mesh, FBSVfxMesh& Buffer, int32& Tier);
	void Dress(UProceduralMeshComponent& Mesh, const TCHAR* Path);
};
