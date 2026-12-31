#pragma once

#include "CoreMinimal.h"
#include "Combat/BSFeedbackModels.h"
#include "Hero/Common/BSFlatJson.h"
#include "Presentation/BSArrivalFx.h"
#include "Presentation/BSBossArrival.h"
#include "Presentation/BSBossChain.h"
#include "Presentation/BSForgeDoorModel.h"
#include "Presentation/BSBossRemains.h"
#include "Presentation/BSRecyclerShow.h"
#include "Subsystems/WorldSubsystem.h"
#include "BSBossStage.generated.h"

class ABSBossBase;
class ABSVfxWorld;
class APawn;
class APlayerController;
class UCameraComponent;
class UMeshComponent;
class UPointLightComponent;
class USpotLightComponent;

/**
 * Entrée en scène des boss, dans le moteur : trouve seul chaque boss qui apparaît, quel que soit le mode de jeu, et joue
 * son arrivée (FBSBossArrival : porte de forge enfoncée, saut géant, très grande Faille, Grand Recycleur assemblé), verrouille la caméra du joueur
 * local sur lui (`feedback.json > boss_focus`) et applique à cette caméra les secousses des boss (ABSBossBase::OnShake et
 * ABSVfxWorld::OnFeltShake), dont le réglage « secousses » du héros.
 *
 * Présentation (ADR-0005) : le boss est invulnérable pendant toute son entrée ; ses règles, ses attaques et ses dégâts ne
 * changent pas. « bs.Boss.Staging 0 » rend l'entrée simple (les secousses restent).
 */
UCLASS()
class BESTSLAYER_API UBSBossStage : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Faux : le boss entre à sa place de combat, même si la carte a une porte (arène PvP, posé au centre). */
	bool bUseDoor = true;
	/** Étiquette du second d'un Double Boss : il sort de terre, sans porte ni caméra, pendant l'entrée du premier. */
	static constexpr const TCHAR* TwinTag = TEXT("BossTwin");
	/**
	 * La caméra ne se tourne vers son entrée que pour un héros à cette distance (cm), et ses secousses faiblissent
	 * au-delà ; 0 : toujours, partout pareil.
	 */
	float FocusWithinCm = 0.f;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Faux avec « bs.Boss.Staging 0 » : les boss apparaissent sans mise en scène. */
	static bool IsStagingOn();
	/** Instant de la carte-titre et de la barre du boss (s depuis son apparition) ; Fallback sans mise en scène. */
	static float RevealOf(const ABSBossBase* InBoss, float Fallback);
	/** Le corps de ce boss mort est tenu par sa mise en scène (morceaux projetés) : ne pas le cacher. */
	static bool HoldsBody(const ABSBossBase* InBoss);
	/** Chaîne de son propre modèle, si ce boss en a une et qu'elle montre ses lancers ; nul sinon. */
	static const FBSBossChain* ChainOf(const ABSBossBase* InBoss);
	/**
	 * Vrai quand la dépouille a touché le sol pour la Index-ième fois : sa vraie chute quand elle en a une, sinon l'heure prévue.
	 * At et Share ne changent que pour une vraie chute : où elle a frappé, et la part de sa force.
	 */
	static bool CorpseLanded(const ABSBossBase* InBoss, int32 Index, float Age, float PlannedS, FVector& At, float& Share);
	/** Plan de fin : retire les morceaux de boss qui couvrent le héros vu de Eye ; vrai si l'un d'eux est parti. */
	static bool ClearSight(const UWorld* World, const FVector& Hero, const FVector& Eye);
	/** Une entrée de boss tient la caméra du joueur local. */
	static bool HoldsView(const UWorld* World);
	/** Drapeau du profil « ce boss est déjà entré devant moi » : son arrivée suivante est courte (bosses.json > arrival_short). */
	static FString SeenFlag(const FString& BossId) { return FString(TEXT("boss:")) + BossId; }
	/** Remet la porte de forge en état (entraînement : le même boss peut entrer plusieurs fois). */
	void RepairDoor();
	/** Secousse 0..1 de la caméra du joueur local ; deux demandes d'une même image ne s'additionnent pas. */
	void AddShake(float Trauma);
	/** Coup de caméra de AmountM mètres depuis From. */
	void AddKick(float AmountM, const FVector& From);
	/** Secousse ressentie à cet instant par le joueur local (cm à droite, cm en haut, roulis en degrés), pour une caméra de cinéma. */
	FVector FeltShake() const;
	/** Part de Trauma ressentie par le héros local pour un choc du boss en At ; entière si FocusWithinCm est nul. */
	float Felt(float Trauma, const FVector& At) const;
	/** Même part, pour le boss suivi le plus proche du héros local. */
	float FeltFromBoss(float Trauma) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	friend struct FBSHeroLensProbe; // test : un boss tient la vue
	/** Un boss suivi. */
	struct FShow
	{
		TWeakObjectPtr<ABSBossBase> Actor;
		FBSBossArrival Arrival;
		/** Pose du maillage au repos, relative à la capsule. */
		FTransform MeshRest = FTransform::Identity;
		float RevealS = -1.f;
		float Age = 0.f;
		bool bStaged = false;
		bool bFocus = false;
		bool bHidden = false;
		/** Sa carte-titre est passée devant ce joueur : noté dans son profil. */
		bool bNoted = false;
		/** Grand Recycleur seulement : corps en pièces, scies, morceaux. */
		TSharedPtr<FBSRecyclerShow> Recycler;
		/** Contremaître : sa chaîne pend, se lance et revient. */
		TSharedPtr<FBSBossChain> Chain;
		bool bChainTried = false;
		/** Mort : morceaux projetés, fumées, dépouille qui se défait. */
		TSharedPtr<FBSBossRemains> Remains;
		FVector LastAt = FVector::ZeroVector;
	};
	TArray<FShow> Shows;

	/** Porte de forge de l'arène. */
	struct FDoorPiece
	{
		TWeakObjectPtr<UMeshComponent> Mesh;
		EBSDoorPart Part = EBSDoorPart::LeafLeft;
		FTransform Rest = FTransform::Identity;
	};
	TArray<FDoorPiece> DoorPieces;
	FBSDoorFrame DoorAt;
	FBSForgeDoorModel Door;
	FBSVfxSheet DoorLook;
	bool bDoorFound = false;
	bool bDoorMoving = false;
	/** L'arène dont la porte est décrite ci-dessus. */
	TWeakObjectPtr<AActor> DoorOwner;

	UPROPERTY(Transient) TObjectPtr<AActor> LampActor;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> ForgeLamp;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> RiftLamp;
	UPROPERTY(Transient) TObjectPtr<USpotLightComponent> ShaftLamp;

	/** bosses.json et réglages du verrou. */
	FBSFlatJson BossJson;
	/** Data/depouilles.json : boîte de chaque morceau. */
	FBSFlatJson RemainBoxes;
	/** `feedback.json > boss_arrival` : sortie de terre. */
	FBSVfxSheet Risen;
	bool bLoaded = false;
	bool bScrapsPlaced = false;
	struct FFocusTuning { float TurnK = 6.f, AimUpM = 1.6f, PitchBiasDeg = -6.f, MaxExtraS = 0.5f, MaxUpDeg = 14.f, FrameShare = 0.42f, MinFovDeg = 34.f, ZoomK = 2.5f; float ReleaseDeg = 0.f, GiveBackS = 0.f; bool bEnabled = true; };
	FFocusTuning Tuning;

	// --- Caméra du joueur local ---
	FBSShakeModel Shake;
	FBSCameraKickModel Kick;
	float FrameTrauma = 0.f;
	/** Plus fort ressenti de choc de l'image (plancher de la secousse, pas une somme). */
	float FrameFelt = 0.f;
	double LastRealS = 0.0;
	bool bHolding = false;
	/** Le joueur a repris la vue pendant cette entrée. */
	FBSViewRelease Release;
	float HeldYaw = 0.f;
	float HeldPitch = 0.f;
	/** Champ retiré par le cadrage (degrés, vertical). */
	float ZoomDeg = 0.f;
	TWeakObjectPtr<UCameraComponent> Lens;
	FVector LensBase = FVector::ZeroVector, LensLeft = FVector::ZeroVector;
	FRotator LensBaseRot = FRotator::ZeroRotator, LensLeftRot = FRotator::ZeroRotator;
	float LensBaseFov = 0.f, LensLeftFov = 0.f;
	bool bLensTouched = false;

	TWeakObjectPtr<ABSVfxWorld> BoundVfx;
	FDelegateHandle FeltHandle;
	FDelegateHandle BossFeltHandle;

	UFUNCTION() void HandleBossShake(float Amount);
	void HandleFelt(float Trauma, const FVector& Direction, float KickM);
	void HandleBossFelt(float Trauma, const FVector& Direction, float KickM);

	void LoadTuning();
	void Watch(ABSBossBase& Actor);
	void BeginStage(FShow& Show, ABSBossBase& Actor);
	void TickShow(FShow& Show, ABSBossBase& Actor, float Dt);
	void EndStage(FShow& Show);
	/** Pose les morceaux du Grand Recycleur dès que la partie complète a tiré son boss final. */
	void PlaceScraps();
	/** Secousse de la caméra à cet instant (cm à droite, cm en haut, roulis en degrés). */
	FVector ShakeNow(const APawn* Pawn) const;
	void PlayEvent(const FShow& Show, const FBSArrivalEvent& Event);
	void ApplyPose(FShow& Show, ABSBossBase& Actor) const;

	bool FindDoor();
	void TickDoor(float Dt);
	void EnsureLamps();
	/** Feu et faisceau posés sur la porte trouvée, à ses couleurs. */
	void PlaceDoorLamps();
	void TickRift(const FShow* Rift);

	APlayerController* LocalPlayer() const;
	/** Ce joueur suit l'entrée : debout, et il n'a pas repris la vue. */
	bool MayHold(const APawn* Pawn) const;
	/** Rend la caméra telle que le héros l'a posée, puis y ajoute verrou, cadrage et secousses. */
	void TickCamera(float Dt);
	static float ShakeSetting(const APawn* Pawn);
	float AspectOf(const APlayerController& PC) const;
	FVector FeetOf(const ABSBossBase& Actor) const;
};
