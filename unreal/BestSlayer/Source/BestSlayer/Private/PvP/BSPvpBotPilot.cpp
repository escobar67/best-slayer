#include "PvP/BSPvpBotPilot.h"

#include "PvP/BSPvpMatchState.h"

namespace BSPvpBotPilotImpl
{
	EBSPvpZone HomeZone(EBSPvpTeam Team) { return Team == EBSPvpTeam::Rouge ? EBSPvpZone::Rouge : EBSPvpZone::Bleu; }

	const FBSPvpSensedHero* FindHero(const FBSPvpSensed& World, int32 Id)
	{
		for (const FBSPvpSensedHero& H : World.Heroes)
		{
			if (H.Id == Id) { return &H; }
		}
		return nullptr;
	}
}

int32 FBSPvpBotPilot::Ticks(float Seconds, int32 Tps)
{
	return FMath::Max(FMath::RoundToInt(Seconds * static_cast<float>(Tps)), 1);
}

FVector2D FBSPvpBotPilot::GuardPoint(EBSPvpTeam Team, int32 Slot, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg)
{
	const FVector2D F = BSDebordementRules::FanalPos(Team, Deb);
	return FVector2D(F.X - BSDebordementRules::Side(Team) * Cfg.GuardDist, Cfg.GuardSpread * (Slot % 4 >= 2 ? 1.f : -1.f));
}

void FBSPvpBotPilot::NoteHit(int32 AttackerId)
{
	// Sans délai de garde, deux bots qui se rendent coup pour coup oublieraient le boss
	if (AttackerId < 0 || Tick - AttackerTick <= RiposteTicks + RiposteCooldownTicks)
	{
		return;
	}
	Attacker = AttackerId;
	AttackerTick = Tick;
}

bool FBSPvpBotPilot::Refresh(const FBSPvpSensed& World, const FBSDebordementConfig& Deb)
{
	switch (Target.Kind)
	{
	case ETargetKind::None:
		return true;
	case ETargetKind::Monster:
		for (const FBSPvpSensedMonster& M : World.Monsters)
		{
			if (M.Id == Target.Id)
			{
				Target.At = M.At;
				return true;
			}
		}
		return false;
	case ETargetKind::Hero:
		if (const FBSPvpSensedHero* H = BSPvpBotPilotImpl::FindHero(World, Target.Id); H && !H->bDead)
		{
			Target.At = H->At;
			return true;
		}
		return false;
	case ETargetKind::Boss:
		Target.At = World.BossAt;
		return World.bBoss && World.BossId == Target.Id;
	case ETargetKind::Fanal:
		return World.FanalId[0] == Target.Id || World.FanalId[1] == Target.Id;
	}
	return false;
}

float FBSPvpBotPilot::Roll(int32 Slot)
{
	// Mélange d'entiers : même bot, même suite, d'une partie à l'autre et sur chaque machine
	uint32 X = ++Rolls * 2654435761u ^ static_cast<uint32>(Slot + 1) * 40503u;
	X ^= X >> 15;
	X *= 2246822519u;
	X ^= X >> 13;
	return static_cast<float>(X % 10000u) / 10000.f;
}

bool FBSPvpBotPilot::Dodge(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSPvpBotConfig& Cfg, bool bFog, int32 Tps, FVector2D& OutDir)
{
	bool bThreat = World.bBoss && World.bBossStriking && BSPvpBotBrain::Distance(World.BossAt, Me.At) <= World.BossRadiusM + Cfg.DodgeRadius;
	FVector2D From = World.BossAt;
	for (const FBSPvpSensedHero& H : World.Heroes)
	{
		if (H.Team != Me.Team && !H.bDead && H.bStriking && World.bBreachOpen && BSPvpBotBrain::Distance(H.At, Me.At) <= H.RadiusM + Cfg.DodgeRadius)
		{
			bThreat = true;
			From = H.At;
		}
	}
	// Un seul choix par coup, à son départ
	if (bThreat && !bThreatened && DodgeIn <= 0 && Tick >= DodgeReadyTick)
	{
		const bool bWill = Roll(Me.Slot) < Cfg.DodgeChance * (bFog ? Cfg.FogDodge : 1.f);
		DodgeReadyTick = Tick + Ticks(bWill ? Cfg.DodgeEveryS : Cfg.DodgeRetryS, Tps);
		if (bWill)
		{
			DodgeIn = Ticks(Cfg.DodgeReactS, Tps) + 1;
			ThreatAt = From;
		}
	}
	bThreatened = bThreat;
	if (DodgeIn <= 0 || --DodgeIn > 0)
	{
		return false;
	}
	const FVector2D Away = (Me.At - ThreatAt).GetSafeNormal();
	const FVector2D Aside = BSPvpBotBrain::Rotated(Away, Roll(Me.Slot) < 0.5f ? PI * 0.5f : -PI * 0.5f);
	OutDir = FVector2D(Aside.X + Away.X * 0.4, Aside.Y + Away.Y * 0.4).GetSafeNormal();
	return OutDir.Size() > 0.001;
}

FBSPvpBotFrame FBSPvpBotPilot::NextFrame(int32 Slot, const FBSPvpSensed& World, const FBSPvpBotKit& Kit, const FBSPvpPaths& Paths,
	const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg, int32 Tps)
{
	++Tick;
	FBSPvpBotFrame Frame;
	const FBSPvpSensedHero* Me = nullptr;
	for (const FBSPvpSensedHero& H : World.Heroes)
	{
		if (H.Slot == Slot) { Me = &H; }
	}
	if (!Cfg.bLoaded || !Me || Me->bDead || World.bFinished)
	{
		// Mort : on repart de zéro, sinon un bot tué en invasion repartirait envahir dès sa réapparition
		Goal = EBSPvpGoal::Defend;
		Target = FTarget();
		Attacker = -1;
		ThinkIn = 0;
		DodgeIn = 0;
		Burst = 0;
		BreatheUntil = 0;
		Frame.YawRad = Yaw;
		return Frame;
	}
	const FVector2D Pos = Me->At;
	RiposteTicks = Ticks(Cfg.RiposteS, Tps);
	RiposteCooldownTicks = Ticks(Cfg.RiposteCooldownS, Tps);
	--ThinkIn;
	const bool bLost = !Refresh(World, Deb);
	if (ThinkIn <= 0 || bLost)
	{
		ThinkIn = Ticks(Cfg.ThinkEveryS, Tps);
		Think(*Me, World, Deb, Cfg, Tps);
	}

	// Point visé : la cible, sinon le poste de garde. Portée comptée jusqu'au BORD de la cible
	const bool bHasTarget = Target.Kind != ETargetKind::None && Goal != EBSPvpGoal::Retreat;
	const FVector2D AimAt = bHasTarget ? Target.At : GuardPoint(Me->Team, Slot, Deb, Cfg);
	const float Reach = bHasTarget ? Kit.AttackRangeM + Target.RadiusM : 0.f;
	const float Engage = bHasTarget ? Kit.AttackRangeM * Cfg.RangeShare + Target.RadiusM : Cfg.WaypointReach;
	const float Dist = BSPvpBotBrain::Distance(Pos, AimAt);
	const bool bInReach = bHasTarget && Dist <= Reach;
	FVector2D Dir = FVector2D::ZeroVector;
	FVector2D Waypoint = AimAt;
	if (Dist > Engage)
	{
		Waypoint = BSPvpBotBrain::NextWaypoint(Pos, AimAt, Paths, Cfg);
		Dir = BSPvpBotBrain::Steer(Pos, Waypoint, Paths.Obstacles, Cfg.AvoidMargin);
	}
	Dir = Unstick(Pos, Dir, Cfg, bInReach, Tps);
	Frame.bJump = UnstickTicks > 0 && UnstickTicks == Ticks(Cfg.UnstickS, Tps);
	const bool bMoving = Dir.Size() > 0.001;

	if (bHasTarget && Dist <= Reach * Cfg.FaceRangeMult)
	{
		Yaw = BSPvpBotBrain::YawTo(Pos, AimAt, Yaw);
	}
	else if (bMoving)
	{
		Yaw = FMath::Atan2(static_cast<float>(-Dir.X), static_cast<float>(-Dir.Y));
	}
	else if (!bHasTarget)
	{
		Yaw = BSDebordementRules::FacingWallYaw(Me->Team);
	}

	// Le brouillard aveugle le bot comme il aveugle un joueur : il hésite avant chaque coup et voit mal venir les autres
	const bool bFog = World.bFog[BSPvpTeams::Index(Me->Team)] && BSDebordementRules::ZoneOf(Pos, Deb) == BSPvpBotPilotImpl::HomeZone(Me->Team);
	const float Slow = bFog ? Cfg.FogSlow : 1.f;
	const FBSPvpSensedHero* Rival = Target.Kind == ETargetKind::Hero ? BSPvpBotPilotImpl::FindHero(World, Target.Id) : nullptr;
	const bool bBreaker = Rival && Rival->bBreaker;
	if (bBreaker && Tick < BreatheUntil && Dist < Cfg.BreakerClearM)
	{
		// Garde brisée : au troisième coup l'onde part ; il souffle hors de sa portée au lieu de tourner contre lui
		Dir = BSPvpBotBrain::Steer(Pos, Pos - (AimAt - Pos).GetSafeNormal() * 3.0, Paths.Obstacles, Cfg.AvoidMargin);
	}
	else if (bInReach)
	{
		const bool bWorth = Target.Kind == ETargetKind::Boss || Target.Kind == ETargetKind::Hero || MonstersNear >= Cfg.UltimateMinMonsters;
		const bool bBreathing = Target.Kind == ETargetKind::Hero && Tick < BreatheUntil;
		Frame.bAttack = Every(Cfg.AttackEveryS * Slow, Slot, Tps);
		if (Target.Kind == ETargetKind::Hero)
		{
			// Une série, puis un souffle à tourner autour de lui : l'ouverture se lit et se punit
			if (bBreathing)
			{
				Frame.bAttack = false;
				Dir = BSPvpBotBrain::Rotated((AimAt - Pos).GetSafeNormal(), PI * 0.5f * CircleSide);
			}
			else if (Frame.bAttack)
			{
				if (BurstGoal <= 0) { BurstGoal = Cfg.BurstMin + FMath::FloorToInt(Roll(Slot) * static_cast<float>(FMath::Max(Cfg.BurstMax - Cfg.BurstMin + 1, 1))); }
				if (++Burst >= (bBreaker ? FMath::Min(BurstGoal, Cfg.BreakerBurst) : BurstGoal))
				{
					Burst = 0;
					BurstGoal = 0;
					BreatheUntil = Tick + Ticks(FMath::Lerp(Cfg.BreatheMinS, Cfg.BreatheMaxS, Roll(Slot)), Tps);
					CircleSide = Roll(Slot) < 0.5f ? 1.f : -1.f;
				}
			}
		}
		// Le souffle est une vraie ouverture : ni compétence ni ultime
		Frame.bSkill = !bBreathing && Dist <= Kit.SkillRangeM + Target.RadiusM && Every(Cfg.SkillEveryS * Slow, Slot, Tps);
		Frame.bUltimate = !bBreathing && bWorth && Every(Cfg.UltimateEveryS, Slot, Tps);
		// Un gros coup se perd dans l'écorce ou le bouclier : il les use d'abord à l'attaque simple
		if (Rival && (Rival->bBark || Rival->bShield)) { Frame.bSkill = Frame.bUltimate = false; }
	}
	else if (bMoving && BSPvpBotBrain::Distance(Pos, Waypoint) >= Cfg.DashGap)
	{
		Frame.bDash = Every(Cfg.DashEveryS, Slot, Tps);
	}
	if (FVector2D Aside; Dodge(*Me, World, Cfg, bFog, Tps, Aside))
	{
		Dir = Aside;
		Frame.bDash = true;
		Frame.bAttack = Frame.bSkill = Frame.bUltimate = false;
	}
	Frame.Move = Dir;
	Frame.YawRad = Yaw;
	return Frame;
}

void FBSPvpBotPilot::Think(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg, int32 Tps)
{
	++Thinks;
	const EBSPvpZone Home = BSPvpBotPilotImpl::HomeZone(Me.Team);
	int32 Mates = 0;
	int32 Bots = 0;
	int32 FirstBotSlot = -1;
	bool bAllyHomeNow = false;
	bool bEscort = false;
	int32 AllyTarget = -1;
	float EnemyRatio = 0.f;
	for (const FBSPvpSensedHero& H : World.Heroes)
	{
		if (H.Team != Me.Team)
		{
			if (!H.bDead) { EnemyRatio = FMath::Max(EnemyRatio, H.HpRatio); }
			continue;
		}
		++Mates;
		if (H.bBot)
		{
			++Bots;
			if (FirstBotSlot < 0) { FirstBotSlot = H.Slot; }
		}
		if (H.Slot == Me.Slot || H.bDead)
		{
			continue;
		}
		const EBSPvpZone Zone = BSDebordementRules::ZoneOf(H.At, Deb);
		bAllyHomeNow |= Zone == Home;
		bEscort |= !H.bBot && Zone == EBSPvpZone::Centre && World.bBoss;
		if (H.TargetId >= 0) { AllyTarget = H.TargetId; }
	}

	const EBSPvpGoal Prev = Goal;
	Context = FBSPvpBotContext();
	Context.HpRatio = Me.HpRatio;
	Context.bInHome = BSDebordementRules::ZoneOf(Me.At, Deb) == Home;
	Context.HomeDist = Context.bInHome ? 0.f : BSPvpBotBrain::Distance(Me.At, GuardPoint(Me.Team, Me.Slot, Deb, Cfg));
	Context.Pressure = World.Pressure[BSPvpTeams::Index(Me.Team)];
	Context.bBreachOpen = World.bBreachOpen;
	Context.BreachLeftS = World.bBreachOpen ? World.BreachLeftS : 0.f;
	Context.bBossActive = World.bBoss;
	Context.bAnchor = Bots >= 2 && FirstBotSlot == Me.Slot;
	Context.bAllyHome = BSPvpBotBrain::Hold(AllyHome, bAllyHomeNow, Tick, Ticks(Cfg.AllyHomeHoldS, Tps));
	Context.bSolo = Mates <= 1;
	Context.bEscortBoss = bEscort;
	Context.EnemyHpRatio = EnemyRatio;
	Context.PrevGoal = Prev;
	Goal = BSPvpBotBrain::Decide(Context, Cfg);

	const int32 PrevId = Target.Id;
	Target = FTarget();
	switch (Goal)
	{
	case EBSPvpGoal::Boss: Target = BossTarget(Me, World, Cfg); break;
	case EBSPvpGoal::Invade: Target = InvadeTarget(Me, World, Deb, Cfg); break;
	case EBSPvpGoal::Defend: Target = DefendTarget(Me, World, Deb, Cfg, PrevId, AllyTarget); break;
	case EBSPvpGoal::Retreat: break;
	}
}

FBSPvpBotPilot::FTarget FBSPvpBotPilot::BossTarget(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSPvpBotConfig& Cfg) const
{
	FTarget Out;
	const FBSPvpSensedHero* Foe = BSPvpBotPilotImpl::FindHero(World, Attacker);
	if (Foe && !Foe->bDead && Foe->Team != Me.Team && Tick - AttackerTick <= RiposteTicks
		&& BSPvpBotBrain::Distance(Foe->At, Me.At) <= Cfg.RiposteRadius)
	{
		Out.Kind = ETargetKind::Hero;
		Out.Id = Foe->Id;
		Out.At = Foe->At;
		Out.RadiusM = Foe->RadiusM;
	}
	else if (World.bBoss)
	{
		Out.Kind = ETargetKind::Boss;
		Out.Id = World.BossId;
		Out.At = World.BossAt;
		Out.RadiusM = World.BossRadiusM;
	}
	return Out;
}

FBSPvpBotPilot::FTarget FBSPvpBotPilot::InvadeTarget(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg) const
{
	const EBSPvpTeam Foe = BSDebordementRules::Other(Me.Team);
	FTarget Out;
	if (World.FanalId[BSPvpTeams::Index(Foe)] >= 0)
	{
		Out.Kind = ETargetKind::Fanal;
		Out.Id = World.FanalId[BSPvpTeams::Index(Foe)];
		Out.At = BSDebordementRules::FanalPos(Foe, Deb);
		Out.RadiusM = Deb.FanalRadius;
	}
	float BestDist = Cfg.ChaseRadius;
	for (const FBSPvpSensedHero& H : World.Heroes)
	{
		if (H.Team != Foe || H.bDead || BSDebordementRules::ZoneOf(H.At, Deb) != BSPvpBotPilotImpl::HomeZone(Foe))
		{
			continue;
		}
		const float D = BSPvpBotBrain::Distance(H.At, Me.At);
		if (D < BestDist)
		{
			BestDist = D;
			Out.Kind = ETargetKind::Hero;
			Out.Id = H.Id;
			Out.At = H.At;
			Out.RadiusM = H.RadiusM;
		}
	}
	return Out;
}

FBSPvpBotPilot::FTarget FBSPvpBotPilot::DefendTarget(const FBSPvpSensedHero& Me, const FBSPvpSensed& World, const FBSDebordementConfig& Deb, const FBSPvpBotConfig& Cfg, int32 PrevId, int32 AllyTarget)
{
	TArray<FBSPvpBotPrey> Prey;
	TArray<FTarget> Found;
	MonstersNear = 0;
	for (const FBSPvpSensedMonster& M : World.Monsters)
	{
		if (M.Zone != Me.Team)
		{
			continue;
		}
		FBSPvpBotPrey P;
		P.Id = M.Id;
		P.At = M.At;
		P.Type = M.Type;
		P.Weight = M.Weight;
		Prey.Add(P);
		FTarget T;
		T.Kind = ETargetKind::Monster;
		T.Id = M.Id;
		T.At = M.At;
		T.RadiusM = M.RadiusM;
		Found.Add(T);
		if (BSPvpBotBrain::Distance(M.At, Me.At) <= Cfg.UltimateRadius) { ++MonstersNear; }
	}
	if (World.bBreachOpen)
	{
		for (const FBSPvpSensedHero& H : World.Heroes)
		{
			if (H.Team == Me.Team || H.bDead || BSDebordementRules::ZoneOf(H.At, Deb) != BSPvpBotPilotImpl::HomeZone(Me.Team))
			{
				continue;
			}
			FBSPvpBotPrey P;
			P.Id = H.Id;
			P.At = H.At;
			P.Type = TEXT("hero");
			Prey.Add(P);
			FTarget T;
			T.Kind = ETargetKind::Hero;
			T.Id = H.Id;
			T.At = H.At;
			T.RadiusM = H.RadiusM;
			Found.Add(T);
		}
	}
	const int32 Best = BSPvpBotBrain::PickMonster(Prey, BSDebordementRules::FanalPos(Me.Team, Deb), Me.At, PrevId, Cfg, AllyTarget);
	return Found.IsValidIndex(Best) ? Found[Best] : FTarget();
}

FVector2D FBSPvpBotPilot::Unstick(const FVector2D& Pos, const FVector2D& Dir, const FBSPvpBotConfig& Cfg, bool bInReach, int32 Tps)
{
	const bool bMoving = Dir.Size() > 0.001;
	if (bInReach || (!bMoving && UnstickTicks <= 0))
	{
		// Au contact de sa cible, un bot qui n'avance plus n'est pas bloqué : il frappe
		if (bInReach) { UnstickTicks = 0; }
		StuckTicks = 0;
		StuckFrom = Pos;
		return Dir;
	}
	if (UnstickTicks > 0)
	{
		--UnstickTicks;
		StuckTicks = 0;
		StuckFrom = Pos;
		if (!bMoving)
		{
			return Dir;
		}
		const FVector2D Aside = BSPvpBotBrain::Rotated(Dir, PI * 0.5f * UnstickSide);
		return FVector2D(Aside.X + Dir.X * 0.3, Aside.Y + Dir.Y * 0.3).GetSafeNormal();
	}
	if (++StuckTicks >= Ticks(Cfg.StuckS, Tps))
	{
		if (BSPvpBotBrain::Distance(Pos, StuckFrom) < Cfg.StuckDist)
		{
			UnstickTicks = Ticks(Cfg.UnstickS, Tps);
			UnstickSide = -UnstickSide;
		}
		StuckTicks = 0;
		StuckFrom = Pos;
	}
	return Dir;
}
