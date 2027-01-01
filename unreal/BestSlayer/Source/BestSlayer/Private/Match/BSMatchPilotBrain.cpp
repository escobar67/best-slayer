#include "Match/BSMatchPilotBrain.h"

namespace
{
	/** Cadences des appuis (s) : celles d'un joueur, pas d'une machine. */
	constexpr float MatchPilotTapS = 0.18f;
	constexpr float MatchPilotDodgeS = 0.9f;
	constexpr float MatchPilotPressS = 0.5f;
	/** Un ennemi au-delà de cette distance laisse le temps d'aller à un événement ; au-delà de l'attente, il y va quand même. */
	constexpr double MatchPilotCalmM = 7.0;
	constexpr float MatchPilotGoalWaitS = 10.f;
	/** Avance (m) du boss dans le choix de la cible. */
	constexpr double MatchPilotBossPullM = 6.0;

	FVector2D MatchPilotAdd(const FVector2D& A, const FVector2D& B, double Share) { return FVector2D(A.X + B.X * Share, A.Y + B.Y * Share); }
	FVector2D MatchPilotSide(const FVector2D& Dir) { return FVector2D(-Dir.Y, Dir.X); }
	double MatchPilotGap(const FBSPilotFoe& Foe, const FVector2D& Me) { return (Foe.At - Me).Size() - Foe.RadiusM; }
}

bool FBSPilotZone::Holds(const FVector2D& Point, float MarginM) const
{
	const FVector2D To = Point - Center;
	switch (Shape)
	{
	case EShape::Corridor:
	{
		const double Along = FVector2D::DotProduct(To, Direction);
		const double Across = FVector2D::DotProduct(To, MatchPilotSide(Direction));
		return Along > -MarginM && Along < A + MarginM && FMath::Abs(Across) < B * 0.5 + MarginM;
	}
	case EShape::Annulus: return To.Size() > A - MarginM && To.Size() < B + MarginM;
	default: return To.Size() < A + MarginM;
	}
}

FVector2D FBSPilotZone::WayOut(const FVector2D& Point) const
{
	const FVector2D To = Point - Center;
	const FVector2D Away = To.Size() < 0.05 ? FVector2D(1.0, 0.0) : To.GetSafeNormal();
	switch (Shape)
	{
	case EShape::Corridor:
	{
		const FVector2D Across = MatchPilotSide(Direction);
		return Across * (FVector2D::DotProduct(To, Across) >= 0.0 ? 1.0 : -1.0);
	}
	case EShape::Annulus: return To.Size() - A < B - To.Size() ? Away * -1.0 : Away;
	default: return Away;
	}
}

FBSPilotStyle FBSPilotStyle::Of(const FString& HeroId)
{
	FBSPilotStyle Out;
	if (HeroId == TEXT("severe"))
	{
		// Tireuse : elle garde ses distances sans sortir de sa portée (croissants 7 m, compétence 4,7 m plus son rayon)
		Out.KeepM = 4.5f;
		Out.AttackM = 6.5f;
		Out.SkillM = 6.f;
		Out.HoldS = 1.4f;
		Out.HoldEveryS = 5.f;
	}
	else if (HeroId == TEXT("demain_9"))
	{
		Out.KeepM = 1.4f;
		Out.HoldS = 0.9f;
	}
	else if (HeroId == TEXT("breche"))
	{
		Out.KeepM = 2.2f;
		Out.AttackM = 4.f;
		Out.HoldS = 1.1f;
		Out.HoldEveryS = 7.f;
	}
	return Out;
}

const FBSPilotFoe* FBSMatchPilotBrain::Choose(const FBSPilotView& View)
{
	const FBSPilotFoe* Best = nullptr;
	const FBSPilotFoe* Kept = nullptr;
	// Un joueur garde le boss à l'image ; il ne s'en détourne que pour un ennemi sur lui
	const auto Weigh = [&View](const FBSPilotFoe& Foe) { return MatchPilotGap(Foe, View.Me) - (Foe.bBoss ? MatchPilotBossPullM : 0.0); };
	for (const FBSPilotFoe& Foe : View.Foes)
	{
		if (Foe.Id == Target) { Kept = &Foe; }
		if (!Best || Weigh(Foe) < Weigh(*Best)) { Best = &Foe; }
	}
	// Garde sa cible tant qu'une autre n'est pas nettement plus près : la caméra ne saute pas de l'une à l'autre
	if (Kept && Weigh(*Kept) < Weigh(*Best) + 1.5) { Best = Kept; }
	Target = Best ? Best->Id : 0;
	return Best;
}

bool FBSMatchPilotBrain::Unstick(const FBSPilotView& View, bool bWantsMove)
{
	if (!bWantsMove || (View.Me - StuckAt).Size() > 0.5)
	{
		StuckAt = View.Me;
		StuckClock = 0.f;
		return false;
	}
	StuckClock += View.Dt;
	if (StuckClock < 0.8f)
	{
		return false;
	}
	StuckClock = 0.f;
	Side = -Side;
	DetourLeft = 0.7f;
	return true;
}

FBSPilotOrder FBSMatchPilotBrain::Think(const FBSPilotView& View)
{
	FBSPilotOrder Out;
	const auto Run = [&View](float& Left) { Left = FMath::Max(Left - View.Dt, 0.f); return Left <= 0.f; };
	const bool bTap = Run(AttackLeft);
	const bool bMayDodge = Run(DashLeft) && View.bDashReady;
	const bool bMaySkill = Run(SkillLeft) && View.bSkillReady;
	const bool bMayUltimate = Run(UltimateLeft) && View.Ultimate >= 1.f;
	const bool bMayInteract = Run(InteractLeft);
	const bool bMayJump = Run(JumpLeft);
	const bool bDetour = !Run(DetourLeft);
	if (Run(SideLeft))
	{
		Side = -Side;
		SideLeft = 2.2f;
	}
	if (View.bDead)
	{
		Target = 0;
		return Out;
	}
	if (View.bPrompt && bMayInteract)
	{
		Out.bInteract = true;
		InteractLeft = 1.f;
	}

	const FBSPilotFoe* Foe = Choose(View);
	GoalWait = View.bGoal ? GoalWait + View.Dt : 0.f;
	const double Gap = Foe ? MatchPilotGap(*Foe, View.Me) : 1e6;
	const bool bToGoal = View.bGoal && (Gap > MatchPilotCalmM || GoalWait > MatchPilotGoalWaitS);

	FVector2D Heading = FVector2D(0.0, 0.0);
	if (Foe)
	{
		const FVector2D To = Foe->At - View.Me;
		const FVector2D Dir = To.Size() < 0.05 ? FVector2D(1.0, 0.0) : To.GetSafeNormal();
		const FVector2D Around = MatchPilotSide(Dir) * Side;
		Out.bLook = true;
		Out.LookAt = Foe->At;
		Out.TargetId = Foe->Id;
		if (Gap > Style.KeepM + 1.0) { Heading = Dir; }
		else if (Gap < Style.KeepM - 1.5) { Heading = MatchPilotAdd(Around * 0.5, Dir, -1.0).GetSafeNormal(); }
		else { Heading = Around * 0.8; } // tourne autour de sa cible : les captures montrent le corps en mouvement

		const bool bReach = Gap <= Style.AttackM;
		if (bReach)
		{
			HoldClock += View.Dt;
			if (HoldClock > Style.HoldEveryS + Style.HoldS) { HoldClock = 0.f; }
			Out.bHold = Style.HoldS > 0.f && HoldClock > Style.HoldEveryS;
			if (bTap && !Out.bHold)
			{
				Out.bAttack = true;
				AttackLeft = MatchPilotTapS;
			}
			if (bMayJump)
			{
				// Saut puis attaque en l'air : estoc plongeant, piqué, marteau
				Out.bJump = true;
				JumpLeft = 9.f;
				AttackLeft = 0.3f;
			}
		}
		if (bMaySkill && Gap <= Style.SkillM)
		{
			Out.bSkill = true;
			SkillLeft = MatchPilotPressS;
		}
		int32 Near = 0;
		bool bBossNear = false;
		for (const FBSPilotFoe& F : View.Foes)
		{
			const double G = MatchPilotGap(F, View.Me);
			Near += G < 8.0 ? 1 : 0;
			bBossNear = bBossNear || (F.bBoss && G < 12.0);
		}
		if (bMayUltimate && (bBossNear || Near >= 3))
		{
			Out.bUltimate = true;
			UltimateLeft = MatchPilotPressS;
		}
	}
	if (bToGoal)
	{
		const FVector2D To = View.Goal - View.Me;
		Heading = To.Size() < 1.2 ? FVector2D() : To.GetSafeNormal();
		if (!Foe || Gap > Style.AttackM)
		{
			Out.bLook = true;
			Out.LookAt = View.Goal;
		}
	}

	// Dangers : sortir de la zone au sol d'abord, puis esquiver le coup qui se prépare tout près
	bool bEscape = false;
	for (const FBSPilotZone& Zone : View.Zones)
	{
		if (Zone.Holds(View.Me, 0.5f))
		{
			Heading = Zone.WayOut(View.Me);
			bEscape = true;
			if (Zone.Progress > 0.55f && bMayDodge) { Out.bDash = true; }
			break;
		}
	}
	if (!bEscape && Foe && bMayDodge)
	{
		bool bThreat = View.bHurt;
		for (const FBSPilotFoe& F : View.Foes)
		{
			bThreat = bThreat || (F.bWinding && MatchPilotGap(F, View.Me) < (F.bBoss ? 4.0 : 2.2));
		}
		if (bThreat)
		{
			Heading = MatchPilotSide((Foe->At - View.Me).GetSafeNormal()) * Side;
			Out.bDash = true;
		}
	}
	if (Out.bDash) { DashLeft = MatchPilotDodgeS; }

	// Bord de l'arène : revenir vers le centre plutôt que glisser le long du mur
	const FVector2D FromCenter = View.Me - View.Center;
	// Boss resté au bord : un joueur va l'y chercher. Repoussé vers le centre, le pilote restait hors de portée jusqu'à la fin du temps
	double Edge = View.HalfSizeM - 2.0;
	if (Foe && Foe->bBoss)
	{
		const FVector2D There = Foe->At - View.Center;
		Edge = FMath::Max(Edge, FMath::Max(FMath::Abs(There.X), FMath::Abs(There.Y)) + 1.0);
	}
	if (FMath::Max(FMath::Abs(FromCenter.X), FMath::Abs(FromCenter.Y)) > Edge)
	{
		Heading = MatchPilotAdd(Heading, FromCenter.GetSafeNormal(), -1.2).GetSafeNormal();
	}
	if (Unstick(View, Heading.Size() > 0.3)) { Out.bJump = true; }
	if (bDetour && !bEscape) { Heading = MatchPilotAdd(Heading * 0.4, MatchPilotSide(Heading.GetSafeNormal()), Side).GetSafeNormal(); }
	Out.Move = Heading;
	return Out;
}
