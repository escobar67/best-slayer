#pragma once

#include "CoreMinimal.h"
#include "PvP/BSFanalRules.h"
#include "Vfx/BSVfxTypes.h"

struct FBSPvpVein;

/** Repère d'une pièce : point et trois axes unitaires (X avant, Y droite, Z haut), en cm d'Unreal. */
struct BESTSLAYER_API FBSPvpFrame
{
	FVector At = FVector(0.0, 0.0, 0.0);
	FVector X = FVector(1.0, 0.0, 0.0);
	FVector Y = FVector(0.0, 1.0, 0.0);
	FVector Z = FVector(0.0, 0.0, 1.0);

	/** Debout en InAt, tourné de YawDeg (lacet d'Unreal). */
	static FBSPvpFrame Upright(const FVector& InAt, float YawDeg);
	FVector P(double Fx, double Fy, double Fz) const { return At + X * Fx + Y * Fy + Z * Fz; }
	/** Même orientation, posé en P(Fx, Fy, Fz). */
	FBSPvpFrame Moved(double Fx, double Fy, double Fz) const;
	/** Tourné autour de son axe Axis (0 = X, 1 = Y, 2 = Z) de Deg degrés. */
	FBSPvpFrame Turned(int32 Axis, float Deg) const;
};

/** Traits communs aux formes du PvP. Couleurs linéaires ; les lueurs prennent leur opacité dans A (0 à 1). */
namespace BSPvpShapes
{
	/** Boîte de demi-tailles Half, centrée en C du repère. */
	BESTSLAYER_API void Box(FBSVfxMesh& M, const FBSPvpFrame& F, const FVector& C, const FVector& Half, const FLinearColor& Col);
	/** Tronc de cône fermé de A à B. */
	BESTSLAYER_API void Tube(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ra, float Rb, int32 Sides, const FLinearColor& Col);
	/** Halo doux face à l'œil : plein au centre, nul au bord. */
	BESTSLAYER_API void Soft(FBSVfxMesh& Glow, const FVector& Eye, const FVector& At, float Radius, const FLinearColor& Col, float Alpha, float Stretch = 1.f);
	/** Ruban face à l'œil le long de Points, déchiré par le bruit du matériau ; Widths : demi-largeurs. */
	BESTSLAYER_API void Ribbon(FBSVfxMesh& Glow, const FVector& Eye, const TArray<FVector>& Points, const TArray<float>& Widths,
		const FLinearColor& From, const FLinearColor& To, float Seed);
	/** Bouffée de poussière ou de fumée face à l'œil. */
	BESTSLAYER_API void Puff(FBSVfxMesh& Dust, const FVector& Eye, const FVector& At, float Radius, const FLinearColor& Col, float Alpha, int32 Seed);
}

/** Bannière d'équipe : drap, broderie et couleurs (`layout.emblem`). */
struct BESTSLAYER_API FBSPvpBannerLook
{
	bool bAlly = true;
	float WidthCm = 100.f;
	float Aspect = 1.8f;
	float ChargeSize = 0.78f;
	FLinearColor Cloth = FLinearColor(0.05f, 0.08f, 0.13f);
	FLinearColor Charge = FLinearColor(0.6f, 0.7f, 0.8f);
};

/** Cadeau empoisonné (`poisoned_gift.gd`) à un instant. */
struct BESTSLAYER_API FBSPvpGiftLook
{
	FLinearColor Ribbon = FLinearColor(0.5f, 0.6f, 0.8f);
	/** Part de la mèche qui reste (1 à 0). */
	float Fuse = 1.f;
	float Scale = 1.3f;
	float Time = 0.f;
};

/** Malédiction de lourdeur (`heavy_curse_fx.gd`) : joug aux épaules, contrepoids et lingots traînés au bout des chaînes. */
struct BESTSLAYER_API FBSPvpYokeLook
{
	FLinearColor Glow = FLinearColor(0.9f, 0.5f, 0.2f);
	float Time = 0.f;
	/** Apparition et disparition (0 à 1). */
	float Fade = 1.f;
	/** Lingots traînés, au sol : gauche, droite. */
	FVector Ingots[2] = {FVector(-125.0, -40.0, 0.0), FVector(-125.0, 40.0, 0.0)};
};

/**
 * Formes du mode Débordement, sans moteur : l'acteur donne un instant et pousse les triangles obtenus. Solid se dessine
 * avec M_VfxSolid (éclairé, couleur par sommet), Glow avec M_VfxGlow (additif), Dust avec M_VfxDust.
 * Rien ici ne dessine de cercle ni d'éclair au sol : les lumières au pied sont de vraies lampes.
 */
namespace BSPvpFx
{
	/** Flamme de veille, Faille qui monte, vitraux et tablettes allumés, fumée. F : pied de la tour, axes du modèle (−X regarde le centre de l'arène). */
	BESTSLAYER_API void Fanal(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& Eye, const FBSPvpFrame& F, const FBSFanalPose& Pose,
		const FBSFanalLookConfig& Cfg, const TArray<FBSPvpVein>& Veins, float Time);

	/** Drap pendu sous F.At, face vers F.X ; il ondule, sa broderie dit l'équipe (écusson allié, losange adverse). */
	BESTSLAYER_API void Banner(FBSVfxMesh& Solid, const FBSPvpFrame& F, const FBSPvpBannerLook& Look, float Time);
	/** Rideau de brume d'une Brèche fermée, large de WidthCm le long de F.Y, haut de HeightCm. */
	BESTSLAYER_API void Curtain(FBSVfxMesh& Glow, const FBSPvpFrame& F, float WidthCm, float HeightCm, const FLinearColor& Col, float Alpha, float Time);
	/** Feu d'un brasero de la fosse. */
	BESTSLAYER_API void Brazier(FBSVfxMesh& Glow, const FVector& Eye, const FVector& At, const FLinearColor& Col, float Time, int32 Seed);
	BESTSLAYER_API void Gift(FBSVfxMesh& Solid, FBSVfxMesh& Glow, const FVector& Eye, const FBSPvpFrame& Feet, const FBSPvpGiftLook& Look);
	/** Bout de la mèche du cadeau : où poser sa lampe. */
	BESTSLAYER_API FVector GiftSpark(const FBSPvpFrame& Feet, const FBSPvpGiftLook& Look);
	/** Feet : pieds du héros maudit ; Look.Ingots en coordonnées du monde. */
	BESTSLAYER_API void Yoke(FBSVfxMesh& Solid, FBSVfxMesh& Glow, const FVector& Eye, const FBSPvpFrame& Feet, const FBSPvpYokeLook& Look);
	/** Brume de la malédiction autour de Center. Level : 0 absente, 1 pleine. */
	BESTSLAYER_API void Fog(FBSVfxMesh& Dust, const FVector& Eye, const FVector& Center, float Level, float Time);
	/** Faille d'un mini-boss envoyé : colonne qui s'ouvre pendant DelayS puis se referme en FadeS. */
	BESTSLAYER_API void Rift(FBSVfxMesh& Solid, FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& Eye, const FVector& Feet, const FLinearColor& Col, bool bAlly, float T, float DelayS, float FadeS);
	/** Braises qui retombent d'une tour effondrée, pied en Foot : elles se détachent du fût rompu et s'éteignent en tombant. */
	BESTSLAYER_API void Embers(FBSVfxMesh& Glow, const FVector& Eye, const FVector& Foot, float Time);
	/** Couleur d'équipe chaude brûlée vers la braise : clair, l'ambre adverse passait pour l'or d'un butin. L'acier ne change pas. */
	BESTSLAYER_API FLinearColor Burnt(const FLinearColor& C);
	/** Énergie de la lampe de cette colonne (unités de Godot). */
	BESTSLAYER_API float RiftLight(float T, float DelayS, float FadeS);
}
