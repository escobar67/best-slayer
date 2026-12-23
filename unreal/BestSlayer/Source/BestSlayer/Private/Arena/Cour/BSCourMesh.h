#pragma once

#include "Arena/Cour/BSCourDecor.h"

#include <functional>
#include <utility>
#include <vector>

/**
 * Atelier de maillage de la Cour : pierres chanfreinées, arcs appareillés, moulures, tours, draperies. Portage enrichi de
 * `src/levels/arena/arena_mesh.gd`. Toutes les entrées sont en mètres, repère de Godot ; les sections sortent en cm d'Unreal.
 */
namespace BSCourMesh
{
	constexpr double CourPi = 3.14159265358979323846;
	constexpr double CourTau = 2.0 * CourPi;

	inline double CourRad(double Deg) { return Deg * CourPi / 180.0; }
	inline double CourMix(double A, double B, double T) { return A + (B - A) * T; }

	FVector CourCross(const FVector& A, const FVector& B);
	/** Hasard fixe (0 à 1) d'une pièce : même décor à chaque construction. */
	double CourHash(double Key);

	/** Repère local dans le monde de Godot (axes unitaires, m). */
	struct FCourFrame
	{
		FVector X = FVector(1, 0, 0);
		FVector Y = FVector(0, 1, 0);
		FVector Z = FVector(0, 0, 1);
		FVector O = FVector(0, 0, 0);

		FVector At(double Lx, double Ly, double Lz) const { return O + X * Lx + Y * Ly + Z * Lz; }
		FCourFrame Moved(double Lx, double Ly, double Lz) const;
		/** Lacet (rotation.y de Godot), puis tangage (rotation.x) et roulis (rotation.z), en radians. */
		FCourFrame Turned(double Yaw) const;
		FCourFrame Pitched(double Pitch) const;
		FCourFrame Rolled(double Roll) const;
		/** rotation_degrees de Godot (ordre YXZ). */
		static FCourFrame Euler(const FVector& Origin, const FVector& Degrees);
	};

	/** Point d'un arc de rayon R (plein cintre si Shift = 0, brisé sinon), T de 0 (droite) à 1 (gauche). */
	FVector2D CourArchPoint(double T, double R, double Shift);

	class FCourBuilder
	{
	public:
		using EMat = EBSCourMat;

		explicit FCourBuilder(FBSCourBlock& InBlock) : Block(&InBlock) {}

		/** Bloc qui reçoit les faces, et occlusion cuite dans les sommets (1 = à l'air libre, 0 = au fond d'une galerie). */
		FBSCourBlock* Block;
		double Open = 1.0;

		void Tri(EMat Mat, FVector A, FVector B, FVector C, const FVector& Outward, double Shade = 0.5,
			const FVector* Na = nullptr, const FVector* Nb = nullptr, const FVector* Nc = nullptr);
		void Quad(EMat Mat, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, double Shade = 0.5);
		/** Quad à normales par sommet. */
		void QuadN(EMat Mat, const FVector (&P)[4], const FVector (&N)[4], double Shade = 0.5);

		/** Boîte simple (petites pièces) : centre local, taille entière. */
		void Box(EMat Mat, const FCourFrame& F, const FVector& C, const FVector& Size, double Shade = 0.5);
		/** Pierre taillée : 12 arêtes chanfreinées à normales arrondies, elles accrochent la lumière rasante. */
		void Stone(EMat Mat, const FCourFrame& F, const FVector& C, const FVector& Size, double Bevel = 0.03, double Shade = 0.5);
		/** Prisme droit (contour XZ convexe du monde, m) à nez arrondi, avec dessus. */
		void Prism(EMat Mat, const TArray<FVector2D>& Outline, double Y0, double Y1, double Bevel = 0.0, double Shade = 0.5);
		/** Révolution d'un profil (rayon, hauteur) autour de Y ; bSmooth lisse aussi le long du profil ; Jitter bossèle le rayon. */
		void Lathe(EMat Mat, const FCourFrame& F, const std::vector<std::pair<double, double>>& Profile, int32 Sides,
			bool bSmooth = true, double Shade = 0.5, double Jitter = 0.0, double PhaseTurns = 0.0);
		/** Boudin rond le long d'un chemin. */
		void Sweep(EMat Mat, const std::vector<FVector>& Path, double Radius, int32 Sides = 6, bool bClosed = false, double Shade = 0.5);
		/**
		 * Arc appareillé dans le plan XY du repère (naissance à l'origine) : Count claveaux séparés par un joint creux ;
		 * Pointed > 0 : arc brisé. Broken : claveaux tombés au sommet (ruine).
		 */
		void Arch(EMat Mat, const FCourFrame& F, double Rin, double Rout, double Depth, int32 Count, double Pointed = 0.0, int32 Broken = 0);
		/** Mur plein au-dessus d'un arc, de la naissance à Top, large de 2 × HalfW. */
		void ArchWall(EMat Mat, const FCourFrame& F, double Rout, double Pointed, double HalfW, double Top, double Depth, double Shade = 0.5);
		/** Boudin qui suit un arc (archivolte) au rayon R, à la profondeur Z. */
		void ArchRoll(EMat Mat, const FCourFrame& F, double R, double Shift, double Z, double Radius, int32 Segments = 18);
		/**
		 * Draperie : grille Cols × Rows, Shape(u, v) en local, normales lissées. UV1 = (−1 à 1 en travers, 0 à 1 vers le bas) ;
		 * Soft(u, v) : souplesse au vent (0 à l'attache, 1 au bout libre), bleu du sommet ; Motif : croissant tissé, alpha.
		 */
		void Cloth(EMat Mat, const FCourFrame& F, const std::function<FVector(double, double)>& Shape, int32 Cols, int32 Rows, double Shade = 0.5,
			const std::function<double(double, double)>& Soft = nullptr, double Motif = 0.0);
		/** Flèche à Sides pans, crochets de pierre sur les arêtes (Crockets par arête) et fleuron. */
		void Spire(EMat Mat, const FCourFrame& F, double Radius, double Height, int32 Sides = 4, int32 Crockets = 0, double Shade = 0.5);
		void Ball(EMat Mat, const FCourFrame& F, const FVector& C, double Radius, int32 Sides = 14, double Shade = 0.5);
		/** Quad que la matière tourne vers la caméra : centre dans tous les sommets, coins dans UV1, phase et taille dans la couleur. */
		void Sprite(EMat Mat, const FVector& Center, double Phase, double SizeScale);

		void Light(EBSCourLight Kind, const FVector& P, TArray<FBSCourLight>& Out) const;

	private:
		void Vertex(FBSCourSection& S, const FVector& P, const FVector& N, double Shade);
	};
}
