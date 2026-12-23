#pragma once

// Outils des tests de combat : réglages du Fantassin (copie des JSON, comparée aux vrais JSON par
// BestSlayer.Combat.Data.FixtureMatchesJson) et corps de test qui applique la sortie du simulateur
// (gravité, sol plat à Z = 0), sans moteur.

#include "CoreMinimal.h"
#include "Combat/BSCombatConfig.h"
#include "Combat/BSHeroCombat.h"

namespace BSCombatTestUtil
{
	/** Gravité de Godot (m/s²), celle que le personnage Unreal reproduit (980 cm/s² × GravityScale). */
	constexpr float Gravity = 9.8f;

	/** Valeurs de `heroes/fantassin.json`, `hero_controller.json`, `feedback.json`, `stats.json` au 2026-12-21. */
	inline FBSCombatConfig FantassinConfig()
	{
		FBSCombatConfig C;
		C.ComboDamage = {12.f, 12.f, 30.f};
		C.ComboKnockback = {4.f, 4.f, 14.f};
		C.Range = 2.8f;
		C.HalfAngleDeg = 70.f;
		C.Phases = {3, 3, 8};
		C.FinisherPhases = {22, 4, 14};
		C.ComboWindowTicks = 24;
		C.MoveFactor = 0.35f;
		C.CloseRange = 0.4f;
		C.StepForward = 2.5f;
		C.FinisherStepForward = 5.f;
		C.DashAttackDamage = 20.f;
		C.DashAttackKnockback = 10.f;
		C.DashAttackStrikeTicks = 10;
		C.DashAttackStrikeSpeed = 26.f;
		C.DashAttackHitRadius = 1.3f;
		C.DashAttackRecoverTicks = 8;
		C.DashAttackWindowTicks = 6;
		C.PlungeDamage = 20.f;
		C.PlungeKnockback = 10.f;
		C.PlungeRadius = 2.6f;
		C.PlungeFallSpeed = 24.f;
		C.PlungeRecoverTicks = 18;
		C.PlungeWindupTicks = 9;
		C.PlungeWindupRise = 2.2f;
		C.PlungeStabOffset = 0.6f;
		C.PlungeStabRadius = 0.8f;
		C.PlungeStabDamage = 26.f;
		C.PauseMinTicks = 12;
		C.PauseMaxTicks = 40;
		C.PauseDamageMult = 1.25f;
		C.PauseKnockback = 14.f;
		C.PauseRadiusMult = 1.3f;
		C.ChargeHoldTicks = 16;
		C.ChargeMinTicks = 18;
		C.ChargeFullTicks = 54;
		C.ChargeMoveFactor = 0.3f;
		C.ChargeDamageMin = 22.f;
		C.ChargeDamageMax = 72.f;
		C.ChargeKnockbackMin = 10.f;
		C.ChargeKnockbackMax = 18.f;
		C.ChargeStrikeTicksMin = 8.f;
		C.ChargeStrikeTicksMax = 13.f;
		C.ChargeStrikeSpeed = 30.f;
		C.ChargeHitRadius = 1.4f;
		C.ChargeRecoverTicks = 10;
		C.RisingDamage = 14.f;
		C.RisingKnockback = 6.f;
		C.RisingHalfAngleDeg = 60.f;
		C.RisingJumpMult = 1.15f;
		C.RisingFinisherMult = 1.5f;
		C.bRisingWindowOnly = true;
		C.ArmedThrustBonusMult = 2.f;
		C.ArmedThrustInvulnerableTicks = 4;
		C.MoveSpeed = 7.f;
		C.DashCooldown = 0.7f;
		C.DashSpeed = 24.f;
		C.DashDurationTicks = 9;
		C.DashCooldownMultFloor = 0.3f;
		C.DashCooldownMinExtraSeconds = 0.25f;
		C.AirDashes = 1;
		C.Acceleration = 60.f;
		C.AirControl = 0.4f;
		C.TurnSpeed = 14.f;
		C.JumpVelocity = 8.f;
		C.GravityMultiplier = 2.2f;
		C.InputBufferSeconds = 0.12f;
		C.MeleeSnapDeg = 10.f;
		C.MeleeSnapRangeM = 4.5f;
		C.AttackSpeed = 1.f;
		C.CritChance = 0.f;
		C.CritDamage = 2.f;
		C.HitstopHitMs = 50;
		C.HitstopHeavyMs = 80;
		C.HitstopCritMs = 90;
		C.HitstopFinisherMs = 100;
		C.HitstopBudgetMsPerS = 160;
		C.ShakeHit = 0.25f;
		C.ShakeCrit = 0.4f;
		C.ShakeFinisher = 0.55f;
		C.ShakeMaxOffset = 0.35f;
		C.ShakeMaxRollDeg = 2.f;
		C.ShakeDecayPerS = 2.5f;
		C.KickLightM = 0.03f;
		C.KickCritM = 0.06f;
		C.KickFinisherM = 0.09f;
		C.KickInS = 0.03f;
		C.KickOutS = 0.12f;
		C.HitstopReturnS = 0.08f;
		C.HitstopReturnMaxM = 1.5f;
		C.FreezeShakeM = 0.025f;
		C.FreezeShakeHz = 30.f;
		C.DashFovKickDeg = 12.f;
		C.HitstopHurtMs = 80;
		C.ShakeHurt = 0.7f;
		C.MaxHealth = 100.f;
		C.Armor = 10.f;
		C.bSuperArmor = true;
		C.SuperArmorInterrupters = {TEXT("tank"), TEXT("petard")};
		C.bBossesInterrupt = true;
		C.AimOriginHeight = 1.2f;
		C.DamageMult = 1.f;
		C.SwordReachMult = 1.f;
		C.KnockbackResist = 0.f;
		C.bReadDodge = true;
		C.ReadRefillAfterDashS = 0.25f;
		C.ReadEmpoweredS = 1.5f;
		C.ReadDamageBonus = 0.5f;
		return C;
	}

	/** Héros de test : position des pieds, vitesse, sol plat à Z = 0, entrées du prochain tick. */
	struct FBody
	{
		FBSHeroCombat Combat;
		FVector Pos = FVector(0, 0, 0);
		FVector Vel = FVector(0, 0, 0);
		bool bGrounded = true;
		FBSCombatTickInput Next;
		TArray<FBSCombatEventData> Log;
		int32 Ticks = 0;

		FBody() { Combat.Configure(FantassinConfig()); }

		/** Un tick : entrées, simulation, puis déplacement (gravité si Z n'est pas imposée). */
		void Step()
		{
			FBSCombatTickInput In = Next;
			In.bGrounded = bGrounded;
			In.Position = Pos;
			In.Velocity = Vel;
			Combat.Tick(In);
			Next = FBSCombatTickInput();
			Next.AimYawDeg = In.AimYawDeg;
			Next.AimPitchDeg = In.AimPitchDeg;
			Next.MoveDir = In.MoveDir;
			const FBSCombatMoveOutput& M = Combat.GetMove();
			Vel = M.Velocity;
			if (!M.bOverrideZ)
			{
				Vel.Z = bGrounded ? 0.f : Vel.Z - Gravity * Combat.GetConfig().GravityMultiplier / 60.f;
			}
			Pos = Pos + Vel * (1.0 / 60.0);
			if (Pos.Z <= 0.0)
			{
				Pos.Z = 0.0;
				if (Vel.Z < 0.0)
				{
					Vel.Z = 0.0;
				}
				bGrounded = true;
			}
			else
			{
				bGrounded = false;
			}
			for (const FBSCombatEventData& E : Combat.GetEvents())
			{
				Log.Add(E);
			}
			++Ticks;
		}

		void Run(int32 N) { for (int32 i = 0; i < N; ++i) { Step(); } }
		void Attack() { Next.bAttackPressed = true; Step(); }
		void DashPress() { Next.bDashPressed = true; Step(); }
		void Jump() { Next.bJumpPressed = true; Step(); }

		int32 Count(EBSCombatEvent Type) const
		{
			int32 N = 0;
			for (const FBSCombatEventData& E : Log) { N += E.Type == Type ? 1 : 0; }
			return N;
		}

		/** Dernier événement de ce type, ou un événement vide (Step = -99). */
		FBSCombatEventData Last(EBSCombatEvent Type) const
		{
			FBSCombatEventData Out;
			Out.Step = -99;
			for (const FBSCombatEventData& E : Log) { if (E.Type == Type) { Out = E; } }
			return Out;
		}

		/** Événements du dernier tick seulement. */
		bool Fired(EBSCombatEvent Type) const
		{
			for (const FBSCombatEventData& E : Combat.GetEvents()) { if (E.Type == Type) { return true; } }
			return false;
		}
	};
}
