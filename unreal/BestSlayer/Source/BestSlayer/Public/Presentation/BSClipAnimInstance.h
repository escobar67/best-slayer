#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/BSBodyDriver.h"
#include "Presentation/BSClipRules.h"
#include "BSClipAnimInstance.generated.h"

class UAnimSequence;

/** Un clip en lecture : séquence, temps (s), vitesse, boucle. */
struct FBSClipPlayback
{
	UAnimSequence* Sequence = nullptr;
	float Time = 0.f;
	/** Temps écoulé après la fin d'un clip sans boucle (s) : un geste écrit finit son retour. */
	float Over = 0.f;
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

/** Geste d'un boss prêt à poser : os, rotations (rad) et montée du corps (cm) dans le repère du maillage. */
struct FBSBodyGesture
{
	TArray<FName> Bones;
	TArray<FVector> Turns;
	/** Par os : déplacement (repère et unités du maillage) et part de taille ajoutée. */
	TArray<FVector> Moves;
	TArray<float> Grows;
	FVector Lift = FVector::ZeroVector;
};

/** Chaîne posée par la physique (BSBossRemains) : os du poing au crochet, et leurs articulations plus le bout, dans le repère du maillage. */
struct FBSBoneRope
{
	TArray<FName> Bones;
	TArray<FVector> Points;
	/** Pointe du crochet dans le repère de son os, où elle doit regarder (repère du maillage), et part de ce tour ; 0 : libre. */
	FVector Prong = FVector::ZeroVector;
	FVector ProngTo = FVector::ZeroVector;
	double ProngShare = 0.0;
};

/** Corps qui tombe de son poids (BSBossRemains) : place entière de certains os dans le repère du maillage, les autres suivent. */
struct FBSBoneLay
{
	TArray<FName> Bones;
	TArray<FTransform> Places;
};

/** Côté évaluation (fils de travail) : copie de l'état du jeu à chaque image, pile de clips et leurs poids. */
struct FBSClipAnimProxy : public FAnimInstanceProxy
{
	FBSClipAnimProxy() = default;
	explicit FBSClipAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	/** Du plus ancien au clip en cours, avec son fondu au même rang. */
	TArray<FBSClipPlayback> Clips;
	TArray<BSClipRules::FFadeLayer> Fades;
	/** Penché du buste au coup reçu (hero_flinch.gd) : axe dans le repère du maillage, angle (rad), part par os. */
	FVector FlinchAxis = FVector::ZeroVector;
	float FlinchAngle = 0.f;
	TArray<TPair<FName, float>> FlinchBones;
	FBSBodyGesture Gesture;
	TArray<FBSBoneSpin> Spins;
	FBSBoneRope Rope;
	FBSBoneLay Lay;
	/** Os de bras → os d'en face, parents d'abord. */
	TArray<TPair<FName, FName>> ArmPairs;
	/** Corps vivant : jambes, pieds, regard, choc, souffle (BSBodyPose). Éteint ou non relié : fondu enchaîné d'origine. */
	FBSBodyRunner Living;

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;
	/** Pose avant les pieds : clips (et allure), penché du coup, pièces tournantes, geste de riposte. */
	void EvaluateClips(FPoseContext& Output);
	void EvaluateRope(FPoseContext& Output) const;
};

/**
 * Lecteur de clips de la scène jouable, sans Blueprint d'animation : un clip à la fois, fondu enchaîné avec la
 * pose affichée (hero_animator.gd > BLEND) : un fondu interrompu continue sous le suivant, sans saut de pose. Le présentateur (UBSModelPresenter) choisit le clip d'après l'état public
 * de l'acteur ; ici on ne fait que le jouer. Pas de racine animée : le gameplay déplace l'acteur.
 */
UCLASS(Transient, NotBlueprintable)
class BESTSLAYER_API UBSClipAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/**
	 * Lance Sequence (depuis StartTime s) avec un fondu de BlendS secondes depuis la pose affichée.
	 * Relancer le même clip sans bRestart ne fait que changer sa vitesse.
	 */
	void PlayClip(UAnimSequence* Sequence, bool bLoop, float BlendS, float Rate = 1.f, float StartTime = 0.f, bool bRestart = false);

	/** Joue le clip en cours bras gauche et droit échangés (l'incantation de Sévère). */
	void SetMirrorArms(bool bOn);
	const TArray<TPair<FName, FName>>& GetArmPairs() const { return ArmPairs; }

	/** Vitesse du clip en cours (cycle de course réglé sur la vitesse au sol). */
	void SetRate(float Rate);

	/** Place le clip en cours à Time s (préparation du boss calée sur son avancement : pose maximale à la fin). */
	void SetCurrentTime(float Time);

	UAnimSequence* GetCurrentClip() const { return Clips.Num() > 0 ? Clips.Last().Sequence : nullptr; }
	/** Vrai si le clip en cours (non bouclé) est arrivé au bout. */
	bool IsCurrentFinished() const;
	float GetCurrentTime() const { return Clips.Num() > 0 ? Clips.Last().Time : 0.f; }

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
	/** Os tournés par le geste d'une riposte de boss, sous les pieds tenus et le choc ; geste vide : aucun. */
	void SetGesture(const FBSBodyGesture& InGesture);
	const FBSBodyGesture& GetGesture() const { return Gesture; }

	/** Corps vivant de ce personnage ; à régler une fois par le présentateur. */
	FBSBodyDriver& Body() { return Living; }
	const FBSBodyDriver& Body() const { return Living; }

	/** Chaîne couchée par la physique, à la place du clip ; vide : aucune. */
	void SetRope(const FBSBoneRope& InRope) { Rope = InRope; }
	const FBSBoneRope& GetRope() const { return Rope; }
	/** Corps posé par sa chute, à la place du clip et des pieds tenus ; vide : aucun. La chaîne se pose par-dessus. */
	void SetLay(const FBSBoneLay& InLay) { Lay = InLay; }
	const FBSBoneLay& GetLay() const { return Lay; }

	/** État lu par le proxy (fil du jeu). */
	const TArray<FBSClipPlayback>& GetClips() const { return Clips; }
	const TArray<BSClipRules::FFadeLayer>& GetFades() const { return Fades; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	/** Garde les séquences en vie, au même rang que Clips (le proxy n'en tient que des pointeurs). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> ClipRefs;

	TArray<FBSClipPlayback> Clips;
	TArray<BSClipRules::FFadeLayer> Fades;
	TArray<TPair<FName, float>> FlinchBones;
	FVector FlinchAxis = FVector::ZeroVector;
	float FlinchAngle = 0.f;
	TArray<FBSBoneSpin> Spins;
	FBSBodyGesture Gesture;
	FBSBoneRope Rope;
	FBSBoneLay Lay;
	TArray<TPair<FName, FName>> ArmPairs;
	FBSBodyDriver Living;

	/** Lâche les Count clips les plus anciens. */
	void DropOldest(int32 Count);
	void Advance(FBSClipPlayback& Clip, float Dt) const;
};
