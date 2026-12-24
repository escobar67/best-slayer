#pragma once

#include "CoreMinimal.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpBotBrain.h"

class IBSPvpNumbers;

/** Matière d'une pièce du mobilier (`layout.materials`). */
enum class EBSPvpMat : uint8 { Plaque, Fer, Pierre, Filet, Braise, Count };

/** Une pièce sans collision. Repère de Godot : mètres, y vers le haut ; YawDeg autour de y, sens de Godot. */
struct BESTSLAYER_API FBSPvpPart
{
	enum class EShape : uint8
	{
		/** Boîte Size autour de Center. */
		Box,
		/** Prisme vertical posé en Center : rayon bas Size.X, rayon haut Size.Z, hauteur Size.Y, Sides côtés. */
		Prism,
		/** Profil convexe (z, y) extrudé de Size.X le long de x, autour de Center. */
		Extrude,
	};
	EShape Shape = EShape::Box;
	EBSPvpMat Mat = EBSPvpMat::Pierre;
	FVector Center = FVector(0.0, 0.0, 0.0);
	FVector Size = FVector(1.0, 1.0, 1.0);
	float YawDeg = 0.f;
	int32 Sides = 4;
	/** Herse de cette Brèche : la pièce descend avec elle ; −1 : fixe. */
	int32 Gate = -1;
	TArray<FVector2D> Profile;
};

/** Une collision. Radius > 0 : cylindre de hauteur Size.Y ; sinon boîte. Barrier ≥ 0 : passage d'une Brèche. */
struct BESTSLAYER_API FBSPvpCollider
{
	FVector Center = FVector(0.0, 0.0, 0.0);
	FVector Size = FVector(1.0, 1.0, 1.0);
	float YawDeg = 0.f;
	float Radius = 0.f;
	int32 Barrier = -1;
	/** Fait partie du Fanal de cette équipe (BSPvpTeams::Index) ; −1 : mur. */
	int32 Fanal = -1;
};

/** Passage d'une Brèche. */
struct BESTSLAYER_API FBSPvpGate
{
	/** Centre au sol, largeur le long de z (m). */
	FVector2D Center = FVector2D::ZeroVector;
	float Width = 4.f;
	/** Hauteur de la lampe et course de la herse (m). */
	float LampY = 2.8f;
	float Drop = 2.6f;
};

/** Bannière d'équipe pendue : haut de la hampe en Top, drap tourné vers Normal (au sol). */
struct BESTSLAYER_API FBSPvpBanner
{
	FVector Top = FVector(0.0, 0.0, 0.0);
	FVector2D Normal = FVector2D::ZeroVector;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	float Width = 1.f;
};

/** Couleurs et énergies que l'acteur applique (`breach_glow`, `emblem`, `decor_tame`). */
struct BESTSLAYER_API FBSPvpArenaLook
{
	FString BreachColor = TEXT("#9DB2C6");
	float GlowClosed = 0.45f;
	float GlowOpen = 1.1f;
	float GlowWarn = 1.6f;
	float LightClosed = 0.4f;
	float LightOpen = 1.4f;
	float CurtainAlpha = 0.12f;
	float BannerAspect = 1.8f;
	float ChargeSize = 0.78f;
	FString ClothAlly = TEXT("#3A5068");
	FString ClothEnemy = TEXT("#7E5E48");
	FString ChargeAlly = TEXT("#D6DEE6");
	FString ChargeEnemy = TEXT("#B0AAA2");
	FString MatTint[3] = {TEXT("#57585A"), TEXT("#6A6E75"), TEXT("#4E5157")};
	FString AlcoveColor = TEXT("#6F7F99");
	float AlcoveMult = 1.f;
	float ForgeMult = 1.f;
	/** Feux de forge éteints à moins de cette distance d'un Fanal (m). */
	float ForgeColdM = 0.f;
	/** Vapeur coupée à moins de cette distance d'un Fanal (m) : elle ressemblait à la fumée d'une tour blessée. */
	float SteamClearM = 0.f;
	FString DoorColor = TEXT("#6A5A4A");
	float DoorMult = 1.f;
	FString PitFireColor = TEXT("#E8782A");
	float PitFireEnergy = 1.f;
};

/**
 * Arène du Débordement (portage de `debordement_layout.gd`, `debordement_ramparts.gd`, `debordement_yard.gd` ; GDD
 * multijoueur-pvp.md D2 R1) : la cour de La Fonderie agrandie, un mur bas en x = 0 percé de deux Brèches, la fosse du
 * boss au centre avec ses deux entrées, deux Fanaux. Liste de pièces et de collisions, sans moteur.
 */
struct BESTSLAYER_API FBSDebordementLayout
{
	struct FPlinth
	{
		FVector2D At = FVector2D::ZeroVector;
		float Radius = 1.f;
		float Height = 0.6f;
	};
	struct FIsland
	{
		FString Kind;
		FVector2D At = FVector2D::ZeroVector;
		float YawDeg = 0.f;
		FVector Size = FVector(1.0, 1.0, 1.0);
	};

	/** Demi-côté de la cour (m), muret extérieur. */
	float Half = 40.f;
	float WallHeight = 6.f;
	float WallThickness = 4.f;
	TArray<FPlinth> Plinths;
	TArray<FIsland> Islands;
	TArray<FBSPvpPart> Parts;
	TArray<FBSPvpCollider> Colliders;
	/** Brèches : les passages du mur, puis les deux entrées de la fosse (rouge, bleue). */
	TArray<FBSPvpGate> Gates;
	TArray<FBSPvpBanner> Banners;
	/** Pied des quatre braseros de la fosse. */
	TArray<FVector2D> PitFires;
	FBSPvpPaths Paths;
	FBSPvpArenaLook Look;

	/** `arena_debordement.json` → arène complète. BayCount : travées par côté du décor de la Fonderie. */
	static FBSDebordementLayout Build(const IBSPvpNumbers& Arena, const FBSDebordementConfig& Deb, int32 BayCount);

	/** Module du décor de la Fonderie à retirer là : vapeur, flamme ou escarbilles trop près d'un Fanal. AtCm : place dans l'arène (cm). */
	bool Quiets(const FString& Module, const FVector& AtCm) const;
	/** AtCm est à moins de RadiusM d'un Fanal, au sol. */
	bool IsNearFanal(const FVector& AtCm, float RadiusM) const;

	/** Distance libre au plus proche obstacle (m, négative dedans) ; bOpen : Brèches ouvertes, pour un héros. */
	float Clearance(const FVector2D& P, bool bOpen) const;
	/** Vrai si un corps de rayon Radius va de From à To sans rien toucher (grille de 25 cm). */
	bool IsReachable(const FVector2D& From, const FVector2D& To, float Radius, bool bOpen) const;
};

/** Contour de la forme d'équipe dans un carré de côté 1, y vers le haut : écusson (allié) ou losange (adverse). */
namespace BSPvpEmblem
{
	BESTSLAYER_API TArray<FVector2D> ShapePoints(bool bAlly);
}

/** Herses des Brèches : descendent à l'ouverture, remontent à la fermeture, tremblent à l'annonce. Pur. */
class BESTSLAYER_API FBSPvpGateAnimator
{
public:
	void Set(bool bInOpen, bool bInWarn) { bOpen = bInOpen; bWarn = bInWarn && !bInOpen; }
	void Tick(float Dt);
	/** Descente (0 fermée, 1 au sol) et tremblement (m). */
	float Drop() const;
	float Shake() const { return bWarn ? 0.03f * FMath::Sin(Pulse * 7.f) : 0.f; }
	/** Émission des filets et énergie de la lampe. */
	float Glow(const FBSPvpArenaLook& Look) const;
	float Light(const FBSPvpArenaLook& Look) const;
	/** Opacité du rideau de brume ; 0 : ouverte. */
	float Curtain(const FBSPvpArenaLook& Look) const;

private:
	bool bOpen = false;
	bool bWarn = false;
	float K = 0.f;
	float Pulse = 0.f;
};
