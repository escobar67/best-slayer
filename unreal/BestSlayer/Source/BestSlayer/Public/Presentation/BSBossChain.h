#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Presentation/BSChainSim.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

class ABSBossBase;
class UStaticMeshComponent;
class USkeletalMeshComponent;

/**
 * Chaîne du Contremaître dans le moteur, tenue par UBSBossStage : FBSChainSim calcule, les os `chaine_1` à `crochet` de
 * son propre modèle suivent, et des copies d'un de ses maillons (bos_contremaitre_maillon) comblent la distance quand il
 * lance son crochet ou fait tourner sa chaîne. Sans ce maillon importé, la chaîne pend et se balance, mais le lancer
 * garde la chaîne dessinée par ABSAaaWorld. Présentation seule : elle lit la place du crochet, elle ne la change pas.
 */
class BESTSLAYER_API FBSBossChain
{
public:
	/** Faux si ce boss n'a pas de chaîne, ou si ses réglages la coupent. */
	bool Begin(ABSBossBase& Boss, const FBSFlatJson& BossJson);
	void Tick(ABSBossBase& Boss, float Dt);
	/** Rend la chaîne à la dépouille (BSBossRemains) : les copies disparaissent. */
	void End();

	/** Le lancer est montré avec la chaîne du modèle : rien d'autre à dessiner. */
	bool ShowsThrow() const { return Link.IsValid(); }
	/** Ligne de la chaîne lancée telle qu'elle est affichée (monde), et arête chaude du crochet, de la pointe à l'anneau. */
	void Shown(TArray<FVector>& OutPath, TArray<FVector>& OutEdge) const;

private:
	FBSChainSim Sim;
	TWeakObjectPtr<USkeletalMeshComponent> Mesh;
	TStrongObjectPtr<UStaticMesh> Link;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Copies;
	TArray<FName> Bones;
	/** Pose de repos des os de la chaîne, dans le repère du maillage. */
	TArray<FTransform> Rest;
	/** Premier maillon dans le repère de l'os de la main. */
	FName Grip;
	FVector GripAt = FVector::ZeroVector;
	/** Os recopié, parmi Bones. */
	int32 LinkBone = 0;
	struct FLeg { FName From, To; double RadiusCm = 60.0; };
	TArray<FLeg> Legs;
	TArray<FVector> HotEdge;
	/** Lancer de l'image d'avant, dans le repère du maillage : c'est lui que le corps montre maintenant. */
	TArray<FBSChainLink> LaidLinks;
	TArray<FVector> LaidPath;
	float SparkCm = 250.f, SparkIn = 0.f;
	/** Tour du crochet vers le sol (lancé) ou vers sa course (moulinet) : part, et place à l'image d'avant. */
	double BiteShare = 0.0;
	FVector HookWas = FVector::ZeroVector;

	/** Tour d'un os depuis sa pose de repos, tel qu'affiché. */
	FQuat TurnOf(int32 Bone) const;
	void ShowCopies(ABSBossBase& Boss);
	void Scrape(ABSBossBase& Boss, float FloorZ, float Dt);
};
