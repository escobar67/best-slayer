#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Vfx/BSDemainFx.h"
#include "Vfx/BSVfxConfig.h"
#include "Vfx/BSVfxFeedback.h"
#include "BSVfxWorld.generated.h"

class ABSBossBase;
class ABSEnemyProjectile;
class UBSBrecheComponent;
class UBSDemain9KitComponent;
class UBSHeroCombatComponent;
class UBSSevereKitComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
struct FBSCombatEventData;
struct FBSFantassinEventData;

/** Secousse ressentie par le héros local : trauma 0..1, direction du recul (à plat, unitaire), recul de caméra (m). */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FBSOnFeltShake, float /*Trauma*/, const FVector& /*Direction*/, float /*KickM*/);

/**
 * Affiche les effets du module Vfx/ : ondes et impacts des boss, explosions, orbe, dash et percée du Fantassin, effets
 * de Sévère, de Demain-9 et de Brèche. Ne change rien au jeu. Un seul acteur par monde, créé par le mode de jeu
 * (ligne à brancher : Private/Vfx/README.md) ; il s'abonne seul au héros du premier joueur et aux orbes. Les boss et les
 * ennemis l'appellent par les fonctions statiques, sans effet s'il n'existe pas.
 *
 * Toute la logique est dans FBSVfxSim et BSVfxRecipes (testées dans le cloud). Matériaux : setup_vfx_materials.py.
 */
UCLASS()
class BESTSLAYER_API ABSVfxWorld : public AActor
{
	GENERATED_BODY()

public:
	ABSVfxWorld();

	virtual void Tick(float DeltaSeconds) override;

	/** L'acteur du monde de Context ; nul s'il n'y en a pas (serveur, tests, aperçu). */
	static ABSVfxWorld* Find(const UObject* Context);
	/** Comme Find, mais le crée s'il manque (Match/, scènes d'essai) ; nul sur un serveur sans affichage. */
	static ABSVfxWorld* Ensure(UWorld& InWorld);
	/**
	 * Partie à plusieurs héros : montre aussi les effets d'un héros qui n'est pas celui du joueur (lames, dash, ultime,
	 * remparts, ancre), par un acteur à lui qui ne porte ni orbe, ni zone, ni boss, ni secousse. Ses effets s'effacent de
	 * moitié quand l'image est chargée. Sans effet sans affichage, ou si ce héros est déjà suivi. Share (0 à 1) : force de sa
	 * lumière et de sa poussière ; 1 pour un adversaire, moins pour un allié dont les effets ne doivent pas couvrir les annonces.
	 */
	static void Accompany(UWorld& InWorld, APawn& Body, float Share = 1.f);
	/** L'acteur qui montre les effets de ce héros : son compagnon s'il en a un, sinon celui du monde ; nul sans affichage. */
	static ABSVfxWorld* FindFor(const AActor& Body);

	/** Réglages des effets, lisibles une fois l'acteur prêt (Find). */
	const FBSVfxConfig& GetConfig() const { return Config; }

	// --- Mise en scène (Presentation/) ---
	/** Compte un effet dessiné ailleurs (coups d'ABSCombatFx et ABSMatchFx) dans la charge de l'image ; rend sa densité (0 : à taire). */
	static float Count(const UObject* Context, int32 Priority, float DurationS);
	/** Écran surchargé d'effets (dernier palier du budget de lisibilité). */
	static bool IsCrowded(const UObject* Context);
	/** Joue une recette à At : Emit reçoit la simulation et ses réglages. Priority : 1 vital (défaut, jamais réduit) … 4 ambiance. */
	void Play(const FVector& At, float DurationS, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Emit, int32 Priority = 1);
	/** Coup ordinaire du héros : compté comme dans Godot (éclat et entaille en priorité 3), donc réduit en pleine surcharge. */
	void PlayHit(const FVector& At, bool bHeavy, bool bArea, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Emit);
	/** Nourrit un effet continu (laser, flaques, crachats en vol) ; à appeler à chaque image, avant le tick de cet acteur. */
	void Sustain(float GroundZ, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Feed);
	/** Décor de lumière redessiné à chaque image (Faille, fond de forge) dans les couches Glow et Dust. Draw vide : retiré. */
	using FOverlay = TFunction<void(const FVector& /*Camera*/, FBSVfxMesh& /*Glow*/, FBSVfxMesh& /*Dust*/)>;
	void SetOverlay(FName Key, FOverlay Draw);
	float GetEnergyRef() const { return Config.Budget.EnergyRef; }
	/** Compteur d'éclats du mode photosensible, partagé avec ABSAaaWorld : un seul plafond par seconde. */
	FBSVfxFlashGate& GetFlashGate() { return FlashGate; }

	// --- Boss : à appeler à côté des événements BP_* du même nom (positions et longueurs en cm) ---
	static void BossImpact(const ABSBossBase* Boss, FName Feel, const FVector& Center, float RadiusCm, float InnerCm = 0.f);
	/** Quartiers qui frappent ensemble (cadran de l'Astrarique), un par axe : rien hors d'eux, un seul son et une seule secousse. */
	static void BossSectors(const ABSBossBase* Boss, FName Feel, const FVector& Center, const TArray<FVector>& Dirs, float RadiusCm, float WidthDeg);
	/** Ressenti d'un choc de boss sans disque (`boss_impact_fx.gd > _feel`) : son, secousse et recul du héros. */
	static void BossFeel(const ABSBossBase* Boss, FName Feel, const FVector& At);
	static void Shockwave(const ABSBossBase* Boss, int32 WaveId, const FVector& Center, float R0Cm, float R1Cm, float DurS, float WidthCm, float CrestCm, FName Feel = NAME_None);
	static void ShockwaveEnd(const ABSBossBase* Boss, int32 WaveId);
	static void Furnace(const ABSBossBase* Boss, const TArray<FVector>& LaneDirs, float StartCm, float LengthCm, float WidthCm, float FlowS);
	static void FurnaceEnd(const ABSBossBase* Boss);
	static void RamStart(const ABSBossBase* Boss, const FVector& Direction);
	static void RamCrash(const ABSBossBase* Boss, const FVector& WallPoint, const FVector& Normal);
	/**
	 * Chute d'un boss vaincu, au rythme de ses sons : « boss_corpse_fall » (poussière), « boss_corpse_rumble » (vague au sol),
	 * « boss_victory » (gerbe dorée, là où le corps est tombé). Tout autre son est ignoré.
	 */
	static void BossCorpse(const UObject* Context, const FString& Sound, const FVector& At, float Power = 1.f);
	static void PressSlam(const ABSBossBase* Boss, const FVector& From, const FVector& Direction, float LengthCm, float WidthCm, FName Feel = TEXT("press"));

	// --- Ennemis ---
	static void PetardExplode(const AActor* Petard, const FVector& At, float RadiusCm);
	static void TankSlam(const AActor* Tank, float ReachCm, float HalfAngleDeg);

	// --- Zones au sol (Élites, pièges) : Source identifie la zone, une seule par acteur ; DamageType « feu », « foudre », « poison » ---
	static void ZoneWarn(const AActor* Source, FName DamageType, const FVector& Center, float RadiusCm, float WarnS);
	/** bLasting : flaque qui brûle jusqu'à ZoneEnd ; faux : éclat unique. */
	static void ZoneStrike(const AActor* Source, FName DamageType, const FVector& Center, float RadiusCm, bool bLasting);
	static void ZoneEnd(const AActor* Source);
	/** Clé de la zone posée par Source, pour une recette jouée avec Play que ZoneEnd doit pouvoir éteindre. */
	static int32 ZoneKey(const AActor* Source);
	/** Le sol sous At. */
	FVector GroundUnder(const FVector& At) const { return FloorUnder(At); }

	/** Option « photosensible » : éclats et lumières brèves adoucis, 3 par seconde au plus (feedback.json > flash). */
	static void SetPhotosensitive(const UObject* Context, bool bOn);

	/**
	 * Secousse des gros impacts ennemis, atténuée par la distance (feedback.json). UBSBossStage l'applique à la caméra
	 * avec ABSBossBase::OnShake, sans les additionner dans une même image.
	 */
	FBSOnFeltShake OnFeltShake;
	/** Choc de boss ressenti (`boss_impact_fx.gd > _feel` → `raise_shake`) : plancher, jamais additionné aux autres. */
	FBSOnFeltShake OnBossFeltShake;

	/** Les effets de ce héros sont-ils montrés, ici ou par un compagnon (Accompany) ? */
	bool Follows(const AActor* Body) const;

	const FBSVfxSim& GetSim() const { return Sim; }
	/** Vrai quand les flammes se dessinent ; faux si leur matériau manque : les formes provisoires doivent alors rester. */
	bool ShowsFire() const { return bFireShown; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Lit les réglages dans les couleurs du mode choisi par le joueur. */
	void LoadConfig(TArray<FString>& OutErrors);
	/** Mode daltonien changé dans les options : palette, réglages et zones vivantes suivent aussitôt. */
	void FollowColorMode();

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> GlowMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> DustMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SolidMesh;
	/** Dalles brisées des dangers (Vfx/BSBrokenGround). */
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SlabMesh;
	/** Marques d'Emprise : lues à travers les corps, comme dans Godot (`no_depth_test`). */
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> MarkMesh;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TArray<TObjectPtr<UDecalComponent>> CraterDecals;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> CraterMaterials;

	struct FOrb
	{
		TWeakObjectPtr<ABSEnemyProjectile> Actor;
		FVector At = FVector::ZeroVector;
		FVector Dir = FVector::ForwardVector;
		float DripCm = 0.f;
		int32 Key = 0;
		bool bReflected = false;
		bool bPopped = false;
	};

	FBSVfxConfig Config;
	/** Réglages lus au départ, gardés pour refaire Config quand l'option daltonienne change. */
	FBSVfxSources Sources;
	FBSDangerPalette Palette;
	EBSColorblindMode ShownMode = EBSColorblindMode::None;
	FBSVfxSim Sim;
	FBSVfxReadability Readability;
	FBSVfxFlashGate FlashGate;
	FBSVfxMesh GlowBuffer, DustBuffer, SolidBuffer, MarkBuffer, SlabBuffer;
	FBSGroundCrowd GroundCrowd;
	TArray<FOrb> Orbs;
	TMap<FName, FOverlay> Overlays;
	/** Id du cratère montré par chaque décalque (0 = libre). */
	TArray<int32> CraterIds;
	FBSVfxTier GlowTier, DustTier, SolidTier, MarkTier, SlabTier;
	int32 NextOrbKey = 100000;
	int32 FurnaceLanes = 0;
	/** Prochains instants (temps du jeu) des battements de charge, braises de lame et suintement d'Emprise. */
	float ChargePulseAt = 0.f, BladeEmberAt = 0.f, SeepAt = 0.f;
	/** Préparation de l'ultime du Fantassin : début, durée (s) et lames. */
	float StormAt = 0.f, StormS = 0.f;
	int32 StormBlades = 0;
	/** Énergie aspirée avant l'ultime : début, durée (s ; 0 = rien), part déjà jouée et milieu, par arme. */
	float DrawAt = 0.f, DrawS = 0.f, DrawBefore = 0.f;
	FVector DrawCenter[2] = {FVector::ZeroVector, FVector::ZeroVector};
	/** Part des filets quand l'écran est chargé, prise au départ ; hauteur du corps au repos (Demain-9 s'élève). */
	float DrawShare = 1.f, DrawRestZ = 0.f;
	/** Ultime annulé : force qui reste, le temps de retomber. */
	float DrawPower = 1.f;
	bool bDrawDropped = false;
	void DropDraw();
	float BodyZ() const;
	/** L'Estoc chargé vient de se remplir : à montrer au prochain battement. */
	bool bChargeFull = false;
	bool bReady = false;
	bool bFireShown = false;
	/** Dernière dépouille de boss à terre, et l'échelle de son modèle. */
	FVector CorpseFeet = FVector::ZeroVector;
	float CorpseScale = 2.f;
	bool bCorpse = false;
	/** Temps restant avant le prochain battement de la charge de Sévère. */
	float SevereBeatS = 0.f;
	/** Temps depuis la pleine charge ; négatif avant. */
	float SevereFullS = -1.f;
	/** Dernier Éventail : main et point de départ de ses projectiles. */
	FVector FanHand = FVector::ZeroVector;
	FVector FanFrom = FVector::ZeroVector;
	/** Os de la main qui porte la charge (presentation.json) ; lu une fois. */
	mutable FName SevereHandBone;
	/** Brèche : temps depuis que sa charge est prête, puis pleine (sursaut du bord des remparts). */
	float BrecheEdgeS = 0.f;
	/** Part du sursaut permise par le quota de flashs. */
	float BrecheEdgeFlash = 1.f;

	/** Compagnon : le héros qu'il suit, et l'acteur principal, dont il partage la charge et la limite de flashs. */
	bool bCompanion = false;
	/** Compagnon : force de ses effets (Accompany). */
	float CompanionShare = 1.f;
	TWeakObjectPtr<APawn> CompanionOf;
	TWeakObjectPtr<ABSVfxWorld> Leader;
	/** Lumières d'un compagnon : la sienne et celle de son ultime. */
	static constexpr int32 CompanionLights = 2;
	/** Priorité au mieux d'un effet de compagnon : réduit dans une image chargée, jamais avant ceux du joueur. */
	static constexpr int32 CompanionPriority = 3;

	TWeakObjectPtr<APawn> HeroPawn;
	TWeakObjectPtr<UBSHeroCombatComponent> Fantassin;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain;
	FBSDemainFx DemainFx;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	FDelegateHandle SpawnHandle, FantassinHandle, FantassinKitHandle, BrecheHandle, EliteZoneHandle;

	void BindHero();
	void UnbindHero();
	/** Écoute les arrivées, morts et relèves du héros. */
	void BindStaging();
	void OnHeroStage(const struct FBSHeroStageFx& Fx);
	TWeakObjectPtr<class UBSHeroEntranceComponent> Staging;
	FDelegateHandle StagingHandle;
	void WatchSpawn(AActor* Spawned);
	void OnFantassin(const FBSCombatEventData& Event);
	/** Lame boomerang, Emprise et ultime du Fantassin. */
	void OnFantassinKit(const FBSFantassinEventData& Event);
	void OnBreche(const FBSBrecheEventInfo& Event);
	UFUNCTION() void OnSevere(const FBSSevereEventInfo& Event);
	UFUNCTION() void OnDemain(const FBSDemain9EventInfo& Event);
	UFUNCTION() void OnDemainHit(const FBSDemain9HitInfo& Hit);

	/** Prépare la simulation pour un effet : sol, densité (budget de lisibilité, distance). Faux = ne rien montrer. */
	bool Begin(const FVector& At, float GroundZ, int32 Priority, float DurationS);
	bool Open(const FVector& At, float GroundZ, float Scale);
	void Felt(const FVector& At, float Trauma, float KickM, bool bBossFloor = false);
	FVector FloorUnder(const FVector& At) const;
	/** Garde et pointe de l'épée du Fantassin (cm, monde). */
	void SwordLine(FVector& OutGuard, FVector& OutTip) const;
	/** Place libre (cm) de From vers Along avant un mur. */
	float ClearAhead(const FVector& From, const FVector& Along) const;
	/** Rayon frappé par la percée ou l'Élan (cm), lu dans le kit. */
	float DemainRadius(bool bCharge) const;
	FVector HeroFeet() const;
	FVector HeroFacing() const;
	/** Main de Sévère qui charge l'Éventail, sur le corps en lévitation. */
	FVector SevereHand() const;
	void Eye(FVector& OutAt) const;

	void FeedOrbs(float Dt);
	void FeedHero(float Dt);
	void StartDraw(float Seconds);
	void FeedDraw(float Dt, float NowS);
	/** Points de l'arme où l'énergie entre (deux pour Brèche) et sa demi-longueur ; 0 si le héros est mort ou inconnu. */
	int32 DrawPoints(FVector (&Out)[2], FVector& Half) const;
	/** Lames en vol, charge, marques d'Emprise et lames de l'ultime du Fantassin. */
	void FeedFantassin(const UBSHeroCombatComponent& Combat, float NowS);
	/** Share : part de l'opacité des sommets (effets en retrait d'un allié). */
	void PushMesh(UProceduralMeshComponent* Mesh, FBSVfxMesh& Buffer, FBSVfxTier& Tier, float Dt, float Share = 1.f, bool bRoot = false) const;
	void PushLights();
	void PushCraters();
	UMaterialInstanceDynamic* Dress(UProceduralMeshComponent* Mesh, const TCHAR* Path, const TCHAR* Fallback);
};
