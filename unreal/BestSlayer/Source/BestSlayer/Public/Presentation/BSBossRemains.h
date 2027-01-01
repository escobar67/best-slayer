#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Presentation/BSBodyFall.h"
#include "Presentation/BSDissolveSkin.h"
#include "Presentation/BSRemains.h"
#include "UObject/StrongObjectPtr.h"

class ABSBossBase;
class ULightComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UMeshComponent;
class UPoseableMeshComponent;
struct FReferenceSkeleton;

/**
 * Mort d'un boss dans le moteur (boss_shatter.gd, `bosses.json > <boss> > model > shatter`), tenue par UBSBossStage :
 * ses vraies pièces sont arrachées et retombent, ses moignons fument, ses lumières meurent, puis tout se défait.
 *
 * Une pièce est un vrai morceau préparé à l'import (glb_shatter_pieces.py, Astrarique) ; à défaut, un second maillage du
 * boss dont seul l'os arraché garde sa taille. Le corps cache cet os, et la pièce porte les matériaux du boss. Trajectoires : FBSRemainPiece (testées au cloud). Rien ne touche au jeu.
 */
class BESTSLAYER_API FBSBossRemains
{
public:
	void Begin(ABSBossBase& Boss, const FBSFlatJson& BossJson, const FBSFlatJson& Boxes, float InFloorZ);
	/** Avance de Dt ; vrai quand la dépouille a disparu et que l'acteur peut quitter le jeu. */
	bool Tick(ABSBossBase& Boss, float Dt);
	/** Des pièces partent, ou vont partir, du modèle. */
	bool ThrowsPieces() const { return bPieces; }
	/**
	 * Retire les morceaux posés sur le héros ou entre lui et l'œil du plan de fin (cm) ; vrai si l'un d'eux est parti :
	 * l'image doit alors commencer par une coupe.
	 */
	bool ClearSight(const FVector& Hero, const FVector& Eye);
	/** Os par nom, tel quel ou avec « : » après « mixamorig » ; None s'il manque. */
	static FName BoneNamed(const ABSBossBase& Boss, const FString& Name);
	/** Pose de repos dans le repère du maillage. */
	static TArray<FTransform> RestPose(const FReferenceSkeleton& Bones);
	/** La corde de la mort tient la chaîne (`chain_ground > at_s`). */
	bool HoldsRope() const { return RopeBones.Num() > 0; }
	/** Le corps tombe de son poids (`model.ragdoll`) ; ses chocs au sol suivent sa chute, pas le clip. */
	bool FallsFreely() const { return bFalls; }
	int32 NumLandings() const { return LandedAt.Num(); }
	/** Où, au sol, et avec quelle part de sa force (1 : entière). */
	const FVector& LandingAt(int32 Index) const { return LandedAt[Index]; }
	float LandingShare(int32 Index) const { return LandedShare[Index]; }

private:
	struct FPart
	{
		TWeakObjectPtr<UMeshComponent> Mesh;
		FBSRemainPiece Move;
		/** Articulation → milieu de la boîte, dans le repère de repos (cm, échelle comprise). */
		FVector Offset = FVector::ZeroVector;
		FVector Scale = FVector::OneVector;
		float SizeCm = 100.f;
	};
	struct FGlow
	{
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
		TWeakObjectPtr<ULightComponent> Lamp;
		float Full = 1.f;
	};

	FBSVfxSheet Cfg;
	FString Id;
	float Age = 0.f;
	float FloorZ = 0.f;
	bool bPieces = false;
	bool bKeepBody = true;
	bool bBurst = false;
	bool bGround = false;
	bool bDark = false;
	TArray<FBSRemainBox> PieceBoxes;
	TArray<FName> PieceBones;
	/** Morceaux préparés, un par pièce, nuls s'ils manquent ; chargés un par image pendant l'agonie. */
	TArray<TStrongObjectPtr<UStaticMesh>> PieceMeshes;
	TArray<FPart> Parts;
	/** Corps sans clip (Astrarique) : il tombe d'un bloc. */
	FBSRemainPiece Body;
	double BodyFromZ = 0.0;
	/** Vraie chute du corps (FBSBodyFall), et l'os de chaque point ou, pour un bout sans os, sa place dans le repère de l'os. */
	FBSBodyFall Fall;
	bool bFalls = false;
	float FallAtS = 0.f, FallPaceS = 0.f;
	int32 MaxLandings = 1;
	TArray<FVector> LandedAt;
	TArray<float> LandedShare;
	TArray<FName> FallBones;
	TArray<FVector> FallTips;
	TArray<FVector> FallWas;
	/** Os posés par la chute et leur tour de départ, dans le monde. */
	TArray<FName> LaidBones;
	TArray<FTransform> LaidFrom;
	TArray<float> SmokeLeft;
	TArray<FGlow> Glows;
	bool bGlowsFound = false;
	FBSRemainRope Rope;
	TArray<FName> RopeBones;
	FBSRopeGrip Grip;
	/** Os qui porte le premier maillon (la main). */
	int32 GripBone = INDEX_NONE;
	bool bRopeTried = false;
	TWeakObjectPtr<UPointLightComponent> Residue;
	float ResidueAge = 0.f;
	FBSDissolveSkin Skin;
	FBSDissolveBreath Breath;
	FBSDissolveLook Look;
	FLinearColor Edge = FLinearColor(0.f, 0.f, 0.f);
	int32 Veils = 0;

	void Burst(ABSBossBase& Boss);
	bool AddPart(ABSBossBase& Boss, int32 Index, const FVector& Heart);
	/** Copie du boss entier réduite à cet os : le repli quand le morceau n'a pas été préparé. */
	UPoseableMeshComponent* CopyOnly(ABSBossBase& Boss, int32 Bone, const TArray<FTransform>& Rest) const;
	void LoadNextPiece();
	/** Prépare la chute : os suivis, bouts sans os. */
	void SetupFall(const ABSBossBase& Boss, const FBSFlatJson& BossJson);
	void TickFall(ABSBossBase& Boss, float Dt);
	void StartFall(ABSBossBase& Boss, const TArray<FVector>& Now);
	void TickParts(ABSBossBase& Boss, float Dt);
	void TickSmoke(ABSBossBase& Boss, float Dt);
	void TickLights(ABSBossBase& Boss);
	void TickRope(ABSBossBase& Boss, float Dt);
	void HitGround(ABSBossBase& Boss);
	bool TickVanish(ABSBossBase& Boss);
	FVector BoneAt(const ABSBossBase& Boss, const FString& Name) const;
	/** Instant où la dépouille a fini de disparaître (s depuis la mort) ; le boss final reste. */
	float GoneS() const;
};
