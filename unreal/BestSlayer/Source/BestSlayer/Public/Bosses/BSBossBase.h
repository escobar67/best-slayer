#pragma once

#include "Bosses/BSBossAdaptive.h"
#include "Bosses/BSBossExecution.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSBossRiposte.h"
#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSTargetSelector.h"
#include "GameFramework/Character.h"
#include "BSBossBase.generated.h"

class ABSBossBase;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** États d'un boss (boss_base.gd > State). Entrée et changement de phase : invulnérable. */
UENUM(BlueprintType)
enum class EBSBossState : uint8
{
	Intro,
	Choose,
	Windup,
	Active,
	Recover,
	Transition,
	Stunned,
	Reposition,
	Dead
};

/** Forme d'une zone de danger au sol. */
UENUM(BlueprintType)
enum class EBSBossZoneShape : uint8
{
	/** Disque de rayon SizeA. */
	Disc,
	/** Couloir qui part de Center vers Direction : longueur SizeA, largeur SizeB. */
	Corridor,
	/** Couronne entre SizeA (intérieur) et SizeB (extérieur). */
	Annulus,
	/** Corps balayé de Center sur SizeA vers Direction, large de SizeB : ses deux bouts ronds débordent de SizeB / 2. */
	Sweep
};

/**
 * Zone de danger annoncée au sol (télégraphe). Le gameplay la décrit, le Blueprint la dessine : décalque au bord
 * organique cassé par plaques, jamais un cercle ou un anneau plat net (règle « sol sans cercles », 2026-12-10).
 * Tailles en cm.
 */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSBossZone
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Id = 0;
	/** Attaque qui l'annonce (le Blueprint choisit le décalque), et graine du bord organique (stable d'une image à l'autre). */
	UPROPERTY(BlueprintReadOnly) FName Attack;
	UPROPERTY(BlueprintReadOnly) int32 EdgeSeed = 0;
	UPROPERTY(BlueprintReadOnly) EBSBossZoneShape Shape = EBSBossZoneShape::Disc;
	UPROPERTY(BlueprintReadOnly) FVector Center = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector Direction = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly) float SizeA = 0.f;
	UPROPERTY(BlueprintReadOnly) float SizeB = 0.f;
	UPROPERTY(BlueprintReadOnly) FLinearColor Color = FLinearColor::Red;
	/** Remplissage du télégraphe (0 = annoncé, 1 = coup). */
	UPROPERTY(BlueprintReadOnly) float Progress = 0.f;
	/** Zone d'une suite de coups (BSBossRiposte) : sa propre horloge, ClearZones et SetZonesProgress n'y touchent pas. */
	bool bOwnClock = false;
	/** Tenue tant que le corps annoncé blesse (cube de l'Aimant) : seul DropZone l'efface. */
	bool bHeld = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSBossHealthChanged, float, Current, float, Maximum);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSBossStaggerChanged, float, Value, float, Maximum);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSBossPhaseChanged, int32, Phase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSBossShake, float, Amount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBSBossEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBSBossRequestAdds, ABSBossBase*, Boss, FName, Type, const TArray<FVector>&, Points);

/**
 * Base des boss (GDD design/gdd/boss-scriptes.md ; reprise de boss_base.gd).
 * Entrée invulnérable, choix d'attaque pondéré à graine (jamais 3 fois la même), préparation télégraphiée (≥ min_telegraph),
 * phase active, récupération ; phase 2 à un seuil de PV sans saut de phase ; jamais interrompu : jauge de déséquilibre
 * → Étourdi, dégâts subis × damage_taken_mult. Pas fixe de 1/60 s comme les ennemis (parties rejouables).
 * Chaque boss remplit les crochets OnWindupStart, WindupTick, OnRelease, ActiveTick, BossTick, CleanupEffects.
 * Présentation (animations, VFX, sons, secousses) : événements BP_* et délégués, branchés dans les Blueprints et le HUD.
 * Boss final (bFinalBoss) : armure à paliers ; minuteur de phase seulement si bAllowPhaseTimer (éteint, D-01).
 * Contres adaptatifs (bosses.json > adaptive) : habitudes d'esquive lues dans UBSBossObserver, figées à l'apparition et
 * à chaque phase ; elles ne changent que le poids des attaques au tirage.
 */
UCLASS(Abstract)
class BESTSLAYER_API ABSBossBase : public ACharacter, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSBossBase();

	/** Coup du héros : F1 (sans armure de base, le boss ne recule pas), puis ApplyResolvedHit avec l'étiquette du kit. */
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return !IsInvulnerableNow(); }

	/** Clé dans bosses.json. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	FName BossId;

	/** Vitesse de rotation vers la cible (1/s, lissage exponentiel ; turn_speed de enemy_base.gd). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Boss")
	float TurnSpeed = 10.f;

	/** Matériau de surbrillance pendant les préparations (paramètres Color, Intensity). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	TObjectPtr<UMaterialInterface> TelegraphOverlay;

	/** Graine du flux « boss » (posée par les vagues avant BeginPlay). */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Boss")
	int32 AISeed = 0;

	/** Multiplicateur de dégâts du créneau (boss de 20:00 : × 1,4), posé par les vagues. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Boss")
	float DamageScale = 1.f;

	/** Centre de l'arène et demi-côté du carré jouable (m) : bornes du Bélier et de la Chute (arena_edge). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Boss")
	FVector ArenaCenter = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Boss")
	float ArenaHalfSizeM = 30.f;

	/** Durée d'entrée imposée (s) par la partie (partie_courte.json > boss_intro_time) ; < 0 = intro_time du boss. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Boss")
	float IntroTimeOverride = -1.f;

	/** Tous les joueurs l'ont déjà vu entrer : arrivée courte (bosses.json > <id> > arrival_short), posée avant BeginPlay. */
	bool bShortArrival = false;

	/** Boss final de la partie (partie_courte.json > boss_is_final), posé par les vagues : armure à paliers. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Boss")
	bool bFinalBoss = false;
	/** Joueurs de la partie, à poser avant FinishSpawning : PV et seuil de déséquilibre montent avec eux (bosses.json > coop). */
	int32 TeamSize = 1;
	/** Minuteur de phase du boss final autorisé par la partie (partie_courte.json > boss_phase_timer). */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Boss")
	bool bAllowPhaseTimer = false;

	/** Difficulté de la partie (arena_waves.json > difficulties), posée avant FinishSpawning : patience au contact et enchaînements. */
	float PatienceMult = 1.f;
	/** Plafond du seuil d'étourdissement donné par la difficulté (fois le premier seuil). Nul : celui des boss. */
	float StaggerCap = 0.f;
	float RiposteCooldownMult = 1.f;
	float RecoverMult = 1.f;
	bool bChains = false;
	/** Part des PV max d'un héros qu'un seul coup peut prendre ; 0 : sans plafond. */
	float HitCapShare = 0.f;
	/**
	 * Étourdissement mérité et exécution (bosses.json > stagger.rare_*, execution), à poser avant FinishSpawning : la partie et
	 * l'Entraînement le posent, le Débordement garde les règles d'avant.
	 */
	bool bRareStagger = false;

	/** Jauge de déséquilibre, de 0 à 1 (coop : montrée aux invités). */
	float GetStaggerRatio() const { return Stagger.GetThreshold() > 0.f ? FMath::Clamp(Stagger.GetShown() / Stagger.GetThreshold(), 0.f, 1.f) : 0.f; }

	/** Où en est l'exécution de l'étourdissement en cours, et qui la fait (nul : personne). */
	EBSExecutionStep GetExecutionStep() const { return Execution.GetStep(); }
	AActor* GetExecutioner() const { return Executioner.Get(); }
	/** Copie d'un invité : l'hôte a parlé. Le boss tient alors le héros comme chez l'hôte, sans rien décider. */
	void FollowExecution(EBSExecutionStep Told, AActor* Hero);
	/** Du corps du boss à celui d'un héros, au sol (cm) ; négatif s'ils se chevauchent. */
	float GapTo(const AActor& Hero) const;

	/** Renforts demandés (phase 2) : les vagues les placent au sol, les annoncent et les suivent. Sans abonné, le boss les fait apparaître lui-même. */
	UPROPERTY(BlueprintAssignable) FBSBossRequestAdds OnRequestAdds;

	UPROPERTY(BlueprintAssignable) FBSBossHealthChanged OnBossHealthChanged;
	UPROPERTY(BlueprintAssignable) FBSBossStaggerChanged OnStaggerChanged;
	UPROPERTY(BlueprintAssignable) FBSBossPhaseChanged OnBossPhaseChanged;
	/** Secousse demandée aux caméras des héros (0..1). */
	UPROPERTY(BlueprintAssignable) FBSBossShake OnShake;
	UPROPERTY(BlueprintAssignable) FBSBossEvent OnStaggered;
	UPROPERTY(BlueprintAssignable) FBSBossEvent OnBossDied;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") EBSBossState GetBossState() const { return State; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetBossPhase() const { return Phases.Phase; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetMaxHealth() const { return MaxHealth; }
	/** Ce qu'un coup lui retire vraiment, en ce moment, par point de dégât (Étourdi, armure, point faible ouvert) : les pièges plafonnent là-dessus. */
	float TrapWeakness() const { return IncomingMultiplier(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsDead() const { return State == EBSBossState::Dead; }
	/** Auteur du coup de grâce, connu dès OnBossDied ; nul s'il vit. */
	AActor* GetVanquisher() const { return Vanquisher.Get(); }
	/** Qui il vise, pour le regard ; nul chez un invité. */
	AActor* GetLookTarget() const { return Target.Get(); }
	/** Attaque en cours (clip d'animation attack_<id> / windup_<id>), None hors attaque. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FName GetCurrentAttack() const { return CurrentAttack; }
	/** Avancement de la préparation (0..1). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetWindupAmount() const { return WindupAmount; }
	/** Avancée de l'annonce allumée, préparation ou coup enchaîné (0..1) ; 0 : rien ne brille. */
	float GetGlowProgress() const { return GlowProgress; }
	/** Attaque dont le membre s'allume. */
	FName GetGlowAttack() const { return GlowAttack.IsNone() ? CurrentAttack : GlowAttack; }
	/**
	 * Un coup annoncé en pleine action, quand l'attaque passe de From à To : durée de son annonce (s), 0 si ce n'en est pas un.
	 * L'hôte envoie cette durée ; la copie d'un invité s'en sert aussi pour reconnaître le cas.
	 */
	virtual float FollowUpWindupS(FName From, FName To) const { return 0.f; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") FBSBossData GetBossData() const { return Boss; }
	/** Palier d'armure du boss final (0 = aucune). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") int32 GetArmorTier() const { return Armor.bEnabled ? Armor.Tier : 0; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsInvulnerableNow() const
	{
		return State == EBSBossState::Intro || State == EBSBossState::Transition || State == EBSBossState::Dead;
	}

	/** Zones de danger en cours (le Blueprint lit leur Progress et leur Center à chaque image). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Boss")
	TArray<FBSBossZone> Zones;

	/** Clip imposé au modèle (« spent » pendant une fenêtre de punition), None sinon ; et sa durée (s). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Présentation") FName ForcedClip;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Présentation") float ForcedClipTime = 0.f;

	/**
	 * Applique un coup de héros dont les dégâts sont calculés (BSCombatMath, côté combat).
	 * Déséquilibre d'abord (Tag = étiquette du kit : normal, finisher, blade…), puis PV plafonnés au seuil de phase.
	 * @return PV réellement retirés (0 si invulnérable).
	 */
	float ApplyResolvedHit(float Damage, const FVector& From, FName Tag, AActor* Source);

	/** Pas fixe (1/60 s) ; public pour les tests. */
	void StepBoss(float Dt);

	virtual void Tick(float DeltaSeconds) override;

	/** L'équipe compte maintenant Heroes joueurs : PV actuels et maximaux, seuil et jauge de déséquilibre changent ensemble, à la même part. */
	void ScaleForTeam(int32 Heroes);

	/** Il quitte l'arène sans mourir (PvP) : ses zones et ses effets d'attaque en cours s'effacent. */
	void DropDanger() { CancelExecution(); CleanupEffects(); ClearZones(); DropBarrages(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Crochets des boss ---------------------------------------------------------------------------------------
	virtual void OnBossSetup() {}
	/** Peut-on lancer cette attaque maintenant (boss_base.gd > _can_use) ? Filtre le tirage ; vrai par défaut. */
	virtual bool CanUseAttack(FName AttackId, float DistM) const { return true; }
	virtual void OnWindupStart(FName AttackId) {}
	/** Préparation : T de 0 à 1. */
	virtual void WindupTick(float T, float Dt, const FVector& ToTarget) { Face(ToTarget, Dt); }
	/** Fin de la préparation ; vrai si l'attaque a une phase active (sinon → récupération). */
	virtual bool OnRelease(FName AttackId) { return false; }
	/** Phase active : vitesse voulue (cm/s) ; appeler FinishActive() pour terminer. */
	virtual FVector ActiveTick(float Dt) { FinishActive(); return FVector::ZeroVector; }
	/** À chaque pas, tous états confondus (projectiles, minuteries). */
	virtual void BossTick(float Dt) {}
	/** Déplacement quand aucune attaque n'est prête (cm/s). */
	virtual FVector IdleMove(const FVector& ToTarget, float DistCm);
	virtual void CleanupEffects() {}
	virtual void OnPhaseEntered(int32 NewPhase) {}
	/** Dégâts subis × Étourdi × armure du boss final (boss_base.gd > incoming_multiplier). */
	virtual float IncomingMultiplier() const { return Stagger.TakenMult() * Armor.DamageMult(); }
	/** Déséquilibre hors coup direct (boss_base.gd > add_stagger : œuf brisé…). Jauge pleine : Étourdi. */
	void AddStaggerAmount(float Amount);

	// --- Ripostes (BSBossRiposte) : suites de coups décrites en données ------------------------------------------------
	/** La riposte s'annonce (OnWindupStart n'est pas appelé). */
	virtual void OnRiposteStart(FName AttackId) {}
	/** Un coup d'une suite vient de frapper (dégâts et effet au sol déjà joués) : flaque, étincelles… */
	virtual void OnStrikeLanded(const FBSBossBarrage& Barrage, const FBSBossStrike& Strike, bool bLoud) {}
	/** Dernier coup de la riposte passé : récupération imposée (s), ou −1 pour celle de l'attaque. */
	virtual float OnRiposteDone(FName AttackId) { return -1.f; }
	/** Deux héros viennent de le prendre en tenaille (coop). */
	virtual void OnPincer() {}
	/** Un héros vient de le toucher ; Tag : étiquette du coup. */
	virtual void OnHeroHit(AActor* Hero, float Applied, FName Tag) {}
	/** Suite qui vit seule (mémoire du sol) : les valeurs (damage, knockback, tag, color) sont celles de Attack. */
	void StartMemory(FName Attack, const TArray<FBSBossStrike>& Strikes);
	/** Son attaque est coupée net et il reste ouvert Seconds : récupération sans enchaînement (mécaniques à plusieurs). */
	void BreakOpen(float Seconds);
	/** Coupe toutes les suites et leurs zones. */
	void DropBarrages();
	bool HasAttack(FName Id) const { return Boss.Attacks.Contains(Id); }
	/** Attaque imposée au prochain choix (ouverture d'une phase). */
	FName NextAttack;

	// --- Outils pour les boss ------------------------------------------------------------------------------------
	/** Termine la phase active ; RecoverOverrideS ≥ 0 remplace la récupération de l'attaque. */
	void FinishActive(float RecoverOverrideS = -1.f);
	/** L'attaque annoncée au départ : CurrentAttack peut changer en route (le grappin finit en pilon). */
	FName StartedAttack;
	/** Lance une attaque hors tirage (enchaînement scripté) : préparation complète. */
	void BeginAttack(FName Id);
	/** Valeur de l'attaque en cours, sous son nom JSON. */
	float N(FName Key, float Default = 0.f) const { return AttackNumber(AttackCfg.Id, Key, Default); }
	/** Valeur d'une attaque du boss ; une clé absente de bosses.json est signalée une fois dans le journal (repli Default). */
	float AttackNumber(FName Attack, FName Key, float Default = 0.f) const;
	/** Même lecture pour un réglage facultatif (propre à Unreal) : absent, il ne se signale pas. */
	float OptionalNumber(FName Attack, FName Key, float Default = 0.f) const;
	/** Dégâts d'une attaque : base × boss × créneau. */
	float BossDamage(float Base) const;

	void Face(const FVector& Dir, float Dt);
	FVector Forward() const;
	/** Pieds du boss (bas de la capsule). */
	FVector FeetLocation() const;
	/** Vecteur au sol vers la cible (cm), zéro sans cible. */
	FVector TargetOffset() const;
	bool HasTarget() const;
	AActor* GetTarget() const { return Target.Get(); }
	/** Héros vivants (pions des joueurs ciblables). */
	TArray<AActor*> LivingHeroes() const;
	/** Pieds d'un héros, et sa hauteur au-dessus du sol Ground (cm). */
	static FVector HeroFeet(const AActor* Hero);
	static float HeroRadius(const AActor* Hero);

	/** Coup boss → héros ; Knockback en m/s (unité des JSON). Renvoie les dégâts pris. */
	float HitHero(AActor* Hero, float Damage, float KnockbackMS, const FVector& From, bool bArea, FName Tag, FName DamageType = NAME_None, bool bSoft = false);
	/** Héros dans le disque au sol (cm), rayon du héros compris. */
	TArray<AActor*> HeroesInDisc(const FVector& Center, float RadiusCm) const;
	/** Coup au sol en disque : touche, puis BP_OnImpact. Tag = étiquette du coup (couvert, relances), Feel = son, secousse
	 *  et VFX de l'attaque : deux noms distincts, comme `_impact` de contremaitre.gd. */
	void GroundImpact(const FVector& Center, float RadiusCm, float Damage, float KnockbackMS, FName Tag, FName Feel);
	/** Onde de choc en anneau à sauter (m, s), qui part de Center après DelayS. */
	void SpawnShockwave(const FVector& Center, float R0M, float R1M, float DurS, float WidthM, float Damage, float JumpM, FName Feel, float DelayS = 0.f);
	/** Demande une secousse aux caméras des héros. */
	void Shake(float Amount) { OnShake.Broadcast(Amount); }

	/** Zones au sol : ajout (renvoie l'id), déplacement, remplissage, suppression. */
	/** AttackTag remplace l'attaque en cours pour le choix du décalque (ex. pilon_final). */
	/** Zone d'un corps de rayon RadiusCm balayé sur LengthCm : tout endroit où il touche un héros. */
	int32 AddSweep(const FVector& From, const FVector& Dir, float LengthCm, float RadiusCm, const FLinearColor& Color);
	int32 AddZone(EBSBossZoneShape Shape, const FVector& Center, const FVector& Dir, float SizeA, float SizeB, const FLinearColor& Color, FName AttackTag = NAME_None);
	void MoveZone(int32 Id, const FVector& Center);
	void SetZonesProgress(float Progress);
	void ClearZones();
	void HoldZone(int32 Id);
	void DropZone(int32 Id);

	// --- Présentation (Blueprint) --------------------------------------------------------------------------------
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnStateChanged(EBSBossState NewState);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnWindup(FName Attack, float WindupS);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnRelease(FName Attack);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnZoneAdded(const FBSBossZone& Zone);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnZonesCleared();
	/** Coup au sol : Feel = attaque dont l'impact, le son et la secousse sont joués (feedback.json > boss_impacts). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnImpact(FName Feel, FVector Center, float RadiusCm);
	/** Onde de choc qui naît : vague de pierre de la largeur exacte de la bande touchée, crête sous la hauteur de saut. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnShockwave(int32 WaveId, FName Feel, FVector Center, float R0Cm, float R1Cm, float DurS, float WidthCm, float CrestCm);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnDeath();
	/** Entrée en scène (invulnérable) de IntroS secondes : marche d'entrée, rugissement, caméra de boss. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnIntro(float IntroS);
	/** Coup reçu : flash, arrêt sur image, chiffres, son. bClamped = le coup a buté sur un seuil de phase. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnDamaged(float Applied, FVector From, FName Tag, bool bFromBack, bool bClamped);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnZoneMoved(int32 ZoneId, FVector Center);
	/** L'onde ne frappe plus : elle retombe en poussière (sans dégâts). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnShockwaveEnd(int32 WaveId);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnStunEnded();
	/** Onde d'air du changement de phase qui repousse les héros (jamais un anneau plat au sol). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPhasePush(float RadiusCm);
	/** L'armure du boss final change de palier (plaques qui se ferment, son métallique ; 0 = retombée à nu). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnArmorTier(int32 Tier);
	/** Le minuteur du boss final force la phase suivante (juste avant le changement de phase) : rugissement de rage. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPhaseTimer();

	/** Surbrillance de préparation (0..1) ; Progress : avancée vraie de l'annonce, qui fait monter la lumière le long du membre (négatif : Amount) ; For : attaque allumée, si ce n'est pas celle en cours. */
	void SetGlow(float Amount, float Progress = -1.f, FName For = NAME_None);
	/** Coups au sol annoncés hors préparation (suites d'une riposte, Rigoles, Écho) : le membre de leur attaque s'allume. Lu aussi par la copie d'un invité. */
	void LightGroundCalls();
	/** Attaque dont le membre brille quand ce n'est pas l'attaque en cours. */
	FName GlowAttack;
	float GlowProgress = 0.f;

	FBSBossData Boss;
	FBSBossCommonData Common;
	FBSBossAttackData AttackCfg;
	FName CurrentAttack;
	EBSBossState State = EBSBossState::Intro;
	int32 StateTicks = 0;
	/** Il se relève d'un étourdissement (Common.RiseTime) : ni pas ni coup. */
	bool bRising = false;
	float Health = 0.f;
	float MaxHealth = 0.f;
	float MoveSpeedCm = 0.f;
	float WindupAmount = 0.f;
	FBSBossPhases Phases;
	FBSBossStagger Stagger;
	FBSBossAttackSelector Selector;
	/** Contres du boss et habitudes figées, par emplacement de joueur. */
	FBSBossCounters Counters;
	TMap<int32, TArray<FBSBossHabit>> Habits;
	FRandomStream Rng;
	FLinearColor TelegraphColor = FLinearColor::Red;
	FBSBossArmor Armor;

private:
	struct FShockwave
	{
		FVector Center = FVector(0.0, 0.0, 0.0);
		float T = 0.f;
		float R0 = 0.f, R1 = 0.f, Dur = 0.f, Width = 0.f, Damage = 0.f, Jump = 0.f;
		FName Feel;
		int32 Id = 0;
		bool bStarted = false;
		TSet<TWeakObjectPtr<AActor>> Hit;
	};

	void Enter(EBSBossState NewState);
	/** L'attaque Id devient l'attaque en cours et s'annonce. */
	void StartAttack(FName Id, const FBSBossAttackData& Cfg);
	bool MayRiposte(EBSBossRiposte Kind) const;
	/** Héros au contact le plus proche ; nul : personne ne le colle. */
	AActor* HuggingHero() const;
	FName PickAttack(float DistM);
	/** Enchaînement de l'attaque finie (chain_to), en difficulté qui les ouvre. */
	bool ChainOn();
	void TickBarrages(float Dt);
	/** bLoud : le premier coup de l'instant porte le son et la secousse, les autres seulement l'effet (<attaque>_quiet). */
	void LandStrike(FBSBossBarrage& Barrage, int32 Index, bool bLoud, TArray<AActor*>& Struck);
	/** Texte d'une attaque (tag, damage_type, chain_to), None s'il manque. */
	FName AttackText(FName Attack, FName Key) const;
	void TickPatience(float Dt);
	void ChooseAttack(float DistM);
	void EndAttack();
	void StartPhaseChange();
	void UpdateShockwaves(float Dt);
	void UpdatePhasePush(float Dt);
	void AcquireTarget();
	/** Combat commencé : horloge des menaces (s, pas fixes). */
	double BossClock() const { return static_cast<double>(TicksLived) / BSBossRules::TicksPerSecond; }
	/** Attaque engagée : la cible ne change plus (`bosses.json > targeting.lock_states`). */
	bool IsTargetLocked() const;
	void EmitStagger();
	void TickPhaseTimer();
	void FreezeHabits();
	/** Habitudes figées du héros visé ; nullptr s'il n'en a pas. */
	const TArray<FBSBossHabit>* TargetHabits() const;
	void Die(AActor* Killer);
	/** Il tombe à genoux : ses attaques se coupent, une exécution s'offre bientôt. */
	void FallStunned();
	/** PV retirés, seuil de phase, armure et mort : la suite commune d'un coup ordinaire et d'une exécution. */
	float LoseHealth(float Damage, const FVector& From, FName Tag, AActor* Source, bool bBack);
	/** Un pas de l'exécution : l'offre, l'élan, le coup, la fin. */
	void StepExecution(float Dt);
	void BeginExecution(AActor& Hero);
	void StrikeExecution();
	/** Coupée net : le héros reprend ses mains. */
	void CancelExecution();
	void ReleaseExecutioner();

	TWeakObjectPtr<AActor> Target;
	FBSTargetSelector TargetPicker;
	int32 TicksLived = 0;
	TWeakObjectPtr<AActor> Vanquisher;
	/** Réglages de l'exécution, tenus par UBSBossExecutionStage ; nul : pas d'exécution pour ce boss. */
	const FBSBossExecutionConfig* ExecutionRules = nullptr;
	FBSBossExecution Execution;
	/** Le premier dont le coup la prend : elle part au pas suivant, une fois le geste de son kit fini. */
	TWeakObjectPtr<AActor> Challenger;
	TWeakObjectPtr<AActor> Executioner;
	int32 RushTicksLeft = 0;
	int32 RecoilTicksLeft = 0;
	FVector RecoilStep = FVector::ZeroVector;
	TArray<FShockwave> Waves;
	TArray<FBSBossBarrage> Barrages;
	/** L'attaque en cours est une riposte : la base la joue de bout en bout. */
	bool bRiposte = false;
	FVector RiposteFacing = FVector::ForwardVector;
	FBSBossPatience Patience;
	FBSBossPincer Pincer;
	int32 WindupTicks = 30;
	int32 RecoverOverrideTicks = -1;
	int32 PushTicksLeft = 0;
	int32 NextZoneId = 1;
	int32 NextWaveId = 1;
	/** Pas de combat actif (hors entrée, changement de phase, Étourdi) : minuteur de phase du boss final. */
	int32 FightTicks = 0;
	/** Clés de bosses.json absentes déjà signalées (une fois par boss, donc par partie). */
	mutable TSet<FString> ReportedKeys;
	/** Héros vivants du pas en cours (une seule recherche par pas). */
	mutable TArray<AActor*> StepHeroes;
	mutable bool bStepHeroesValid = false;
	float LastStaggerSent = -1.f;
	float IntroSeconds() const { return IntroTimeOverride >= 0.f ? IntroTimeOverride : Boss.IntroTime; }
	float StepAccumulator = 0.f;
	FVector DesiredVelocity = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OverlayInstance;
};
