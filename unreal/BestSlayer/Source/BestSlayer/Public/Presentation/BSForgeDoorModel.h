#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

/** Rythme d'un segment animé (les courbes de Tween de Godot que la porte utilise). */
enum class EBSDoorEase : uint8 { Linear, QuadIn, BackOut, ElasticOut };

/** Valeur qui enchaîne des segments : chacun part de la valeur atteinte par le précédent. */
class BESTSLAYER_API FBSDoorTrack
{
public:
	float Value = 0.f;

	/** Oublie ce qui restait à jouer, garde la valeur, et part vers To en DurS. */
	void Go(float To, float DurS, EBSDoorEase Ease = EBSDoorEase::Linear);
	/** Ajoute un segment à la suite. */
	void Then(float To, float DurS, EBSDoorEase Ease = EBSDoorEase::Linear);
	void Set(float To);
	void Step(float Dt);
	static float Curve(EBSDoorEase Ease, float U);

private:
	struct FSegment { float To; float DurS; EBSDoorEase Ease; };
	TArray<FSegment> Queue;
	float From = 0.f;
	float Age = 0.f;
	bool bStarted = false;
};

/** Pièces mobiles de la porte de forge (env_porte_forge.glb). */
enum class EBSDoorPart : uint8 { LeafLeft, LeafRight, BarLeft, BarRight };

/**
 * Mouvement rigide d'une pièce, dans le repère de la porte (X = travers, Y = côté cour, Z = haut, cm) : tourne autour de
 * Pivot (AxisA puis AxisB, degrés), puis se décale. À appliquer à la pose de repos.
 */
struct BESTSLAYER_API FBSDoorMotion
{
	FVector Pivot = FVector::ZeroVector;
	FVector AxisA = FVector(0, 0, 1);
	float DegA = 0.f;
	FVector AxisB = FVector(0, 0, 1);
	float DegB = 0.f;
	FVector Offset = FVector::ZeroVector;

	/** Place d'un point de la pièce au repos après le mouvement (même calcul que l'acteur, pour les tests et les gerbes). */
	FVector Apply(const FVector& Point) const;
};

/**
 * La grande porte de fer que le Contremaître enfonce, sans moteur (portée de `forge_door.gd`) : le fer bombe, les
 * battants s'entrouvrent, la barre plie, puis le battant gauche est arraché et tombe à plat dans l'arène, le droit pend de
 * travers et la forge inonde la brèche. Réglages : `bosses.json > contremaitre > arrival > door`.
 */
class BESTSLAYER_API FBSForgeDoorModel
{
public:
	void Setup(const FBSVfxSheet& InLook);

	void Strike(float Bomb1, float Bomb2, float OpenDeg, float Glow);
	void Burst(float FallS);
	/** Déjà enfoncée (deuxième venue du boss dans la partie). */
	void ShowBroken();
	void Repair();
	/** La lumière retombe après l'entrée. */
	void Settle(float Seconds);
	void Step(float Dt);

	bool IsBroken() const { return bBroken; }
	bool AreBarsGone() const { return bBarsGone; }
	/** Clés de forme « bombe1 » et « bombe2 » des battants. */
	float GetBomb1() const { return Bomb1.Value; }
	float GetBomb2() const { return Bomb2.Value; }
	FBSDoorMotion Motion(EBSDoorPart Part) const;

	/** Énergies Godot : lueur du seuil à la fente, lumière rasante, faisceau de la brèche, fond incandescent. */
	float GetGlow() const { return Glow.Value; }
	float GetSill() const { return Sill.Value; }
	float GetShaft() const { return Shaft.Value; }
	float GetBack() const { return Back.Value; }
	const FBSVfxSheet& GetLook() const { return Look; }

private:
	FBSVfxSheet Look;
	FBSDoorTrack Bomb1, Bomb2, Open, Bend, Push, Torn, Hang, Fling;
	FBSDoorTrack Glow, Sill, Shaft, Back;
	bool bBroken = false;
	bool bBarsGone = false;

	float L(const TCHAR* Key, float Fallback) const { return Look.Json.NumberOr(Key, Fallback); }
	void Flare(float Energy, float RiseS, float SettleShare);
};
