#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpMatchConfig.h"

/** But d'un bot du Débordement. */
enum class EBSPvpGoal : uint8
{
	/** Tuer les monstres de sa moitié. */
	Defend,
	/** Passer une Brèche ouverte : héros adverse ou Fanal. */
	Invade,
	/** Boss commun dans la fosse. */
	Boss,
	/** Rentrer chez soi, blessé. */
	Retreat,
};

/** État relevé par le pilote. Pressions en part du seuil, PV en part du maximum, m, s. */
struct BESTSLAYER_API FBSPvpBotContext
{
	float HpRatio = 1.f;
	bool bInHome = true;
	/** Distance jusqu'à son poste ; 0 chez soi. */
	float HomeDist = 0.f;
	float Pressure = 0.f;
	bool bBreachOpen = false;
	float BreachLeftS = 0.f;
	bool bBossActive = false;
	/** Sentinelle : premier bot d'une équipe de plusieurs, ne quitte jamais sa moitié. */
	bool bAnchor = false;
	bool bAllyHome = false;
	bool bSolo = false;
	/** L'allié humain est dans la fosse avec le boss. */
	bool bEscortBoss = false;
	/** PV du héros adverse vivant le mieux portant ; 0 s'il n'y en a pas. */
	float EnemyHpRatio = 0.f;
	EBSPvpGoal PrevGoal = EBSPvpGoal::Defend;
};

/** Monstre ou envahisseur visible par pick_monster. */
struct BESTSLAYER_API FBSPvpBotPrey
{
	int32 Id = -1;
	FVector2D At = FVector2D::ZeroVector;
	/** Type d'ennemi, ou « hero ». */
	FString Type;
	/** Poids de débordement (Élite 2, mini-boss 4). */
	float Weight = 1.f;
};

/** Ligne du menu vue par l'IA d'envoi. */
struct BESTSLAYER_API FBSPvpBotMenuItem
{
	FString Kind;
	float Price = 0.f;
	bool bOk = false;
	/** Refusé faute de Rancune seulement. */
	bool bFundsOnly = false;
};

struct BESTSLAYER_API FBSPvpSendPlanInput
{
	float Rancune = 0.f;
	TArray<FBSPvpBotMenuItem> Menu;
	float EnemyPressure = 0.f;
	bool bDuel = false;
	bool bHeavyUsed = false;
	int32 SendIndex = 0;
	float Now = 0.f;
	/** Très négatif : aucun envoi encore. */
	float LastSend = -1.0e9f;
};

/** Obstacle rond de l'arène. */
struct BESTSLAYER_API FBSPvpObstacle
{
	FVector2D C = FVector2D::ZeroVector;
	float R = 1.f;
	bool bPit = false;
};

/** Passages de l'arène que lit le cheminement (`arena_debordement.json > layout`). */
struct BESTSLAYER_API FBSPvpPaths
{
	float PitRadius = 11.f;
	float PitGapWidth = 4.f;
	float GapWidth = 4.f;
	TArray<float> GapsZ;
	TArray<FBSPvpObstacle> Obstacles;
};

/** Booléen temporisé, tenu par l'appelant. */
struct BESTSLAYER_API FBSPvpHeldFlag
{
	bool bSet = false;
	bool bValue = false;
	int32 Since = 0;
};

/**
 * Cerveau des bots du Débordement (portage de `pvp_bot_brain.gd` ; GDD multijoueur-pvp.md D2, D5). Fonctions pures et
 * déterministes : ni monde, ni hasard, ni horloge. À égalité, le premier examiné gagne.
 * Points au sol en repère Godot (x, z), mètres ; angles en radians, l'avant au lacet θ est (−sin θ, −cos θ).
 */
namespace BSPvpBotBrain
{
	constexpr float Forbidden = -1.0e9f;

	struct FUtilities
	{
		float Defend = 0.f;
		float Invade = Forbidden;
		float Boss = Forbidden;
		float Retreat = Forbidden;
	};

	BESTSLAYER_API bool CanLeave(const FBSPvpBotContext& Ctx);
	/** Seuil de PV du repli : plus on est loin, plus tôt on rentre. */
	BESTSLAYER_API float RetreatHp(float HomeDist, const FBSPvpBotConfig& Cfg);
	BESTSLAYER_API FUtilities Utilities(const FBSPvpBotContext& Ctx, const FBSPvpBotConfig& Cfg);
	BESTSLAYER_API EBSPvpGoal Decide(const FBSPvpBotContext& Ctx, const FBSPvpBotConfig& Cfg);
	/** Ne suit Raw qu'une fois resté différent HoldTicks ticks d'affilée. */
	BESTSLAYER_API bool Hold(FBSPvpHeldFlag& State, bool bRaw, int32 NowTick, int32 HoldTicks);
	/** Indice de la proie à tuer d'abord ; −1 si la liste est vide. */
	BESTSLAYER_API int32 PickMonster(const TArray<FBSPvpBotPrey>& Prey, const FVector2D& Fanal, const FVector2D& Me, int32 PrevId, const FBSPvpBotConfig& Cfg, int32 AllyId = -1);

	/** Tourniquet pondéré lissé : [{a, 2}, {b, 1}] → a, b, a. */
	BESTSLAYER_API TArray<FString> RotationSequence(const TArray<FBSPvpRotationItem>& Rotation);
	/** Envoi à demander maintenant, ou vide. */
	BESTSLAYER_API FString PlanSend(const FBSPvpSendPlanInput& In, const FBSPvpBotConfig& Cfg);
	/** Vrai si le bot garde sa Rancune pour l'envoi d'épargne dont c'est le tour. */
	BESTSLAYER_API bool SavesFor(const FBSPvpSendPlanInput& In, const FBSPvpBotConfig& Cfg, const TArray<FString>& Sequence, float Reserve);

	BESTSLAYER_API float Distance(const FVector2D& A, const FVector2D& B);
	/** Lacet qui regarde de From vers To ; Fallback si les points se confondent. */
	BESTSLAYER_API float YawTo(const FVector2D& From, const FVector2D& To, float Fallback = 0.f);
	/** Prochain point de passage : Brèche la plus courte, ou entrée de la fosse. */
	BESTSLAYER_API FVector2D NextWaypoint(const FVector2D& Pos, const FVector2D& Target, const FBSPvpPaths& Paths, const FBSPvpBotConfig& Cfg);
	/** Direction de marche normée qui contourne les obstacles ronds ; nulle si on y est. */
	BESTSLAYER_API FVector2D Steer(const FVector2D& Pos, const FVector2D& Waypoint, const TArray<FBSPvpObstacle>& Obstacles, float Margin);
	/** Rotation d'un vecteur au sol (sens de Vector2.rotated de Godot). */
	BESTSLAYER_API FVector2D Rotated(const FVector2D& V, float Radians);
}
