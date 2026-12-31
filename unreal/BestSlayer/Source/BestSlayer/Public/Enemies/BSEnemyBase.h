#pragma once

#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSArmorPlates.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemyReaction.h"
#include "Enemies/BSEnemyRules.h"
#include "Enemies/BSLateAttack.h"
#include "Enemies/BSSeparation.h"
#include "Enemies/BSSurvivorExit.h"
#include "Enemies/BSTargetSelector.h"
#include "GameFramework/Character.h"
#include "BSEnemyBase.generated.h"

class UDamageType;
class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FBSEnemyCue;
struct FBSEnemyHitPacket;
struct FBSVfxMesh;

/** Hasard des cerveaux branché sur le flux d'IA d'un ennemi (graine posée par les vagues : parties rejouables). */
class FBSStreamDice final : public IBSEnemyDice
{
public:
	explicit FBSStreamDice(FRandomStream& InStream) : Stream(InStream) {}
	virtual float Range(float Lo, float Hi) override { return Stream.FRandRange(Lo, Hi); }
	virtual bool Chance(float P) override { return Stream.FRand() < P; }

private:
	FRandomStream& Stream;
};

namespace BSEnemyWorld
{
	/** Identifiant de l'ennemi ou du boss (« tireur », « mere_crachat ») ; None pour tout le reste. */
	BESTSLAYER_API FName IdOf(const AActor* Actor);

	/**
	 * Le décor coupe-t-il le segment From → To ? Seuls les objets qui BLOQUENT le canal Channel comptent (pas les volumes
	 * déclencheurs ni les ramassables en recouvrement), sauf les personnages, les ennemis et les orbes (étiquettes
	 * « Enemy », « EnemyProjectile ») et Ignore. OutHit : premier mur.
	 * Sert à la ligne de vue du Tireur et au vol de son orbe (projectile.gd : rayon sur le calque du décor).
	 */
	BESTSLAYER_API bool DecorBlocks(const UWorld* World, const FVector& From, const FVector& To, const AActor* Ignore, FHitResult* OutHit = nullptr,
		ECollisionChannel Channel = ECC_Visibility);

	/**
	 * Le décor fixe met-il la cible à couvert d'un coup de zone (`area_cover.gd`) ? Origin : centre du coup au sol ;
	 * Feet : pieds de la cible (cm). Tag : étiquette de l'attaque, certaines passent le couvert.
	 */
	BESTSLAYER_API bool CoveredFromArea(const UWorld* World, const FBSAreaCoverData& Cover, FName Tag, const FVector& Origin, const FVector& Feet);

	/** Héros vivants que Seeker peut viser, pour le choix de cible (distance au sol en m). */
	BESTSLAYER_API void GatherTargets(const AActor& Seeker, TArray<AActor*>& OutHeroes, TArray<FBSTargetCandidate>& OutCandidates);
}

/** Comment il se déplace par rapport à son regard : choix du clip de marche. Même ordre que BSEnemyRules::EGait. */
UENUM(BlueprintType)
enum class EBSEnemyGait : uint8 { Still, Forward, Back, Left, Right, TurnLeft, TurnRight };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSEnemyPhaseChanged, ABSEnemyBase*, Enemy, EBSEnemyPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSEnemyDied, ABSEnemyBase*, Enemy, bool, bKilledByHero);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSEnemyLeft, ABSEnemyBase*, Enemy);

/**
 * Base des ennemis de la partie courte (GDD IA ennemie ; repris de enemy_base.gd).
 * L'IA avance à pas fixes de 1/60 s (comme le jeu Godot) : mêmes durées en ticks, résultat indépendant des images/s.
 * Chaque type décide dans un cerveau en logique pure (BSEnemyBrains.h, BSEnemySpecialBrains.h, testés dans
 * le cloud) ; l'acteur le fait tourner (RunBrain) et joue ses actions (PerformAction : bond, cône, explosion, tir).
 * Les valeurs viennent de enemies.json (UBSGameDataSubsystem) ; les unités du JSON (m, m/s) sont converties en cm.
 * Présentation (animations, VFX, sons) : événements OnPhaseChanged / BP_OnTelegraph, branchés dans les Blueprints.
 */
UCLASS(Abstract)
class BESTSLAYER_API ABSEnemyBase : public ACharacter, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSEnemyBase();

	/** Coup du héros (combat du Fantassin) : F1 avec l'armure de enemies.json, puis ApplyResolvedHit. */
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return !IsDead() && !IsInvulnerableNow(); }

	/** Prépare une attaque (télégraphe en cours) : `enemy_base.gd > is_winding_up` (Contre-temps de Demain-9). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi")
	bool IsWindingUp() const { return !IsDead() && Phase == EBSEnemyPhase::Windup; }

	/**
	 * Interrompt la préparation sans condition de recul (`enemy_base.gd > interrupt_windup`, Contre-temps de Demain-9) :
	 * passe en récupération et joue On Interrupted. Faux si l'ennemi ne préparait rien, porte l'étiquette « Boss » ou
	 * prépare une attaque non interruptible (mèche du Pétard, Élites). Source : le héros.
	 */
	bool InterruptWindup(AActor* Source);

	/** Identifiant de son aspect (teinte, carrure, mort) ; 0 = tiré de l'acteur. Posé avant l'apparition : la copie de l'invité
	 *  reçoit celui de l'hôte et montre le même ennemi. */
	int32 LookId = 0;

	/** Id du type dans enemies.json > types (faucheur, tank, petard). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	FName EnemyId;

	/** Vitesse de rotation vers la cible (1/s, lissage exponentiel ; enemy_base.gd > turn_speed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	float TurnSpeed = 10.f;

	/** Freinage du recul (m/s²) : le recul retombe linéairement (enemy_base.gd > _knockback.move_toward, 30). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	float KnockbackDecayMS2 = 30.f;

	/**
	 * Gonflement du corps pendant la préparation (fraction à la fin : enemy.gd 0,2 pour le Faucheur, petard.gd 0,3 ;
	 * 0 = corps rigide, Tank et Tireur). Appliqué à l'échelle du maillage.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	float WindupSwell = 0.f;

	/** Matériau de surbrillance posé par-dessus le modèle pendant les télégraphes (paramètres Color, Intensity). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	TObjectPtr<UMaterialInterface> TelegraphOverlay;

	/** Le corps reste ce temps après la mort avant d'être détruit (enemy_base.gd > _die : queue_free après 0,23 s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	float DeathLingerSeconds = 0.23f;

	/** Canal des obstacles du décor (ligne de vue du Tireur, éclatement des orbes) : seuls les blocages comptent. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	TEnumAsByte<ECollisionChannel> DecorChannel = ECC_Visibility;

	/** Graine du flux d'IA de cet ennemi (posée par les vagues avant BeginPlay : parties rejouables à l'identique). */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	int32 AISeed = 0;

	/** Montée des vagues (R12, F8), posée par les vagues avant BeginPlay : PV et dégâts × ces valeurs. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	float HealthScale = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	float DamageScale = 1.f;
	/** Mutateur « Cadence Folle » (mutator_set.gd > apply_to_enemy) : récupération et intervalle de tir × cette valeur. Posé avant BeginPlay. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	float AttackCooldownScale = 1.f;

	/** Épreuve : il connaît sa deuxième attaque quelle que soit la vague. Posé avant BeginPlay. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	bool bEarlyLesson = false;

	/** Vague de l'ennemi, posée avant BeginPlay : elle ouvre sa deuxième attaque. 0 : inconnue, il ne la connaît pas. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	int32 Wave = 0;

	/** Héros que ses explosions épargnent (Débordement : l'équipe qui l'a envoyé) ; vide : personne. */
	TFunction<bool(const AActor& Hero)> SparesFromBlast;

	UPROPERTY(BlueprintAssignable) FBSEnemyPhaseChanged OnPhaseChanged;
	UPROPERTY(BlueprintAssignable) FBSEnemyDied OnDied;
	/** Il cède l'arène à un boss, vivant : jamais suivi de OnDied, donc ni gerbe, ni cri, ni élimination. */
	UPROPERTY(BlueprintAssignable) FBSEnemyLeft OnLeft;

	/** Vrai si l'acteur est un héros (pour le crédit des morts : XP, récompenses). */
	static bool IsHero(const AActor* Actor);
	/** Qui a porté le coup mortel ; nullptr s'il vit, ou s'il est mort sans héros (PvP : à qui revient l'élimination). */
	AActor* GetKiller() const { return Killer.Get(); }
	/** Héros qui l'a repoussé depuis moins de WithinS secondes ; nul sinon (pièges de l'arène : l'élimination est à lui). */
	AActor* RecentPusher(float WithinS) const { return AIClock() - LastPushAt <= WithinS ? LastPusher.Get() : nullptr; }

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") EBSEnemyPhase GetPhase() const { return Phase; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetMaxHealth() const { return MaxHealth; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") bool IsDead() const { return Phase == EBSEnemyPhase::Dead || bLeftArena; }

	/** Corps affiché, lu à chaque image par UBSEnemyBody, même après la mort : hauteur ajoutée au maillage (cm). Sans effet sur les règles. */
	virtual float StepBodyLift(float Dt) { return 0.f; }
	/** Haut du modèle au-dessus des pieds, à l'échelle 1 (cm) ; 0 : le corps de collision suffit (étiquette de l'Élite). */
	virtual float GetModelTopCm() const { return 0.f; }
	/** Clip à lancer maintenant, vide si rien ne change ; bOutLoop : en boucle ; bOutHold : l'animateur commun ne choisit plus les clips. Vivant seulement. */
	virtual FString StepBodyClip(bool bFinished, bool& bOutHold, bool& bOutLoop) { return FString(); }
	/** Avancement du télégraphe en cours (0..1), pour l'animation et les VFX. */
	/** Qui il vise, pour le regard ; nul chez un invité. */
	AActor* GetLookTarget() const { return Target.Get(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetTelegraphAmount() const { return TelegraphAmount; }
	/** Durée tirée de la préparation en cours (s). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetWindupDuration() const { return WindupDuration; }

	/**
	 * Applique un coup dont les dégâts sont déjà calculés (armure, critique : BSCombatMath, côté combat).
	 * Gère le bouclier (IncomingMultiplier), l'interruption de la préparation (R7), le recul et la mort.
	 * @param KnockbackMS recul brut en m/s (unité des JSON) ; @param Tag étiquette du coup du héros, vide pour le reste
	 * (explosion, allié) ; @return dégâts appliqués.
	 */
	float ApplyResolvedHit(float Damage, float KnockbackMS, const FVector& From, bool bArea, AActor* Source, FName Tag = NAME_None);

	/** Résistance au recul (0..1), Élite comprise. */
	float GetKnockbackResist() const { return Data.KnockbackResist; }

	/** Sursaute en ce moment (coup reçu) : il ne marche pas et ne lance rien. Juste aussi sur l'écran d'un invité. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") bool IsFlinching() const { return bShownFlinch || Flinch.IsFlinching(); }
	/** Plaques tombées de sa jauge de rupture : 0 (intact, ou sans jauge) à 4 (rompu). */
	/** Os cherché par son nom d'origine (« mixamorig:x », devenu « mixamorig_x » à l'import) et sa place au repos dans le maillage. */
	static bool FindRestJoint(const USkeletalMeshComponent& Body, const FString& Bone, FName& OutName, FTransform& OutJoint);
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") int32 GetLostPlates() const { return ShownPlates; }
	/** Rompu : étourdi par sa jauge, garde ouverte. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") bool IsPoiseBroken() const { return Phase == EBSEnemyPhase::Stunned && ShownPlates >= FBSPoise::Plates; }

	/** Marche en cours par rapport au regard, juste aussi sur l'écran d'un invité ; pour le choix du clip. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") EBSEnemyGait GetGait() const { return static_cast<EBSEnemyGait>(Gait); }
	/** Marche en travers (X, vers la droite) et vers l'avant (Y), en part de sa vitesse, bornée à 1 : mélange de clips. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") FVector2D GetMoveAxes() const;
	/** La même marche en vitesse réelle (cm/s, monde), non bornée : les pieds suivent aussi une ruée. */
	FVector GetWalkVelocity() const { return GetVelocity() - KnockbackVelocity; }
	/** Sens du dernier coup reçu (à plat), d'où qu'il vienne ; nul s'il date d'avant Since (heure du monde). */
	FVector GetLastBlow(double Since) const { return LastBlowAt >= Since ? LastBlow : FVector::ZeroVector; }

	/** Prépare, porte ou finit sa deuxième attaque (BSLateAttack.h). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") bool IsLateAttacking() const { return bLateNow; }
	EBSLateKind GetLateKind() const { return LateKind; }
	/** Zones de sa deuxième attaque à cet instant : les mêmes sont dessinées et blessent. */
	TArray<FBSAttackZone> LateZones() const;
	/** Tout ce que cet ennemi annonce au sol en ce moment, chez l'hôte comme chez l'invité. Un type qui annonce autre chose l'ajoute. */
	virtual TArray<FBSAttackZone> DangerZones() const;
	/** Distance à plat (cm) d'un point à son danger le plus proche ; FBSAttackZone::NoGap s'il n'annonce rien. */
	float DangerGapCm(const FVector& Point) const { return FBSAttackZone::GapTo(DangerZones(), Point); }
	/** Le sol sous lui (cm) : ses pieds, sauf s'il vole. */
	FVector GetGroundPoint() const { return LateOrigin(); }

	/** L'autre bout de son Fil de perle, tant qu'il le tient. */
	const ABSEnemyBase* GetWireAlly() const { return bLateNow && LateKind == EBSLateKind::PearlWire ? LateAlly.Get() : nullptr; }
	/** Allié au bout du fil du Soigneur, choisi ici ou reçu de l'hôte. */
	void TieWire(ABSEnemyBase* Ally) { LateAlly = Ally; }

	/** Mèche restante d'un Pétard allumé (s) ; négatif : rien ne brûle. */
	virtual float GetFuseLeft() const { return -1.f; }

	/** Élan donné par un allié (coup d'aile du Volant), à plat, cm/s : la poussée la plus forte gagne. */
	void Shove(const FVector& PushCmS);

	/** Son corps tiendrait-il debout là (pieds, cm) : ni mur, ni plafond, ni héros. Les autres ennemis s'écartent d'eux-mêmes. */
	bool HasRoomAt(const FVector& Feet) const;
	/** Le Permutant change deux ennemis de place : le corps saute d'un coup, sans traverser personne. */
	void JumpTo(const FVector& Feet);

	/** Un boss arrive : il cède l'arène (BSSurvivorExit). Ses attaques, ses annonces et sa mèche s'arrêtent à l'instant. */
	void BeginExit(const FBSSurvivorExit& Route);
	bool IsLeaving() const { return Exit.IsOn(); }
	/** Le même départ chez un invité, à l'instant où l'hôte l'annonce : Route part de ses pieds. */
	void ShowLeaving(const FBSSurvivorExit& Route);
	/** Parti vivant : hors des règles (IsDead), sans mort ni élimination. Son corps finit seulement sa sortie. */
	bool HasLeft() const { return bLeftArena; }
	/** Une image de sa sortie, une fois parti. */
	void StepGone(float Dt);
	/** Un boss arrive (écran d'un invité) : ses annonces s'effacent et ses jambes pourront courir, comme chez l'hôte. */
	void FeelBoss(const FBSExitTuning& Retreat) { StrideMax = Retreat.Pace; DropOmens(); }
	/** En fuite : jusqu'où sa foulée accélère (fois sa marche) ; 0 : réglage habituel. */
	float GetStrideMax() const { return StrideMax; }
	/** Sa sortie : allure du corps lue par la présentation. */
	const FBSSurvivorExit& GetExit() const { return Exit; }
	float GetExitTime() const { return ExitT; }
	/** Garde d'un boss qui fait son entrée : au garde-à-vous, tournée vers le héros, elle ne frappe pas. Un coup de héros la réveille. */
	void StandGuard(bool bOn) { bStandGuard = bOn; }
	bool IsOnGuard() const { return bStandGuard; }

	/** Étourdit (s) : interrompt tout, prolongé par un nouvel étourdissement. */
	void Stun(float Seconds);
	/** Arrêt donné par un objet : un répit le suit, un Élite n'en subit qu'une part (BSEnemyRules::ItemStun). */
	void StunFromItem(float Seconds);

	/** Faux quand le choc contre un mur ne doit pas l'étourdir (mèche allumée du Pétard : petard.gd > can_wall_stun). */
	virtual bool CanBeStunned() const { return true; }

	/** Hors d'atteinte à cet instant (Fissureur sous terre) : ni coup, ni explosion, ni soin. */
	virtual bool IsInvulnerableNow() const { return false; }

	/** Vole au-dessus de la mêlée (Volant) : il ne pousse que ses semblables et la horde passe dessous. */
	virtual bool IsFlying() const { return false; }

	/** Porte un UBSEliteComponent promu (étourdissement au mur plus court, soins réduits). */
	bool IsElite() const;

	/** Soin d'un allié (Soigneur), borné aux PV manquants ; renvoie les PV rendus. */
	float ReceiveHeal(float Amount);
	/** PV déjà rendus par des Soigneurs (plafond heal_cap_fraction). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetHealedTotal() const { return HealedTotal; }

	/**
	 * Origine de l'arène (cm, au niveau du sol), posée avant BeginPlay par les vagues : hauteur sous laquelle l'ennemi est
	 * perdu, et centre où il rentre sans héros. Sans elle : l'origine du monde, au sol où l'ennemi apparaît.
	 */
	void SetArena(const FVector& Origin);

	/** Pieds de l'ennemi (cm). */
	FVector GetFeet() const;

	/** Tombé sous le monde : il meurt au lieu d'être effacé en silence, sinon la vague l'attendrait toujours. */
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;

	/** Le déplacement bute sur quelque chose : contact gardé pour le pas d'IA suivant. */
	virtual void MoveBlockedBy(const FHitResult& Impact) override;

	/** Valeurs de ce type d'ennemi (résistances, armure) : couleur des chiffres de dégâts. */
	const FBSEnemyData& GetStats() const { return Data; }

	/** Pas d'IA fixe (1/60 s) ; public pour les tests. */
	void StepAI(float Dt);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Fait tourner le cerveau du type pour ce pas : perception → Step → orientation, télégraphe, phases, action.
	 * Renvoie la vitesse voulue (cm/s) ; à appeler depuis Think.
	 */
	FVector RunBrain(FBSEnemyBrain& Brain, float Dt);

	/** Action décidée par le cerveau (bond, cône, explosion, tir), jouée après le premier changement de phase. */
	virtual void PerformAction(const FBSEnemyIntent& Intent) {}

	/** Le reste de l'intention propre au type (tics de mèche du Pétard…), après les phases et l'action. */
	virtual void OnIntent(const FBSEnemyIntent& Intent) {}

	/** Ligne de vue vers la cible pour le cerveau (Tireur) ; relevée aux pas de décision seulement (R5). */
	virtual bool SenseLineOfSight(bool bDecisionTick) { return true; }

	/** Lecture des champs propres au type (Numbers de FBSEnemyData). */
	virtual void SetupFromData(const FBSEnemyData& InData) {}

	/** Décision du type pour ce pas : renvoie la vitesse voulue (cm/s, au sol). */
	virtual FVector Think(float Dt) { return FVector::ZeroVector; }

	/** Sans héros à viser (enemy_base.gd > _no_target) : la préparation s'annule, l'attaque finit, puis il rentre au centre. */
	virtual FVector NoTarget(float Dt);

	/** Complète la perception du cerveau (positions, alliés, contacts) pour les types qui en ont besoin. */
	virtual void FillSense(FBSEnemySense& Sense) {}

	/** Vitesse verticale voulue (cm/s) ; 0 pour qui marche. */
	virtual float VerticalSpeedCm() const { return 0.f; }

	/** Fin de chaque pas d'IA d'un ennemi vivant : ce qui vit à côté du cerveau (fissures ouvertes du Fissureur). */
	virtual void OnStep(float Dt) {}
	/** Il cède l'arène : ce qu'il a posé hors de son corps (fissures, soins en cours) s'éteint. Appelé au début de la sortie, puis au départ. */
	virtual void OnExitBegun() {}

	/** Héros à portée de Center (corps qui touche la sphère de RadiusCm) ; ni ennemis, ni boss. */
	TArray<AActor*> HeroesNear(const FVector& Center, float RadiusCm) const;

	/**
	 * Annonce dessinée dans le monde (cône, fissures, filaments, ligne de piqué) : DrawOmen est appelé à chaque image entre
	 * ShowOmen et HideOmen, dans les couches d'ABSVfxWorld. Sans effet sur les règles ; rien sans ABSVfxWorld.
	 */
	void ShowOmen();
	/** Hauteur du décor sous un point d'une annonce, autour de ses pieds (rampe, estrade, contrebas). */
	FBSFloorPatch::FProbe FloorProbe() const;
	void HideOmen();
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const {}

	/** Multiplicateur des dégâts reçus (bouclier du Tank). */
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const { return 1.f; }

	/** Vrai si la préparation en cours peut être interrompue par un gros coup (faux pour la mèche du Pétard). */
	virtual bool IsWindupInterruptible() const { return true; }

	/** Un coup reçu ne l'a pas tué ; appelé en dernier, après le sursaut et l'interruption. */
	virtual void OnStruck(AActor* Source, FName Tag, float KnockbackMS, const FVector& From, bool bArea) {}

	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) {}
	/** bByDamage : tué par des dégâts (coup, orbe, explosion), et non par sa propre explosion. */
	virtual void OnDeath(bool bByDamage) {}

	/** Deuxième attaque de ce type, posée par son constructeur ; elle ne sert qu'avec un bloc late_attack, à la bonne vague. */
	EBSLateKind LateKind = EBSLateKind::None;
	/** Le coup : par défaut, blesse les héros dans ses zones. Appelé à chaque pas pour le fil du Soigneur. */
	virtual void PerformLate(const FBSEnemyIntent& Intent);
	/** Image et son du coup, chez l'hôte comme chez l'invité. */
	virtual void ShowLateRelease();
	/** Couleur d'annonce de sa deuxième attaque (late_attack.color), sinon celle du type. */
	FLinearColor LateColor() const;
	/**
	 * Blesse les héros dont les pieds sont dans une des zones ; bPull : ramenés vers lui au lieu d'être repoussés.
	 * Burns : un même héros n'est repris qu'après rehit s (fil du Soigneur) ; heure (AIClock) de sa prochaine brûlure.
	 */
	int32 StrikeZones(const TArray<FBSAttackZone>& Zones, float Damage, float KnockbackMS, bool bPull, FName Tag,
		TMap<TWeakObjectPtr<AActor>, float>* Burns = nullptr);
	/** Dégâts de sa deuxième attaque, montée des vagues comprise. */
	float LateDamage() const;
	/** Départ de sa deuxième attaque, au sol (le Volant est en l'air). */
	virtual FVector LateOrigin() const { return GetFeet(); }
	virtual void DrawLate(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const;
	void SetLateNow(bool bNow);
	/** Alliés utiles à sa deuxième attaque ; OutActors suit les mêmes rangs. */
	void GatherLateAllies(TArray<FBSLateAlly>& OutAllies, TArray<ABSEnemyBase*>& OutActors) const;
	FBSLateAttack Late;
	bool bLateNow = false;
	/** Bout du fil du Soigneur. */
	TWeakObjectPtr<ABSEnemyBase> LateAlly;

	/** Coup reçu : sursaut, ou usure de la jauge de rupture. */
	void TakeReaction(float KnockbackMS, bool bFinal, bool bGuarded);
	/** Un Élite Galvanisant tout près : il encaisse sans broncher. */
	bool IsSteadied() const;
	/** Plaques montrées : comptées chez l'hôte, reçues chez un invité. */
	void ShowPlates(int32 Lost);
	/** Relève sa marche et fait vivre ses plaques, une fois par image. */
	void StepShown(float Dt);
	int32 ShownPlates = 0;
	/** Sursaut reçu de l'hôte (copie chez l'invité). */
	bool bShownFlinch = false;
	FBSHitReactionTuning Reaction;
	FBSFlinch Flinch;
	FBSPoise Poise;

	/** Change de phase si la table le permet ; renvoie faux sinon. */
	bool SetPhase(EBSEnemyPhase NewPhase);

	/** Durée de préparation tirée (F2) pour une base en secondes. */
	float PrepTime(float Base);

	/** Tourne vers Dir (au sol) avec TurnSpeed. */
	void Face(const FVector& Dir, float Dt);

	/** Vecteur au sol vers la cible (cm) ; zéro sans cible. */
	FVector TargetOffset() const;
	bool HasTarget() const;
	bool IsDecisionTick() const;

	/** Avant du corps (au sol). */
	FVector Forward() const;

	/** Touche le premier héros atteint dans une capsule balayée From → To (bond). Renvoie 1 si le coup a porté. */
	int32 SweepHeroes(const FVector& From, const FVector& To, float RadiusCm, float Damage, float KnockbackMS);

	/** Touche les héros dont le corps entre dans un cône au sol, de −0,4 à 2,2 m autour de ses pieds (coup du Tank). */
	int32 WedgeHeroes(float ReachCm, float HalfAngleDeg, float Damage, float KnockbackMS);

	/**
	 * Explosion : héros (sauf ceux que SparesFromBlast épargne ; et ennemis si bHurtEnemies) dans le rayon. Credit = source des coups portés aux ennemis
	 * (un héros : morts créditées à ce héros ; nul : l'ennemi lui-même, morts non créditées). Le décor met à couvert ; la
	 * montée des dégâts des vagues (DamageScale) ne vaut que pour les héros.
	 */
	void Blast(const FVector& Center, float RadiusCm, float Damage, bool bHurtEnemies, float KnockbackMS, AActor* Credit = nullptr);

	/** Son explosion touche un autre ennemi : résistance et armure de la victime, sans la montée des vagues. */
	void BlastEnemy(ABSEnemyBase& Enemy, float Damage, float KnockbackMS, const FVector& Center, AActor* Credit);

	/** Surbrillance du télégraphe (0 = éteint, 1 = coup imminent), couleur feedback.json > telegraph > colors. */
	void SetTelegraph(float Amount);

	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation", meta = (DisplayName = "On Telegraph"))
	void BP_OnTelegraph(float Amount, FLinearColor Color);

	/**
	 * Une préparation commence (son de télégraphe, animation calée sur Duration, cône du Tank, mèche du Pétard).
	 * Appelé une fois par attaque ; BP_OnTelegraph suit la montée (seulement quand elle change de plus de 1 %).
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation", meta = (DisplayName = "On Windup Start"))
	void BP_OnWindupStart(float Duration, FLinearColor Color);

	/** Horloge de l'IA (s depuis l'apparition, pas fixes). */
	float AIClock() const { return static_cast<float>(TicksAlive) / BSEnemyRules::TicksPerSecond; }


	/** bByDamage : mort par des dégâts (chaînes de Pétards) ; bCreditHero : mort créditée au héros (XP, récompenses). */
	void Die(bool bByDamage, bool bCreditHero);

	/** Coup reçu (flash, écrasement, son d'impact : enemy_base.gd > _flash, play_hit_squash). bReduced : bouclier. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation", meta = (DisplayName = "On Damaged"))
	void BP_OnDamaged(float Applied, FVector From, bool bReduced, bool bKilled);

	/** Préparation coupée par un gros coup (enemy_base.gd > interrupted). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation", meta = (DisplayName = "On Interrupted"))
	void BP_OnInterrupted();

	/** Coup ennemi → héros (applique au héros s'il implémente IBSHeroDamageable). */
	float HitHero(AActor* Hero, float Damage, float KnockbackMS, const FVector& From, bool bArea, bool bSoft = false, FName Tag = NAME_None);

	/** Annonce un moment de cet ennemi à la présentation (BSEnemyCues). */
	void SendCue(FBSEnemyCue Cue);

	FBSEnemyData Data;
	FBSEnemyAIData AI;
	FLinearColor TelegraphColor = FLinearColor::Red;

	EBSEnemyPhase Phase = EBSEnemyPhase::Spawn;
	float PhaseTime = 0.f;
	int32 TicksAlive = 0;
	float Health = 0.f;
	float MaxHealth = 0.f;
	float MoveSpeedCm = 0.f;
	float StunLeft = 0.f;
	/** Instant (AIClock) où un objet peut de nouveau l'arrêter. */
	float ItemStunReadyAt = 0.f;
	float TelegraphAmount = 0.f;
	/** Position au pas précédent (capsule balayée des bonds). */
	FVector PrevLocation = FVector::ZeroVector;

	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<AActor> Killer;
	/** Dernier héros qui l'a repoussé, et quand (AIClock) : crédit des explosions de Pétard. */
	TWeakObjectPtr<AActor> LastPusher;
	float LastPushAt = -1.e9f;
	/** Préparation en cours (s), posée par BP_OnWindupStart. */
	float WindupDuration = 0.f;
	FRandomStream Rng;
	/** Origine de l'arène (SetArena), et centre où les ennemis rentrent sans héros (enemies.json > ai > arena_center). */
	FVector ArenaOrigin = FVector::ZeroVector;
	FVector ArenaCentre() const;
	/** A touché le sol ou le décor depuis le pas précédent. */
	bool bTouchedDecor = false;

private:
	/** Contact avec le décor pendant le déplacement. */
	struct FContact
	{
		FVector At = FVector::ZeroVector;
		FVector Normal = FVector::ZeroVector;
		/** Vitesse du recul dans la surface à cet instant (m/s). */
		float Speed = 0.f;
	};
	TArray<FContact> Contacts;
	FBSSkirt Skirt;
	bool bSlamArmed = false;
	bool bArenaSet = false;
	bool bOmenShown = false;
	FName OmenKey() const;
	float BelowArenaTime = 0.f;
	float HealedTotal = 0.f;

	FBSSurvivorExit Exit;
	float ExitT = 0.f;
	float LastShiver = 0.f;
	float StrideMax = 0.f;
	bool bStandGuard = false;
	bool bLeftArena = false;
	/** Taille et cap du corps au moment où il s'en va. */
	FVector GoneScale = FVector(1.0, 1.0, 1.0);
	FRotator GoneFacing = FRotator::ZeroRotator;
	void StepExit(float Dt);
	void DropOmens();
	void Leave(const FBSSurvivorExit& Route);

	void CheckWallSlam();
	bool StepLate(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& Out);
	/** Couche dessinée en plus de l'annonce du type : zones de la deuxième attaque, plaques. */
	void ShowLayer(const TCHAR* Layer, bool& bShown, bool bShow, void (ABSEnemyBase::*Draw)(const FVector&, float, FBSVfxMesh&, FBSVfxMesh&) const);
	void DrawPlates(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const;
	/** Plaques du type, ramenées dans le repère de l'os qui les porte ; cherchées à la première plaque perdue. */
	void FitPlates();
	FBSArmorPlates Armor;
	FName ArmorBone;
	bool bArmorSought = false;
	bool bLateShown = false;
	bool bPlatesShown = false;
	/** Secondes depuis la dernière plaque tombée. */
	float PlateAge = 10.f;
	mutable FBSFloorPatch LateFloor;
	BSEnemyRules::EGait Gait = BSEnemyRules::EGait::Still;
	float LastYaw = 0.f;
	float YawRate = 0.f;
	FVector SkirtObstacles(const FVector& Desired);
	/** Sommet de l'obstacle derrière le contact, au-dessus des pieds (cm) ; négatif : rien, ou plus haut que LimitCm. */
	float ObstacleTop(const FContact& Contact, float LimitCm) const;
	void CheckOutOfArena(float Dt);

	void AcquireTarget();
	FVector Separate(const FVector& Desired);
	FBSTargetSelector TargetPicker;
	FBSSeparation Crowd;
	bool bCrowdKnown = false;
	void ApplyDesiredVelocity(const FVector& Desired, float Dt);

	void ApplySwell();

	float StepAccumulator = 0.f;
	FVector BaseMeshScale = FVector(1.0, 1.0, 1.0);
	/** Vitesse voulue au dernier pas (cm/s) et recul en cours (cm/s), réappliqués à chaque image. */
	FVector DesiredVelocity = FVector::ZeroVector;
	FVector KnockbackVelocity = FVector::ZeroVector;
	FVector LastBlow = FVector::ZeroVector;
	double LastBlowAt = -1.0e9;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OverlayInstance;
};
