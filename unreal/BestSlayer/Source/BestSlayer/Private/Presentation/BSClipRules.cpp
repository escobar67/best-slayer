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
		// Lent : « idle » tel quel, comme boss_model.gd (l'appelant ne joue rien si le modèle ne l'a pas)
		return SpeedMS > MoveThresholdMS ? FirstOf(Has, {FString(TEXT("move")), Idle}) : Idle;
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
		return Idle;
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

void BSClipRules::Advance(float& Time, float& Over, float Step, float Length, bool bLoop)
{
	if (bLoop)
	{
		Time = FMath::Fmod(Time + Step, Length);
		Time = Time < 0.f ? Time + Length : Time;
		return;
	}
	const float Whole = Time + Over + Step;
	Time = FMath::Clamp(Whole, 0.f, Length);
	Over = FMath::Max(Whole - Length, 0.f);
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

namespace
{
	/** Lâche les Count clips du dessous ; celui qui reste en bas est entier, il n'a plus rien à recouvrir. */
	void DropFades(TArray<BSClipRules::FFadeLayer>& Layers, int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Layers.RemoveAt(0);
		}
		if (Count > 0 && Layers.Num() > 0)
		{
			Layers[0].Alpha = 1.f;
		}
	}
}

int32 BSClipRules::PushFade(TArray<FFadeLayer>& Layers, float BlendS)
{
	FFadeLayer Top;
	Top.BlendS = Layers.Num() > 0 ? FMath::Max(BlendS, 0.f) : 0.f;
	Top.Alpha = BlendAlpha(0.f, Top.BlendS);
	Layers.Add(Top);
	// Sans fondu, le nouveau clip recouvre tout d'un coup
	const int32 Drop = Top.Alpha >= 1.f ? Layers.Num() - 1 : FMath::Max(Layers.Num() - MaxFadeLayers, 0);
	DropFades(Layers, Drop);
	return Drop;
}

int32 BSClipRules::AdvanceFades(TArray<FFadeLayer>& Layers, float Dt)
{
	int32 Drop = 0;
	for (int32 I = 1; I < Layers.Num(); ++I)
	{
		FFadeLayer& Layer = Layers[I];
		Layer.Elapsed += Dt;
		Layer.Alpha = BlendAlpha(Layer.Elapsed, Layer.BlendS);
		if (Layer.Alpha >= 1.f)
		{
			Drop = I;
		}
	}
	DropFades(Layers, Drop);
	return Drop;
}
