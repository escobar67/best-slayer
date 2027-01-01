#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHittable.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "Hub/BSHubPractice.h"
#include "UI/Menus/BSMenuHubLayout.h"
#include "Vfx/BSHubPortal.h"
#include "BSMenuHubActor.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;
class USceneComponent;
class UBSPortalPane;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBSMenuDummyHit, int32 /*Damage*/, const FString& /*Tag*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSMenuDummyPractice, FBSHubPractice::EBeat);

/** Mannequin d'entraînement : encaisse les coups du héros sans mourir et annonce chacun d'eux ; frappe la garde de Brèche. */
UCLASS()
class BESTSLAYER_API ABSMenuHubDummy : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSMenuHubDummy();
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	FBSMenuDummyHit OnDummyHit;
	/** Élan, onde bloquée, onde passée : pour les consignes à l'écran. */
	FBSMenuDummyPractice OnPractice;
	/** L'onde ne part que pendant l'atelier, comme dans hub.gd > _physics_process. */
	void SetPractice(bool bOn) { bPracticeOn = bOn; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	/** Pied du mannequin : tout ce qui penche y est attaché. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Body;
	/** Volumes simples, tant que le modèle n'est pas importé. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Simple;
	/** Coque claire, un centimètre au-dessus du corps simple : une surcouche ne se dessine pas sur un maillage procédural. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Shell;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Model;
	/** Le coup éclaire aussi la natte et le héros. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FlashLight;
	/** Balancement au coup (degrés), amorti. */
	float Swing = 0.f;
	float SwingAge = 10.f;
	FVector SwingAxis = FVector::RightVector;
	/** Cabré de l'élan (degrés) et son axe : il se redresse en douceur si l'élan est abandonné. */
	float Lean = 0.f;
	FVector LeanAxis = FVector::RightVector;
	/** Éclat clair du coup reçu, posé par-dessus les matières. */
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FlashGlow;
	float FlashAge = 10.f;
	float FlashedAt = -10.f;
	bool bCalmFlash = false;
	bool bFlashOn = false;
	FBSHubPractice Practice;
	bool bPracticeOn = false;
	void TickPractice(float DeltaSeconds);
	void TickFlash(float DeltaSeconds);
};

/** Hub « Parvis des Astres » : décor de BSMenuHubLayout, lumières, collisions et mannequin, posés à l'origine de l'acteur. */
UCLASS()
class BESTSLAYER_API ABSMenuHubActor : public AActor
{
	GENERATED_BODY()

public:
	ABSMenuHubActor();
	virtual void Tick(float DeltaSeconds) override;
	/** Point du hub (m, repère de Godot) → monde (cm). */
	FVector PointToWorld(float X, float Y, float Z) const;
	/** Position au sol d'un point du monde, dans le plan du hub (x, z de Godot, m). */
	FVector2D WorldToPlan(const FVector& World) const;
	/** Départ du héros, face à la Porte de l'Arène. */
	FTransform GetHeroStart() const;
	ABSMenuHubDummy* GetDummy() const { return Dummy; }
	/** Voile de la Porte à la couleur choisie au Foyer ; aucune : le bleu froid du lieu. */
	void TintVeil(const FBSMenuHearth& State);
	/** Les vasques de ces ouvrages (« lame », « trait »…) flambent haut, puis retombent à leur taille. */
	void Flare(const TArray<FString>& Genres);

	/** Maillage d'une liste de faces : une section par matière. */
	static void BuildMesh(UProceduralMeshComponent* Mesh, const TArray<FBSMenuHubFace>& Faces);
	/** Meuble importé de hub_props.py, attaché à Parent ; nul s'il manque (models.json, import_models.py). */
	static UStaticMeshComponent* PutProp(AActor& Host, USceneComponent* Parent, const TCHAR* Model, const FVector& AtCm, float GodotYaw, float LeanDeg = 0.f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FFlame
	{
		TWeakObjectPtr<UPointLightComponent> Light;
		float Base = 0.f;
		float Phase = 0.f;
	};
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Decor;
	/** Voile de la Porte de l'Arène, qui respire lentement. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Veil;
	/** Repli en volumes simples : flammes et braises des vasques et du foyer, redessinées à chaque image. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Fires;
	TArray<FBSMenuHubFire> Hearths;
	/** Flambée en cours : feux touchés, leur hauteur de repos, et son début (Clock). */
	TArray<int32> Flaring;
	TArray<float> FlareRest;
	float FlareAt = -100.f;
	void TickFires();
	/** Décor en maillages importés (contacts et distances pour Lumen) ; faux s'ils manquent ou datent d'un autre plan. */
	bool RaiseDecor(const TArray<FBSMenuHubFace>& Faces);
	/** Flammes peintes : un composant par groupe (BSMenuHubLayout::GroupFlames), une section par planche ; faux si une matière ou une texture manque. */
	bool RaiseTongues();
	void TickTongues();
	TArray<FVector> Wicks;
	UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> Groups;
	TArray<int32> GroupOf;
	bool bTongues = false;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> VeilGlow;
	/** Déchirure électrique de la Porte, dessiné par l'acteur des effets ; sans lui, le voile uni reste. */
	BSHubPortal::FPortal Vortex;
	bool bVortex = false;
	/** La Porte peinte par sa matière, et ce qu'elle souffle devant les pierres ; nuls : dessin en maillage. */
	UPROPERTY(Transient) TObjectPtr<UBSPortalPane> Gate;
	UPROPERTY(Transient) TObjectPtr<UBSPortalPane> Breath;
	/** Devant les claveaux (ils dépassent de 0,8 m), derrière celui qui s'approche. */
	static constexpr float GateBreathCm = 130.f;
	/** Confie la déchirure à l'acteur des effets, dès qu'il est prêt ; le voile uni s'efface alors. */
	void RaiseVortex();
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubDummy> Dummy;
	TArray<FFlame> Flames;
	float Clock = 0.f;
};

/**
 * Mode de jeu du hub : le héros jouable, sans vagues ni HUD de combat. Le parvis est posé loin de l'arène de la
 * carte courante, avec sa propre nuit (ABSHubNight). Ouvert par UBSMenuSubsystem (`?game=/Script/BestSlayer.BSMenuHubGameMode`).
 */
UCLASS()
class BESTSLAYER_API ABSMenuHubGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSMenuHubGameMode();
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void StartPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	const FString& GetHeroId() const { return HeroId; }
	/** Vestiaire : le joueur devient ce héros là où il se tient. Faux si le héros est inconnu ou déjà porté. */
	bool WearHero(const FString& Id);

private:
	/** Héros du hub : celui de l'adresse (BSHero), sinon le dernier choisi. */
	FString HeroId = TEXT("fantassin");
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubActor> HubActor;
	ABSMenuHubActor* EnsureHub();
};
