#pragma once

#include "BSCourMesh.h"

/** Pièces d'architecture partagées par la Cour et l'observatoire (portage enrichi de `arena_cour.gd`). Mètres, repère de Godot. */
namespace BSCourPieces
{
	using BSCourMesh::FCourBuilder;
	using BSCourMesh::FCourFrame;

	/** Pile gothique : base moulurée, noyau, huit colonnettes engagées, chapiteau évasé, tailloir. Foot : pied, dans F. bFar : allégée. */
	void Column(FCourBuilder& M, const FCourFrame& F, const FVector& Foot, double Height, double Width, EBSCourMat Mat = EBSCourMat::Pale,
		bool bBroken = false, bool bFar = false);
	/** Balustrade de A à B (points locaux ; B peut être plus haut : escalier). */
	void Balustrade(FCourBuilder& M, const FCourFrame& F, const FVector& A, const FVector& B, double Height, EBSCourMat Mat = EBSCourMat::Pale);
	/** Bannière à pointe suspendue à une tringle de fer. */
	void Banner(FCourBuilder& M, const FCourFrame& F, const FVector& Top, double Width, double Drop);
	/** Feston en chaînette et ses deux pans qui retombent. */
	void Swag(FCourBuilder& M, const FCourFrame& F, const FVector& Center, double Span, double Sag);
	/** Candélabre de fer à cinq bougies ; bLit : avec sa lumière. */
	void Candelabra(FCourBuilder& M, FCourBuilder& Fire, const FCourFrame& F, const FVector& Foot, bool bLit, TArray<FBSCourLight>& Lights);
	/** Brasero sur pied : vasque de fer, braises, flamme, escarbilles et lumière. */
	void Brazier(FCourBuilder& M, FCourBuilder& Fire, const FCourFrame& F, const FVector& Foot, TArray<FBSCourLight>& Lights);
	/** Statue d'astronome encapuchonné (3 m) qui tient un disque de bronze. */
	void Astronomer(FCourBuilder& M, const FCourFrame& F, const FVector& Foot, EBSCourMat Mat = EBSCourMat::Sombre);
	/** Voûte d'arêtes sur un rectangle, ogives et clef : X0..X1, Z0..Z1, de Spring à Spring + Rise. */
	void Vault(FCourBuilder& M, const FCourFrame& F, double X0, double X1, double Z0, double Z1, double Spring, double Rise, bool bFirstRib = true);
	/** Anneau d'astrolabe appareillé (rayon, largeur, épaisseur, de A0 à A0 + Sweep), graduations et rotules de bronze. */
	void OrbitRing(FCourBuilder& M, const FCourFrame& F, double Radius, double Width, double Thick, double A0, double Sweep, int32 Joints,
		EBSCourMat Stone, EBSCourMat Metal);
	/** Lune brisée en croissant (rayon extérieur R), facettes d'éclat ; dans le plan XY du repère. */
	void Crescent(FCourBuilder& M, const FCourFrame& F, double R, double Thick, EBSCourMat Mat);
	/** Dalle gravée d'une porte de vagues, tournée vers le centre. */
	void GateSlab(FCourBuilder& M, const FVector2D& P, double Ground, const FVector& Size);
	/** Île flottante : roche, château et fenêtres allumées. */
	/** Créneaux d'une tour lointaine : Count merlons de côté Size au rayon Radius, posés à la hauteur Y. */
	void Crown(FCourBuilder& M, const FCourFrame& F, double Radius, double Y, double Size, int32 Count);
	void Island(FCourBuilder& M, const FVector& At, double R, int32 Index, bool bLitWindows);
	/** Pose d'un bloc mobile : vertices dans le repère local, axes de F. */
	void PlaceBlock(FBSCourBlock& Block, const FCourFrame& F, double SpinRad);
	/** Ciel : coupole de rayon R vue de l'intérieur ; nappes de brume du vide. */
	void SkyAndMist(FCourBuilder& Flat);
}
