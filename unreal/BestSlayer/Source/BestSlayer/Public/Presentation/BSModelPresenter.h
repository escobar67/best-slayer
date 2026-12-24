#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/BSBossAnimator.h"
#include "Animation/BSEnemyAnimator.h"
#include "Animation/BSHeroAnimator.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Presentation/BSDissolveSkin.h"
#include "Templates/UniquePtr.h"
#include "BSModelPresenter.generated.h"

class ABSBossBase;
class ABSHeroCharacter;
class UAnimSequence;
class UBSBladePresenter;
class UBSClipAnimInstance;
class UBSRosterPresenter;
struct FBSCombatEventData;
struct FBSFantassinEventData;
struct FBSModelEntry;

/**
 * Présentation d'un personnage de la scène jouable : pose le modèle importé (presentation.json > models > ModelId)
 * dans le maillage du personnage — échelle de jeu, lacet d'import, pieds au bas de la capsule — et joue ses clips
 * d'après l'état public de l'acteur (héros, ennemi ou boss), comme hero_animator.gd, enemy_animator.gd et
 * boss_model.gd. Ne décide rien du gameplay. Un modèle absent (avant l'import) laisse la capsule seule, sans erreur
 * bloquante (un avertissement au journal).
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSModelPresenter : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSModelPresenter();

	/** Id dans presentation.json > models (fantassin, faucheur, tireur, tank, petard, contremaitre). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	FName ModelId;

	/**
	 * Vrai : les clips sont choisis par les animateurs portés de Godot (Animation/, réglages animation.json),
	 * sinon par les règles simples de la scène jouable. « bs.Anim.Animators » (1 par défaut) le demande pour tous ;
	 * à 0 avant l'apparition des personnages, seuls ceux qui cochent cette case les gardent.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	bool bUseAnimators = false;

	/** Vrai si le maillage du modèle a été trouvé et posé. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation")
	bool HasModel() const { return bHasModel; }

	/**
	 * Clip imposé par une mise en scène (arrivée d'un boss) : joué en DurationS (0 = sa durée), relancé quand Key change ;
	 * il passe devant l'état du personnage jusqu'à ClearStagedClip. Un clip absent du modèle est ignoré.
	 */
	void SetStagedClip(const FString& Name, float DurationS, const FString& Key, bool bLoop);
	void ClearStagedClip();

	/**
	 * Vrai : UBSEnemyBody tient les clips de cet ennemi (Volant au sol) ; l'animateur garde sa pose et son suivi, mais ne
	 * change plus de clip, sauf à la mort. Sans effet sur les autres personnages.
	 */
	void HoldClips(bool bHeld) { bClipsHeld = bHeld; }

	/** Clip joué en ce moment (nom du jeu), vide sans modèle. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Présentation")
	FString GetPlayingClip() const { return Playing; }

	/** Le coup de cet ennemi a touché le héros : son geste se fige un instant (enemy_weight > hit_hold_s). */
	void NotifyDealtHit();
	/** Cet ennemi vient d'être touché : sens du coup (monde, à plat) et coup lourd (critique ou renforcé). */
	void NotifyStruck(const FVector& PushWorld, bool bHeavy);

	/** Clip du modèle par son nom d'asset : durée, impact et boucle ; invalide s'il manque. */
	FBSAnimClip ResolveClip(const FString& Asset);
	void ApplyClipCommand(const FBSClipCommand& Command);
	UBSClipAnimInstance* Anim() const;
	/** Hauteur du corps au-dessus du sol (cm) : lévitation, sauts de l'ultime. */
	void SetBodyLift(float LiftCm);
	/** Vrai si les accessoires du kit (remparts, éclats, lames) sont montrés par leurs vrais modèles. */
	bool ShowsKitProps() const;
	/** Garde et pointe de l'arme tenue, dans le monde (presentation.json > weapon) ; faux et sorties intactes sans arme. */
	bool WeaponLine(FVector& OutGuard, FVector& OutTip) const;

	virtual void InitializeComponent() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Séquences chargées par nom du jeu (alias résolus) ; les absentes sont notées pour ne pas les rechercher. */
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAnimSequence>> Clips;
	TSet<FString> MissingClips;
	/** Clips présents (boss : choix « le premier qui existe »). */
	TSet<FString> Available;
	/** Méta « impact » des coups du héros (fichier exporté avec le GLB). */
	TMap<FString, float> Impacts;
	TSet<FString> Loops;
	/** Sévère, Demain-9 et Brèche : leur kit n'est pas celui du Fantassin, leurs clips non plus. */
	UPROPERTY(Transient)
	TObjectPtr<UBSRosterPresenter> Roster;
	/** Croix de lames du Fantassin, lancée et rattrapée. */
	UPROPERTY(Transient)
	TObjectPtr<UBSBladePresenter> BladeProps;

	bool bHasModel = false;
	/** Mode daltonien déjà porté par la surbrillance d'annonce (EBSColorblindMode). */
	int32 OverlayMode = 0;
	/** Surbrillance d'annonce dans les couleurs du joueur, même quand l'option change en pleine partie. */
	void TintOverlay();
	bool bClipsHeld = false;
	/** Clé du clip de mise en scène en cours ; vide : aucun. */
	FString StagedKey;
	FString Playing;
	float LastHealth = -1.f;
	/** Geste tenu (s) : la locomotion ou l'état ne reprend la main qu'après. */
	float Lock = 0.f;
	float HitCooldown = 0.f;
	bool bWasFalling = false;
	bool bDeathPlayed = false;
	/** Animateurs éteints (bs.Anim.Animators 0) : l'animateur du boss ne sert qu'aux signaux de son (audit AAA S01). */
	bool bBossSoundOnly = false;
	/** Clip simulé de l'animateur pour le son : temps restant (s) et boucle. */
	float SoundClipLeftS = 0.f;
	bool bSoundClipLoop = true;
	bool bSoundDeathPlayed = false;
	/** Temps depuis la mort (s) ; négatif : en vie. Fin : corps disparu, négatif : pas de dépouille. */
	float CorpseAge = -1.f, CorpseStart = 0.f, CorpseEnd = -1.f;
	int32 LastLivePhase = 0;
	FBSDissolveSkin CorpseSkin;
	FBSDissolveBreath CorpseBreath;
	FDelegateHandle CombatHandle, KitHandle;

	UAnimSequence* Clip(const FString& Name);
	/** Joue Name (nom du jeu) ; faux s'il manque. */
	bool Play(const FString& Name, bool bLoop, float Rate = 1.f, float StartTime = 0.f, bool bRestart = false, float BlendS = -1.f);
	float ClipLength(const FString& Name);
	void ProbeClips(const FBSModelEntry& Model);

	void TickHero(ABSHeroCharacter* Hero, float Dt);
	void TickEnemy(ABSEnemyBase* Enemy, float Dt);
	void TickBoss(ABSBossBase* Boss, float Dt);
	/** Dépouille d'un ennemi : le clip de mort se joue, puis le corps se défait en braises (feedback.json > enemy_dissolve). */
	void TickCorpse(ABSEnemyBase* Enemy, float Dt);
	void HandleCombatEvent(const FBSCombatEventData& Event);

	// --- Animateurs portés de Godot (Animation/), actifs si bUseAnimators ou bs.Anim.Animators -------------------
	TUniquePtr<FBSHeroAnimator> HeroAnimator;
	TUniquePtr<FBSEnemyAnimator> EnemyAnimator;
	TUniquePtr<FBSBossAnimator> BossAnimator;
	/** Phases d'IA reçues depuis la dernière image, dans l'ordre (Tireur : Active puis Recover dans le même tick). */
	TArray<int32> PhaseQueue;
	/** Temps passé dans la phase en cours (s). */
	float AnimPhaseClock = 0.f;
	/** Pose du maillage posée à l'initialisation (pieds au bas de la capsule, lacet d'import). */
	FVector MeshBaseLocation = FVector::ZeroVector;
	FRotator MeshBaseRotation = FRotator::ZeroRotator;
	/** Tour complet du modèle au moulinet : attente, durée, temps écoulé (s) ; négatif = aucun. */
	float SpinWait = 0.f;
	float SpinTurn = 0.f;
	float SpinElapsed = -1.f;

	bool CreateAnimators();
	void HandleFantassinEvent(const FBSFantassinEventData& Event);
	void HandleCombatEventAnimator(const FBSCombatEventData& Event);
	void TickHeroAnimator(ABSHeroCharacter* Hero, float Dt);
	void TickEnemyAnimator(ABSEnemyBase* Enemy, float Dt);
	void TickBossAnimator(ABSBossBase* Boss, float Dt);
	void TickModelSpin(float Dt);
	void FlushHeroAnimator();
	/** Coup reçu (OnHeroHurtBP) : réaction du héros, sauf esquive, brûlure et super-armure. */
	UFUNCTION()
	void HandleHeroHurt(const FBSHeroHurtInfo& HurtInfo);
	/** Coup du héros qui porte (OnHitLandedBP) : l'ennemi touché apprend d'où il vient et s'il est lourd. */
	UFUNCTION()
	void HandleHitLanded(const FBSHitLandedInfo& HitInfo);
	UFUNCTION()
	void HandleEnemyPhase(ABSEnemyBase* PhaseOwner, EBSEnemyPhase EnteredPhase);
	/** Sens et force du dernier coup reçu par l'ennemi, lus au prochain Tick. */
	FVector StruckPushWorld = FVector::ZeroVector;
	bool bStruckHeavy = false;
};
