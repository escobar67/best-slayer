#include "Presentation/BSClipRules.h"

namespace
{
	FString FirstOf(const TSet<FString>& Has, std::initializer_list<FString> Wanted)
	{
		for (const FString& Clip : Wanted)
		{
			if (Has.Contains(Clip))
			{
				return Clip;
			}
		}
		return FString();
	}

	bool StartsWithWindup(const FString& Clip)
	{
		return Clip.StartsWith(FString(TEXT("windup")));
	}
}

FString BSClipRules::EnemyClip(int32 Phase, float SpeedMS, float MoveThresholdMS, const FString& Playing)
{
	switch (Phase)
	{
	case EnemyMove:
		return SpeedMS > MoveThresholdMS ? FString(TEXT("move")) : FString(TEXT("idle"));
	case EnemyWindup:
		return FString(TEXT("attack_windup"));
	case EnemyActive:
		return FString(TEXT("attack"));
	case EnemyRecover:
		return Playing == FString(TEXT("attack")) ? FString(TEXT("attack")) : FString(TEXT("idle"));
	case EnemyStunned:
		return Playing == FString(TEXT("hit")) ? FString(TEXT("hit")) : FString(TEXT("idle"));
	case EnemyDead:
		return FString(TEXT("death"));
	default:
		return FString(TEXT("idle"));
	}
}

bool BSClipRules::EnemyHitAllowed(int32 Phase)
{
	return Phase == EnemySpawn || Phase == EnemyMove || Phase == EnemyRecover || Phase == EnemyStunned;
}

FString BSClipRules::BossClip(int32 State, const FString& Attack, float SpeedMS, float MoveThresholdMS,
	const TSet<FString>& Has, const FString& Playing, bool bAttackDone)
{
	const FString Idle(TEXT("idle"));
	switch (State)
	{
	case BossIntro:
		return FirstOf(Has, {FString(TEXT("intro")), Idle});
	case BossChoose:
	case BossReposition:
		return SpeedMS > MoveThresholdMS ? FirstOf(Has, {FString(TEXT("move")), Idle}) : FirstOf(Has, {Idle});
	case BossWindup:
		return FirstOf(Has, {FString(TEXT("windup_")) + Attack, FString(TEXT("windup")), Idle});
	case BossActive:
		return FirstOf(Has, {FString(TEXT("attack_")) + Attack, FString(TEXT("attack")), Idle});
	case BossRecover:
	{
		const FString Atk = FirstOf(Has, {FString(TEXT("attack_")) + Attack, FString(TEXT("attack"))});
		if (!Atk.IsEmpty() && (StartsWithWindup(Playing) || (Playing == Atk && !bAttackDone)))
		{
			return Atk;
		}
		return FirstOf(Has, {FString(TEXT("recover")), Idle});
	}
	case BossTransition:
		return FirstOf(Has, {FString(TEXT("phase")), Idle});
	case BossStunned:
		return FirstOf(Has, {FString(TEXT("stunned")), Idle});
	case BossDead:
		return FirstOf(Has, {FString(TEXT("death")), Idle});
	default:
		return FirstOf(Has, {Idle});
	}
}

bool BSClipRules::BossHitAllowed(int32 State)
{
	return State == BossChoose || State == BossReposition;
}

float BSClipRules::RunRate(float SpeedMS, float RunSpeedRefMS)
{
	return FMath::Clamp(SpeedMS / FMath::Max(RunSpeedRefMS, 0.1f), 0.6f, 1.6f);
}

float BSClipRules::BlendAlpha(float Elapsed, float BlendS)
{
	if (BlendS <= 0.f)
	{
		return 1.f;
	}
	const float T = FMath::Clamp(Elapsed / BlendS, 0.f, 1.f);
	// Fondu adouci (départ et arrivée sans à-coup), comme les fondus de l'AnimationPlayer de Godot à l'œil
	return T * T * (3.f - 2.f * T);
}

FVector BSClipRules::MirrorAxis(const FVector& Axis, const FVector& Side)
{
	// Un axe de rotation est un vecteur axial : le miroir garde sa part en travers du corps et retourne le reste
	return Side * (2.0 * FVector::DotProduct(Axis, Side)) - Axis;
}

FString BSClipRules::OtherArmBone(const FString& Bone)
{
	for (const TCHAR* Part : {TEXT("Shoulder"), TEXT("Arm"), TEXT("ForeArm"), TEXT("Hand")})
	{
		if (Bone.Contains(FString(TEXT("Left")) + Part)) { return Bone.Replace(TEXT("Left"), TEXT("Right")); }
		if (Bone.Contains(FString(TEXT("Right")) + Part)) { return Bone.Replace(TEXT("Right"), TEXT("Left")); }
	}
	return FString();
}
