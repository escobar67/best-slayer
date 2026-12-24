#include "Net/BSNetPrediction.h"
#include "Net/BSNetTime.h"
#include "Net/BSNetWire.h"

TArray<uint8> FBSNetAck::Encode() const
{
	FBSNetWriter W;
	W.U32(Tick);
	W.Vec(Pos);
	W.Vec(Vel);
	W.U8(FMath::Clamp(Stagger, 0, 255));
	W.U8(Flags);
	W.U8(BSNetWire::RoundAway(FMath::Clamp(Depth * 10.0, 0.0, 255.0)));
	W.U8(FMath::Clamp(Starved, 0, 255));
	W.U8(FMath::Clamp(Combo + 1, 0, 255));
	W.U8(FMath::Clamp(DashCd, 0, 255));
	W.U16(FMath::Clamp(SkillCd, 0, 65535));
	W.U8(FMath::Clamp(Lock, 0, 255));
	W.U8(UltWindup < 0 ? 0 : FMath::Clamp(UltWindup + 1, 1, 255));
	if (Heat > 0) { W.U8(FMath::Min(Heat, 255)); }
	return W.Bytes;
}

bool FBSNetAck::Decode(const TArray<uint8>& InBytes)
{
	if (InBytes.Num() != Bytes && InBytes.Num() != Bytes + 1)
	{
		return false;
	}
	FBSNetReader R(InBytes);
	FBSNetAck A;
	A.Tick = R.U32();
	A.Pos = R.Vec();
	A.Vel = R.Vec();
	A.Stagger = R.U8();
	A.Flags = R.U8();
	A.Depth = static_cast<double>(R.U8()) / 10.0;
	A.Starved = R.U8();
	A.Combo = R.U8() - 1;
	A.DashCd = R.U8();
	A.SkillCd = R.U16();
	A.Lock = R.U8();
	A.UltWindup = R.U8() - 1;
	A.Heat = InBytes.Num() > Bytes ? R.U8() : 0;
	if (!R.Done())
	{
		return false;
	}
	*this = A;
	return true;
}

namespace BSNetPredictionMath
{
	/** Vitesse horizontale freinée de Decel, verticale sous la gravité (ou gardée au sol). */
	static FVector Slowed(const FVector& V, double Decel, double Gravity, bool bOnFloor)
	{
		const double Speed = FMath::Sqrt(V.X * V.X + V.Z * V.Z);
		const double Left = Speed - Decel * FBSNetPrediction::Dt;
		const double Scale = Speed > 0.0 && Left > 0.0 ? Left / Speed : 0.0;
		return FVector(V.X * Scale, bOnFloor ? V.Y : V.Y - Gravity * FBSNetPrediction::Dt, V.Z * Scale);
	}

	static int32 PosModInt(int32 V, int32 M)
	{
		const int32 R = V % M;
		return R < 0 ? R + M : R;
	}
}

void FBSNetPrediction::Record(const FBSNetPredictedStep& Step)
{
	History.Add(Step);
	if (History.Num() > HistoryMax)
	{
		History.RemoveAt(0);
	}
}

const FBSNetPredictedStep* FBSNetPrediction::StepAt(uint32 Tick) const
{
	for (const FBSNetPredictedStep& S : History)
	{
		if (S.Tick == Tick)
		{
			return &S;
		}
	}
	return nullptr;
}

void FBSNetPrediction::ShiftDiscrete(uint32 Tick, int32 ComboDelta, int32 ComboLen, int32 DashDelta, int32 SkillDelta, int32 LockDelta, int32 HeatDelta, int32 HeatMax)
{
	for (FBSNetPredictedStep& S : History)
	{
		if (S.Tick < Tick)
		{
			continue;
		}
		if (ComboDelta != 0 && ComboLen > 0)
		{
			S.Combo = BSNetPredictionMath::PosModInt(BSNetPredictionMath::PosModInt(S.Combo, ComboLen) + ComboDelta, ComboLen);
		}
		S.DashCd = FMath::Max(S.DashCd + DashDelta, 0);
		S.SkillCd = FMath::Max(S.SkillCd + SkillDelta, 0);
		S.Lock = FMath::Max(S.Lock + LockDelta, 0);
		if (HeatDelta != 0) { S.Heat = FMath::Clamp(S.Heat + HeatDelta, 0, HeatMax); }
	}
}

void FBSNetPrediction::MarkUlt(uint32 Tick)
{
	for (FBSNetPredictedStep& S : History)
	{
		if (S.Tick >= Tick)
		{
			S.UltWindup = -2;
		}
	}
}

FBSNetCorrection FBSNetPrediction::Reconcile(const FBSNetAck& Ack, const FVector& Current)
{
	FBSNetCorrection Out;
	++Counters.Acks;
	while (History.Num() > 0 && History[0].Tick < Ack.Tick)
	{
		History.RemoveAt(0);
	}
	if (History.Num() == 0 || History[0].Tick != Ack.Tick)
	{
		++Counters.Unmatched;
		return Out;
	}
	const FVector Error = Ack.Pos - History[0].Pos;
	const double ErrorM = Error.Size();
	const bool bDead = (Ack.Flags & FBSNetAck::DeadHero) != 0;
	const bool bFirst = !bAligned || (bLastDead && !bDead);   // départ ou réapparition : un saut voulu
	bAligned = true;
	bLastDead = bDead;
	if (!bFirst)
	{
		Counters.ErrorSum += ErrorM;
		++Counters.ErrorCount;
		Counters.ErrorMax = FMath::Max(Counters.ErrorMax, ErrorM);
	}
	History[0].Pos = Ack.Pos;
	int32 Stagger = Ack.Stagger;
	const bool bKnocked = Stagger > 0;
	int32 Lock = Ack.Lock > History[0].Lock ? Ack.Lock : 0;   // blocage que l'invité n'avait pas
	bool bCarry = FMath::Abs(Ack.Vel.Y - History[0].VelOut.Y) > VerticalCarryMin;
	const bool bCarried = bCarry;
	Out.Error = Error;
	if (ErrorM < DeadzoneM && !bKnocked && Lock <= 0 && !bCarry)
	{
		if (ErrorM < 0.0005)
		{
			return Out;
		}
		for (int32 I = 1; I < History.Num(); ++I)   // petit reste : décalé sans rejeu, sinon il resterait toujours
		{
			History[I].Pos += Error;
		}
		Out.bApply = true;
		Out.Pos = Current + Error;
		Out.Vel = Ack.Vel;
		Out.Move = Error;
		return Out;
	}
	++Counters.Replays;
	FVector P = Ack.Pos;
	FVector V = Ack.Vel;
	bool bOnFloor = (Ack.Flags & FBSNetAck::Floor) != 0;
	if (Ghost)
	{
		Ghost->Place(P, bOnFloor);
	}
	for (int32 I = 1; I < History.Num(); ++I)
	{
		FBSNetPredictedStep& S = History[I];
		FVector VelIn = S.VelIn;
		Stagger = FMath::Max(Stagger - 1, 0);
		Lock = FMath::Max(Lock - 1, 0);
		if (Stagger > 0)
		{
			VelIn = BSNetPredictionMath::Slowed(V, KnockbackDecel, Gravity, bOnFloor);
		}
		else if (Lock > 0)
		{
			VelIn = BSNetPredictionMath::Slowed(V, bOnFloor ? LockDecelFloor : LockDecelAir, Gravity, bOnFloor);
		}
		else if (bCarry && !bOnFloor)
		{
			VelIn = FVector(V.X, V.Y - Gravity * Dt, V.Z);
			S.VelIn = VelIn;   // gardée : l'accusé suivant rejoue ce tick avec la même vitesse
		}
		else if (bCarry)
		{
			bCarry = false;
		}
		if (Ghost)
		{
			Ghost->Step(S.Pre, VelIn, S.Post, static_cast<float>(Dt), P, V, bOnFloor);
		}
		else
		{
			P = P + S.Pre + VelIn * Dt + S.Post;
			V = VelIn;
		}
		S.Pos = P;
		S.VelOut = V;
	}
	Out.bApply = true;
	Out.Pos = P;
	Out.Vel = V;
	Out.Stagger = Stagger;
	Out.Move = P - Current;
	Out.Replayed = History.Num() - 1;
	Out.bCarried = bCarried;
	const double MoveM = Out.Move.Size();
	Out.bSnap = MoveM > (bKnocked || bCarried ? KnockbackSmoothMaxM : SmoothMaxM);
	if (bFirst)
	{
		++Counters.Aligned;
	}
	else if ((bKnocked || bCarried) && MoveM > SmoothMaxM)
	{
		++Counters.Knockbacks;
	}
	else if (Out.bSnap)
	{
		++Counters.Snaps;
	}
	else if (MoveM > 0.02)
	{
		++Counters.Smooth;
	}
	return Out;
}

double FBSNetPrediction::OnDepth(double Depth, int32 Starved)
{
	Counters.Starved += Starved;
	Dilation = FBSNetClock::DilationFor((BufferTarget - Depth) * DilationGain, DilationMax);
	return Dilation;
}

FVector FBSNetPrediction::DecayOffset(const FVector& Offset, double Keep)
{
	const FVector Left = Offset * FMath::Clamp(Keep, 0.0, 1.0);
	return Left.Size() < 0.001 ? FVector::ZeroVector : Left;
}
