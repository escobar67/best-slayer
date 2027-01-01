#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHeroCombatComponent.h"
#include "GameFramework/Actor.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Vfx/BSAaaAir.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSAaaFlip.h"
#include "Vfx/BSAaaHit.h"
#include "Vfx/BSAaaLaser.h"
#include "Enemies/BSEnemyFx.h"
#include "Vfx/BSAaaUltStage.h"
#include "Vfx/BSAaaZone.h"
#include "Vfx/BSVfxFeedback.h"
#include "BSAaaWorld.generated.h"

class ABSBossBase;
class ABSContremaitre;
class ABSCrapaud;
class ABSEnemyBase;
class ABSEnemyProjectile;
class ABSGrandRecycleur;
class ABSVfxWorld;
class UBSAaaHeroLook;
class UBSHeroCombatComponent;
class UBSMatchHeroRig;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class UBSHeroEntranceComponent;
struct FBSCombatEventData;
struct FBSEnemyCue;
struct FBSHeroStageFx;
struct FBSHitPacket;
struct FBSItemDef;
struct FBSMatchHit;

/** Moment de la Mère-Crachat que rien ne laisse deviner de l'extérieur (`BSCrapaud.cpp`, à côté des BP_* du même nom). */
enum class EBSAaaToad : uint8 { Splash, Lock, GulpSpit, HopLand, EggLaid, EggBroken };

/**
 * Deuxième couche d'effets, à côté d'ABSVfxWorld qui la crée : planches animées, ondes d'air, zones de danger qui se
 * consument, laser et bile de la Mère-Crachat, chaîne du Contremaître, broyeurs du Grand Recycleur, éclat et écrasement
 * des ennemis, objets ramassés et lisibilité du héros (UBSAaaHeroLook). Ne change rien au jeu.
 *
 * Toute la logique est dans les classes BSAaa* sans moteur (testées dans le cloud) ; ici on lit l'état public des acteurs
 * et on affiche. Matériaux : unreal/tools/setup_aaa_materials.py ; un matériau absent coupe son effet, jamais le jeu.
 */
UCLASS()
class BESTSLAYER_API ABSAaaWorld : public AActor
{
	GENERATED_BODY()

public:
	ABSAaaWorld();

	virtual void Tick(float DeltaSeconds) override;

	/** L'acteur du monde de Context ; nul s'il n'y en a pas (serveur, tests). */
	static ABSAaaWorld* Find(const UObject* Context);
	/** Le crée une fois à côté des effets du module Vfx/. */
	static void Attach(ABSVfxWorld& Vfx);

	/**
	 * Zone de danger de cette image : à redonner tant qu'elle existe. Key : unique dans la partie (ZoneKey). Rideau de
	 * lumière sur son bord ; quand elle cesse d'être nourrie au moment du coup, elle éclate puis se consume.
	 */
	static void FeedZone(const UObject* Owner, int32 ZoneId, const FBSAaaZoneMark& Mark);

	/** Ennemi touché : éclat blanc, liseré, écrasement (`enemy_base.gd > _flash, play_hit_squash`). */
	/** By : qui a frappé ; l'éclat prend la couleur de son héros (celle du joueur par défaut). */
	static void EnemyHit(ABSEnemyBase* Enemy, const FVector& From, float Applied, bool bReduced, const AActor* By = nullptr);
	/** Coup paré par le bouclier d'un Tank. */
	static void ShieldBlock(const AActor* Tank, const FVector& From);
	/** Vrai si Target vient de parer à cette image (ou depuis moins de WithinS) : aucun autre effet ne doit montrer une blessure. */
	static bool WasBlocked(const AActor* Target, float WithinS = 0.f);
	/** Coup reçu annoncé par l'hôte : l'invité ne calcule pas ses propres blessures. */
	static void HeroHurt(const AActor* Hero, bool bBurn);
	/** Échelle de repos du modèle d'un héros, sans son écrasement du moment : ce qu'il porte se règle sur elle. */
	static float HeroStature(const ACharacter* Hero);
	/** Suit ce héros : ses coups, ses gestes. Appelé seul pour le héros du joueur local. */
	void WatchHero(APawn* Pawn);
	/** Coups du héros reçus depuis le début, parés compris (tests). */
	int32 GetHitsHeard() const { return HitsHeard; }
	/** Ennemi projeté contre le décor : Point de contact, Normal sort du mur, SpeedMS = vitesse du recul. */
	static void WallSlam(const AActor* Enemy, const FVector& Point, const FVector& Normal, float SpeedMS, float TopCm = 0.f);
	static void Toad(const ABSCrapaud* Boss, EBSAaaToad Moment, const FVector& At, float RadiusCm = 0.f, bool bFirst = false, float SoundDelayS = 0.f);
	/**
	 * Niveaux gagnés d'un coup par ce héros : une seule colonne cyan, un peu plus ample à plusieurs. L'invité l'appelle quand
	 * l'hôte lui annonce un niveau, pour son héros comme pour le corps d'un allié (Hero : l'acteur répliqué). Un héros qui n'est
	 * pas celui du joueur local sort plus bas et plus doux, sans onde d'air.
	 */
	static void LevelUp(const AActor* Hero, int32 Levels = 1);
	/** Onde d'air nommée de vfx_aaa.json > shock ; HitRadiusCm : rayon du coup. */
	static void Shock(const UObject* Context, const TCHAR* Name, const FVector& At, float HitRadiusCm = 0.f, float DelayS = 0.f);
	/** Ferraille du Grand Recycleur détruite : le modèle disparaît, ses morceaux partent, avec le bruit du métal. */
	static void ScrapBreak(const AActor* Scrap, UMeshComponent* Shown, float SizeCm);
	/** Explosion de rayon exact RadiusCm : planche de feu et onde d'air. */
	static void Explosion(const UObject* Context, const FVector& At, float RadiusCm);

	/** Esquive au dernier moment du héros local : éclat doré de part et d'autre du buste (`hero_hurt.gd`). */
	static void ReadDodge(const AActor* Hero);
	/** Clic juste (Heat 0 à 1) ou Trempe du héros local, au bout de son arme. */
	static void Rebound(const AActor* Hero, float Heat, bool bTemper);
	/** Le héros local perd la chaleur de son arme. */
	static void CoolWeapon(const AActor* Hero);
	/** Attaque de dash essoufflée du héros local (bWhole : la prochaine est de nouveau entière). */
	static void RushBreath(const AActor* Hero, bool bWhole);
	/** Chaleur de l'arme du héros local (0 à 1), à chaque image : à 1 elle sème du métal et sa lueur bat, la Trempe est prête. */
	static void SetWeaponHeat(const AActor* Hero, float Heat);
	/** Vrai pendant l'arrêt sur image du héros local : les effets déjà nés s'arrêtent avec lui. */
	static bool IsHitstop(const UObject* Context);
	/** Danger annoncé ou installé près du héros, mesuré à sa vraie forme (zones des boss et des Élites, et ABSEnemyBase::DangerZones de chaque ennemi) : 1 à moins de 1 m, 0 au-delà de 2,2 m. Ses lames s'effacent alors devant. */
	static float DangerNear(const UObject* Context);
	/** Distance à plat (cm) d'un point au danger annoncé le plus proche ; vide s'il n'y en a aucun (FBSVfxSim::SetDangers). */
	static TFunction<float(const FVector&)> DangerGap(const UObject* Context);
	/** Ennemis et dangers à garder visibles depuis la caméra locale (FBSVfxSim::Sight). */
	static FBSVfxSight SightLines(const UObject* Context);

	void SetPhotosensitive(bool bOn);
	/** Option « photosensible » : aucune lumière brève à l'impact. */
	static bool IsPhotosensitive(const UObject* Context);
	/** Couleur du héros local (feedback.json > impact.hero_colors), sinon Fallback. */
	static FLinearColor HeroTint(const UObject* Context, const FLinearColor& Fallback);
	/** Couleur du héros local si Type est son propre type de dégâts (impact.hero_own_type), sinon nul : le violet reste à la Faille. */
	static const FLinearColor* OwnTint(const UObject* Context, FName Type);
	/** Portée de la lumière d'un coup : elle éclaire la cible, pas le sol de l'arène. */
	static constexpr float HitLightRangeCm = 210.f;
	/** Vrai si le laser en volume est prêt : sinon la forme simple de Match/ reste affichée. */
	static bool DrawsBeam(const UObject* Context);
	/** Vrai si les planches animées remplacent les étoiles d'impact dessinées par ABSCombatFx et ABSMatchFx. */
	static bool ReplacesFlares(const UObject* Context);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// --- Affichage ---
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> FlipAdd;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> FlipMix;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> AirMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SolidMesh;
	UPROPERTY() TObjectPtr<UBSAaaHeroLook> HeroLook;
	UPROPERTY() TObjectPtr<UPostProcessComponent> PunchView;
	/** Pénombre des ultimes et images laissées par Demain-9. */
	UPROPERTY() TObjectPtr<UBSAaaUltStage> UltStage;
	/** Une image de Demain-9 à prendre cette frame, une fois son corps arrivé sur la cible. */
	bool bImageDue = false;
	int32 ImageCount = 0;
	/** Ultime du héros local, quel qu'il soit : préparation, coup, abandon. */
	void UltBegins(float WindupS);
	void UltStrikes();
	void UltFails();
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PunchMaterial;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Beams;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BeamMaterials;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Drums;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TArray<TObjectPtr<UDecalComponent>> ZoneDecals;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ZoneMaterials;
	UPROPERTY() TObjectPtr<UMaterialInterface> ZoneMaster;
	bool bZoneAsked = false;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> RimMaterials;
	/** Une par planche ; nulle si sa texture manque. */
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FlipMaterials;
	UPROPERTY() TObjectPtr<UMaterialInterface> AirMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RimMaster;
	UPROPERTY() TObjectPtr<UMaterialInterface> SolidMaster;

	TArray<int32> FlipTiers;
	int32 AirTier = 0, SolidTier = 0;

	// --- État ---
	TWeakObjectPtr<ABSVfxWorld> Vfx;
	FBSFlatJson Aaa, Feedback;
	FBSAaaFlip Flip;
	FBSAaaAir Air;
	FBSAaaPunch Punch;
	FBSAaaLaser Laser;
	FBSAaaHitConfig HitConfig;
	FBSVfxFlashGate Gate;
	FBSVfxSheet SlamSheet, Pickup;
	FBSAaaLevelUpLook LevelLook;
	/** Ampleur d'une mort d'Élite (feedback.json > death_burst > elite_mult). */
	float EliteDeath = 1.6f;
	FBSAaaView View;
	/** Tangente du demi-champ vertical de la caméra. */
	float TanHalf = 0.6f;
	TArray<FBSAaaQuads> FlipBuffers;
	FBSAaaQuads AirBuffer;
	FBSVfxMesh SolidBuffer;
	bool bReady = false;
	float Clock = 0.f;
	float LastDeathS = -10.f, LastStruckS = -1.f, LastElementS = -10.f;
	FVector LastDeathAt = FVector::ZeroVector;
	/** Morts fondues dans la dernière planche ; la troisième la relance, plus large, au milieu de la grappe. */
	int32 DeathsMerged = 0;
	int32 HitSerial = 0;
	/** Un seul coup entier à la fois sur tout l'écran. */
	FBSVfxHitRoles HitRoles;
	/** Coups parés : le même coup ne joue pas en plus l'impact d'un coup qui porte. */
	FBSAaaParry Parry;

	// --- Zones ---
	struct FZone { uint64 Key = 0; FBSAaaZoneMark Mark; bool bFed = false; float LastStep = 0.f; FBSFloorPatch Floor; };
	/** bUnder : le danger dure, ses dalles vivantes sont déjà dessinées. */
	struct FBurn { FBSAaaZoneMark Mark; float Age = 0.f; FBSFloorPatch Floor; bool bUnder = false; };
	FBSFloorPatch::FProbe ZoneProbe() const;
	TArray<FZone> Zones;
	TArray<FBurn> Burns;
	int32 ZoneDecalsUsed = 0;
	void StepZones(float Dt);
	/** Décalque libre de cette image, réglé sur Mark. */
	void ShowDecal(const FBSAaaZoneMark& Mark);

	// --- Boss ---
	TWeakObjectPtr<ABSCrapaud> ToadBoss;
	TWeakObjectPtr<ABSContremaitre> Foreman;
	TWeakObjectPtr<ABSGrandRecycleur> Recycler;
	struct FPool { int32 Id = 0; float Debt = 0.f; int32 Serial = 0; bool bSeen = false; };
	/** Crachat en vol : part de la jauge à son départ. */
	struct FSpit { int32 Id = 0; float From = 0.f, Debt = 0.f; bool bSeen = false; };
	struct FLateSound { FString Event; FVector At = FVector::ZeroVector; float Left = 0.f; };
	TArray<FPool> Pools;
	TArray<FSpit> Spits;
	TArray<FLateSound> LateSounds;
	TArray<TWeakObjectPtr<AActor>> PulledScrap;
	float MeltIn = 0.f, OpenK = 0.f;
	float GulpK = 0.f, SawSoundIn = 0.f, HeatDebt = 0.f, DrumDeg = 0.f;
	int32 DrumSerial = 0;
	int32 HookStepSeen = 0;
	/** Chaîne du Contremaître de cette image (arête chaude, DrawGlow). */
	FVector ChainFrom = FVector::ZeroVector, ChainTo = FVector::ZeroVector;
	float ChainSag = 0.f, ChainK = 0.f, ChainDustIn = 0.f;
	/** Le Contremaître lance la chaîne de son propre modèle (UBSBossStage::ChainOf) : ligne affichée et arête du crochet. */
	TArray<FVector> OwnPath, OwnEdge;
	bool bOwnChain = false;
	/** Tête au bout de la chaîne : direction du crochet (nulle pour la masse), taille, rotation. */
	FVector HeadDir = FVector::ZeroVector;
	float HeadCm = 84.f, HeadSpin = 0.f;
	bool bWhirlSeen = false, bLaserSeen = false, bVentSeen = false;
	FVector HookSeen = FVector::ZeroVector;
	void StepToad(float Dt);
	void StepForeman(float Dt);
	void StepRecycler(float Dt);
	/** Aimant, Fonte et évacuation du Grand Recycleur. */
	void StepRecyclerHeart(float Dt);
	FVector RecyclerCore() const;
	void ShowBeams();
	void ShowDrums(const TArray<FBSAaaZoneMark>& Bands);
	void Sound(const TCHAR* Event, const FVector& At) const;
	static FVector ToadMouth(const ABSCrapaud& Boss);

	// --- Ennemis ---
	struct FBody
	{
		TWeakObjectPtr<AActor> Actor;
		TWeakObjectPtr<UMeshComponent> Mesh;
		TWeakObjectPtr<UMaterialInterface> Original;
		int32 Rim = INDEX_NONE;
		FBSAaaFlash Flash;
		FBSAaaSquash Squash;
		FVector BaseScale = FVector::OneVector, SetScale = FVector::ZeroVector;
		FBSVfxFlashGate::FShow Show;
		double SoftAt = -1.0;
		/** Point touché, dans le repère du corps : l'éclat le suit. */
		FVector HitLocal = FVector::ZeroVector;
		/** Axe horizontal du coup, dans le même repère : la distance à l'éclat ne se compte pas le long de lui. */
		FVector HitDirLocal = FVector::ZeroVector;
		bool bRigid = false, bWearing = false, bScaled = false;
	};
	TArray<FBody> Bodies;
	TArray<TWeakObjectPtr<ABSEnemyBase>> Enemies;
	/** Cadence des dégâts qui durent : un éclat au plus par ennemi dans ce délai (s). */
	static constexpr double SoftEveryS = 0.22;
	FBody* BodyOf(AActor* Actor);
	void Release(FBody& Body);
	void StepBodies(float Dt);
	void Strike(AActor* Target, const FVector& At, const FLinearColor& Color, bool bCrit, bool bHeavy);
	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);

	/** Annonces des ennemis (BSEnemyCues) : choc au mur. */
	FDelegateHandle CueHandle;
	void OnEnemyCue(const FBSEnemyCue& Cue);

	// --- Héros ---
	TWeakObjectPtr<UBSHeroEntranceComponent> Staging;
	FDelegateHandle StagingHandle;
	void OnHeroStage(const FBSHeroStageFx& Fx);
	TWeakObjectPtr<APawn> HeroPawn;
	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	TWeakObjectPtr<UBSHeroCombatComponent> Fantassin;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	FDelegateHandle SpawnHandle, HitHandle, FantassinHandle, FantassinHitHandle, FantassinKitHandle, BrecheHandle, ItemHandle, LevelHandle;
	FLinearColor HeroColor = FLinearColor::White;
	/** Type de dégâts propre au héros local ; NAME_None s'il n'en a pas. */
	FName HeroOwnType;
	float WeaponHeat = 0.f;
	float WeaponDripIn = 0.f;
	int32 WeaponDrips = 0;
	void StepWeapon(float Dt);
	FName HeroId;
	int32 HitsHeard = 0;
	void BindHero();
	void UnbindHero();
	bool IsFrozen() const;
	/** Écrasement du modèle du héros à la ruée et à l'atterrissage (`player.gd > _squash`). Affichage seul. */
	FVector HeroSquash = FVector::OneVector, HeroBaseScale = FVector::OneVector, HeroSetScale = FVector::OneVector;
	float HeroSquashAge = 9.f;
	bool bHeroSquashed = false, bHeroAirborne = false;
	void SquashHero(float Wide, float Tall);
	void StepHeroBody(float Dt);
	FVector HeroFeet() const;
	void HeroStruck(AActor* Target, bool bCrit, bool bArea, bool bFinisher, bool bHeavy, FName DamageType, const FVector& Dir, bool bItem = false);
	void OnRigHit(const FBSMatchHit& Hit);
	void OnFantassinHit(AActor* Target, const FBSHitPacket& Packet, int32 Damage);
	void OnFantassin(const FBSCombatEventData& Event);
	void OnFantassinKit(const FBSFantassinEventData& Event);
	void OnBreche(const FBSBrecheEventInfo& Event);
	/** Corps du héros local touché (`hero_hurt.gd > _flash`) : rouge pour un coup, orange pour une brûlure. */
	UFUNCTION() void OnHeroHurt(const FBSHeroHurtInfo& Hurt);
	UFUNCTION() void OnBrecheHurt(const FBSBrecheHurtInfo& Hurt);
	void HurtFlash(bool bBurn);
	UFUNCTION() void OnSevere(const FBSSevereEventInfo& Event);
	UFUNCTION() void OnDemain(const FBSDemain9EventInfo& Event);
	void OnItem(int32 Slot, const FBSItemDef& Item);
	void OnLevel(int32 Slot, int32 Level);
	void StepLevels();
	struct FNewLevels { TWeakObjectPtr<const AActor> Hero; int32 Count = 0; };
	TArray<FNewLevels> NewLevels;

	// --- Orbes ---
	struct FOrb { TWeakObjectPtr<ABSEnemyProjectile> Actor; int32 Key = 0; };
	TArray<FOrb> Orbs;
	int32 NextOrb = 1;
	FLinearColor OrbColor = FLinearColor(0.f, 0.f, 0.f), OrbReflected = FLinearColor(0.f, 0.f, 0.f);
	void StepOrbs(float Dt);

	void WatchSpawn(AActor* Spawned);
	void ReadView();
	/** Couche Glow : rideaux, laser, aspiration, ennemis sonnés. Appelée par ABSVfxWorld à son affichage. */
	void DrawGlow(FBSVfxMesh& Glow);
	void PushFlips();
	void PushAir();
	void PushSolid();
	void PushLamps(const TArray<FBSVfxLight>& Wanted);
	void PushPunch(float Dt);
	FLinearColor DustUnder() const { return FLinearColor(0.35f, 0.32f, 0.30f); }
	/** Joue une planche et l'onde d'air de ses anneaux. */
	void PlayFlip(const TCHAR* Effect, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Scale = 1.f, float SizeMult = 1.f);
};
