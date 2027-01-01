#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Control/BSHeroPoseMath.h"

/** Mur près d'une dépouille : la face visible, sur ReachCm de part et d'autre du point touché (cm, monde). */
struct BESTSLAYER_API FBSFallWall
{
	FVector At = FVector::ZeroVector;
	FVector Out = FVector(1, 0, 0);
	double ReachCm = 350.0;
};

namespace BSFallWalls
{
	/** Rayons lancés tout autour du boss, et leur portée : aucun mur à sa taille ne passe entre deux. */
	constexpr int32 Rays = 48;
	constexpr double RangeCm = 1200.0;
	/** Murs d'après les points touchés (At, Out), dans l'ordre des rayons : les points d'une même face n'en font qu'un. */
	BESTSLAYER_API TArray<FBSFallWall> Merge(const FVector& From, const TArray<FBSFallWall>& Hits);
}

/**
 * Vraie chute d'un boss mort (boss_ragdoll.gd ; Juan David, 2026-12-12 : « il flotte, c'est une statue ») : à `at_s`
 * son clip s'arrête et son poids prend le relais. Pantin de points tenus par les longueurs de ses os, les limites de ses
 * articulations et l'épaisseur de son corps ; il bascule, touche le sol, s'affaisse et ne bouge plus.
 *
 * Réglages : `bosses.json > <boss> > model > ragdoll`, plus ses blocs rigides (`blocks` : bas, gauche, droite, haut, puis le
 * reste), ses pieds et bouts en plus (`more`) et ses genoux et bras. Calcul pur et sans hasard, en cm dans le monde : la même mort
 * donne la même chute chez tous les joueurs.
 */
class BESTSLAYER_API FBSBodyFall
{
public:
	/** ModelCm : cm du monde pour un mètre du modèle. Faux si ce boss n'a pas de pantin. */
	bool Setup(const FBSFlatJson& Json, const FString& Block, double ModelCm);

	/** Points suivis, dans l'ordre donné à Start : des os (sans préfixe), ou « <os>+ » pour un bout sans os. */
	const TArray<FString>& GetJoints() const { return Joints; }
	int32 NumParts() const { return Parts.Num(); }
	/** Os que ce morceau pose. */
	const FString& PartBone(int32 Part) const { return Joints[Parts[Part].A]; }

	/** Part de la pose affichée (Now) et de celle d'avant (Was, DtS plus tôt) ; Forward : devant le boss, à plat. */
	void Start(const TArray<FVector>& Now, const TArray<FVector>& Was, double DtS, const FVector& Forward, double InFloorZ, const TArray<FBSFallWall>& InWalls);
	/** Avance de Dt ; force (0..1) du fracas de cette image, 0 : aucun. */
	float Step(float Dt);

	bool IsStarted() const { return P.Num() > 0; }
	bool IsAtRest() const { return bRest; }
	const TArray<FVector>& GetPoints() const { return P; }
	FVector PartAt(int32 Part) const { return P[Parts[Part].A]; }
	/** Tour de ce morceau depuis le départ de la chute. */
	FBSPoseQuat PartTurn(int32 Part) const { return Turns[Part]; }
	/** À terre ou contre un mur, le tronc ne bouge plus : aucun autre fracas ne viendra. */
	bool IsSpent() const { return bRest || (Crashes > 0 && RootStill > 0.12 && Slumps == 0); }
	/** Dernier fracas : où, au sol. */
	const FVector& GetCrash() const { return Crash; }

private:
	struct FPart { int32 A = 0, B = 0, Parent = -1; double RadiusCm = 30.0, Mass = 1.0, SwingDeg = 180.0; bool bHinge = false; };
	/** Distance tenue entre deux points : exacte, ou seulement au moins ou au plus. */
	struct FTie { int32 A = 0, B = 0; double Min = 0.0, Max = 0.0; };
	struct FKnee { int32 Hip = 0, Knee = 0, Foot = 0; };
	/** Morceau rigide du corps : bas, gauche, droite, haut, puis ce qu'il porte. */
	struct FBlock { TArray<int32> Points; };

	TArray<FString> Joints;
	TArray<FPart> Parts;
	TArray<double> Weight, Thick;
	TArray<FVector> P, V, From;
	TArray<FTie> Ties;
	TArray<FKnee> Knees;
	TArray<FBlock> Blocks;
	TArray<FString> KneeNames, ArmNames, FlatNames;
	TArray<FBSPoseQuat> Turns;
	TArray<FBSFallWall> Walls;
	TArray<float> Powers;
	double FloorZ = 0.0, Age = 0.0, Still = 0.0, RootStill = 0.0, WatchS = 6.0, SinceCrash = 10.0;
	/** Plus forte que la vraie pour un colosse : à sa taille, 9,8 m/s² le font flotter. */
	double GravityCm = 980.0;
	double DropCm = 0.0, ToppleCm = 0.0, PushCm = 0.0, SlumpHipsCm = 0.0, SlumpCm = 0.0;
	double Friction = 0.9, Bounce = 0.05, Damp = 0.2, LimbDamp = 4.0, LandCm = 300.0;
	int32 Slumps = 0, Crashes = 0;
	double ForwardSign = 1.0;
	bool bRest = false;
	FVector Face = FVector(1, 0, 0), Crash = FVector::ZeroVector;

	int32 Find(const FString& Name) const;
	int32 Point(const FString& Name);
	/** Bloc qui porte ce morceau, ou -1 : un membre porté par un autre. */
	int32 BlockOf(const FPart& Part) const;
	FBSPoseQuat BlockTurn(int32 Block) const;
	FVector Along(int32 A, int32 B) const { return (P[B] - P[A]).GetSafeNormal(); }
	void Limit(int32 A, int32 B, double Min) { FTie T; T.A = A; T.B = B; T.Min = Min; T.Max = 1.0e9; Ties.Add(T); }
	FVector PelvisFront() const;
	/** Vitesse donnée au corps en proportion de la hauteur : rien aux pieds, tout à la tête. */
	void Tip(const FVector& Speed);
	float Substep(double Dt);
	/** Tourne les os vers leur place ; vrai quand tous y sont. */
	bool Turn(double Dt);
};
