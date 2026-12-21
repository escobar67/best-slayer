#include "Animation/BSCrowdVariety.h"

#include "Animation/BSAnimTypes.h"
#include "Presentation/BSClipRules.h"

namespace
{
	/** Rang du clip dans crowd_variety.gd > RATE_CLIPS (idle, move, hit, death), −1 sinon. */
	int32 CrowdRateClipIndex(const FString& Clip)
	{
		const char* const Names[] = {"idle", "move", "hit", "death"};
		for (int32 I = 0; I < 4; ++I)
		{
			if (Clip == FString(Names[I]))
			{
				return I;
			}
		}
		return -1;
	}

	/** Rang dans LOOP_CLIPS (idle, move), −1 sinon. */
	int32 CrowdLoopClipIndex(const FString& Clip)
	{
		return Clip == FString("idle") ? 0 : (Clip == FString("move") ? 1 : -1);
	}

	/** Produit d'entiers 64 bits qui reboucle comme les entiers de GDScript (complément à deux). */
	int64 CrowdWrapMul(int64 A, int64 B)
	{
		return static_cast<int64>(static_cast<uint64>(A) * static_cast<uint64>(B));
	}
}

float BSCrowdVariety::Unit(int64 Id, int64 Salt)
{
	// crowd_variety.gd > unit : décalages arithmétiques sur entiers signés 64 bits, comme GDScript
	int64 H = CrowdWrapMul(Id, 73856093) ^ CrowdWrapMul(Salt, 19349663) ^ static_cast<int64>(0x5bd1e995);
	H = CrowdWrapMul(H ^ (H >> 13), 0x27d4eb2d);
	H = H ^ (H >> 15);
	return static_cast<float>(H & 0xFFFFFF) / static_cast<float>(0x1000000);
}

float BSCrowdVariety::Signed(int64 Id, int64 Salt)
{
	return Unit(Id, Salt) * 2.f - 1.f;
}

float BSCrowdVariety::RateMult(const FBSCrowdVarietyConfig& Cfg, int64 Id, const FString& Clip)
{
	const int32 Index = CrowdRateClipIndex(Clip);
	if (!Cfg.bEnabled || Index < 0)
	{
		return 1.f;
	}
	const float J = FMath::Clamp(Cfg.RateJitter, 0.f, 0.3f);
	return 1.f + Signed(Id, 11 + Index) * J;
}

float BSCrowdVariety::LoopStart(const FBSCrowdVarietyConfig& Cfg, int64 Id, const FString& Clip, float Length)
{
	const int32 Index = CrowdLoopClipIndex(Clip);
	if (!Cfg.bEnabled || Index < 0 || Length <= 0.f || !Cfg.bPhaseOffset)
	{
		return 0.f;
	}
	return Unit(Id, 31 + Index) * Length;
}

FBSStrikeStyle BSCrowdVariety::StrikeStyle(const FBSCrowdVarietyConfig& Cfg, int64 Id)
{
	FBSStrikeStyle S;
	if (!Cfg.bEnabled || !Cfg.bStrike)
	{
		return S;
	}
	S.Side = Unit(Id, 71) < 0.5f ? 1.f : -1.f;
	S.Twist = FMath::DegreesToRadians(BSAnimMath::Lerp(Cfg.TwistMinDeg, Cfg.TwistMaxDeg, Unit(Id, 73)));
	S.Depth = BSAnimMath::Lerp(Cfg.DepthMin, Cfg.DepthMax, Unit(Id, 79));
	return S;
}

float BSCrowdVariety::StrikeYaw(const FBSStrikeStyle& Style, const FBSCrowdVarietyConfig& Cfg, int32 Phase, float T)
{
	const float Tw = Style.Twist * Style.Side;
	if (Tw == 0.f)
	{
		return 0.f;
	}
	const float U = FMath::Clamp(T, 0.f, 1.f);
	switch (Phase)
	{
	case BSClipRules::EnemyWindup:
		return Tw * U * U;
	case BSClipRules::EnemyActive:
		return -Tw * Cfg.FollowThrough;
	case BSClipRules::EnemyRecover:
		return -Tw * Cfg.FollowThrough * (1.f - U);
	default:
		return 0.f;
	}
}

FBSFlinchKick BSCrowdVariety::FlinchKick(const FBSCrowdVarietyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bTelegraph)
{
	FBSFlinchKick K;
	if (!Cfg.bEnabled || !Cfg.bFlinch)
	{
		return K;
	}
	FVector P(PushLocal.X, 0.0, PushLocal.Z);
	if (P.SizeSquared() < 0.0001)
	{
		P = FVector(0.0, 0.0, 1.0);   // coup sans origine connue : de face
	}
	P = P.GetSafeNormal();
	float Kick = bHeavy ? Cfg.HeavyKick : Cfg.Kick;
	if (bTelegraph)
	{
		Kick *= Cfg.TelegraphMult;
	}
	// Tangage + : le haut du corps part vers +Z (l'arrière) ; roulis + : vers −X (la gauche)
	K.Spin = FVector2D(P.Z * Kick, -P.X * Kick);
	if (bHeavy && !bTelegraph)
	{
		K.Step = P * Cfg.HeavyStepM;
	}
	K.bSoft = bHeavy && !bTelegraph;
	return K;
}

void BSCrowdVariety::FlinchStep(const FBSCrowdVarietyConfig& Cfg, FVector2D& X, FVector2D& V, float Dt, bool bSoft)
{
	const float K = bSoft ? Cfg.HeavyStiffness : Cfg.Stiffness;
	const float C = 2.f * FMath::Sqrt(FMath::Max(K, 0.f)) * Cfg.Damping;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Dt / (1.f / 120.f)));
	const double H = static_cast<double>(Dt) / Steps;
	for (int32 I = 0; I < Steps; ++I)
	{
		V.X += (-K * X.X - C * V.X) * H;
		V.Y += (-K * X.Y - C * V.Y) * H;
		X.X += V.X * H;
		X.Y += V.Y * H;
	}
	const double Lim = FMath::DegreesToRadians(Cfg.MaxDeg);
	X.X = FMath::Clamp(X.X, -Lim, Lim);
	X.Y = FMath::Clamp(X.Y, -Lim, Lim);
}

FBSWeightPose BSAttackWeight::Pose(int32 Phase, float T, const FBSAttackWeightConfig& Cfg)
{
	FBSWeightPose P;
	const float U = FMath::Clamp(T, 0.f, 1.f);
	const float Back = FMath::DegreesToRadians(Cfg.LeanBackDeg);
	const float Fwd = FMath::DegreesToRadians(Cfg.StrikeLeanDeg);
	switch (Phase)
	{
	case BSClipRules::EnemyWindup:
	{
		// Montée lente puis armement serré en fin de préparation (le gros du geste à la fin)
		const float K = U * U;
		P.Lean = -Back * K;
		P.Crouch = Cfg.CrouchM * K;
		P.Tremble = Cfg.WindupTremble * K;
		break;
	}
	case BSClipRules::EnemyActive:
		P.Lean = Fwd;
		P.Crouch = Cfg.CrouchM * 0.3f;
		break;
	case BSClipRules::EnemyRecover:
	{
		// Déséquilibre tenu un instant (part RecoverHold de la récupération), puis retour en douceur
		const float Hold = FMath::Clamp(Cfg.RecoverHold, 0.f, 0.95f);
		const float R = U <= Hold ? 0.f : (U - Hold) / (1.f - Hold);
		const float K = 1.f - (1.f - (1.f - R) * (1.f - R));
		P.Lean = Fwd * Cfg.RecoverLean * K;
		P.Crouch = Cfg.CrouchM * 0.3f * K;
		break;
	}
	default:
		break;
	}
	return P;
}

float BSAttackWeight::RecoverRate(const FBSAttackWeightConfig& Cfg)
{
	return FMath::Clamp(Cfg.RecoverRate, 0.2f, 2.f);
}
