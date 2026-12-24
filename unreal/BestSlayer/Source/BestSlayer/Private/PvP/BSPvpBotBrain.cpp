#include "PvP/BSPvpBotBrain.h"

namespace BSPvpBotBrainImpl
{
	float SignOr(double V, float Fallback)
	{
		return FMath::Abs(static_cast<float>(V)) > 0.001f ? (V > 0.0 ? 1.f : -1.f) : Fallback;
	}

	void AddOnce(TArray<FString>& List, const FString& Kind)
	{
		if (!List.Contains(Kind))
		{
			List.Add(Kind);
		}
	}
}

bool BSPvpBotBrain::CanLeave(const FBSPvpBotContext& Ctx)
{
	return Ctx.bSolo || (!Ctx.bAnchor && Ctx.bAllyHome);
}

float BSPvpBotBrain::RetreatHp(float HomeDist, const FBSPvpBotConfig& Cfg)
{
	return FMath::Min(Cfg.RetreatHp + Cfg.RetreatHpPerM * FMath::Max(HomeDist, 0.f), FMath::Max(Cfg.RetreatHpMax, Cfg.RetreatHp));
}

BSPvpBotBrain::FUtilities BSPvpBotBrain::Utilities(const FBSPvpBotContext& Ctx, const FBSPvpBotConfig& Cfg)
{
	FUtilities Out;
	Out.Defend = Cfg.DefendBase + Cfg.DefendPressure * Ctx.Pressure;

	// Repli : loin de chez soi seulement, tenu jusqu'au retour ou jusqu'aux PV remontés
	const bool bLow = Ctx.HpRatio < RetreatHp(Ctx.HomeDist, Cfg);
	const bool bStillLow = Ctx.PrevGoal == EBSPvpGoal::Retreat && Ctx.HpRatio < Cfg.RecoverHp;
	if (!Ctx.bInHome && (bLow || bStillLow))
	{
		Out.Retreat = Cfg.Retreat;
	}

	const bool bFree = CanLeave(Ctx);
	if (Ctx.bBreachOpen && bFree)
	{
		// Entrée stricte, maintien plus souple
		const bool bStaying = Ctx.PrevGoal == EBSPvpGoal::Invade;
		const bool bOk = bStaying
			? Ctx.Pressure < Cfg.InvadeAbortPressure && Ctx.HpRatio >= Ctx.EnemyHpRatio * Cfg.InvadeAbortHpRatio
			: Ctx.Pressure <= Cfg.InvadeMaxPressure && Ctx.HpRatio >= Cfg.InvadeMinHp
				&& Ctx.HpRatio >= Ctx.EnemyHpRatio * Cfg.InvadeHpAdvantage && Ctx.BreachLeftS >= Cfg.InvadeMinTimeLeftS;
		if (bOk)
		{
			Out.Invade = Cfg.Invade + (bStaying ? Cfg.KeepBonus : 0.f);
		}
	}

	// Escorte : le bot allié suit l'humain au boss même si personne ne garde, à des seuils plus bas
	const bool bEscort = Ctx.bEscortBoss && !Ctx.bAnchor && !bFree;
	if (Ctx.bBossActive && (bFree || bEscort))
	{
		const bool bAtBoss = Ctx.PrevGoal == EBSPvpGoal::Boss;
		const float Enter = bEscort ? Cfg.EscortMaxPressure : Cfg.BossMaxPressure;
		const float Leave = bEscort ? Cfg.EscortLeavePressure : Cfg.BossLeavePressure;
		if (bAtBoss ? Ctx.Pressure < Leave : (Ctx.Pressure <= Enter && Ctx.HpRatio >= Cfg.BossMinHp))
		{
			Out.Boss = Cfg.Boss + (bAtBoss ? Cfg.KeepBonus : 0.f);
		}
	}
	return Out;
}

EBSPvpGoal BSPvpBotBrain::Decide(const FBSPvpBotContext& Ctx, const FBSPvpBotConfig& Cfg)
{
	const FUtilities U = Utilities(Ctx, Cfg);
	EBSPvpGoal Best = EBSPvpGoal::Retreat;
	float BestU = U.Retreat;
	if (U.Defend > BestU) { BestU = U.Defend; Best = EBSPvpGoal::Defend; }
	if (U.Boss > BestU) { BestU = U.Boss; Best = EBSPvpGoal::Boss; }
	if (U.Invade > BestU) { Best = EBSPvpGoal::Invade; }
	return Best;
}

bool BSPvpBotBrain::Hold(FBSPvpHeldFlag& State, bool bRaw, int32 NowTick, int32 HoldTicks)
{
	if (!State.bSet)
	{
		State.bSet = true;
		State.bValue = bRaw;
		State.Since = NowTick;
	}
	else if (bRaw == State.bValue)
	{
		State.Since = NowTick;
	}
	else if (NowTick - State.Since >= HoldTicks)
	{
		State.bValue = bRaw;
		State.Since = NowTick;
	}
	return State.bValue;
}

int32 BSPvpBotBrain::PickMonster(const TArray<FBSPvpBotPrey>& Prey, const FVector2D& Fanal, const FVector2D& Me, int32 PrevId, const FBSPvpBotConfig& Cfg, int32 AllyId)
{
	int32 Best = -1;
	float BestScore = 0.f;
	for (int32 i = 0; i < Prey.Num(); ++i)
	{
		const FBSPvpBotPrey& P = Prey[i];
		float Score = BSPvpFindNamed(Cfg.Danger, P.Type, 0.f) + Cfg.WeightBonus * (P.Weight - 1.f);
		if (P.Id == PrevId && PrevId != -1) { Score += Cfg.TargetKeepBonus; }
		if (P.Id == AllyId && AllyId != -1) { Score -= Cfg.AllyMalus; }
		Score -= Cfg.SelfWeight * Distance(P.At, Me) + Cfg.FanalWeight * Distance(P.At, Fanal);
		if (Best < 0 || Score > BestScore)
		{
			BestScore = Score;
			Best = i;
		}
	}
	return Best;
}

TArray<FString> BSPvpBotBrain::RotationSequence(const TArray<FBSPvpRotationItem>& Rotation)
{
	TArray<FString> Out;
	TArray<int32> Credit;
	int32 Total = 0;
	for (const FBSPvpRotationItem& R : Rotation)
	{
		Total += FMath::Max(R.Weight, 0);
		Credit.Add(0);
	}
	for (int32 StepIndex = 0; StepIndex < Total; ++StepIndex)
	{
		int32 Best = 0;
		for (int32 i = 0; i < Rotation.Num(); ++i)
		{
			Credit[i] += FMath::Max(Rotation[i].Weight, 0);
			if (Credit[i] > Credit[Best]) { Best = i; }
		}
		Credit[Best] -= Total;
		Out.Add(Rotation[Best].Kind);
	}
	return Out;
}

bool BSPvpBotBrain::SavesFor(const FBSPvpSendPlanInput& In, const FBSPvpBotConfig& Cfg, const TArray<FString>& Sequence, float Reserve)
{
	if (Sequence.IsEmpty() || Cfg.SaveKinds.IsEmpty())
	{
		return false;
	}
	const FString& Turn = Sequence[In.SendIndex % Sequence.Num()];
	if (!Cfg.SaveKinds.Contains(Turn) || In.Now - In.LastSend >= Cfg.SaveMaxWaitS)
	{
		return false;
	}
	for (const FBSPvpBotMenuItem& Item : In.Menu)
	{
		if (Item.Kind == Turn)
		{
			return Item.bFundsOnly || (Item.bOk && In.Rancune - Item.Price < Reserve);
		}
	}
	return false;
}

FString BSPvpBotBrain::PlanSend(const FBSPvpSendPlanInput& In, const FBSPvpBotConfig& Cfg)
{
	if (In.Now - In.LastSend < Cfg.SendMinIntervalS)
	{
		return FString();
	}
	const bool bFinish = In.EnemyPressure >= Cfg.FinishPressure;
	const float Reserve = bFinish ? 0.f : Cfg.SendReserve;
	TArray<FString> Wanted;
	if (In.bDuel && !In.bHeavyUsed)
	{
		for (const FString& Kind : Cfg.DuelKinds) { BSPvpBotBrainImpl::AddOnce(Wanted, Kind); }
	}
	if (bFinish)
	{
		for (const FString& Kind : Cfg.FinishKinds) { BSPvpBotBrainImpl::AddOnce(Wanted, Kind); }
	}
	const TArray<FString> Sequence = RotationSequence(Cfg.Rotation);
	const bool bOnly = In.EnemyPressure >= Cfg.MonstersPressure && !Cfg.PressureKinds.IsEmpty();
	for (int32 k = 0; k < Sequence.Num(); ++k)
	{
		const FString& Kind = Sequence[(In.SendIndex + k) % Sequence.Num()];
		if (!bOnly || Cfg.PressureKinds.Contains(Kind))
		{
			BSPvpBotBrainImpl::AddOnce(Wanted, Kind);
		}
	}
	if (SavesFor(In, Cfg, Sequence, Reserve))
	{
		return FString();
	}
	for (const FString& Kind : Wanted)
	{
		for (const FBSPvpBotMenuItem& Item : In.Menu)
		{
			if (Item.Kind == Kind && Item.bOk && In.Rancune - Item.Price >= Reserve)
			{
				return Kind;
			}
		}
	}
	return FString();
}

float BSPvpBotBrain::Distance(const FVector2D& A, const FVector2D& B)
{
	return static_cast<float>((A - B).Size());
}

float BSPvpBotBrain::YawTo(const FVector2D& From, const FVector2D& To, float Fallback)
{
	const FVector2D D = To - From;
	return D.Size() < 0.001 ? Fallback : FMath::Atan2(static_cast<float>(-D.X), static_cast<float>(-D.Y));
}

FVector2D BSPvpBotBrain::Rotated(const FVector2D& V, float Radians)
{
	const double C = FMath::Cos(Radians);
	const double S = FMath::Sin(Radians);
	return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C);
}

FVector2D BSPvpBotBrain::NextWaypoint(const FVector2D& Pos, const FVector2D& Target, const FBSPvpPaths& Paths, const FBSPvpBotConfig& Cfg)
{
	using BSPvpBotBrainImpl::SignOr;
	const float Clear = Cfg.GapClear;
	const float Reach = Cfg.WaypointReach;
	const float Pit = Paths.PitRadius;
	const float PosX = static_cast<float>(Pos.X);
	const float PosZ = static_cast<float>(Pos.Y);
	const bool bPosIn = Pos.Size() < Pit;
	const bool bTargetIn = Target.Size() < Pit;
	const bool bOnAxis = FMath::Abs(PosZ) < Paths.PitGapWidth * 0.5f * 0.6f;
	if (bPosIn && bTargetIn)
	{
		return Target;
	}
	if (bPosIn)
	{
		// Sortir du côté de la cible : s'aligner sur l'entrée, puis la franchir
		const float S = SignOr(Target.X, SignOr(Pos.X, 1.f));
		const FVector2D Inner(S * (Pit - Clear), 0.0);
		const bool bAligned = bOnAxis && S * PosX >= Pit - Clear - Reach;
		return bAligned || Distance(Pos, Inner) < Reach ? FVector2D(S * (Pit + Clear), 0.0) : Inner;
	}
	if (bTargetIn)
	{
		const float S = SignOr(Pos.X, 1.f);
		const FVector2D Outer(S * (Pit + Clear), 0.0);
		const bool bAligned = bOnAxis && S * PosX <= Pit + Clear + Reach;
		return bAligned || Distance(Pos, Outer) < Reach ? Target : Outer;
	}
	if (Pos.X * Target.X >= 0.0)
	{
		return Target;
	}
	// Changer de moitié : la Brèche qui rallonge le moins
	float BestZ = 0.f;
	float BestCost = 0.f;
	bool bFound = false;
	for (const float Z : Paths.GapsZ)
	{
		const float Cost = FMath::Abs(PosZ - Z) + FMath::Abs(static_cast<float>(Target.Y) - Z);
		if (!bFound || Cost < BestCost)
		{
			bFound = true;
			BestCost = Cost;
			BestZ = Z;
		}
	}
	const float SideX = SignOr(Pos.X, Target.X > 0.0 ? -1.f : 1.f);
	const FVector2D Entry(SideX * Clear, BestZ);
	const bool bInLane = FMath::Abs(PosZ - BestZ) < Paths.GapWidth * 0.3f && FMath::Abs(PosX) <= Clear + Reach;
	return bInLane || Distance(Pos, Entry) < Reach ? FVector2D(-SideX * Clear, BestZ) : Entry;
}

FVector2D BSPvpBotBrain::Steer(const FVector2D& Pos, const FVector2D& Waypoint, const TArray<FBSPvpObstacle>& Obstacles, float Margin)
{
	const FVector2D Span = Waypoint - Pos;
	const double Dist = Span.Size();
	if (Dist < 0.001)
	{
		return FVector2D::ZeroVector;
	}
	const FVector2D Dir = Span * (1.0 / Dist);
	const FBSPvpObstacle* Blocker = nullptr;
	double BlockerAlong = 0.0;
	for (const FBSPvpObstacle& O : Obstacles)
	{
		const double R = O.R + Margin;
		// Obstacle qui contient le point visé (on y va exprès), ou fosse dont on sort
		if ((Waypoint - O.C).Size() < R || (O.bPit && (Pos - O.C).Size() < O.R))
		{
			continue;
		}
		const FVector2D Rel = O.C - Pos;
		const double Along = FVector2D::DotProduct(Rel, Dir);
		if (Along <= 0.0 || Along >= Dist)
		{
			continue;
		}
		if ((Rel - Dir * Along).Size() < R && (!Blocker || Along < BlockerAlong))
		{
			BlockerAlong = Along;
			Blocker = &O;
		}
	}
	if (!Blocker)
	{
		return Dir;
	}
	const double R = Blocker->R + Margin;
	const FVector2D Rel = Blocker->C - Pos;
	const double D = Rel.Size();
	const FVector2D Left(-Dir.Y, Dir.X);
	if (D <= R)
	{
		// Déjà dans la marge : glisser le long du bord en s'écartant un peu
		const FVector2D OutDir = D > 0.001 ? Rel * (-1.0 / D) : Left;
		FVector2D Tangent(-OutDir.Y, OutDir.X);
		if (FVector2D::DotProduct(Tangent, Dir) < 0.0)
		{
			Tangent = Tangent * -1.0;
		}
		return FVector2D(Tangent.X + OutDir.X * 0.5, Tangent.Y + OutDir.Y * 0.5).GetSafeNormal();
	}
	// Côté où l'obstacle dépasse le moins de la ligne droite
	const float SideSign = FVector2D::DotProduct(Rel, Left) <= 0.0 ? 1.f : -1.f;
	const float Angle = FMath::Asin(FMath::Clamp(static_cast<float>(R / D), 0.f, 1.f));
	return Rotated(Rel * (1.0 / D), Angle * SideSign);
}
