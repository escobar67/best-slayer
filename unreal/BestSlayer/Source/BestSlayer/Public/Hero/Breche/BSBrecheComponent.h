#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroReflexEvents.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSFeedbackModels.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Hero/Breche/BSBrecheKit.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Math/RandomStream.h"
#include "BSBrecheComponent.generated.h"

class ACharacter;
class UBSBrecheComponent;
class USkeletalMeshComponent;

/** Événement du kit de Brèche (miroir Blueprint de EBSBrecheEvent, même ordre). */
UENUM(BlueprintType)
enum class EBSBrecheEventKind : uint8
{
	SwingStart, RempartLaunch, RempartHit, Wave, GuardOpen, GuardClose, GuardHit, GuardArmor, SkillThrow, GuardBurst,
	RamStart, RamHit, RamEnd, ChargeStart, ChargeReady, ChargeFull, ChargePulse, ChargeCancel, Push, Leap, Jump,
	PlungeStart, PlungeLand, PlungeLine, PlungeCancel, UltWindup, UltRelease, CitadelPull, UltCancel, BastionRaise, BastionFall,
	AttackCancelled, FrontBlock, ComboCue, Sound
};
static_assert(static_cast<uint8>(EBSBrecheEventKind::Sound) == static_cast<uint8>(EBSBrecheEvent::Sound),
	"EBSBrecheEventKind doit suivre l'ordre de EBSBrecheEvent");

/**
 * Événement pour l'animation, les VFX et les sons (positions en cm). Clips et notifications à brancher côté
 * animation : SwingStart (Step 0 « breche_droite », 1 « breche_gauche », 2 « breche_rupture »), GuardOpen/GuardClose
 * (« breche_garde »), SkillThrow (« breche_lancer »), RamStart/RamEnd (« breche_belier »), ChargeStart/Push
 * (« breche_mur » puis « breche_poussee »), Leap, PlungeStart/PlungeLand (« breche_chute »), UltWindup/UltRelease
 * (« breche_citadelle »). Les remparts eux-mêmes suivent GetRempartPose (pas de clip).
 */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBrecheEventInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") EBSBrecheEventKind Kind = EBSBrecheEventKind::SwingStart;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") int32 Step = -1;
	/** Rempart : 0 = gauche (RempartL), 1 = droit (RempartR). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") int32 Side = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FVector Direction = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FVector From = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FVector To = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float RadiusCm = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float DurationS = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float Ratio = 0.f;
	/** Largeur totale et demi-angle de la zone (faille en ligne, Bastion, Poussée) : télégraphes sans chiffre recopié. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float WidthCm = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float HalfAngleDeg = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bFlag = false;
	/** Annonce d'enchaînement, étiquette de l'onde ou événement sonore (audio.json). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FName Name;
};

/** Un coup de Brèche qui a porté (chiffres de dégâts, étincelles violettes « faille »). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBrecheHitInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") TObjectPtr<AActor> Target = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") int32 FinalDamage = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bCrit = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FName Tag;
	/** Numéro de la frappe (FBSKitHit::Blow) : le même pour tous les ennemis qu'elle touche. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") int32 Blow = 0;
	/** « faille » (remparts, ondes, ultime) ou « physique » (Poussée, Chute) : couleur des étincelles et des chiffres. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FName DamageType;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FVector Direction = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bArea = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bKilled = false;
	/** Première cible d'un coup renforcé par une esquive lue : gerbes or. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bEmpowered = false;
};

/** Coup reçu par Brèche (garde comprise). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBrecheHurtInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") int32 Taken = 0;
	/** Le coup touche, même si un bouclier a tout pris (Taken = 0) : douleur, son et indicateur restent dus. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bLanded = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bEvaded = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bReadDodge = false;
	/** Encaissé en garde ou par le Mur d'acier : étincelles sur le rempart, pas d'éclair rouge. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bAbsorbed = false;
	/** bAbsorbed par le Mur d'acier (clic tenu) et non par la garde de la compétence. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bFrontBlock = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bStaggered = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bDied = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") bool bSoft = false;
	/** Origine du coup (cm) et recul (cm/s) : indicateur de direction et sursaut, même sans Source (piège, orbe orpheline). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FVector From = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float KnockbackCm = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FName Tag;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float Health = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float MaxHealth = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") TObjectPtr<AActor> Source = nullptr;
	/** Identifiant de l'auteur, même mort (tir en vol, zone au sol). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") FName SourceId;
	/** Force de la secousse demandée par ce coup : la manette vibre pareil. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Brèche") float Trauma = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnBrecheEventBP, const FBSBrecheEventInfo&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnBrecheHitBP, const FBSBrecheHitInfo&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnBrecheHurtBP, const FBSBrecheHurtInfo&, Hurt);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBSOnBrecheDiedBP);
/** Absorbed = dégâts pris par un bouclier ou une réduction ; Passed = dégâts qui ont atteint les PV. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSOnBrecheHitAbsorbedBP, float, Absorbed, float, Passed);
/** PV laissés au héros ; Source peut être nul. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBSOnBrecheDeathPreventedBP, float, Health, float, MaxHealth, AActor*, Source);
/** Versions C++ (présentation native, tests), diffusées juste avant celles des Blueprints. */
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnBrecheEvent, const FBSBrecheEventInfo&);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnBrecheHit, const FBSBrecheHitInfo&);
/** Orbe ennemie détruite par un mur du Bastion (éclat à cet endroit, en cm). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnBrecheBlockedBP, FVector, Where);

/**
 * Seconde fonction de tick du composant, en fin d'image (TG_PostUpdateWork) : pose les corps figés par l'arrêt sur
 * image APRÈS le déplacement des capsules (même principe que FBSHitstopPresentationTick du Fantassin).
 */
USTRUCT()
struct FBSBrechePresentationTick : public FTickFunction
{
	GENERATED_BODY()

	UBSBrecheComponent* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
		const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override { return TEXT("UBSBrecheComponent::UpdateFrozen"); }
};

template <>
struct TStructOpsTypeTraits<FBSBrechePresentationTick> : public TStructOpsTypeTraitsBase2<FBSBrechePresentationTick>
{
	enum { WithCopy = false };
};

/**
 * Brèche dans Unreal : fait tourner FBSBrecheKit à 60 Hz fixes et lui prête le monde (IBSHeroWorld) avec de vraies
 * requêtes de collision par type d'objet : cibles (Pawn et WorldDynamic, forme exacte jugée par BSHitGeometry ; un boss
 * qui ignore le canal Pawn en charge reste touchable), murs et sol (décor bloquant et cubes du Grand Recycleur), coups par IBSHittable (repli TakeDamage), étourdissement par
 * ABSEnemyBase::Stun, attraction par déplacement balayé, orbes du Bastion détruites.
 * Réglages : heroes/breche.json, hero_controller.json, feedback.json, stats.json, loot_items.json (BSFlatJsonLoader).
 *
 * Entrées : PressAttack, SetAttackHeld, PressDash, PressJump, PressSkill, PressUltimate, SetMoveInput, SetAimYaw,
 * SetAimPitch.
 * Présentation : OnBrecheEventBP, OnHitLandedBP, OnHeroHurtBP, GetRempartPose, GetCameraFeedback, GetDashFovKick.
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSBrecheComponent : public UActorComponent, public IBSBrecheWorld
{
	GENERATED_BODY()

public:
	UBSBrecheComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Brèche")
	FName EnemyTag = TEXT("Enemy");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Brèche")
	FName EnemyProjectileTag = TEXT("EnemyProjectile");
	/** Option « Aide à la visée » : le combo s'aimante vers l'ennemi proche de l'axe visé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Brèche")
	bool bMeleeAimAssist = true;
	/** Réglage joueur Options > Secousse de l'écran (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Brèche")
	float ScreenShakeSetting = 1.f;
	/** Graine des critiques et tirages (déterminisme des parties). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Brèche")
	int32 RandomSeed = 1;
	/** Règle le mouvement du personnage pour tenir la vitesse imposée par le kit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Brèche")
	bool bConfigureCharacterMovement = true;
	/** Le héros traverse les ennemis, comme Godot (masque 1, décor seul) : le bélier fend la meute au lieu de buter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Brèche")
	bool bPassThroughPawns = true;
	/** Clignotement du corps pendant l'invulnérabilité qui suit un coup reçu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Brèche")
	bool bBlinkOnHurt = true;

	// --- Entrées ---
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void PressAttack() { bPendingAttack = true; }
	/** Place devant pour le pas imposé (m, négative sans cible), mesurée ici : l'invité l'envoie dans sa trame. */
	float AskStepRoom(bool bPressed) const { return bPressed || Kit.WantsSwingAim() ? StepRoomMeters(false) : -1.f; }
	/** Héros tenu par le réseau : la place vient de la trame de son joueur ; ce poste la réduit encore, il ne l'agrandit pas. */
	void GiveStepRoom(float RoomM) { bStepGiven = true; GivenStepRoom = RoomM; }
	void ForgetStepRoom() { bStepGiven = false; }
	/** Clic tenu (Mur d'acier) : vrai tant que le bouton d'attaque est enfoncé. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void SetAttackHeld(bool bHeld) { bAttackHeldInput = bHeld; }
	/** Fin de partie : plus rien ne part, ni appui en attente, ni coup, ni ultime. */
	void StandDown()
	{
		bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
		Kit.StandDown();
	}
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void PressDash() { bPendingDash = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void PressJump() { bPendingJump = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void PressSkill() { bPendingSkill = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void PressUltimate() { bPendingUltimate = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void SetMoveInput(FVector WorldDir) { MoveInput = WorldDir; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void SetAimYaw(float YawDeg) { AimYaw = YawDeg; }
	/** Hauteur visée (degrés, positif = vers le haut) : les remparts du combo partent vers le viseur. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void SetAimPitch(float PitchDeg) { AimPitch = FRotator::NormalizeAxis(PitchDeg); }

	/**
	 * Objet ramassé (`loot_items.json > items`, par id) : stats par stats.json > item_stat_map et effet spécial. Refusé si l'objet est
	 * à un autre héros ou déjà au maximum d'exemplaires (`max_stacks`). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") bool ApplyLootItem(FName ItemId);
	/** Retire un exemplaire. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void RemoveLootItem(FName ItemId);

	/**
	 * Coup d'un ennemi (relayé par le personnage, IBSHeroDamageable). Renvoie les dégâts après l'armure, bouclier ou non
	 * (`Combat.apply` de Godot) : un coup tout absorbé reste un coup qui touche ; 0 = esquivé. Reçu pendant le tick du kit
	 * ou pendant un autre coup, il renvoie 0 et attend la fin du tick.
	 */
	float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet);

	/**
	 * Modificateur de coup reçu (objet, carte, augment : IBSHeroHurtHook), gardé après une réapparition. À retirer avant sa
	 * destruction, et le composant doit encore exister à ce moment-là. Faux si Hook est nul.
	 */
	bool AddHurtHook(IBSHeroHurtHook* Hook, int32 Order = 0);
	void RemoveHurtHook(IBSHeroHurtHook* Hook);
	/** À appeler depuis PreventHeroDeath (FBSHeroBody::SurviveLethalHit). */
	void SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds);

	/**
	 * Modificateur de stat qui ne vient pas d'un objet (carte, niveau, série, pacte), même contrat que Sévère : faux si la
	 * stat est inconnue de stats.json. Les objets passent par ApplyLootItem, qui pose déjà leurs stats. Demandé pendant un
	 * tick du kit ou un coup reçu, il est appliqué juste après.
	 */
	bool AddStatModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& SourceName);
	void RemoveStatSource(const FString& SourceName);
	/** Fin de partie, cartes ouvertes : la charge du Mur d'acier tombe sans coup. */
	void AbandonCharge() { Kit.AbandonCharge(); }

	// --- Lecture (HUD, animation) ---
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsConfigured() const { return bConfigured; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsDead() const { return Kit.GetBody().IsDead(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetHealth() const { return Kit.GetBody().GetHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetMaxHealth() const { return Kit.GetBody().GetMaxHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsAttacking() const { return Kit.IsAttacking(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") int32 GetComboStep() const { return Kit.ComboStep(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsGuarding() const { return Kit.IsGuarding(); }
	/** Stock de garde / plafond (jauge du rempart). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetStockRatio() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsCharging() const { return Kit.IsCharging(); }
	/** Charge du Mur d'acier (−1 sous le minimum, puis 0..1). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetChargeRatio() const { return Kit.CurrentChargeRatio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsRamming() const { return Kit.IsRamming(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsPlunging() const { return Kit.IsPlunging(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsCastingUltimate() const { return Kit.IsCastingUltimate(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetUltimateRatio() const { return Kit.GetGauge().Ratio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetSkillCooldownRatio() const { return Kit.GetBody().SkillCooldownRatio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetDashCooldownRatio() const { return Kit.GetBody().GetDash().CooldownRatio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") int32 GetBastionWalls() const { return Kit.BastionWalls(); }
	/** Position d'un rempart (Side 0 gauche, 1 droit, cm) et degrés de lacet à ajouter à celui du corps (vol ou ouverture). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") FVector GetRempartPose(int32 Side, float& OutSpinDeg, bool& bOutInFlight) const;
	/** Décalage caméra (X droite cm, Y haut cm, Z roulis degrés) : secousse × réglage + kick. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") FVector GetCameraFeedback(FRotator CameraRotation) const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") bool IsHitstopFrozen() const;
	/** Degrés à ajouter au champ de vision (bélier), lissés et multipliés par le réglage de secousse. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Brèche") float GetDashFovKick() const { return DashFov; }
	/** Réapparition, une fois l'acteur placé : face de l'acteur, protection (s), part des PV max. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Brèche") void ResetBreche(float InvulnerabilityS = 0.f, float HealthRatio = 1.f);

	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheEventBP OnBrecheEventBP;
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheHitBP OnHitLandedBP;
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheHurtBP OnHeroHurtBP;
	/** Gel, secousse et kick réellement demandés par un coup porté (la manette vibre de la même force). */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnHitFeedbackBP OnHitFeedbackBP;
	/** Appui gardé rendu, clic juste, Trempe, chaleur perdue : son et étincelles (BSHeroReflex.h). */
	FBSOnHeroReflex OnHeroReflex;
	/** Crans de chaleur de la Frappe au rebond (0 à HeatMax). */
	int32 GetReboundHeat() const { return Kit.GetBody().Reflex.GetHeat(); }
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheDiedBP OnHeroDiedBP;
	/** Un modificateur a pris une part du coup. OnHeroHurtBP suit, avec Taken = 0 si tout est absorbé. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheHitAbsorbedBP OnHeroHitAbsorbedBP;
	/** Mort annulée (Second souffle…), à la place de OnHeroHurtBP : Godot ne joue pas la douleur sur ce coup. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheDeathPreventedBP OnHeroDeathPreventedBP;
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Brèche") FBSOnBrecheBlockedBP OnProjectileBlockedBP;

	FBSOnBrecheEvent OnBrecheEvent;
	FBSOnBrecheHit OnHitLanded;

	const FBSBrecheKit& GetKit() const { return Kit; }
	/** Coop : retard (s) à ajouter à l'âge de la garde (FBSBrecheKit::SetGuardLead). */
	void SetGuardLead(float Seconds) { Kit.SetGuardLead(Seconds); }
	/** Logique modifiable, pour les objets (Items/) : à toucher hors du tick du kit seulement. */
	FBSBrecheKit& MutableKit() { return Kit; }

	/** Avance d'un tick de simulation (1/60 s) : public pour les tests. */
	void StepSimulation();
	/** Pose des corps figés (seconde fonction de tick, fin d'image). */
	void UpdateFrozen();

	// --- IBSHeroWorld (mètres) ---
	virtual FVector ClipPath(const FVector& From, const FVector& To) const override;
	virtual bool HasClearLineTo(const FVector& A, const FVector& B, uint64 TargetId) const override;
	virtual FVector FloorPoint(const FVector& P) const override;
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override;
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override;
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override;
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override;
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override;
	virtual bool IsAlive(uint64 Id) const override;
	virtual bool IsWindingUp(uint64 Id) const override;
	virtual bool InterruptWindup(uint64 Id) override;
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override;
	virtual void Stun(uint64 Id, float Seconds) override;
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override;
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override;
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override;
	virtual FVector MoveHero(const FVector& Delta) override;
	virtual float RandomUnit() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void RegisterComponentTickFunctions(bool bRegister) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FCandidate
	{
		TWeakObjectPtr<AActor> Actor;
		uint64 Id = 0;
		FVector Feet = FVector::ZeroVector;
		float Radius = 0.4f;
		float Height = 1.8f;
	};

	/** Corps figé par l'arrêt sur image, puis rendu en douceur à sa place. */
	struct FFrozenMesh
	{
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		FVector FrozenWorld = FVector::ZeroVector;
		FQuat FrozenRotation = FQuat::Identity;
		FVector RelativeLocation = FVector::ZeroVector;
		FRotator RelativeRotation = FRotator::ZeroRotator;
		FVector OwnerForward = FVector::ForwardVector;
		FVector ShakeDir = FVector::ZeroVector;
		bool bShake = false;
		bool bReleased = false;
		double FrozenAt = 0.0;
		FVector GapAtRelease = FVector::ZeroVector;
		double ReleasedAt = 0.0;
	};

	/** Cible attirée (`enemy_base.gd > pull_toward`) : vitesse à plat qui retombe de 30 m/s². */
	struct FPull
	{
		TWeakObjectPtr<AActor> Actor;
		uint64 Id = 0;
		FVector Direction = FVector::ZeroVector;
		float Speed = 0.f;
	};

	void StepPulls();
	/** Annonce des touches (après la simulation, ou tout de suite pour un coup rendu hors tick). */
	void FlushHits();
	void AnnounceDeath();
	void RunOrDefer(TFunction<void()> Change);
	void ApplyDeferredChanges();
	/** Le bélier va buter contre un mur au prochain pas (corps entier, pas le sol ni les pentes marchables). */
	bool RamWallAhead(const FVector& VelocityCm) const;
	/** Part du déplacement (0..1) que le corps, bordures basses ignorées, peut faire avant un mur. */
	float DecorFraction(const FVector& DeltaCm) const;
	void Gather(const FVector& CenterMeters, float RadiusMeters, TArray<FCandidate>& Out) const;
	/** Pieds et gabarit d'un acteur : capsule d'un personnage, sinon boîte englobante. */
	static FCandidate MakeCandidate(AActor* A);
	const FCandidate* FindCandidate(uint64 Id) const;
	AActor* ActorOf(uint64 Id) const;
	FVector FeetMeters() const;
	float AssistedAimYaw() const;
	/** Place libre pour le pas d'attaque (m), murs, vide et zones compris ; négative = pas de cible. bGiven : celle de la trame, si le réseau tient ce héros. */
	float StepRoomMeters(bool bGiven) const;
	bool bStepGiven = false;
	float GivenStepRoom = -1.f;
	double NowSeconds() const;
	void ApplyFeedback(const FBSHitFeedback& Fb, const TArray<TWeakObjectPtr<AActor>>& HitActors);
	void StartHitstop(int32 Ms, const TArray<TWeakObjectPtr<AActor>>& Targets);
	void FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir);
	void ReleaseFrozen();
	void UpdateBlink();
	FVector2D KickScreenDir(const FVector& WorldDir) const;
	void UpdateFacing(float DeltaTime);
	void Broadcast(const FBSBrecheEventData& E);

	FBSBrecheKit Kit;
	FBSBrecheConfig Config;
	FBSFlatJson StatsJson;
	FBSFlatJson LootJson;
	bool bConfigured = false;
	TWeakObjectPtr<ACharacter> Character;
	FRandomStream Random;

	/** Cibles vues pendant la simulation (identifiant → acteur) : rafraîchies à chaque requête. */
	mutable TMap<uint64, FCandidate> Known;

	double Accumulator = 0.0;
	bool bPendingAttack = false;
	bool bAttackHeldInput = false;
	bool bPendingDash = false;
	bool bPendingJump = false;
	bool bPendingSkill = false;
	bool bPendingUltimate = false;
	FVector MoveInput = FVector::ZeroVector;
	float AimYaw = 0.f;
	float AimPitch = 0.f;
	bool bWasBlocked = false;
	bool bDeathAnnounced = false;
	bool bSnapFacing = false;

	FBSHitstopModel Hitstop;
	FBSShakeModel Shake;
	FBSCameraKickModel Kick;
	float MeleeSnapDeg = 0.f;
	float MeleeSnapRangeM = 0.f;
	float ChainFree = 4.f;
	float ChainSoftCap = 3.f;
	/** Touches du tick : annoncées après la simulation, figées avec le ressenti du tick. */
	TArray<FBSBrecheHitInfo> TickHits;
	TArray<FFrozenMesh> Frozen;
	TArray<FPull> Pulls;
	FBSBrechePresentationTick PresentationTick;
	/** Avance de la simulation (m) entre deux sous-ticks d'une même image : le moteur n'a pas encore bougé la capsule. */
	FVector SubTickOffset = FVector::ZeroVector;
	FBSImpactTuning Impact;
	float DashFov = 0.f;
	bool bBlinkHidden = false;
	/** Direction du corps à prendre net (coup, Poussée), au lieu de la face lissée. */
	FVector SnapDir = FVector::ForwardVector;
	/** Déplacement demandé par tous les ticks de l'image (m) ; vitesse moyenne donnée au moteur et vitesse du kit à reprendre. */
	FVector FrameMove = FVector::ZeroVector;
	FVector AppliedMean = FVector::ZeroVector;
	FVector KitVelocity = FVector::ZeroVector;
	bool bMeanApplied = false;
	/** Exemplaires portés par objet. */
	TMap<FString, int32> LootOwned;
	/** Le kit travaille (tick ou coup reçu) : ripostes et réapparition attendent la fin du tick. */
	bool bInStep = false;
	TArray<FBSEnemyHitPacket> DeferredHits;
	TArray<TFunction<void()>> DeferredChanges;
	/** Change à chaque réapparition : ce qui restait à annoncer appartient à la vie d'avant. */
	int32 ResetCount = 0;
	bool bEmpoweredShown = false;
	bool bResetPending = false;
	float PendingInvulnerabilityS = 0.f;
	float PendingHealthRatio = 1.f;
	/** Sens du kick à l'écran fixé au moment du coup, depuis le lacet du dernier GetCameraFeedback. */
	mutable float LastCameraYaw = 0.f;
	mutable bool bHasCameraYaw = false;
};
