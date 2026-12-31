#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSBrokenGround.h"
#include "Vfx/BSVfxTypes.h"

/**
 * Zone de danger au sol telle qu'elle est montrée (cm). Ses dalles sont taillées à la limite du coup : aucun point qui
 * blesse n'est oublié, et la pierre dépasse de 40 cm au plus (BSBrokenGround::OverOf).
 */
struct BESTSLAYER_API FBSAaaZoneMark
{
	/** 0 disque, 1 couloir, 2 couronne, 3 corps balayé (couloir aux bouts ronds, compris dans HalfAlong) : EBSBossZoneShape ; 4 quartier de disque (HalfDeg), sans décalque de suie. */
	int32 Shape = 0;
	FVector Center = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	/** Demi-largeur en travers de Dir et demi-longueur selon Dir ; rayon pour un disque. */
	float HalfAcross = 100.f, HalfAlong = 100.f;
	/** Rayon intérieur d'une couronne. */
	float InnerCm = 0.f;
	/** Demi-ouverture d'un quartier (degrés), autour de Dir. */
	float HalfDeg = 180.f;
	FLinearColor Color = FLinearColor(1.f, 0.1f, 0.05f);
	/** 0 = annoncé, 1 = le coup tombe (ou zone active). */
	float Progress = 0.f;
	/** 0 = vivante ; au-delà, elle se consume (1 = disparue). */
	float Release = 0.f;
	/** Éclat au moment du coup ; 0 = elle s'éteint sans éclat (flaque qui sèche). */
	float Flash = 1.6f;
	int32 Seed = 0;
	/** Côté de ses dalles (cm), figé à sa première image par BSAaaZone::KeepSlabs ; 0 : celui de sa surface. */
	float SideCm = 0.f;
	/** Danger installé (flaque, broyeur) : il ne bat jamais comme l'annonce d'un coup. */
	bool bPersistent = false;
	/** Elle bout et déborde (fosse d'un piège) : FBSGroundLook::bBoil. */
	bool bBoil = false;
	/** Part de force, 0 à 1 : hauteur et chaleur des dalles. */
	float Share = 1.f;
	/** Piège au repos, ou qui sort du sol : le bord seul, bas. On le voit, il ne blesse pas : ce n'est pas un danger. */
	bool bDormant = false;
	/** Pierres du bord d'une autre couleur (couleur du jeu) ; opacité 0 : celle de la zone. */
	FLinearColor RimColor = FLinearColor(0.f, 0.f, 0.f, 0.f);
	/** Chaleur des pierres : une teinte pâle à pleine chaleur vire au blanc (FBSGroundLook::Glow). */
	float Glow = 1.f;

	/** Vrai si un point à plat est dans la zone qui frappe. */
	bool Covers(const FVector& Point) const;
	/** Distance à plat (cm) d'un point à la forme qui frappe ; 0 dedans. */
	float Gap(const FVector& Point) const;
};

/** Zones au sol (`telegraph_decal.gd`), sans moteur : dalles brisées, battement final, broyeurs du Grand Recycleur. */
namespace BSAaaZone
{
	/** Marge du décalque autour de la zone : le bord ondulé ne se coupe pas net. */
	constexpr float PadCm = 30.f;
	/** Âge auquel une zone interrompue commence à s'éteindre : plus vite qu'une zone qui a frappé. */
	constexpr float CancelledFromS = 0.12f;
	constexpr float ReleaseS = 0.4f;
	constexpr float PulseFrom = 0.72f;
	constexpr float PulseHz = 6.f;

	/** Distance à plat (cm) d'un point à un cône posé en Feet, tourné vers Fwd ; 0 dedans. */
	BESTSLAYER_API float ConeGap(const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, const FVector& Point);
	/** Présence d'un danger à cette distance : 1 jusqu'à 1 m, 0 au-delà de 2,2 m. */
	BESTSLAYER_API float Presence(float GapCm);
	/** Matière du sol : 0 braise (rouge, orange), 1 bulles d'acide (vert), 2 nappes d'énergie (bleu, violet). */
	BESTSLAYER_API int32 PatternOf(const FLinearColor& Color);
	/** Battement « maintenant » : 0 avant PulseFrom, puis il bat de plus en plus fort jusqu'au coup. bCalm (photosensible) : montée lisse. */
	BESTSLAYER_API float Pulse(float Progress, float TimeS, bool bCalm = false);
	/** Une zone retirée a-t-elle frappé ? LastStep : avance de sa jauge à sa dernière image. Sinon elle a été interrompue. */
	BESTSLAYER_API bool Struck(float Progress, float LastStep);
	/** Forme au sol de la zone, à la taille exacte du coup. */
	BESTSLAYER_API FBSGroundShape GroundShape(const FBSAaaZoneMark& Mark);
	/** Même zone à l'image suivante : elle peut grandir, la taille de ses dalles ne saute pas. Before : l'image d'avant, ou nullptr. */
	BESTSLAYER_API void KeepSlabs(FBSAaaZoneMark& Mark, const FBSAaaZoneMark* Before);
	/** Dalles brisées de la zone (BSBrokenGround) : c'est elles qui la montrent, le décalque n'y ajoute que de la suie. Mark.Color est la couleur du jeu : le mode daltonien (BSVfxDanger) s'applique ici. */
	BESTSLAYER_API void Break(const FBSAaaZoneMark& Mark, float TimeS, const BSBrokenGround::FFloor& Floor, const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, bool bCalm = false);
	/** Les quatre bandes des broyeurs, exactement là où InGrinder blesse, sans recouvrement. */
	BESTSLAYER_API void GrinderBands(const FVector& SafeCenter, float InnerEdgeCm, float MarginCm, const FLinearColor& Color, TArray<FBSAaaZoneMark>& Out);
	/** Rouleau denté à demi enterré (couche Solid) : axe selon X, centré, longueur LengthCm. */
	BESTSLAYER_API void GrinderDrum(float LengthCm, float RadiusCm, FBSVfxMesh& Solid);
}
