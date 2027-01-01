#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Net/BSNetHeroPredictor.h"
#include "Net/BSNetHurtTale.h"
#include "Net/BSNetMotion.h"
#include "Net/BSNetPuppetGauge.h"
#include "Net/BSNetMessages.h"
#include "Net/BSNetSnapshot.h"
#include "BSNetHeroDriver.generated.h"

class ACharacter;
struct FHitResult;
class FBSHeroBody;
class FBSHeroCombat;
class FBSUltimateGauge;
class UActorComponent;
class UBSBrecheComponent;
class UBSDemain9KitComponent;
class UBSHeroCombatComponent;
class UBSMatchHeroRig;
class UBSSevereKitComponent;
class UCharacterMovementComponent;

/**
 * Contrôleur d'un héros tenu par le réseau. Il n'a ni joueur, ni caméra, ni commandes : il existe parce que les ennemis et
 * les boss ne cherchent leurs cibles que parmi les pions des contrôleurs de joueur.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetPuppetController : public APlayerController
{
	GENERATED_BODY()

public:
	ABSNetPuppetController();
	/** Pas de caméra : l'écran reste celui du joueur de ce poste. */
	virtual void SpawnPlayerCameraManager() override {}
	/**
	 * Sans joueur, un contrôleur du serveur se croit local : vibrations, menus et sons iraient au joueur de ce poste. Il ne
	 * l'est que le temps d'un pas de mouvement : UCharacterMovementComponent ne déplace qu'un pion « contrôlé localement ».
	 */
	virtual bool IsLocalController() const override { return bMoving; }
	/** Vrai pendant le pas de mouvement que joue le pilote. */
	bool bMoving = false;
};

/**
 * Fait jouer un héros tick par tick, d'après des trames d'entrée, avec son vrai kit et son vrai mouvement. Un seul pilote
 * pour trois usages : l'invité chez l'hôte, le joueur prédit chez l'invité et les marionnettes des autres joueurs.
 *
 * Tant qu'il tient un héros, le kit et le mouvement ne tournent plus à l'image mais seulement dans Play : même trame, même
 * pas de 1/60 s, donc même résultat sur deux postes. Le volant (UBSMatchHeroRig) garde son tick : caméra et jauges.
 *
 * Entre deux ticks, Present montre le héros entre ses deux dernières places (l'écran va plus vite que 60 Hz) et y ajoute
 * l'écart que la prédiction est en train de gommer. Settle le remet à sa place exacte avant de jouer. Positions en mètres
 * et repère du protocole (BSNetSpace), aux pieds.
 */
class BESTSLAYER_API FBSNetHeroDriver : public IBSNetPredictedHero, public IBSNetGhostBody
{
public:
	/** Facteurs de mouvement envoyés à un invité, dans l'ordre de FBSNetSlotState::MotionValues (noms de stats.json). */
	static const TCHAR* MotionStat(int32 Index);

	virtual ~FBSNetHeroDriver() override;

	/** Prend un héros (UBSMatchHeroRig posé, BeginPlay passé) ; faux s'il n'est pas jouable. */
	bool Take(ACharacter& Hero);
	/** Observe un héros que son joueur pilote sur ce poste : lecture seule, ses ticks ne changent pas. */
	bool Watch(ACharacter& Hero);
	/** Rend le héros à ses propres ticks. */
	void Release();
	bool IsReady() const;
	ACharacter* GetHero() const { return Hero.Get(); }
	UBSMatchHeroRig* GetRig() const { return Rig.Get(); }

	/** Joue un tick avec cette trame ; Out (facultatif) décrit le pas. */
	void Play(const FBSNetInputFrame& Frame, FBSNetPredictedStep* Out = nullptr);
	/** Trame que StepOnce jouera pour le joueur de ce poste : posée avant le tick du prédicteur. */
	FBSNetInputFrame Input;

	/** Remet le héros à sa place exacte ; à appeler avant de jouer ou de lire. */
	void Settle();
	/** Montre le héros à la part Alpha (0 à 1) du tick en cours, décalé de Offset (m). */
	void Present(double Alpha, const FVector& Offset);

	/** Lâche tout ce qu'il faisait (charge, garde, tirs en vol), le temps que son joueur revienne. */
	void Rest();
	/** Le rend intouchable au moins Seconds, sans rien changer d'autre (retour d'une coupure). */
	void Shelter(float Seconds);
	/** Remet le héros en jeu, pieds en FeetAt (cm), protégé ProtectionS secondes, avec cette part de PV. */
	void Respawn(const FVector& FeetAt, float ProtectionS, float HealthRatio);

	// --- Hôte ---
	/** Un nouveau coup étourdit : l'étourdissement raconté repart de son début, même s'il durait encore. */
	void RestartStagger() { bWasStaggered = false; }
	/** Place, vitesse et recharges au tick joué. Le tick et l'état du tampon sont posés par la session. */
	void ReadAck(FBSNetAck& Out) const;
	/** État montré à tous ; l'emplacement est posé par l'appelant. */
	FBSNetHeroState ReadState() const;
	/** PV, jauge et recharge gardés pour un invité qui relance son jeu (les objets sont ajoutés par l'appelant). */
	FBSNetHeroSave ReadSave() const;

	// --- Invité ---
	/** Remet le héros dans l'état gardé par l'hôte. */
	void Restore(const FBSNetHeroSave& Save);
	/**
	 * PV, jauge et mort décidés par l'hôte. bLocal : héros prédit, dont les recharges suivent les accusés ; sinon celles
	 * d'une marionnette sont ouvertes dès que l'hôte les dit prêtes.
	 */
	void FollowHost(const FBSNetHeroState& State, bool bLocal);
	/** Vitesses et recharges que les objets et les niveaux donnent au héros chez l'hôte. */
	void SetMotion(const float (&Values)[FBSNetSlotState::MotionStats]);

	// --- IBSNetPredictedHero ---
	virtual FBSNetInputFrame ReadInput(uint32 Tick) override;
	virtual void StepOnce(const FBSNetInputFrame& Frame, FBSNetPredictedStep& Out) override { Play(Frame, &Out); }
	virtual FVector Position() const override;
	virtual void SetPosition(const FVector& Pos) override;
	virtual void SetVelocity(const FVector& Vel) override;
	virtual void ReadMotion(double& Gravity, double& DecelFloor, double& DecelAir) const override;
	virtual bool IsDead() const override;
	virtual void SetStagger(int32 Ticks) override;
	virtual void HearStagger(const FBSNetAck& Ack, bool bSpent) override;
	virtual void StopDive() override {}
	// Les kits d'Unreal n'exposent ni le rang du combo, ni la récupération, ni la préparation de l'ultime à l'écriture : la
	// prédiction ne les compare pas. L'enchaînement reste d'accord parce que les gestes touchent aussi chez l'invité
	// (FBSNetForeseen).
	virtual int32 ComboCount() const override { return 0; }
	virtual int32 Combo() const override { return -1; }
	virtual void SetCombo(int32 Step) override {}
	virtual bool IsAttacking() const override;
	virtual void ShiftDash(int32 Ticks) override;
	virtual void ShiftSkill(int32 Ticks) override;
	virtual void ShiftLock(int32 Ticks) override {}
	virtual void ShiftHeat(int32 Steps) override;
	virtual int32 HeatMax() const override;
	virtual int32 HeatSpills() const override;
	virtual void SetStrikeConnected(bool bConnected) override {}
	virtual int32 UltWindup() const override { return -1; }
	virtual void BeginUlt(int32 TicksLeft) override {}
	virtual void CancelUlt() override {}

	// --- IBSNetGhostBody ---
	virtual void Place(const FVector& Pos, bool bOnFloor) override;
	virtual void Step(const FVector& Pre, const FVector& VelIn, const FVector& Post, float Dt, FVector& Pos, FVector& Vel, bool& bOnFloor) override;

private:
	/** Retrouve le volant, le mouvement et le kit du héros. */
	bool Resolve(ACharacter& Body);
	FBSHeroBody* RosterBody() const;
	class FBSHeroReflex* Reflex() const;
	double AskStepRoom(bool bPressed) const;
	/** Le kit prend la place de la trame (bHeld), ou la mesure de nouveau lui-même. */
	void GiveStepRoom(bool bHeld, double RoomM);
	FBSHeroCombat* Combat() const;
	FBSUltimateGauge* Gauge() const;
	int32 DashTicksLeft() const;
	int32 SkillTicksLeft() const;
	bool IsHurt() const;
	bool IsDashingNow() const;
	/** Coup venu de l'hôte. bSoft : PV seulement ; sinon la vraie réaction du héros, poussé à la vitesse Push (cm/s). */
	void TakeHostHit(float Damage, bool bSoft, const FVector& Push);
	void FollowHealth(float Wanted);
	FVector FeetCm() const;
	/** Déplace la capsule fantôme contre le décor, en glissant ; bOutFloor : une surface où l'on marche a été touchée. */
	void Slide(FVector& CenterCm, FVector DeltaCm, bool& bOutFloor) const;
	bool Sweep(const FVector& From, const FVector& To, FHitResult& Out) const;

	TWeakObjectPtr<ACharacter> Hero;
	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	TWeakObjectPtr<UCharacterMovementComponent> Move;
	TWeakObjectPtr<UActorComponent> Kit;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain9;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	TWeakObjectPtr<UBSHeroCombatComponent> Fantassin;

	/** Place exacte et place montrée (centre de capsule, cm). */
	FBSNetShownBody Spot;
	/** Le pilote tient le héros ; faux : il ne fait que l'observer. */
	bool bDrives = false;
	int32 StaggerLeft = 0;
	bool bWasStaggered = false;
	/** Réaction demandée par l'hôte, jouée avec la vitesse qui suit. */
	bool bStaggerPending = false;
	/** Un coup raconté par plusieurs accusés ne se joue qu'une fois. */
	FBSNetHurtEcho Echo;
	/** Le coup de l'accusé en cours protège le héros un instant (monstre) ; un coup entre héros, non. */
	bool bShielded = true;
	/** Le coup de l'accusé en cours se joue avec le corps. */
	bool bPlaysStagger = false;
	/** Ticks pendant lesquels la jauge de l'hôte n'est pas suivie : l'ultime prédit vient de la vider. */
	FBSNetPuppetGauge GaugeHold;
	float GravityMult = 1.f;
	/** PV max ajoutés au Fantassin pour égaler ceux de l'hôte. */
	float HealthAdded = 0.f;
	FVector GhostCm = FVector::ZeroVector;
};
