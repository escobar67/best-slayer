#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSBossFraming.h"

/**
 * Bras de caméra contre les murs, sans saut : des moustaches de part et d'autre sentent le pilier avant que la caméra n'y
 * passe, le bras se raccourcit d'avance, puis se rallonge doucement. Un mur continu sur le côté ne raccourcit rien : il
 * n'arrive jamais d'un coup dans l'axe. L'objectif ne traverse jamais ce que touche le bras. Règle pure, en mètres et secondes.
 */
struct BESTSLAYER_API FBSArmEase
{
	struct FConfig
	{
		/** Moustaches de chaque côté, et angle entre deux (degrés) ; 0 : bras d'Unreal, tel quel. */
		int32 Whiskers = 0;
		float StepDeg = 12.f;
		/** Raccourcir : vivacité (1/s) et vitesse au plus. Rallonger : pareil, après HoldS secondes libres. */
		float ShortenK = 14.f;
		float ShortenMS = 22.f;
		float ExtendK = 5.f;
		float ExtendMS = 5.f;
		float HoldS = 0.2f;
	};

	/** Une moustache : place libre (m), et celle qu'aurait sa voisine vers l'axe si la surface touchée continuait tout droit. */
	struct FSide
	{
		float FreeM = 0.f;
		float NextM = 0.f;
	};
	/** Ce que sent le bras : place libre dans l'axe, puis moustaches par paires (gauche, droite), de la plus proche de l'axe à la plus écartée. */
	struct FFan
	{
		float FreeM = 0.f;
		TArray<FSide> Sides;
	};
	/** NextM d'une surface touchée à FreeM ; Out et In : cosinus entre sa normale et la moustache, puis sa voisine vers l'axe. */
	static float Carry(float FreeM, float Out, float In);
	/** Longueur (m) où le bras se pose devant ce décor, sans le temps ; FullM : bras voulu. */
	static float Settled(const FConfig& C, float FullM, const FFan& Fan);
	/** La même, sur le bras seul : le moteur le sonde avec le décalage de l'épaule. */
	static float Along(const FConfig& C, float ArmM, float ShoulderM, const FFan& Fan);

	/** Lens ramené vers Origin jusqu'au carré de demi-côté Half (mêmes unités, centré sur Center) ; Origin dehors : Lens est ramené au bord. */
	static FVector Within(const FVector& Origin, const FVector& Lens, const FVector& Center, double Half);

	/** Longueur du bras à cette image, jamais plus que Fan.FreeM. */
	float Step(const FConfig& C, float FullM, const FFan& Fan, float Dt);
	/** Téléportation, réapparition : rien à lisser. */
	void Reset() { Cut.Snap(0.f); HeldM = 0.f; LeftS = 0.f; }

private:
	/** Ce qui manque au bras voulu (m) : nul loin des murs, où la caméra ne prend donc aucun retard. */
	FBSCalmSpring Cut;
	/** Dernier besoin senti (m), gardé LeftS secondes de plus. */
	float HeldM = 0.f;
	float LeftS = 0.f;
};

/**
 * Pas de côté de l'objectif dos au mur (FBSBossFraming > CornerShoulder), rendu petit à petit devant un pilier : des sondes
 * partent de l'attache vers l'objectif décalé de 1/3, 2/3, 3/3 puis 4/3 du pas voulu.
 */
struct BESTSLAYER_API FBSArmAside
{
	static constexpr int32 Feelers = 4;
	/** Décalage (part du pas voulu) où va la sonde I. */
	static float Share(int32 I) { return static_cast<float>(I + 1) / 3.f; }
	/** Pas (m) à cette image. Reach : part de chemin libre de chaque sonde. */
	float Step(float WantM, const TArray<float>& Reach, float Dt);

private:
	FBSCalmSpring Part;
};

/**
 * Place autour de l'objectif une fois posé : il s'écarte d'un mur qui prendrait un tiers de l'image, et passe au-dessus d'un
 * obstacle bas dans le dos du héros au lieu de se coller à lui. Règle pure, en mètres et secondes.
 */
struct BESTSLAYER_API FBSArmRoom
{
	struct FConfig
	{
		/** Air voulu de chaque côté de l'objectif, et pas de côté au plus ; mesuré aussi AheadM devant. SideM nul : rien. */
		float SideM = 0.f;
		float MaxShiftM = 0.9f;
		float AheadM = 1.2f;
		/** Bras plus court que cela : on essaie de passer au-dessus, de RiseM au plus. RiseM nul : jamais. */
		float ShortM = 2.4f;
		float RiseM = 0.f;
		float K = 7.f;
		float MaxMS = 5.f;
	};
	/** Hauteurs essayées, de la plus basse à la plus haute. */
	static constexpr int32 Steps = 3;
	static float RiseAt(const FConfig& C, int32 I) { return C.RiseM * static_cast<float>(I + 1) / static_cast<float>(Steps); }
	/** Pas de côté voulu (m, positif à droite), pour ces places libres à gauche et à droite. */
	static float Shift(const FConfig& C, float LeftM, float RightM);
	/** Hauteur voulue (m) : la plus basse qui rend nettement plus de bras. ArmM : bras sans monter ; Free : bras à chaque hauteur. */
	static float Rise(const FConfig& C, float ArmM, const TArray<float>& Free);

	FBSCalmSpring Side;
	FBSCalmSpring Up;
};
