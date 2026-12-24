#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetInput.h"
#include "Net/BSNetPrediction.h"

struct FBSNetConfig;

/** Héros local d'un invité, tel que le prédicteur le fait avancer. Mètres, repère du protocole. */
class IBSNetPredictedHero
{
public:
	virtual ~IBSNetPredictedHero() = default;
	/** Trame du joueur pour ce tick. */
	virtual FBSNetInputFrame ReadInput(uint32 Tick) = 0;
	/** Joue un tick avec cette trame et décrit le pas (le tick est posé par le prédicteur). */
	virtual void StepOnce(const FBSNetInputFrame& Frame, FBSNetPredictedStep& Out) = 0;

	virtual FVector Position() const = 0;
	virtual void SetPosition(const FVector& Pos) = 0;
	virtual void SetVelocity(const FVector& Vel) = 0;
	/** Gravité, freinage au sol et en l'air du moment (m/s²). */
	virtual void ReadMotion(double& Gravity, double& DecelFloor, double& DecelAir) const = 0;
	virtual bool IsDead() const = 0;
	/** Étourdi par un coup vu de l'hôte seul ; le premier appel coupe l'attaque et le combo. */
	virtual void SetStagger(int32 Ticks) = 0;
	/** Chaque accusé, avant SetStagger : il porte le numéro du dernier étourdissement. bSpent : déjà fini ici, le coup s'entend seulement. */
	virtual void HearStagger(const FBSNetAck& Ack, bool bSpent) {}
	/** Élan vers le haut reçu de l'hôte pendant un piqué : le piqué prédit s'arrête. */
	virtual void StopDive() = 0;

	/** Nombre de coups du combo et coup en cours (−1 : aucun). */
	virtual int32 ComboCount() const = 0;
	virtual int32 Combo() const = 0;
	virtual void SetCombo(int32 Step) = 0;
	virtual bool IsAttacking() const = 0;
	/** Décale une recharge ou la récupération en cours, en ticks (jamais sous 0). */
	virtual void ShiftDash(int32 Ticks) = 0;
	virtual void ShiftSkill(int32 Ticks) = 0;
	virtual void ShiftLock(int32 Ticks) = 0;
	/** Décale les crans de chaleur de la Frappe au rebond. */
	virtual void ShiftHeat(int32 Steps) {}
	virtual int32 HeatMax() const { return 0; }
	virtual int32 HeatSpills() const { return 0; }
	/** La percée a-t-elle touché chez l'hôte ? */
	virtual void SetStrikeConnected(bool bConnected) = 0;
	/** Préparation de l'ultime restante (−1 : aucune), départ et arrêt décidés par l'hôte. */
	virtual int32 UltWindup() const = 0;
	virtual void BeginUlt(int32 TicksLeft) = 0;
	virtual void CancelUlt() = 0;
};

/**
 * Fait avancer le héros local d'un invité sans attendre l'hôte (portage de hero_prediction.gd) : zéro, un ou deux pas par
 * tick selon l'horloge, accusés appliqués, écart gommé à l'image. Le corps logique est toujours juste ; seule l'image
 * (Offset) rejoint sa place en douceur.
 */
class BESTSLAYER_API FBSNetHeroPredictor
{
public:
	FBSNetHeroPredictor(IBSNetPredictedHero& InHero, const FBSNetConfig& Config);

	/** Accusé reçu, appliqué au prochain tick. */
	void QueueAck(const FBSNetAck& Ack) { Acks.Add(Ack); }
	/** Un tick de 1/60 s. Renvoie les trames jouées, à envoyer à l'hôte telles quelles. */
	TArray<FBSNetInputFrame> Tick();
	/** Écart à ajouter au modèle et à la caméra (m). */
	const FVector& Offset() const { return Shown; }
	/** Tick de la dernière trame jouée. */
	uint32 LastTick() const { return SimTick; }
	/** Reprise après une coupure : le premier accusé repose le héros sans glisser. */
	void Restart();
	FBSNetPrediction& Core() { return Prediction; }

	/**
	 * Contact prédit d'une percée entre deux points contre un ennemi : sa réplique est montrée en retard et l'invité vit
	 * en avance, sa position est donc prolongée par sa vitesse au sol.
	 */
	static bool Contact(const FVector& From, const FVector& To, double Radius, const FVector& EnemyFeet, const FVector& EnemyVel, const FBSNetConfig& Config);

private:
	void ApplyAcks();
	void ResyncDiscrete(const FBSNetAck& Ack);
	/** Pose le décalage de combo en attente, jamais au milieu d'un coup. */
	void SettleCombo();
	int32 ComboAsHost() const;

	IBSNetPredictedHero& Hero;
	FBSNetPrediction Prediction;
	TArray<FBSNetAck> Acks;
	double SmoothKeep;
	double Budget = 0.5;
	uint32 SimTick = 0;
	int32 ComboShift = 0;
	FVector Shown = FVector::ZeroVector;
};
