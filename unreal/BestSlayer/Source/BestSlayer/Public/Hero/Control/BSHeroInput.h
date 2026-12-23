#pragma once

#include "CoreMinimal.h"

/** Boutons d'une trame, mêmes bits que input_frame.gd et que la trame du réseau. */
namespace BSHeroButton
{
	constexpr uint32 Jump = 1;
	constexpr uint32 Dash = 2;
	constexpr uint32 Attack = 4;
	constexpr uint32 Skill = 8;
	constexpr uint32 Ultimate = 16;
	/** Lu par le point d'intérêt où se tient le héros ; les bots ne l'envoient jamais. */
	constexpr uint32 Interact = 32;
}

/**
 * Tout ce qu'un pas de héros a le droit de savoir des commandes (input_frame.gd, ADR-0010) : la même trame vient du
 * joueur, d'un bot, du réseau ou d'un rejeu. Angles d'Unreal (degrés, lacet positif à droite).
 */
struct BESTSLAYER_API FBSHeroInputFrame
{
	int32 Tick = 0;
	/** Direction voulue, longueur ≤ 1 : X = droite, Y = avant (repère du lacet YawDeg). */
	FVector2D Move = FVector2D::ZeroVector;
	/** Lacet de la caméra : oriente le déplacement. */
	float YawDeg = 0.f;
	/** Appuis de ce tick. */
	uint32 Buttons = 0;
	/** Boutons tenus à ce tick. */
	uint32 Held = 0;
	/** Visée vue de la poitrine du héros ; sans visée (bots), il vise à plat dans l'axe de YawDeg. */
	bool bHasAim = false;
	float AimYawDeg = 0.f;
	float AimPitchDeg = 0.f;

	static FBSHeroInputFrame Make(int32 InTick, const FVector2D& InMove, float InYawDeg, uint32 InButtons, uint32 InHeld = 0);
	/** Même trame un pas plus tard, sans ses appuis : déplacement, visée et boutons tenus continuent. */
	static FBSHeroInputFrame Repeat(const FBSHeroInputFrame& Last);
	void SetAim(float InYawDeg, float InPitchDeg);
	bool Has(uint32 Button) const { return (Buttons & Button) != 0; }
	bool IsHeld(uint32 Button) const { return (Held & Button) != 0; }
	/** Déplacement voulu dans le monde, à plat, longueur ≤ 1. */
	FVector WorldMove() const;
	float FacingYawDeg() const { return bHasAim ? AimYawDeg : YawDeg; }
	float FacingPitchDeg() const { return bHasAim ? AimPitchDeg : 0.f; }
};

/**
 * Mémoire des commandes du joueur entre deux pas (local_input.gd) : un appui survenu entre deux pas n'est jamais perdu,
 * et rien ne passe tant qu'un menu retient les commandes (coop : le jeu continue derrière lui).
 */
class BESTSLAYER_API FBSHeroInputBuffer
{
public:
	/** Appui sur Button ; ignoré pendant qu'un menu retient les commandes. */
	void Press(uint32 Button);
	void SetAttackHeld(bool bDown);
	void SetMove(const FVector2D& InMove) { Move = InMove; bFed = true; }
	/** Quelqu'un remplit-il ce tampon ? Sinon il ne doit pas parler au kit : il écraserait les ordres du contrôleur (C26). */
	bool IsFed() const { return bFed; }

	/** Un menu s'ouvre / se ferme ; les menus s'empilent. */
	void Hold() { ++Blocked; }
	void ReleaseHold() { Blocked = Blocked > 0 ? Blocked - 1 : 0; }
	bool IsBlocked() const { return Blocked > 0; }
	/** Stick droit pris par la bande de cartes en coop ; la souris continue de tourner la caméra. */
	void SetLookSuspended(bool bOn) { bLookSuspended = bOn; }
	bool CanStickLook() const { return Blocked == 0 && !bLookSuspended; }

	/** Trame du pas, et appuis vidés. Neutre pendant qu'un menu retient les commandes : rien ne part après. */
	FBSHeroInputFrame Build(int32 Tick, float YawDeg);

private:
	FVector2D Move = FVector2D::ZeroVector;
	uint32 Pending = 0;
	int32 Blocked = 0;
	bool bAttackDown = false;
	bool bLookSuspended = false;
	bool bFed = false;
};

/**
 * Le jeu local applique ses commandes à chaque image, mais le réseau et les rejeux comptent en pas de 60 Hz : cette
 * horloge rend exactement une trame numérotée par pas, sans perdre un appui (144 i/s) ni sauter un numéro (30 i/s).
 */
class BESTSLAYER_API FBSHeroFrameClock
{
public:
	/** Steps pas écoulés depuis l'image d'avant (0 possible) : trames à émettre. Les appuis partent avec la première. */
	TArray<FBSHeroInputFrame> Emit(const FBSHeroInputFrame& Image, int32 Steps);
	int32 GetTick() const { return Tick; }

private:
	int32 Tick = 0;
	uint32 Kept = 0;
};

/** Héros à terre qu'un bot peut aller relever. */
struct BESTSLAYER_API FBSDownedAlly
{
	int32 Slot = 0;
	FVector Location = FVector::ZeroVector;
};

/**
 * Bot d'entrées déterministe (scripted_input.gd, bot_driver.gd) : une trame par pas à partir du SEUL numéro de pas,
 * donc deux exécutions donnent la même partie. Il avance en cercle, frappe, dashe, lance sa compétence et son ultime.
 * Motif d'outil (coop locale, essais), pas d'équilibrage. Un bot relève d'abord un allié à terre proche.
 */
class BESTSLAYER_API FBSHeroBotScript
{
public:
	/** Lacet ajouté par pas : 0,012 rad, vers la gauche comme dans le jeu Godot (lacet Unreal négatif). */
	float YawStepDeg = -0.6875494f;
	float YawStartDeg = 0.f;
	FVector2D Move = FVector2D(0.0, 1.0);
	int32 AttackEvery = 18;
	int32 DashEvery = 150, DashOffset = 75;
	int32 SkillEvery = 300, SkillOffset = 40;
	int32 UltimateEvery = 600, UltimateOffset = 590;
	/** Toutes les PauseEvery trames, il s'arrête PauseLength trames et frappe sur place. */
	int32 PauseEvery = 240, PauseLength = 60;

	/** Un allié à terre est rejoint sous cette distance à plat (cm), jusqu'à StopCm de lui. */
	static constexpr float ReviveSeekCm = 1200.f;
	static constexpr float ReviveStopCm = 100.f;

	/** Décale le motif par emplacement (1 à 4) : quart de tour, sens de rotation, phase des boutons. */
	void Configure(int32 Slot);
	FBSHeroInputFrame FrameFor(int32 InTick) const;
	FBSHeroInputFrame Next() { return FrameFor(Tick++); }
	int32 GetTick() const { return Tick; }

	/** Trame qui mène à l'allié à terre le plus proche ; faux s'il n'y en a pas à portée. */
	static bool ReviveFrame(const FVector& Pos, const TArray<FBSDownedAlly>& Downs, int32 OwnSlot, FBSHeroInputFrame& Out);

private:
	int32 Tick = 0;
};
