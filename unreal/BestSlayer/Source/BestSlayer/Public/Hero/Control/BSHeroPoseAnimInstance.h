#pragma once

#include "BonePose.h"
#include "CoreMinimal.h"
#include "Hero/Control/BSHeroCape.h"
#include "Hero/Control/BSHeroCloth.h"
#include "Hero/Control/BSHeroEntranceRules.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Templates/SharedPointer.h"
#include "BSHeroPoseAnimInstance.generated.h"

/** Données du héros, fixées au lancement et partagées en lecture seule avec le fil d'animation. */
struct FBSHeroPoseSetup
{
	FBSHeroEntranceConfig Entrance;
	FBSHeroCapeConfig Cape;
	/** Étoffe complète (Data/etoffes.json) ; sans ses os dans le modèle, Cape prend le relais. */
	FBSHeroClothConfig Cloth;
	/** Clips des mises en scène ; gardés en vie par UBSHeroPoseAnimInstance::EntranceClips. */
	TMap<FString, const UAnimSequence*> Clips;
	/** Bras gauche tenu sous la cape (Fantassin). */
	bool bCapeArm = false;
	float GustPhase = 0.f;
};

/** Ce que la mise en scène demande au corps pour cette image. */
struct FBSHeroPoseStage
{
	/** Change à chaque séquence : le fondu part alors de la pose affichée. */
	int32 Serial = 0;
	EBSHeroPhase Phase = EBSHeroPhase::None;
	float TimeS = 0.f;
	/** Entrée dans la séquence (0 : pose d'avant, 1 : séquence seule). */
	float In = 1.f;
	/** Part de la séquence face aux clips du jeu ; redescend à 0 quand le héros reprend la main. */
	float Weight = 0.f;
	/** Décalage du corps (m) : X = vers l'arrière, Y = vers le haut. */
	FVector2D OffsetM = FVector2D::ZeroVector;
	/** Penché (degrés) : X = vers l'avant, Y = vers la droite. */
	FVector2D LeanDeg = FVector2D::ZeroVector;
};

/** Pose du héros sur le fil d'animation : clip en cours, puis séquence, bras sous la cape, cape et penché du corps. */
struct FBSHeroPoseProxy : public FBSClipAnimProxy
{
	FBSHeroPoseProxy() = default;
	explicit FBSHeroPoseProxy(UAnimInstance* Instance) : FBSClipAnimProxy(Instance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	/** Relit le squelette quand le niveau de détail ou le modèle change. */
	void Rebuild(const FCompactPose& Pose);
	/** Séquence de cette image, fondue avec Locals. */
	void MixSequence(FPoseContext& Output, TArray<FBSPoseBone>& Locals);
	/** Penché et décalage du corps entier, autour des pieds. */
	void MoveBody(TArray<FBSPoseBone>& Locals) const;

	TSharedPtr<const FBSHeroPoseSetup> HeroSetup;
	FBSHeroPoseStage HeroStage;
	FTransform MeshToWorld;
	/** Temps écoulé depuis la dernière pose calculée (une pose hors écran n'est pas évaluée). */
	float PendingS = 0.f;

	TSharedPtr<const FBSHeroPoseSetup> BuiltFor;
	int32 BuiltBones = 0;
	int32 BuiltLast = -1;
	double BuiltScale = 0.0;
	FBSPoseSkeleton HeroBones;
	FBSPoseFrame HeroFrame;
	FBSHeroSequencePose SequencePose;
	FBSHeroCape Cape;
	FBSHeroCloth Cloth;
	/** Le geste en cours fait claquer l'étoffe (coup final, dash offensif, ultime). */
	bool bWhip = false;
	bool bGrounded = true;
	FBSClothWind Wind;
	/** Heure du monde à la dernière mise à jour (s) ; négative : jamais. */
	double SeenAtS = -1.0;
	FBSHeroCapeArm CapeArm;
	int32 SeenSerial = 0;
	/** Dernière pose de séquence montrée, et pose dont part le fondu de la suivante (vide : les clips du jeu). */
	TArray<FBSPoseBone> Shown;
	TArray<FBSPoseBone> Origin;
};

/**
 * Lecteur de clips du héros, avec ses mises en scène par-dessus : arrivée, mort, réapparition, relève (`heroes/<id>.json
 * > entrance`, poses calculées en direct depuis les clips du modèle), penché du corps, bras et cape du Fantassin. Le
 * présentateur continue de choisir les clips du jeu ; UBSHeroEntranceComponent pose le reste. N'écrit rien du gameplay.
 */
UCLASS(Transient, NotBlueprintable)
class BESTSLAYER_API UBSHeroPoseAnimInstance : public UBSClipAnimInstance
{
	GENERATED_BODY()

public:
	/** Données du héros et ses clips, une fois. */
	void Configure(const TSharedPtr<const FBSHeroPoseSetup>& InSetup, const TArray<UAnimSequence*>& InClips);
	/** Reprend le clip en cours d'un autre lecteur (remplacement sans saut). */
	void TakeOver(const UBSClipAnimInstance& Other);
	void SetStage(const FBSHeroPoseStage& InStage) { Stage = InStage; }

	const TSharedPtr<const FBSHeroPoseSetup>& GetSetup() const { return Setup; }
	const FBSHeroPoseStage& GetStage() const { return Stage; }
	/** Vent de l'arène, relu dès qu'elle est posée. */
	const FBSClothWind& GetWind() const { return Wind; }
	void ReadWind();

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> EntranceClips;

	TSharedPtr<const FBSHeroPoseSetup> Setup;
	FBSHeroPoseStage Stage;
	FBSClothWind Wind;
	FBSWindWatch WindWatch;
};
