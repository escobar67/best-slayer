#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "BSClipAnimInstance.generated.h"

class UAnimSequence;

/** Un clip en lecture : séquence, temps (s), vitesse, boucle. */
struct FBSClipPlayback
{
	UAnimSequence* Sequence = nullptr;
	float Time = 0.f;
	float Rate = 1.f;
	bool bLoop = false;
	/** Bras gauche et droit échangés. */
	bool bMirrorArms = false;
};

/** Pièce qui tourne sur elle-même par-dessus le clip (scie d'épaule) : axe unitaire et centre dans le repère de l'os. */
struct FBSBoneSpin
{
	FName Bone;
	FVector Axis = FVector(0, 0, 1);
	FVector Center = FVector::ZeroVector;
	float Angle = 0.f;
};

/** Côté évaluation (fils de travail) : copie de l'état du jeu à chaque image, deux clips et le poids du second. */
struct FBSClipAnimProxy : public FAnimInstanceProxy
{
	FBSClipAnimProxy() = default;
	explicit FBSClipAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	FBSClipPlayback From;
	FBSClipPlayback To;
	float Alpha = 1.f;
	/** Penché du buste au coup reçu (hero_flinch.gd) : axe dans le repère du maillage, angle (rad), part par os. */
	FVector FlinchAxis = FVector::ZeroVector;
	float FlinchAngle = 0.f;
	TArray<TPair<FName, float>> FlinchBones;
	TArray<FBSBoneSpin> Spins;
	/** Os de bras → os d'en face, parents d'abord. */
	TArray<TPair<FName, FName>> ArmPairs;

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;
};

/**
 * Lecteur de clips de la scène jouable, sans Blueprint d'animation : un clip à la fois, fondu enchaîné avec le
 * précédent (hero_animator.gd > BLEND). Le présentateur (UBSModelPresenter) choisit le clip d'après l'état public
 * de l'acteur ; ici on ne fait que le jouer. Pas de racine animée : le gameplay déplace l'acteur.
 */
UCLASS(Transient, NotBlueprintable)
class BESTSLAYER_API UBSClipAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/**
	 * Lance Sequence (depuis StartTime s) avec un fondu de BlendS secondes depuis le clip en cours.
	 * Relancer le même clip sans bRestart ne fait que changer sa vitesse.
	 */
	void PlayClip(UAnimSequence* Sequence, bool bLoop, float BlendS, float Rate = 1.f, float StartTime = 0.f, bool bRestart = false);

	/** Joue le clip en cours bras gauche et droit échangés (l'incantation de Sévère). */
	void SetMirrorArms(bool bOn);
	const TArray<TPair<FName, FName>>& GetArmPairs() const { return ArmPairs; }

	/** Vitesse du clip en cours (cycle de course réglé sur la vitesse au sol). */
	void SetRate(float Rate) { To.Rate = Rate; }

	/** Place le clip en cours à Time s (préparation du boss calée sur son avancement : pose maximale à la fin). */
	void SetCurrentTime(float Time);

	UAnimSequence* GetCurrentClip() const { return To.Sequence; }
	/** Vrai si le clip en cours (non bouclé) est arrivé au bout. */
	bool IsCurrentFinished() const;
	float GetCurrentTime() const { return To.Time; }

	/** Os penchés par la réaction au coup et part de l'angle de chacun. */
	void SetFlinchBones(const TArray<TPair<FName, float>>& InBones) { FlinchBones = InBones; }
	/** Rotation ajoutée au buste par-dessus le clip : axe (repère du maillage, unitaire), angle (rad) ; 0 = aucune. */
	void SetFlinch(const FVector& InAxis, float InAngle) { FlinchAxis = InAxis; FlinchAngle = InAngle; }
	const TArray<TPair<FName, float>>& GetFlinchBones() const { return FlinchBones; }
	const FVector& GetFlinchAxis() const { return FlinchAxis; }
	float GetFlinchAngle() const { return FlinchAngle; }

	/** Os qui tournent sur eux-mêmes par-dessus le clip ; liste vide : aucun. */
	void SetSpins(const TArray<FBSBoneSpin>& InSpins) { Spins = InSpins; }
	const TArray<FBSBoneSpin>& GetSpins() const { return Spins; }

	/** État lu par le proxy (fil du jeu). */
	const FBSClipPlayback& GetFrom() const { return From; }
	const FBSClipPlayback& GetTo() const { return To; }
	float GetAlpha() const { return Alpha; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	/** Gardent les séquences en vie (le proxy n'en tient que des pointeurs). */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> FromRef;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ToRef;

	FBSClipPlayback From;
	FBSClipPlayback To;
	float Alpha = 1.f;
	float BlendTime = 0.f;
	float BlendElapsed = 0.f;
	TArray<TPair<FName, float>> FlinchBones;
	FVector FlinchAxis = FVector::ZeroVector;
	float FlinchAngle = 0.f;
	TArray<FBSBoneSpin> Spins;
	TArray<TPair<FName, FName>> ArmPairs;

	static void Advance(FBSClipPlayback& Clip, float Dt);
};
