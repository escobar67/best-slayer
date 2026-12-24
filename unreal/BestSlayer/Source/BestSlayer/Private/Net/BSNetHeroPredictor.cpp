#include "Net/BSNetHeroPredictor.h"
#include "Net/BSNetConfig.h"

namespace BSNetPredictorImpl
{
	int32 PosMod(int32 V, int32 M) { return ((V % M) + M) % M; }

	void Configure(FBSNetPrediction& P, const FBSNetConfig& C)
	{
		P.DeadzoneM = C.DeadzoneM;
		P.SmoothMaxM = C.SmoothMaxM;
		P.KnockbackSmoothMaxM = C.KnockbackSmoothMaxM;
		P.BufferTarget = C.BufferTarget;
		P.DilationGain = C.DilationGain;
		P.DilationMax = C.DilationMax;
	}
}

FBSNetHeroPredictor::FBSNetHeroPredictor(IBSNetPredictedHero& InHero, const FBSNetConfig& Config) : Hero(InHero), SmoothKeep(Config.SmoothKeep)
{
	BSNetPredictorImpl::Configure(Prediction, Config);
}

void FBSNetHeroPredictor::Restart()
{
	const FBSNetPrediction Old = Prediction;
	Prediction = FBSNetPrediction();
	Prediction.DeadzoneM = Old.DeadzoneM;
	Prediction.SmoothMaxM = Old.SmoothMaxM;
	Prediction.KnockbackSmoothMaxM = Old.KnockbackSmoothMaxM;
	Prediction.BufferTarget = Old.BufferTarget;
	Prediction.DilationGain = Old.DilationGain;
	Prediction.DilationMax = Old.DilationMax;
	Prediction.Ghost = Old.Ghost;
	Prediction.Counters = Old.Counters;
	Acks.Reset();
	ComboShift = 0;
	Budget = 0.5;
	Shown = FVector::ZeroVector;
}

TArray<FBSNetInputFrame> FBSNetHeroPredictor::Tick()
{
	ApplyAcks();
	Budget += Prediction.Dilation;
	const int32 Steps = FMath::Clamp(static_cast<int32>(Budget), 0, 2);
	Budget -= static_cast<double>(Steps);
	TArray<FBSNetInputFrame> Played;
	for (int32 I = 0; I < Steps; ++I)
	{
		++SimTick;
		FBSNetInputFrame Frame = Hero.ReadInput(SimTick);
		Frame.Tick = SimTick;
		Frame = BSNetInputCodec::AsReceived(Frame);   // l'invité simule exactement ce que l'hôte lira
		FBSNetPredictedStep Step;
		Hero.StepOnce(Frame, Step);
		SettleCombo();
		Step.Tick = SimTick;
		Step.Combo = ComboAsHost();
		Prediction.Record(Step);
		Played.Add(Frame);
	}
	Shown = FBSNetPrediction::DecayOffset(Shown, SmoothKeep);
	return Played;
}

void FBSNetHeroPredictor::ApplyAcks()
{
	const TArray<FBSNetAck> Todo = Acks;
	Acks.Reset();
	for (const FBSNetAck& Ack : Todo)
	{
		Prediction.OnDepth(Ack.Depth, Ack.Starved);
		Hero.ReadMotion(Prediction.Gravity, Prediction.LockDecelFloor, Prediction.LockDecelAir);
		const FBSNetCorrection C = Prediction.Reconcile(Ack, Hero.Position());
		ResyncDiscrete(Ack);
		Hero.HearStagger(Ack, C.Stagger <= 0);
		if (!C.bApply)
		{
			continue;
		}
		Hero.SetPosition(C.Pos);
		if (C.Stagger > 0)
		{
			Hero.SetStagger(C.Stagger);
			Hero.SetVelocity(C.Vel);
		}
		else if (C.bCarried)
		{
			Hero.SetVelocity(C.Vel);
			if (C.Vel.Y > 0.0)
			{
				Hero.StopDive();
			}
		}
		Shown = C.bSnap ? FVector::ZeroVector : Shown - C.Move;
	}
}

void FBSNetHeroPredictor::ResyncDiscrete(const FBSNetAck& Ack)
{
	const FBSNetPredictedStep* Found = Prediction.StepAt(Ack.Tick);
	if (Found == nullptr)
	{
		return;
	}
	const FBSNetPredictedStep Then = *Found;
	const int32 Count = Hero.ComboCount();
	int32 ComboDelta = 0;
	if (Count > 0 && Ack.Combo != Then.Combo)
	{
		// −1 (aucun coup) se lit comme le dernier du combo : dans les deux cas, le suivant est le premier
		ComboDelta = BSNetPredictorImpl::PosMod(BSNetPredictorImpl::PosMod(Ack.Combo, Count) - BSNetPredictorImpl::PosMod(Then.Combo, Count), Count);
		if (ComboDelta != 0)
		{
			ComboShift = BSNetPredictorImpl::PosMod(ComboShift + ComboDelta, Count);
			SettleCombo();
		}
	}
	const int32 DashDelta = Ack.DashCd - Then.DashCd;
	const int32 SkillDelta = Ack.SkillCd - Then.SkillCd;
	const int32 LockDelta = Ack.Lock - Then.Lock;
	if (DashDelta != 0)
	{
		Hero.ShiftDash(DashDelta);
	}
	if (SkillDelta != 0)
	{
		Hero.ShiftSkill(SkillDelta);
	}
	if (LockDelta != 0)
	{
		if (Ack.Lock > 0)
		{
			Hero.SetStrikeConnected((Ack.Flags & FBSNetAck::Connected) != 0);
		}
		Hero.ShiftLock(LockDelta);
	}
	// Vidée ici depuis ce tick (Trempe, rythme cassé) : l'écart portait sur une chaleur déjà dépensée
	const int32 HeatDelta = Hero.HeatSpills() == Then.HeatSpills ? Ack.Heat - Then.Heat : 0;
	if (HeatDelta != 0)
	{
		Hero.ShiftHeat(HeatDelta);
	}
	if (ComboDelta != 0 || DashDelta != 0 || SkillDelta != 0 || LockDelta != 0 || HeatDelta != 0)
	{
		Prediction.ShiftDiscrete(Ack.Tick, ComboDelta, Count, DashDelta, SkillDelta, LockDelta, HeatDelta, Hero.HeatMax());
	}
	if (Ack.UltWindup >= 0 && Then.UltWindup == -1 && Hero.UltWindup() < 0 && !Hero.IsDead())
	{
		Hero.BeginUlt(FMath::Max(Ack.UltWindup - static_cast<int32>(SimTick - Ack.Tick), 0));
		Prediction.MarkUlt(Ack.Tick);
	}
	else if (Ack.UltWindup < 0 && Then.UltWindup >= 0 && Hero.UltWindup() >= 0)
	{
		Hero.CancelUlt();
		Prediction.MarkUlt(Ack.Tick);
	}
}

void FBSNetHeroPredictor::SettleCombo()
{
	const int32 Count = Hero.ComboCount();
	if (ComboShift == 0 || Count <= 0 || Hero.IsAttacking())
	{
		return;
	}
	Hero.SetCombo(BSNetPredictorImpl::PosMod(BSNetPredictorImpl::PosMod(Hero.Combo(), Count) + ComboShift, Count));
	ComboShift = 0;
}

int32 FBSNetHeroPredictor::ComboAsHost() const
{
	const int32 Count = Hero.ComboCount();
	const int32 Step = Hero.Combo();
	return ComboShift == 0 || Count <= 0 ? Step : BSNetPredictorImpl::PosMod(BSNetPredictorImpl::PosMod(Step, Count) + ComboShift, Count);
}

bool FBSNetHeroPredictor::Contact(const FVector& From, const FVector& To, double Radius, const FVector& EnemyFeet, const FVector& EnemyVel,
	const FBSNetConfig& Config)
{
	const double Ahead = static_cast<double>(Config.ContactLookaheadS);
	const FVector Center = EnemyFeet + FVector(EnemyVel.X * Ahead, 0.9, EnemyVel.Z * Ahead);
	const FVector Path = To - From;
	const double Size2 = Path.SizeSquared();
	const double T = Size2 > 1.0e-12 ? FMath::Clamp(FVector::DotProduct(Center - From, Path) / Size2, 0.0, 1.0) : 0.0;
	return (Center - (From + Path * T)).Size() <= Radius + static_cast<double>(Config.ContactMarginM);
}
