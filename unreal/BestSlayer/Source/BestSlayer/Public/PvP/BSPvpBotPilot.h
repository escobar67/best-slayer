#pragma once

#include "CoreMinimal.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpBotBrain.h"

/** Un héros vu par le pilote d'un bot. */
struct BESTSLAYER_API FBSPvpSensedHero
{
	/** Identifiant de cible, unique entre héros, monstres, boss et Fanaux. */
	int32 Id = -1;
	int32 Slot = 0;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	FVector2D At = FVector2D::ZeroVector;
	float HpRatio = 1.f;
	float RadiusM = 0.4f;
	bool bDead = false;
	bool bBot = false;
	/** Son coup vient de partir. */
	bool bStriking = false;
	/** Objets de duel visibles sur lui : écorce posée, bouclier levé, et Garde brisée prise (annoncée à tous). */
	bool bBark = false;
	bool bShield = false;
	bool bBreaker = false;
	/** Cible de ce bot ; −1 si aucune ou s'il s'agit d'un humain. */
	int32 TargetId = -1;
};

/** Un monstre de vague ou d'envoi. */
struct BESTSLAYER_API FBSPvpSensedMonster
{
	int32 Id = -1;
	EBSPvpTeam Zone = EBSPvpTeam::Rouge;
	FVector2D At = FVector2D::ZeroVector;
	FString Type;
	float Weight = 1.f;
	float RadiusM = 0.5f;
};

/** Photographie de la partie pour une trame. Heroes est trié par emplacement. */
struct BESTSLAYER_API FBSPvpSensed
{
	TArray<FBSPvpSensedHero> Heroes;
	TArray<FBSPvpSensedMonster> Monsters;
	bool bFinished = false;
	bool bBreachOpen = false;
	float BreachLeftS = 0.f;
	/** Pression de chaque moitié (BSPvpTeams::Index). */
	float Pressure[2] = {0.f, 0.f};
	/** Brouillard sur chaque moitié. */
	bool bFog[2] = {false, false};
	/** Identifiant de chaque Fanal. */
	int32 FanalId[2] = {-1, -1};
	bool bBoss = false;
	int32 BossId = -1;
	FVector2D BossAt = FVector2D::ZeroVector;
	float BossRadiusM = 0.f;
	/** Son coup est sur le point de partir. */
	bool bBossStriking = false;
};

/** Portées du héros piloté (`heroes/<id>.json > attack.range`, `skill.range`). */
struct BESTSLAYER_API FBSPvpBotKit
{
	float AttackRangeM = 2.4f;
	float SkillRangeM = 2.4f;
};

/** Commandes d'une trame. Move en monde (repère Godot, normé ou nul), YawRad au lacet du héros. */
struct BESTSLAYER_API FBSPvpBotFrame
{
	FVector2D Move = FVector2D::ZeroVector;
	float YawRad = 0.f;
	bool bJump = false;
	bool bAttack = false;
	bool bSkill = false;
	bool bUltimate = false;
	bool bDash = false;
};

/**
 * Pilote d'un bot (portage de `pvp_bot_pilot.gd`) : demande un but au cerveau, choisit une cible, marche en contournant
 * les obstacles, frappe. Aucun dégât direct : ses commandes passent par UBSMatchHeroRig, comme celles d'un joueur.
 * Déterministe : cadences comptées en ticks et décalées par emplacement ; esquives et souffles suivent une suite fixée
 * par l'emplacement, sans tirage de la partie.
 */
class BESTSLAYER_API FBSPvpBotPilot
{
public:
	/** Trame du héros Slot. Héros absent ou mort, partie finie ou réglages absents : trame immobile. */
	FBSPvpBotFrame NextFrame(int32 Slot, const FBSPvpSensed& World, const FBSPvpBotKit& Kit, const FBSPvpPaths& Paths, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg, int32 Tps = 60);
	/** Un héros adverse vient de blesser le bot : riposte au boss pendant `boss.riposte_s`. */
	void NoteHit(int32 AttackerId);

	EBSPvpGoal GetGoal() const { return Goal; }
	int32 GetTargetId() const { return Target.Id; }
	const FBSPvpBotContext& GetContext() const { return Context; }
	int32 GetThinks() const { return Thinks; }

	/** Poste devant son Fanal, un couloir par emplacement. */
	static FVector2D GuardPoint(EBSPvpTeam Team, int32 Slot, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg);

private:
	enum class ETargetKind : uint8 { None, Monster, Hero, Boss, Fanal };
	struct FTarget
	{
		int32 Id = -1;
		ETargetKind Kind = ETargetKind::None;
		FVector2D At = FVector2D::ZeroVector;
		float RadiusM = 0.f;
	};
	static int32 Ticks(float Seconds, int32 Tps);
	bool Every(float Seconds, int32 Slot, int32 Tps) const { return (Tick + Slot * 7) % Ticks(Seconds, Tps) == 0; }
	/** Remet à jour la cible en cours ; faux si elle a disparu. */
	bool Refresh(const FBSPvpSensed& World, const FBSDebordementConfig& Deb);
	void Think(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg, int32 Tps);
	FTarget BossTarget(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSPvpBotConfig& Cfg) const;
	FTarget InvadeTarget(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg) const;
	FTarget DefendTarget(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg, int32 PrevId, int32 AllyTarget);
	FVector2D Unstick(const FVector2D& Pos, const FVector2D& Dir, const FBSPvpBotConfig& Cfg, bool bInReach, int32 Tps);

	/** Prochain nombre de la suite du bot, dans [0, 1[. */
	float Roll(int32 Slot);
	/** Esquive d'un coup annoncé : vrai à l'image où le dash part, OutDir = pas de côté. */
	bool Dodge(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSPvpBotConfig& Cfg, bool bFog, int32 Tps, FVector2D& OutDir);

	EBSPvpGoal Goal = EBSPvpGoal::Defend;
	FTarget Target;
	FBSPvpBotContext Context;
	FBSPvpHeldFlag AllyHome;
	int32 Thinks = 0;
	int32 Tick = 0;
	int32 ThinkIn = 0;
	float Yaw = 0.f;
	int32 MonstersNear = 0;
	int32 Attacker = -1;
	int32 AttackerTick = -1000000;
	int32 RiposteTicks = 0;
	int32 RiposteCooldownTicks = 0;
	FVector2D StuckFrom = FVector2D::ZeroVector;
	int32 StuckTicks = 0;
	int32 UnstickTicks = 0;
	float UnstickSide = 1.f;
	uint32 Rolls = 0;
	int32 DodgeIn = 0;
	int32 DodgeReadyTick = 0;
	bool bThreatened = false;
	FVector2D ThreatAt = FVector2D::ZeroVector;
	int32 Burst = 0;
	int32 BurstGoal = 0;
	int32 BreatheUntil = 0;
	float CircleSide = 1.f;
};
