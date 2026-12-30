#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Presentation/BSDissolveSkin.h"
#include "Presentation/BSRemains.h"
#include "UObject/StrongObjectPtr.h"

class ABSBossBase;
class ULightComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UMeshComponent;
class UPoseableMeshComponent;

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
	void TickParts(ABSBossBase& Boss, float Dt);
	void TickSmoke(ABSBossBase& Boss, float Dt);
	void TickLights(ABSBossBase& Boss);
	void TickRope(ABSBossBase& Boss, float Dt);
	void HitGround(ABSBossBase& Boss);
	bool TickVanish(ABSBossBase& Boss);
	/** Os par nom, tel quel ou avec « : » après « mixamorig » ; None s'il manque. */
	static FName BoneNamed(const ABSBossBase& Boss, const FString& Name);
	FVector BoneAt(const ABSBossBase& Boss, const FString& Name) const;
	/** Instant où la dépouille a fini de disparaître (s depuis la mort) ; le boss final reste. */
	float GoneS() const;
};
