#pragma once

#include "Combat/BSCombatConfig.h"
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroStats.h"
#include "Match/BSMatchPlay.h"
#include "Presentation/BSBossCamera.h"
#include "Vfx/BSVfxFeedback.h"
#include "BSMatchHeroRig.generated.h"

struct FBSHeroReflexEvent;
class ACharacter;
class UBSBrecheComponent;
class UBSDemain9KitComponent;
class UBSHeroCombatComponent;
class UBSHeroItemsComponent;
class UBSSevereKitComponent;
class FBSUltimateGauge;
class UCameraComponent;
class USpringArmComponent;
struct FBSBrecheHitInfo;
struct FBSCombatEventData;
struct FBSDemain9HitInfo;
struct FBSEnemyHitPacket;
struct FBSHeroDuelState;
struct FBSHitPacket;
struct FBSItemDef;
struct FBSItemHitInfo;
struct FBSRosterHitInfo;
struct FBSBrecheEventInfo;
struct FBSBrecheHurtInfo;
struct FBSDemain9EventInfo;
struct FBSHeroHurtInfo;
struct FBSSevereEventInfo;

/** Ce qu'une partie suspendue garde du héros, en plus de ses stats. */
struct BESTSLAYER_API FBSMatchVitals
{
	float Health = 0.f;
	/** Charge de l'ultime (points). */
	float Ultimate = 0.f;
	/** Recharge restante de la compétence (s). */
	float SkillCooldown = 0.f;
	int32 BreathKillsLeft = 0;
	/** Dettes de la Faille déjà consommées. */
	int32 DebtsUsed = 0;
	/** Brèche : armure gagnée en garde. */
	float GuardArmor = 0.f;
};

/** Coup porté par le héros de la partie, quel que soit son kit. */
struct BESTSLAYER_API FBSMatchHit
{
	TWeakObjectPtr<AActor> Target;
	int32 Damage = 0;
	bool bCrit = false;
	bool bArea = false;
	/** Renforcé par le kit : pèse comme un critique sur le corps touché. */
	bool bEmpowered = false;
	/** Étiquette Godot du coup (finisher, dash_attack…) et type de dégâts (physique, feu, foudre, faille). */
	FName Tag;
	FName DamageType;
	FVector Direction = FVector::ForwardVector;
	/** Coup d'un objet, pas d'un geste du héros : ses effets ne portent pas la couleur du héros. */
	bool bItem = false;
};

/** Ce qu'on a demandé au héros depuis la dernière lecture (UBSMatchHeroRig::TakeCommands). */
struct BESTSLAYER_API FBSMatchCommands
{
	enum : int32 { Attack = 1, Dash = 2, Jump = 4, Skill = 8, Ultimate = 16, Abandon = 32 };
	/** Appuis, gardés jusqu'à la lecture. */
	int32 Pressed = 0;
	bool bAttackHeld = false;
	/** Direction voulue dans le monde, à plat, et visée (degrés). */
	FVector Move = FVector::ZeroVector;
	float AimYaw = 0.f;
	float AimPitch = 0.f;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnMatchHit, const FBSMatchHit&);
DECLARE_MULTICAST_DELEGATE_FourParams(FBSOnMatchSwing, const FVector& /*Dir*/, float /*ReachCm*/, float /*HalfAngleDeg*/, int32 /*Step*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnMatchHurt, const FVector& /*From*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnMatchDodge, const FVector2D& /*Move*/);

/**
 * Un même volant pour les quatre héros : entrées, jauges, réapparition, stats de Progression et caméra à l'épaule. Le
 * contrôleur, le directeur et le HUD de la partie ne parlent qu'à lui et ignorent quel kit est dessous. Il ne décide
 * rien du combat.
 *
 * Caméra : mêmes réglages que le Fantassin jouable (hero_controller.json, feedback.json > boss_fight_camera). Le
 * Fantassin garde la sienne : le volant ne prend que celle qu'il a créée.
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSMatchHeroRig : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSMatchHeroRig();

	/** À appeler dans le constructeur du personnage. bWithCamera faux : il a déjà sa caméra. */
	static UBSMatchHeroRig* Build(ACharacter& Hero, FName InHeroId, bool bWithCamera);
	/** Volant d'un pion ; nullptr s'il n'en a pas. */
	static UBSMatchHeroRig* Of(const AActor* Actor);

	/** Identifiant du jeu (severe, demain_9, breche, fantassin). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Partie") FName HeroId;

	// --- Entrées ----------------------------------------------------------------------------------------------------
	void PressAttack();
	void SetAttackHeld(bool bHeld);
	void PressDash();
	void PressJump();
	void PressSkill();
	void PressUltimate();
	/** Direction voulue dans le monde, à plat, longueur ≤ 1. */
	void SetMove(const FVector& WorldDir);
	/** Regard de la caméra (degrés). */
	void SetAim(float YawDeg, float PitchDeg);
	/** Option « Aide à la visée » : aimant des frappes de mêlée. */
	void SetAimAssist(bool bOn);
	/** Lacet de la caméra, sans la correction d'épaule de la visée : le boss y lit le sens des esquives. À appeler après SetAim. */
	void SetCameraYaw(float YawDeg) { if (!bInputLocked) { LookYaw = YawDeg; } }
	/** Perd la charge en cours sans rien lancer, pour les quatre héros : le jeu relâche le clic à la place du joueur. */
	void AbandonCharge();
	/**
	 * Relâche le clic d'un pion à la place du joueur (menus) : la charge se perd, rien ne part à la reprise. Vaut aussi
	 * pour un héros sans volant (salle d'entraînement).
	 */
	static void ReleaseAttack(const AActor* Actor);
	/** Fin de partie : plus aucune entrée n'arrive au kit, et rien de ce qui se préparait ne part. */
	void SetInputLocked(bool bLocked);
	bool IsInputLocked() const { return bInputLocked; }
	/**
	 * Un geste imposé tient le héros (exécution d'un boss) : ni commande ni coup ne l'atteint, la caméra reste au joueur. Il
	 * se relâche seul après Seconds et une marge, même si l'ordre de fin se perd en route ; 0 : tout de suite.
	 */
	void HoldForGesture(float Seconds);
	bool IsHeldByGesture() const { return GestureS > 0.f; }
	/** Commandes reçues depuis le dernier appel : l'hôte d'une partie en ligne les fait rejouer chez ses invités. */
	FBSMatchCommands TakeCommands();

	// --- Lecture (HUD, partie) --------------------------------------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") bool IsReady() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") bool IsDead() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") float GetHealth() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") float GetMaxHealth() const;
	/** Multiplicateur des dégâts reçus par le Fantassin (son combat ne porte pas cette stat). */
	float GetFantassinTakenMult() const { return FantassinStats.GetOr(TEXT("damage_taken_mult"), 1.f); }
	/** Part de recharge restante (1 = vient de partir, 0 = prêt) ; −1 : ce héros n'a pas la capacité. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") float GetDashCooldown() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") float GetSkillCooldown() const;
	/** Fantassin : la compétence rappellerait la lame en vol. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") bool CanRecallBlade() const;
	/** Jauge d'ultime (0 à 1) ; −1 : pas d'ultime. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") float GetUltimate() const;
	/**
	 * Second appui possible sur la compétence (rappel de Demain-9, remparts de Brèche) : ce qu'il fait, secondes qui
	 * restent et leur part. Faux : aucun.
	 */
	bool GetSkillAgain(FString& OutWord, float& OutSeconds, float& OutShare) const;
	/** Croissants de Sévère : total, prêts, et prochain clic (0 ou 1 lance, 2 finisher, −1 retour). Faux : autre héros. */
	bool GetCrescents(int32& OutTotal, int32& OutReady, int32& OutNext) const;
	/** Portée du coup de base (m) : le viseur dit quand un ennemi est assez près. */
	float GetReachM() const;
	/** Temps écoulé depuis la dernière attaque (s) : le viseur s'écarte. */
	float SinceAttack() const;
	/** Options du joueur : mouvements réduits, donc secousses très adoucies et caméra calme quand le héros tombe. */
	void SetReduceMotion(bool bOn);
	/** Secousse d'un boss (ABSBossBase::OnShake) dans la manette ; UBSBossStage la donne à la caméra. */
	UFUNCTION() void HandleBossShake(float Trauma);
	/** Vibration dosée comme une secousse (0 à 1), à la manette seulement. */
	void RumbleBy(float Trauma);
	/** Plan de fin de partie : la caméra tourne lentement autour du héros, tournée d'abord vers Focus s'il existe. */
	void StartEndShot(AActor* Focus);
	bool IsEndShot() const { return bEndShot; }
	/** Tangage de départ de la caméra (degrés). */
	float GetStartPitchDeg() const { return CameraData.PitchDeg; }

	/** Coups portés, coups de pied de Demain-9 et coups reçus : pour les effets et le HUD (jamais pour les règles). */
	FBSOnMatchHit OnHit;
	FBSOnMatchSwing OnSwing;
	FBSOnMatchHurt OnHurt;
	/** Coup encaissé, même arrêté par une garde ; ni esquive, ni dégâts continus. */
	FBSOnMatchHurt OnStruck;
	/** Dash qui part : direction tenue, vue depuis la caméra (X = droite, Y = arrière), nulle si rien n'est tenu. */
	FBSOnMatchDodge OnDodge;

	/** Dégâts infligés, et PV perdus, depuis le dernier appel. */
	int32 TakeDamageDealt();
	int32 TakeHealthLost();
	/** Les PV perdus à l'instant viennent d'un coup franc, pas d'un dégât continu. */
	bool WasStruck() const;
	/** Le dernier coup annoncé par OnHurt a étourdi le héros ; à lire pendant l'annonce. */
	bool WasStaggered() const { return bLastStaggered; }
	/** Type de l'ennemi ou du boss du dernier coup reçu ; vide : décor, zone au sol. */
	const FString& GetStriker() const { return Striker; }
	/** Coup encaissé sans étourdissement, dit par l'hôte : entendu et montré, sans interrompre le geste. bRumble : la manette le sent. */
	void TellHurt(const FVector& From, bool bRumble = false);
	/** Son d'un coup reçu, à la taille de la part de vie perdue ; négative : inconnue, taille moyenne. */
	void SoundHurt(float Share) const;
	/** Vrai pendant qu'un coup de l'hôte est rejoué ici avec un dégât de façade : le message du coup a déjà le son. */
	bool bHurtSoundElsewhere = false;
	/** Un coup a porté : compté, entendu, senti dans la manette, puis annoncé par OnHit. */
	void Land(const FBSMatchHit& Hit);
	/** Compte un coup : total de la partie, et étiquette pour l'écran de fin. */
	void NoteDealt(const FString& Tag, int32 Damage);

	// --- Partie -----------------------------------------------------------------------------------------------------
	/** Remet le héros en jeu, centre de capsule en Location : protection (s) et part des PV max. */
	void Respawn(const FVector& Location, float InvulnerabilityS, float HealthRatio);

	/** Reporte dans le kit ce que Progression a posé (niveaux, objets, mutateurs). */
	void SyncStats(const FBSHeroStats& Wanted);
	/** Modificateur posé par la partie (série, pacte, anomalie) ; faux si le kit ne sait pas le porter. */
	bool AddModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& Source);
	void RemoveModifiers(const FString& Source);
	/**
	 * Objet pris : les effets communs vont à UBSHeroItemsComponent, pour les quatre héros ; les effets propres à un kit y
	 * vont directement (Sévère, Demain-9), ou l'objet entier (Brèche, qui lit loot_items.json).
	 */
	void TakeItem(const FBSItemDef& Item);
	/** Un exemplaire d'un effet spécial, d'où qu'il vienne (objet, Unique, transformation). bKitKnows : le kit l'a déjà compté. */
	void TakeSpecial(const FString& Special, const FString& SourceId, bool bKitKnows = false);
	/** Effets que la forge a donnés (« -effet » : retiré) : seuls les nouveaux se posent. Sans risque à rappeler. */
	void FollowForge(const TArray<FString>& Gifts);
	/** Soin de la partie (Sang Chaud) : jamais au-delà des PV max, jamais sur un mort. */
	void Heal(float Amount);
	FBSMatchVitals GetVitals() const;
	/** Partie reprise, une fois stats, objets et pactes reposés : ni soin ni perte de PV n'est compté. */
	void RestoreVitals(const FBSMatchVitals& Kept);

	// --- Coop en ligne (hôte) ----------------------------------------------------------------------------------------
	/** Pose par l'hôte sur le héros d'un invité : vrai si ce coup attend son esquive, partie avec le retard du réseau. Vide ailleurs. */
	TFunction<bool(const FBSEnemyHitPacket&)> HoldHit;
	/** Retard (s) entre le geste de ce joueur et le coup tel qu'il le voit : sa garde parfaite se juge avec. 0 ailleurs qu'en ligne. */
	void SetGuardLead(float Seconds);

	/**
	 * Héros d'un allié : ses sons sortent SoundDb plus bas (négatif) et ses effets se montrent en retrait. À poser avant son
	 * premier coup.
	 */
	void SetAside(float SoundDb) { AsideDb = SoundDb; }
	bool IsAside() const { return AsideDb < 0.f; }
	/** Héros dont l'hôte décide la vie et la mort (UBSHeroItemsComponent::FollowToldDeaths). À poser avant son premier objet. */
	void FollowToldDeaths() { bToldDeaths = true; }
	/** Effets d'objets de ce héros ; nullptr tant qu'il n'en porte aucun. */
	UBSHeroItemsComponent* GetItems() const;
	/** Déclenchements de sa Cape du Dernier Souffle. */
	int32 GetBreaths() const;
	/** Dettes de la Faille qui ont déjà effacé un coup mortel. */
	int32 GetDebtsUsed() const;
	float GetAsideDb() const { return AsideDb; }

	// --- Duel entre héros (PvP) --------------------------------------------------------------------------------------
	/** Ce que fait le héros, pour les règles d'un duel ; FromCm : d'où vient le coup. Faux tant qu'aucun kit n'est prêt. */
	bool DescribeDuel(const FVector& FromCm, FBSHeroDuelState& Out) const;
	/** Règles du mode, à reposer à chaque pas : part de la jauge prise aux monstres, plancher de recharge du dash, part des soins. */
	void SetDuelRules(float MonsterGaugeMult, float DashCooldownFloor, float HealShare);
	/**
	 * Kit tel que ce mode le veut face aux héros, à reposer à chaque pas : préparation d'ultime d'au moins TelegraphS (0 :
	 * inchangée), Emprise de RustS sur un héros (0 : inchangée), Cape du Dernier Souffle permise et réarmée après BreathS (0 :
	 * par les éliminations de monstres, comme en solo).
	 */
	void SetDuelKit(float TelegraphS, float RustS, bool bBreath, float BreathS);
	/** Cape du Dernier Souffle prête tout de suite. */
	void RearmBreath();
	/** Protection en cours retirée (réapparition rompue par une attaque). */
	void DropProtection();
	/** Jauge d'ultime du kit, modifiable ; nullptr tant qu'il n'est pas prêt. */
	FBSUltimateGauge* MutableGauge();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Appelle Fn sur le kit présent. */
	template <typename TFn> void WithKit(TFn&& Fn) const;
	FVector CameraFeedback(const FRotator& View) const;
	float DashFovKick() const;
	void TickCamera(float Dt);
	void HideNearCamera();
	void TickEndShot();
	void TickDownShot(float Dt);
	void SeatFantassinStats();
	void ApplyFantassinStats();
	void HandleBrecheEvent(const FBSBrecheEventInfo& Info);
	UFUNCTION() void HandleSevereEvent(const FBSSevereEventInfo& Info);
	UFUNCTION() void HandleDemain9Event(const FBSDemain9EventInfo& Info);
	UFUNCTION() void HandleHitFeedback(const FBSHitFeedbackInfo& Feedback);
	UFUNCTION() void HandleHurt(const FBSHeroHurtInfo& Hurt);
	UFUNCTION() void HandleBrecheHurt(const FBSBrecheHurtInfo& Hurt);
	/** Son du kit : tout nom d'événement d'audio.json se joue tel quel. */
	void PlaySound(FName Event, const FVector& At) const;
	void NoteHurt(bool bLanded, bool bReadDodge, const AActor* Source, const FVector& From, float Trauma, bool bStaggered);
	/** Matière de la cible touchée (claque et masse d'un ennemi, métal d'un boss), critique compris. */
	void PlayImpact(const FBSMatchHit& Hit);
	/** Vibration d'un moment (clé de feedback.json > shake), à la manette seulement. */
	void Rumble(const TCHAR* ShakeKey);
	void NoteAttack();
	void WatchUltimate();
	void HandleBrecheHit(const FBSBrecheHitInfo& Hit);
	/** Coup d'un effet d'objet : compté et montré comme ceux du kit. */
	void HandleItemHit(const FBSItemHitInfo& Hit);
	void HandleFantassinEvent(const FBSCombatEventData& Event);
	void HandleFantassinKit(const FBSFantassinEventData& Event);
	/** Frappe au rebond : son et étincelles du clic juste et de la Trempe. */
	void HandleReflex(const FBSHeroReflexEvent& Event);
	void NoteDodge();
	void HandleFantassinHit(AActor* Struck, const FBSHitPacket& Packet, int32 FinalDamage);
	UFUNCTION() void HandleRosterHit(const FBSRosterHitInfo& Hit);
	UFUNCTION() void HandleDemain9Hit(const FBSDemain9HitInfo& Hit);

	TWeakObjectPtr<ACharacter> Body;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain9;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	TWeakObjectPtr<UBSHeroCombatComponent> Fantassin;
	TWeakObjectPtr<USpringArmComponent> Arm;
	TWeakObjectPtr<UCameraComponent> Eye;
	UPROPERTY() bool bOwnsCamera = false;

	FBSCameraData CameraData;
	/** Recul du combat de boss et boss entier dans le cadre. */
	FBSBossCamera BossCamera;
	/** Ultime de Sévère : recul de la caméra (cm) et temps qui reste à le tenir après le lâcher (s). */
	float CrownArmCm = 0.f;
	float CrownHoldS = 0.f;
	bool bHidden = false;
	bool bInputLocked = false;
	/** Temps qui reste au geste imposé (s). */
	float GestureS = 0.f;
	/** Aucune commande ne passe. */
	bool IsDeaf() const { return bInputLocked || GestureS > 0.f; }
	bool bLastStaggered = false;
	FString Striker;
	void NoteStriker(const AActor* Source, const FName& SourceId, const FName& Tag);
	/** Direction voulue dans le monde et regard de la caméra, tels que reçus. */
	FVector HeldMove = FVector::ZeroVector;
	float LookYaw = 0.f;
	FBSMatchCommands Commands;
	float AsideDb = 0.f;

	bool bEndShot = false;
	float EndShotS = 0.f;
	double EndShotAt = 0.0;
	TWeakObjectPtr<AActor> EndFocus;

	/** Réglages lus au lancement et stats en cours du Fantassin, dont le combat ne prend que des réglages entiers. */
	FBSCombatConfig FantassinBase;
	FBSHeroStats FantassinStats;
	bool bFantassinDirty = false;

	/** Vibrations de la manette (feedback.json > haptics) et secousses qui les règlent. */
	FBSVfxHaptics Haptics;
	FBSFlatJson FeedbackJson;
	bool bHaptics = false;
	float SeenUltimate = -1.f;
	bool bCalm = false;
	/** Temps passé à terre (s), pour le plan de caméra. */
	float DownS = 0.f;
	double LastAttackAt = -100.0;
	TArray<FString> ImpactLayers;

	int32 DamageDealt = 0;
	bool bToldDeaths = false;
	float LastHealth = -1.f;
	float LastMaxHealth = 0.f;
	float HealthLost = 0.f;
	double StruckAt = -100.0;
	/** Ce que SyncStats a déjà posé. */
	TArray<FBSMatchStatMod> Synced;
	/** Exemplaires d'effets spéciaux portés (Sévère compte, Demain-9 empile par source). */
	TMap<FString, int32> Specials;
};
