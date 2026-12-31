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
	BESTSLAYER_API TArray<FBSFallWall> Merge(const FVector& From, const TArray<FBSFallWall>& Hits, int32 RaysCount = Rays);
}

/** Morceau d'une dépouille plus ancienne, sur laquelle les suivantes se posent : un os et son épaisseur (cm, monde). */
struct BESTSLAYER_API FBSFallBump
{
	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	double RadiusCm = 10.0;
};

/** Élan du coup fatal, donné au corps au départ de sa chute (cm/s, rad/s). */
struct BESTSLAYER_API FBSFallThrow
{
	/** Vitesse de tout le corps. */
	FVector Push = FVector::ZeroVector;
	/** Vitesse en plus à la tête, nulle aux pieds : il bascule. */
	FVector Topple = FVector::ZeroVector;
	/** Tour autour de son centre : vrille, ou roulade d'un corps rond. */
	FVector Spin = FVector::ZeroVector;
	/** Tour autour de sa propre longueur (`capsize_rps`) : un corps bas et long verse sur le flanc. */
	double Capsize = 0.0;

	/**
	 * Élan d'un petit ennemi (enemy_ragdoll.gd > impulse), lu dans `Block` (`light`, `heavy`, `types.<Id>`). Away : sens du
	 * coup ; Carried : sa vitesse vivant (cm/s) ; Roll (-1 à 1) : propre à chacun, deux morts voisines ne partent pas pareil.
	 */
	static FBSFallThrow Make(const FBSFlatJson& Json, const FString& Block, const FString& Id, const FVector& Away, bool bHeavy, const FVector& Carried, float Roll);
};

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
	/** ModelCm : cm du monde pour un mètre du modèle ; Shared : réglages communs, pour ce que Block ne dit pas. Faux sans pantin. */
	bool Setup(const FBSFlatJson& Json, const FString& Block, double ModelCm, const FString& Shared = FString());

	/** Points suivis, dans l'ordre donné à Start : des os (sans préfixe), ou « <os>+<suite> » pour un bout ou un flanc sans os. */
	const TArray<FString>& GetJoints() const { return Joints; }
	int32 NumParts() const { return Parts.Num(); }
	/** Os que ce morceau pose. */
	const FString& PartBone(int32 Part) const { return Joints[Parts[Part].A]; }

	/** Part de la pose affichée (Now) et de celle d'avant (Was, DtS plus tôt) ; Forward : devant le boss, à plat. */
	void Start(const TArray<FVector>& Now, const TArray<FVector>& Was, double DtS, const FVector& Forward, double InFloorZ, const TArray<FBSFallWall>& InWalls);
	/** Le coup fatal l'emporte ; à appeler juste après Start. */
	void Throw(const FBSFallThrow& Go);
	/** Dépouilles plus anciennes sur lesquelles il se pose : elles ne bougent pas pour lui. */
	void SetBumps(const TArray<FBSFallBump>& InBumps) { Bumps = InBumps; }
	/** Ajoute ses propres morceaux à Out, pour les dépouilles suivantes. */
	void AddBumps(TArray<FBSFallBump>& Out) const;
	/** Le sol sous lui a changé : une marche, une rampe. At : un point de ce sol ; Normal : son dessus. */
	void SetFloor(const FVector& At, const FVector& Normal = FVector(0, 0, 1));
	/** Hauteur du sol sous un point. */
	double FloorAt(const FVector& At) const { return FloorZ + Slope.X * (At.X - FloorFrom.X) + Slope.Y * (At.Y - FloorFrom.Y); }
	/** Ce qui le portait n'est plus là : il retombe. */
	void Wake();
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
	/** Vrai à l'image où il heurte un mur (`wall_knock_mps`), une fois par chute ; et où. */
	bool HitWall() const { return bKnocking; }
	const FVector& GetKnock() const { return Knock; }

private:
	struct FPart { int32 A = 0, B = 0, Parent = -1; double RadiusCm = 30.0, Mass = 1.0, SwingDeg = 180.0; bool bHinge = false; };
	/** Distance tenue entre deux points : exacte, ou seulement au moins ou au plus. */
	struct FTie { int32 A = 0, B = 0; double Min = 0.0, Max = 0.0; };
	struct FKnee { int32 Hip = 0, Knee = 0, Foot = 0; };
	/** Morceau rigide du corps : bas, gauche, droite, haut, puis ce qu'il porte. */
	struct FBlock { TArray<int32> Points; };

	TArray<FString> Joints;
	TArray<FPart> Parts;
	TArray<double> Weight, Thick, Girth;
	/** Points de flanc (`marks`), sans os à eux : l'épaisseur d'un corps rond. */
	TArray<int32> Marks;
	/** Bouts qui glissent (`slick`) : des pattes mortes s'écartent, elles ne portent plus. */
	TArray<int32> Slick;
	TArray<FVector> P, V, From;
	TArray<FTie> Ties;
	TArray<FKnee> Knees;
	TArray<FBlock> Blocks;
	/** Morceaux des bras, tenus hors du torse. */
	TArray<FPart> Sides;
	TArray<FString> KneeNames, ArmNames, FlatNames;
	TArray<FBSPoseQuat> Turns;
	TArray<FBSFallWall> Walls;
	TArray<FBSFallBump> Bumps;
	TArray<float> Powers;
	double FloorZ = 0.0, Age = 0.0, Still = 0.0, RootStill = 0.0, WatchS = 6.0, SinceCrash = 10.0;
	double DropCm = 0.0, ToppleCm = 0.0, PushCm = 0.0, SlumpHipsCm = 0.0, SlumpCm = 0.0;
	double Friction = 0.9, Bounce = 0.05, Damp = 0.2, LimbDamp = 4.0, LandCm = 300.0, RiseDamp = 7.0, StrikeMass = 12.0, Grip = 0.0, KnockCm = 0.0, Thud = 0.0;
	int32 Slumps = 0, Crashes = 0;
	/** Bout qui ne doit pas rester dressé (`slump_on`) : au repos trop haut, le corps verse sur le côté. -1 : le bassin. */
	int32 Nose = -1;
	double ForwardSign = 1.0;
	bool bRest = false, bKnocked = false, bKnocking = false, bMoved = false;
	FVector Face = FVector(1, 0, 0), Crash = FVector::ZeroVector, Knock = FVector::ZeroVector;
	/** Pente du sol (montée par cm vers X et Y) et le point où FloorZ est lu. */
	FVector Slope = FVector::ZeroVector, FloorFrom = FVector::ZeroVector;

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
