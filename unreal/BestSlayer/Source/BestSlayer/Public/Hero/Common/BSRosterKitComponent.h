#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroReflexEvents.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSFeedbackModels.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Math/RandomStream.h"
#include "Templates/Function.h"
#include "BSRosterKitComponent.generated.h"

class ACharacter;
class AController;
class USkeletalMeshComponent;
class UBSRosterKitComponent;

/** Coup d'un héros du roster qui a porté (chiffres de dégâts, étincelles, son d'impact). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSRosterHitInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") TObjectPtr<AActor> Target = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") int32 FinalDamage = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") bool bCrit = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") bool bKilled = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") bool bArea = false;
	/** Étiquette Godot du coup (combo, finisher, braise, couronne…). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") FName Tag;
	/** Type de dégâts (« physique », « feu », « foudre », « faille ») : code couleur. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") FName DamageType;
	/** Numéro de la frappe (FBSKitHit::Blow) : le même pour tous les ennemis qu'elle touche. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") int32 Blow = 0;
	/** Pieds de la cible au moment du coup (cm) : la cible a pu mourir depuis. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") FVector Location = FVector::ZeroVector;
	/** Direction du coup à plat (de l'origine vers la cible). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Roster") FVector Direction = FVector::ForwardVector;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnRosterHitBP, const FBSRosterHitInfo&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBSOnRosterRespawnedBP);
/** Absorbed = dégâts pris par un bouclier ou une réduction ; Passed = dégâts qui ont atteint les PV. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSOnRosterHitAbsorbedBP, float, Absorbed, float, Passed);
/** PV laissés au héros (barre de vie, battement de cœur : OnHeroHurtBP n'est pas émis sur ce coup) ; Source peut être nul. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBSOnRosterDeathPreventedBP, float, Health, float, MaxHealth, AActor*, Source);

/** Seconde fonction de tick, en fin d'image : pose les corps figés par le gel après le déplacement des capsules. */
USTRUCT()
struct FBSRosterPresentationTick : public FTickFunction
{
	GENERATED_BODY()

	UBSRosterKitComponent* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
		const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override { return TEXT("UBSRosterKitComponent::UpdateFrozen"); }
};

template <>
struct TStructOpsTypeTraits<FBSRosterPresentationTick> : public TStructOpsTypeTraitsBase2<FBSRosterPresentationTick>
{
	enum { WithCopy = false };
};

/**
 * Base moteur des héros du roster : fait tourner un kit en logique pure à 60 Hz fixes et lui sert de monde (IBSHeroWorld)
 * avec de vraies requêtes (recouvrements pour les cibles, rayons pour les murs et le sol, coups par IBSHittable, renvoi
 * des orbes). Elle porte aussi tout ce qui ne dépend pas du héros : entrées, critique, chaîne de dégâts, arrêt sur image,
 * secousse, coup de caméra, champ de vision du dash, clignotement, traversée des ennemis, coups reçus.
 *
 * Un héros en hérite et remplit les fonctions « Kit… » (voir UBSSevereKitComponent). Mètres côté kit, centimètres côté
 * Unreal : la conversion se fait ici et nulle part ailleurs.
 */
UCLASS(Abstract)
class BESTSLAYER_API UBSRosterKitComponent : public UActorComponent, public IBSHeroWorld
{
	GENERATED_BODY()

public:
	UBSRosterKitComponent();

	/** Étiquette des orbes ennemies : renvoyées, ignorées par l'aide à la visée. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Roster")
	FName EnemyProjectileTag = TEXT("EnemyProjectile");

	/** Option « Aide à la visée » : les coups s'aimantent vers l'ennemi proche de l'axe visé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Roster")
	bool bMeleeAimAssist = true;

	/** Réglage joueur Options > Secousse de l'écran (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Roster")
	float ScreenShakeSetting = 1.f;

	/** Graine des tirages (critiques, choix au hasard) : parties déterministes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Roster")
	int32 RandomSeed = 9;

	/** Règle le personnage (gravité, freinage) pour que la vitesse imposée par le kit soit tenue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Roster")
	bool bConfigureCharacterMovement = true;

	/** Le corps clignote pendant l'invulnérabilité après un coup reçu (`hero_tick.gd`). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Roster")
	bool bBlinkOnHurt = true;

	// --- Entrées ---
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void PressAttack() { bPendingAttack = true; }
	/** Clic gardé enfoncé (attaque chargée) : à tenir à jour à chaque image. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void SetAttackHeld(bool bHeld) { bAttackHeldInput = bHeld; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void PressDash() { bPendingDash = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void PressJump() { bPendingJump = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void PressSkill() { bPendingSkill = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void PressUltimate() { bPendingUltimate = true; }
	/** Direction voulue dans le monde (à plat, longueur ≤ 1), déjà relative à la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void SetMoveInput(FVector WorldDir) { MoveInput = WorldDir; }
	/** Lacet visé (degrés), celui de la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void SetAimYaw(float YawDeg) { AimYaw = YawDeg; }
	/** Tangage visé (degrés, positif = vers le haut). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster") void SetAimPitch(float PitchDeg) { AimPitch = PitchDeg; }

	/** Coup d'un ennemi (IBSHeroDamageable du personnage) ; renvoie les dégâts après l'armure, bouclier ou
	 *  non (`Combat.apply` de Godot) : un coup tout absorbé reste un coup qui touche (orbe, bond, crochet). 0 = esquivé. */
	float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet);

	/**
	 * Modificateur de coup reçu (objet, carte, augment : IBSHeroHurtHook), gardé après une réapparition. À retirer avant sa
	 * destruction, et le composant doit encore exister à ce moment-là. Pendant une étape, un coup d'ennemi ou une réapparition attend la fin du tick. Faux si le héros n'en
	 * accepte pas.
	 */
	bool AddHurtHook(IBSHeroHurtHook* Hook, int32 Order = 0);
	void RemoveHurtHook(IBSHeroHurtHook* Hook);
	/** À appeler depuis PreventHeroDeath (FBSHeroBody::SurviveLethalHit). */
	void SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds);

	/**
	 * Réapparition (`hero_life.gd > respawn`) : le héros est posé en ActorLocationCm (centre de la capsule), à l'arrêt, kit
	 * remis à zéro (jauge d'ultime gardée), gel et secousse effacés. InvulnerabilitySeconds vient de la partie
	 * (`arena_waves.json > respawn_invulnerability`, `revive.invuln`) ; HealthRatio < 1 = relevé par un allié en coop.
	 * Appelée pendant un coup, elle attend la fin du tick.
	 */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Roster")
	void RespawnHero(FVector ActorLocationCm, float InvulnerabilitySeconds, float HealthRatio = 1.f);

	// --- Lecture ---
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") bool IsConfigured() const { return bConfigured; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") bool IsDead() const { return KitBody().IsDead(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") bool IsDashing() const { return KitBody().IsDashing(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") bool IsStaggered() const { return KitBody().IsStaggered(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") float GetHealth() const { return KitBody().GetHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") float GetMaxHealth() const { return KitBody().GetMaxHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") bool IsHitstopFrozen() const;
	/** Décalage de caméra (X = droite cm, Y = haut cm, Z = roulis degrés) : secousse × réglage + kick directionnel. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") FVector GetCameraFeedback(FRotator CameraRotation) const;
	/** Supplément de champ de vision pendant le dash (degrés). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Roster") float GetDashFovKick() const { return DashFov; }

	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnRosterHitBP OnRosterHitBP;
	/** Ressenti d'un impact (gel, secousse, kick) : même structure que le Fantassin. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnHitFeedbackBP OnHitFeedbackBP;
	/** Appui gardé rendu, clic juste, Trempe, chaleur perdue : son et étincelles (BSHeroReflex.h). */
	FBSOnHeroReflex OnHeroReflex;
	/** Crans de chaleur de la Frappe au rebond (0 à HeatMax). */
	int32 GetReboundHeat() const { return KitBody().Reflex.GetHeat(); }
	/** Coup reçu ou esquive lue : porte aussi les sons « hurt » et « esquive_lue », absents des événements du kit. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnHeroHurtBP OnHeroHurtBP;
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnHeroDiedBP OnHeroDiedBP;
	/** Un modificateur a pris une part du coup. OnHeroHurtBP suit, avec Taken = 0 si tout est absorbé : éclair et son « hurt »
	 *  restent dus, comme dans Godot. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnRosterHitAbsorbedBP OnHeroHitAbsorbedBP;
	/** Mort annulée (Second souffle…), à la place de OnHeroHurtBP : Godot ne joue pas la douleur sur ce coup. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnRosterDeathPreventedBP OnHeroDeathPreventedBP;
	/** De retour en jeu, déjà placé (animation d'arrivée, caméra, traînes à couper). */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Roster") FBSOnRosterRespawnedBP OnHeroRespawnedBP;

	/** Avance d'un tick de simulation (1/60 s) : public pour les tests. */
	void StepSimulation();
	/** Pose des corps figés (seconde fonction de tick, fin d'image). */
	void UpdateFrozen();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void RegisterComponentTickFunctions(bool bRegister) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- IBSHeroWorld (mètres, pieds) ---
	virtual FVector ClipPath(const FVector& From, const FVector& To) const override;
	virtual FVector FloorPoint(const FVector& P) const override;
	virtual FVector FloorPointWithin(const FVector& P, float Depth) const override;
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override;
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override;
	virtual void QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float PitchDeg,
		float PivotHeight, TArray<uint64>& Out) const override;
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override;
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override;
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override;
	virtual bool IsAlive(uint64 Id) const override;
	virtual bool IsWindingUp(uint64 Id) const override;
	virtual bool InterruptWindup(uint64 Id) override;
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override;
	virtual void Stun(uint64 Id, float Seconds) override;
	/** Sans effet par défaut (Citadelle de Brèche). */
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override {}
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryProjectilesWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
		TArray<uint64>& Out) const override;
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override;
	/** Aucune orbe bloquée par défaut (Bastion de Brèche). */
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override { return 0; }
	virtual FVector MoveHero(const FVector& Delta) override;
	virtual float RandomUnit() override { return KitStream.FRand(); }

protected:
	/** Oublie les appuis qui attendent le prochain tick. */
	void DropPresses() { bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false; }
	/** Entrées communes d'un tick, en mètres. */
	struct FTickInput
	{
		bool bAttackPressed = false;
		bool bAttackHeld = false;
		bool bDashPressed = false;
		bool bJumpPressed = false;
		bool bSkillPressed = false;
		bool bUltimatePressed = false;
		FVector MoveDir = FVector::ZeroVector;
		float AimYawDeg = 0.f;
		float AimPitchDeg = 0.f;
		float SwingYawDeg = 0.f;
		bool bGrounded = true;
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
	};

	/** Fichiers de données communs, déjà aplatis. */
	struct FData
	{
		FBSFlatJson Hero;
		FBSFlatJson Controller;
		FBSFlatJson Feedback;
		FBSFlatJson Stats;
		FBSFlatJson Loot;
	};

	// --- À remplir par le héros ---
	/** Fiche du héros, ex. « heroes/severe.json ». */
	virtual FString KitHeroFile() const { return FString(); }
	/** Configure le kit ; faux (et des erreurs nommées) si une valeur manque : le héros ne joue pas à moitié réglé. */
	virtual bool KitLoad(const FData& Data, TArray<FString>& OutErrors) { return false; }
	/** Avance le kit d'un tick et renvoie la vitesse voulue du corps (m/s, hauteur comprise). */
	virtual FVector KitTick(const FTickInput& In) { return FVector::ZeroVector; }
	/** Joue les événements du kit depuis le dernier appel (tick ou coup reçu). */
	virtual void KitFlushEvents() {}
	virtual FBSHeroHurtResult KitReceiveHit(const FBSHeroIncomingHit& Hit) { return FBSHeroHurtResult(); }
	/** Kit remis à zéro ; le corps du personnage est déjà à sa nouvelle place (FeetMeters). */
	virtual void KitRespawn(float InvulnerabilitySeconds, float HealthRatio) {}
	/** Corps du héros (PV, dash, étourdissement). */
	virtual const FBSHeroBody& KitBody() const;
	/** Le même corps, modifiable (AddHurtHook) ; nul par défaut : le héros n'accepte alors aucun modificateur. */
	virtual FBSHeroBody* KitMutableBody() { return nullptr; }
	virtual float KitBodyYaw() const { return 0.f; }
	virtual float KitDamageStat() const { return 1.f; }
	virtual float KitCritChance() const { return 0.f; }
	virtual float KitCritDamage() const { return 2.f; }
	/** Plus grande vitesse imposée par le kit (m/s) : plafond du personnage. */
	virtual float KitFastestSpeed() const { return 30.f; }

	// --- Aides pour le héros ---
	/**
	 * Lance un changement du kit (stats, effets d'objet) tout de suite, ou juste après le tick s'il est demandé pendant un
	 * coup : un ennemi tué peut donner un objet au milieu du parcours des croissants.
	 */
	void RunOrDefer(TFunction<void()> Change);
	/** Change à chaque réapparition : un lot d'événements en cours de diffusion s'arrête là. */
	int32 GetResetCount() const { return ResetCount; }
	/** Ressenti par clés de `feedback.json` : gel (`hitstop_ms`), secousse (`shake`), kick (`shake.kick`, sans « _m »). */
	void PlayFeel(const FString& HitstopKey, const FString& ShakeKey, const FString& KickKey, uint64 TargetId, const FVector& Dir);
	void AddShake(float Trauma) { Shake.Add(Trauma); }
	AActor* FindActor(uint64 Key) const;
	FVector FeetMeters() const;
	/** Avance dans l'image depuis le dernier tick de simulation (0..1) : positions affichées sans à-coups. */
	float TickAlpha() const { return static_cast<float>(FMath::Clamp(Accumulator * 60.0, 0.0, 1.0)); }

private:
	/** Une cible candidate : pieds, rayon et hauteur (m). */
	struct FCandidate
	{
		uint64 Key = 0;
		FVector Feet = FVector::ZeroVector;
		float Radius = 0.f;
		float Height = 0.f;
	};

	/** Réglages de présentation (`feedback.json`, `hero_controller.json`). */
	struct FPresentation
	{
		int32 HitstopBudgetMs = 160;
		float ShakeMaxOffset = 0.35f;
		float ShakeMaxRollDeg = 2.f;
		float ShakeDecayPerS = 2.5f;
		float KickInS = 0.03f;
		float KickOutS = 0.12f;
		float DashFovKickDeg = 0.f;
		float DashFovLerpK = 10.f;
		float HitstopReturnS = 0.f;
		float HitstopReturnMaxM = 0.f;
		float FreezeShakeM = 0.f;
		float FreezeShakeHz = 0.f;
		FBSImpactTuning Impact;
		float MeleeSnapDeg = 0.f;
		float MeleeSnapRangeM = 4.5f;
		bool bSuperArmor = false;
		bool bBossesInterrupt = true;
		TArray<FString> Interrupters;
	};

	/** Couvert contre les zones (`enemies.json > ai > area_cover`, `area_cover.gd`), en mètres. */
	struct FAreaCover
	{
		bool bEnabled = true;
		float OriginLift = 0.6f;
		float TargetLift = 0.9f;
		float BossTargetLift = 2.f;
		float MinDistance = 0.5f;
		TArray<FString> ExemptTags;
	};

	/** Corps figé par l'arrêt sur image, puis rendu en douceur à sa place (même rendu que le Fantassin). */
	struct FFrozenMesh
	{
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		FVector FrozenWorld = FVector::ZeroVector;
		FQuat FrozenRotation = FQuat::Identity;
		FVector RelativeLocation = FVector::ZeroVector;
		FRotator RelativeRotation = FRotator::ZeroRotator;
		FVector ShakeDir = FVector::ZeroVector;
		bool bShake = false;
		bool bReleased = false;
		double FrozenAt = 0.0;
		FVector GapAtRelease = FVector::ZeroVector;
		double ReleasedAt = 0.0;
	};

	bool LoadData(TArray<FString>& OutErrors);
	void ConfigureMovement();
	void ResetFeedback();
	void Gather(const FVector& CenterMeters, float RadiusMeters, bool bProjectiles, TArray<FCandidate>& OutCandidates) const;
	template <typename TTest>
	void Collect(const FVector& Ref, float RadiusMeters, bool bProjectiles, TTest Test, TArray<uint64>& Out) const;
	float AssistedAimYaw() const;
	void FlushAfterTick();
	void ApplyRespawn(const FVector& ActorLocationCm, float InvulnerabilitySeconds, float HealthRatio);
	/** Une zone ne traverse pas le décor : vrai si un mur coupe la ligne du centre du coup au buste de la cible. */
	bool IsBehindCover(const AActor& TargetActor, const FVector& TargetFeetMeters, const FBSKitHit& Hit) const;
	/** Le kit passe après le contrôleur du joueur : les entrées de l'image servent dans la même image. */
	void FollowController();
	void StartHitstop(int32 Ms, AActor* TargetActor);
	void FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir);
	/** Rend tous les corps figés à leur place (réapparition, fin de partie). */
	void ReleaseFrozen();
	void UpdateBlink();
	FVector2D KickScreenDir(const FVector& WorldDir) const;
	double NowSeconds() const;

	FPresentation Presentation;
	FAreaCover AreaCover;
	TWeakObjectPtr<AController> FollowedController;
	/** `feedback.json` : hitstop_ms.* (ms), shake.* (trauma), shake.kick.* (m). */
	TMap<FString, float> FeelValues;
	float ChainFree = 4.f;
	float ChainSoftCap = 3.f;

	FBSHitstopModel Hitstop;
	FBSShakeModel Shake;
	FBSCameraKickModel Kick;
	mutable float LastCameraYaw = 0.f;
	mutable bool bHasCameraYaw = false;
	TArray<FFrozenMesh> Frozen;
	FBSRosterPresentationTick PresentationTick;

	/** Clé opaque (GetUniqueID) → acteur, remplie par les requêtes. */
	mutable TMap<uint64, TWeakObjectPtr<AActor>> KnownTargets;
	/** Coups portés pendant le tick, annoncés après lui (un abonné peut rappeler le kit). */
	TArray<FBSRosterHitInfo> PendingHits;
	/** Coups reçus pendant le tick (riposte immédiate d'une cible), résolus après lui. */
	TArray<FBSEnemyHitPacket> DeferredHits;
	/** Changements de stats, d'effets ou réapparition demandés pendant le tick, faits après lui. */
	TArray<TFunction<void()>> DeferredChanges;
	bool bInKitTick = false;

	FRandomStream CritStream;
	FRandomStream KitStream;
	TWeakObjectPtr<ACharacter> Character;
	bool bConfigured = false;
	bool bDeathAnnounced = false;
	bool bBlinkHidden = false;
	float DashFov = 0.f;
	double Accumulator = 0.0;
	float PreviousYaw = 0.f;
	/** Chemin des ticks déjà simulés dans l'image, pas encore fait par CharacterMovement (m). */
	FVector SubTickOffset = FVector::ZeroVector;
	/** Images de plusieurs ticks : vitesse moyenne donnée au personnage, vitesse du dernier tick rendue au kit (cm/s). */
	FVector FrameVelocitySum = FVector::ZeroVector;
	int32 FrameTicks = 0;
	FVector LastTickVelocity = FVector::ZeroVector;
	FVector SentVelocity = FVector::ZeroVector;
	bool bSentAverage = false;
	int32 ResetCount = 0;

	bool bPendingAttack = false;
	bool bAttackHeldInput = false;
	bool bPendingDash = false;
	bool bPendingJump = false;
	bool bPendingSkill = false;
	bool bPendingUltimate = false;
	FVector MoveInput = FVector::ZeroVector;
	float AimYaw = 0.f;
	float AimPitch = 0.f;
};
