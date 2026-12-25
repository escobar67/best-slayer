#include "Animation/BSEnemyAnimator.h"

#include "Presentation/BSClipRules.h"

namespace
{
	const char* const EnemyAnimKeys[] = {"idle", "move", "attack_windup", "attack", "hit", "death"};
	static_assert(sizeof(EnemyAnimKeys) / sizeof(EnemyAnimKeys[0]) == static_cast<int32>(EBSEnemyAnim::Count),
		"Une clé de données par clip de EBSEnemyAnim");
	const FBSAnimClip NoEnemyClip;

	EBSEnemyAnim EnemyAnimFromKey(const FString& Key)
	{
		for (int32 I = 0; I < static_cast<int32>(EBSEnemyAnim::Count); ++I)
		{
			if (Key == FString(EnemyAnimKeys[I]))
			{
				return static_cast<EBSEnemyAnim>(I);
			}
		}
		return EBSEnemyAnim::Idle;
	}
}

const char* BSEnemyAnim::Key(EBSEnemyAnim Anim)
{
	const int32 I = static_cast<int32>(Anim);
	return (I >= 0 && I < static_cast<int32>(EBSEnemyAnim::Count)) ? EnemyAnimKeys[I] : "";
}

FBSEnemyAnimConfig::FBSEnemyAnimConfig()
{
	for (int32 I = 0; I < static_cast<int32>(EBSEnemyAnim::Count); ++I)
	{
		Clips.Add(FBSAnimClip());
	}
}

const FBSAnimClip& FBSEnemyAnimConfig::Get(EBSEnemyAnim Anim) const
{
	const int32 I = static_cast<int32>(Anim);
	return Clips.IsValidIndex(I) ? Clips[I] : NoEnemyClip;
}

FBSAnimClip& FBSEnemyAnimConfig::Edit(EBSEnemyAnim Anim)
{
	return Clips[static_cast<int32>(Anim)];
}

FBSEnemyAnimator::FBSEnemyAnimator(const FBSEnemyAnimConfig& InConfig, int64 InInstanceId, float InHealth)
	: Config(InConfig), Id(InInstanceId), LastHealth(InHealth)
{
	Style = BSCrowdVariety::StrikeStyle(Config.Variety, Id);
}

TArray<FBSClipCommand> FBSEnemyAnimator::ConsumeCommands()
{
	TArray<FBSClipCommand> Out = Pending;
	Pending.Reset();
	return Out;
}

FBSClipCommand FBSEnemyAnimator::Make(EBSEnemyAnim Anim, float Rate, bool bRestart)
{
	const FBSAnimClip& Clip = Config.Get(Anim);
	FBSClipCommand C;
	C.Clip = Clip.Clip;
	C.bLoop = Anim == EBSEnemyAnim::Idle || Anim == EBSEnemyAnim::Move;
	// Chaque ennemi a son allure (idle, move, hit, death ; jamais la préparation ni le coup, calés sur le télégraphe)
	C.Rate = Rate * BSCrowdVariety::RateMult(Config.Variety, Id, FString(BSEnemyAnim::Key(Anim)));
	C.Blend = Config.Blend;
	if (Clip.Clip == Current && !bRestart)
	{
		C.bRestart = false;
		return C;
	}
	C.bRestart = true;
	// Une vague qui se met en marche ne marche plus au pas : chacun reprend sa boucle à sa propre phase
	C.Start = bRestart ? 0.f : BSCrowdVariety::LoopStart(Config.Variety, Id, FString(BSEnemyAnim::Key(Anim)), Clip.Length);
	Current = Clip.Clip;
	CurrentAnim = Anim;
	bHasAnim = true;
	return C;
}

void FBSEnemyAnimator::OnSpawn()
{
	const FBSAnimClip& Idle = Config.Get(EBSEnemyAnim::Idle);
	if (!Idle.IsValid())
	{
		return;
	}
	FBSClipCommand C = Make(EBSEnemyAnim::Idle, 1.f, false);
	C.bRestart = true;
	C.Blend = 0.f;
	// Désynchronise les ennemis apparus ensemble
	C.Start = BSAnimMath::Wrap(static_cast<float>(((Id % 997) + 997) % 997) * Config.SpawnDesyncS, Idle.Length);
	Pending.Add(C);
}

void FBSEnemyAnimator::OnPhaseChanged(int32 Phase, float WindupTime)
{
	if (bDead)
	{
		return;
	}
	if (Phase != BSClipRules::EnemyDead)
	{
		LastLivePhase = Phase;
	}
	switch (Phase)
	{
	case BSClipRules::EnemyWindup:
	{
		// La pose maximale tombe à la fin de la préparation, quelle que soit sa durée (graine, Élite, affixe)
		const FBSAnimClip& W = Config.Get(EBSEnemyAnim::AttackWindup);
		if (W.IsValid())
		{
			Pending.Add(Make(EBSEnemyAnim::AttackWindup, W.Length / FMath::Max(WindupTime, 0.2f), true));
		}
		Lock = 0.f;
		break;
	}
	case BSClipRules::EnemyActive:
	{
		const FBSAnimClip& A = Config.Get(EBSEnemyAnim::Attack);
		if (A.IsValid())
		{
			Pending.Add(Make(EBSEnemyAnim::Attack, 1.f, true));
			Lock = A.Length * 0.5f;
		}
		break;
	}
	case BSClipRules::EnemyStunned:
	{
		const FBSAnimClip& H = Config.Get(EBSEnemyAnim::Hit);
		if (H.IsValid())
		{
			Pending.Add(Make(EBSEnemyAnim::Hit, 1.f, true));
			Lock = H.Length;
		}
		break;
	}
	default:
		break;
	}
}

void FBSEnemyAnimator::OnDealtHit()
{
	if (!bDead && Config.Weight.bEnabled)
	{
		HoldLeft = FMath::Max(HoldLeft, Config.Weight.HitHoldS);
	}
}

void FBSEnemyAnimator::OnDeath(bool bPlayClip)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	HoldLeft = 0.f;
	// Déjà sur « death » : il continue (play() de Godot sur le même clip)
	if (bPlayClip && Config.Get(EBSEnemyAnim::Death).IsValid() && !(bHasAnim && CurrentAnim == EBSEnemyAnim::Death))
	{
		FBSClipCommand C = Make(EBSEnemyAnim::Death, 1.f, true);
		C.Blend = Config.DeathBlend;
		Pending.Add(C);
	}
}

bool FBSEnemyAnimator::LeavesCorpse(const FString& EnemyId, int32 InLastLivePhase)
{
	return !(EnemyId == FString("petard") && (InLastLivePhase == BSClipRules::EnemyWindup || InLastLivePhase == BSClipRules::EnemyActive));
}

void FBSEnemyAnimator::Flinch(const FBSEnemyAnimInput& In)
{
	if (!Config.Variety.bEnabled)
	{
		return;
	}
	const FBSFlinchKick Kick = BSCrowdVariety::FlinchKick(Config.Variety, In.LastHitPushLocal, In.bLastHitHeavy,
		!BSClipRules::EnemyHitAllowed(In.Phase));
	FlV.X += Kick.Spin.X;
	FlV.Y += Kick.Spin.Y;
	bFlSoft = bFlSoft || Kick.bSoft;
	Step += Kick.Step;
}

void FBSEnemyAnimator::ApplyWeight(const FBSEnemyAnimInput& In)
{
	const float Dt = In.Dt;
	Clock += Dt;
	float T = 0.f;
	if (In.Phase == BSClipRules::EnemyWindup)
	{
		T = In.PhaseTime / FMath::Max(In.WindupTime, 0.05f);
	}
	else if (In.Phase == BSClipRules::EnemyRecover)
	{
		T = In.PhaseTime / FMath::Max(In.RecoverTime > 0.f ? In.RecoverTime : 0.6f, 0.05f);
	}
	float Shake = 0.f;
	const FBSAttackWeightConfig& W = Config.Weight;
	if (W.bEnabled)
	{
		const FBSWeightPose Target = BSAttackWeight::Pose(In.Phase, T, W);
		const float Rate = In.Phase == BSClipRules::EnemyActive ? W.StrikeSnap : W.Smooth;
		const float K = BSAnimMath::SmoothK(Rate, Dt);
		Lean = BSAnimMath::Lerp(Lean, Target.Lean * Style.Depth, K);
		Crouch = BSAnimMath::Lerp(Crouch, Target.Crouch * Style.Depth, K);
		Shake = Target.Tremble * W.TrembleM;
	}
	const float YawTarget = BSCrowdVariety::StrikeYaw(Style, Config.Variety, In.Phase, T);
	const float YawRate = In.Phase == BSClipRules::EnemyActive ? Config.Variety.StrikeSnap : Config.Variety.StrikeSmooth;
	Yaw = BSAnimMath::Lerp(Yaw, YawTarget, BSAnimMath::SmoothK(YawRate, Dt));
	if (Fl.X != 0.0 || Fl.Y != 0.0 || FlV.X != 0.0 || FlV.Y != 0.0)
	{
		BSCrowdVariety::FlinchStep(Config.Variety, Fl, FlV, Dt, bFlSoft);
		if (Fl.Size() < 0.001 && FlV.Size() < 0.01)
		{
			Fl = FVector2D(0.0, 0.0);
			FlV = FVector2D(0.0, 0.0);
			bFlSoft = false;
		}
	}
	if (Step.SizeSquared() > 0.0)
	{
		Step = Step * (1.0 - BSAnimMath::SmoothK(Config.Variety.StepReturn, Dt));
		if (Step.Size() < 0.002)
		{
			Step = FVector::ZeroVector;
		}
	}
	Pose.Pitch = -Lean + static_cast<float>(Fl.X);   // + = buste vers l'arrière (−Lean : penché avant)
	Pose.Yaw = Yaw;
	Pose.Roll = static_cast<float>(Fl.Y);
	Pose.Offset = FVector(FMath::Sin(Clock * 55.f) * Shake, -Crouch, 0.0) + Step;
}

bool FBSEnemyAnimator::CurrentLoops() const
{
	return bHasAnim && (CurrentAnim == EBSEnemyAnim::Idle || CurrentAnim == EBSEnemyAnim::Move);
}

bool FBSEnemyAnimator::Tick(const FBSEnemyAnimInput& In, FBSClipCommand& Out)
{
	if (bDead)
	{
		return false;
	}
	Lock -= In.Dt;
	if (HoldLeft > 0.f)
	{
		// Arrêt sur image : le coup a porté, le geste reste figé un instant (pose et clip)
		HoldLeft -= In.Dt;
		Out = FBSClipCommand();
		Out.Clip = Current;
		Out.bLoop = CurrentLoops();
		Out.bRestart = false;
		Out.Rate = 0.f;
		if (HoldLeft <= 0.f)
		{
			Out.Rate = In.Phase == BSClipRules::EnemyRecover ? BSAttackWeight::RecoverRate(Config.Weight) : 1.f;
		}
		return !Current.IsEmpty();
	}
	if (In.Health < LastHealth && In.Health > 0.f)
	{
		Flinch(In);
		const FBSAnimClip& Hit = Config.Get(EBSEnemyAnim::Hit);
		if (BSClipRules::EnemyHitAllowed(In.Phase) && Hit.IsValid())
		{
			Pending.Add(Make(EBSEnemyAnim::Hit, 1.f, true));
			Lock = Hit.Length;
		}
	}
	LastHealth = In.Health;
	ApplyWeight(In);
	if (Lock > 0.f)
	{
		return false;
	}
	const bool bPlaying = !In.bClipFinished || !Pending.IsEmpty();
	const FString Want = BSClipRules::EnemyClip(In.Phase, In.GroundSpeedMS, Config.MoveThresholdMS,
		(bPlaying && bHasAnim) ? FString(BSEnemyAnim::Key(CurrentAnim)) : FString());
	const EBSEnemyAnim WantAnim = EnemyAnimFromKey(Want);
	if (!Config.Get(WantAnim).IsValid())
	{
		return false;
	}
	if (WantAnim == EBSEnemyAnim::Move)
	{
		const float Rate = FMath::Clamp(In.GroundSpeedMS / FMath::Max(In.MoveSpeedMS, 0.1f), Config.MoveRateMin, FMath::Max(Config.MoveRateMax, In.MoveRateRun));
		Out = Make(EBSEnemyAnim::Move, Rate, false);
		return true;
	}
	if (Config.Get(WantAnim).Clip != Current)
	{
		Out = Make(WantAnim, 1.f, false);
		return true;
	}
	if (WantAnim == EBSEnemyAnim::Attack && In.Phase == BSClipRules::EnemyRecover && Config.Weight.bEnabled)
	{
		// Retour au repos ralenti : geste lourd
		Out = FBSClipCommand();
		Out.Clip = Current;
		Out.bLoop = CurrentLoops();
		Out.bRestart = false;
		Out.Rate = BSAttackWeight::RecoverRate(Config.Weight);
		return true;
	}
	return false;
}
