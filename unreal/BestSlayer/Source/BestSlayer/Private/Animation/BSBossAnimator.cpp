#include "Animation/BSBossAnimator.h"

#include "Presentation/BSClipRules.h"

const FBSAnimClip* FBSBossAnimConfig::Find(const FString& Key) const
{
	for (const FBSBossClipEntry& E : Clips)
	{
		if (E.Key == Key && E.Clip.IsValid())
		{
			return &E.Clip;
		}
	}
	return nullptr;
}

void FBSBossAnimConfig::Set(const FString& Key, const FBSAnimClip& Clip)
{
	for (FBSBossClipEntry& E : Clips)
	{
		if (E.Key == Key)
		{
			E.Clip = Clip;
			return;
		}
	}
	FBSBossClipEntry& E = Clips.AddDefaulted_GetRef();
	E.Key = Key;
	E.Clip = Clip;
}

bool FBSBossAnimConfig::SetGesture(const FString& Key, const FBSAnimClip& Clip, const FBSBossGesture& Gesture)
{
	if (!Clip.IsValid() || !Gesture.IsValid())
	{
		return false;
	}
	FBSAnimClip Once = Clip;
	Once.bLoop = false; // un morceau de clip ne boucle pas
	Set(Key, Once);
	for (FBSBossClipEntry& E : Clips)
	{
		if (E.Key == Key) { E.Gesture = Gesture; }
	}
	return true;
}

const FBSBossGesture* FBSBossAnimConfig::FindGesture(const FString& Key) const
{
	for (const FBSBossClipEntry& E : Clips)
	{
		if (E.Key == Key && E.Gesture.IsValid()) { return &E.Gesture; }
	}
	return nullptr;
}

FBSBossAnimator::FBSBossAnimator(const FBSBossAnimConfig& InConfig, float InHealth)
	: Config(InConfig), LastHealth(InHealth)
{
	for (const FBSBossClipEntry& E : Config.Clips)
	{
		if (E.Clip.IsValid())
		{
			Has.Add(E.Key);
		}
	}
}

TArray<FBSClipCommand> FBSBossAnimator::ConsumeCommands()
{
	TArray<FBSClipCommand> Out = Pending;
	Pending.Reset();
	return Out;
}

TArray<FBSBossAnimCue> FBSBossAnimator::ConsumeCues()
{
	TArray<FBSBossAnimCue> Out = Cues;
	Cues.Reset();
	return Out;
}

bool FBSBossAnimator::Play(const FString& Key, float InRate, bool bRestart, FBSClipCommand& Out, float RiseS)
{
	const FBSAnimClip* Clip = Config.Find(Key);
	if (!Clip)
	{
		return false;
	}
	Out = FBSClipCommand();
	Out.Clip = Clip->Clip;
	Out.bLoop = Clip->bLoop;
	Out.Rate = InRate;
	Out.Blend = Config.Blend;
	Rate = InRate;
	if (Key == Current && !bRestart)
	{
		Out.bRestart = false;
		return true;
	}
	Out.bRestart = true;
	Current = Key;
	if (const FBSBossGesture* Gesture = Config.FindGesture(Key))
	{
		// Le morceau dure ce que durerait le clip entier : la préparation finit toujours à l'instant du coup
		Out.Start = Clip->Length * Gesture->From;
		Out.Rate = InRate * Gesture->Span();
		Gestures.Start(*Gesture, RiseS > 0.f ? RiseS : Gesture->SettleS);
	}
	else
	{
		Gestures.Release(Config.GestureReleaseS);
	}
	if (Key != FString("move") && Key != FString("idle"))
	{
		FBSBossAnimCue Cue;
		Cue.Clip = Key;
		Cue.SoundEvent = FString("bos_") + Config.BossId + FString("_") + Key;
		Cue.bVoice = Key == FString("intro") || Key == FString("phase");
		Cues.Add(Cue);
	}
	return true;
}

void FBSBossAnimator::OnSpawn()
{
	FBSClipCommand C;
	if (Play(FString("idle"), 1.f, true, C))
	{
		C.Blend = 0.f;
		Pending.Add(C);
	}
}

void FBSBossAnimator::OnStagingEnded()
{
	Current = FString();
	Gestures.Release(Config.GestureReleaseS);
}

void FBSBossAnimator::OnDeath()
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	FBSClipCommand C;
	if (Play(FString("death"), 1.f, true, C))
	{
		Pending.Add(C);
	}
}

void FBSBossAnimator::Steps(float Dt)
{
	if (Config.StepIntervalS <= 0.f)
	{
		return;
	}
	StepLeft -= Dt * Rate;
	if (StepLeft <= 0.f)
	{
		StepLeft = Config.StepIntervalS;
		FBSBossAnimCue Cue;
		Cue.Kind = FBSBossAnimCue::EKind::Step;
		Cue.SoundEvent = FString("bos_") + Config.BossId + FString("_step");
		Cues.Add(Cue);
	}
}

bool FBSBossAnimator::Tick(const FBSBossAnimInput& In, FBSClipCommand& Out)
{
	Gestures.Tick(In.Dt);
	if (bDead)
	{
		return false;
	}
	if (In.State == BSClipRules::BossDead)
	{
		OnDeath();
		return false;
	}
	HitLock -= In.Dt;
	const FBSAnimClip* Hit = Config.Find(FString("hit"));
	if (In.Health < LastHealth && In.Health > 0.f && BSClipRules::BossHitAllowed(In.State) && HitLock <= -Config.HitCooldownS && Hit)
	{
		FBSClipCommand C;
		Play(FString("hit"), 1.f, true, C);
		Pending.Add(C);
		HitLock = Hit->Length;
	}
	LastHealth = In.Health;
	const bool bChanged = In.State != LastState || In.Attack != LastAttack;
	LastState = In.State;
	LastAttack = In.Attack;
	if (HitLock > 0.f && BSClipRules::BossHitAllowed(In.State))
	{
		return false;
	}
	// Un clip d'attaque en boucle (charge, laser, tapis) ne finit jamais seul : la récupération le coupe
	const FBSAnimClip* Playing = Config.Find(Current);
	const bool bLooping = Playing && Playing->bLoop;
	const bool bPlaying = !In.bClipFinished || !Pending.IsEmpty();
	const bool bDone = !bPlaying || (In.State == BSClipRules::BossRecover && (bLooping || Config.FindGesture(Current)));
	// Clip imposé par le script du boss, joué en ForcedClipS
	if (!In.ForcedClip.IsEmpty())
	{
		if (const FBSAnimClip* Forced = Config.Find(In.ForcedClip))
		{
			if (In.ForcedClip != Current)
			{
				return Play(In.ForcedClip, Forced->Length / FMath::Max(In.ForcedClipS, 0.1f), true, Out);
			}
			return false;
		}
	}
	const FString Want = BSClipRules::BossClip(In.State, In.Attack, In.GroundSpeedMS, Config.MoveThresholdMS, Has, Current, bDone);
	const FBSAnimClip* WantClip = Want.IsEmpty() ? nullptr : Config.Find(Want);
	if (!WantClip)
	{
		return false;
	}
	if (In.State == BSClipRules::BossWindup)
	{
		// La pose maximale tombe à la fin de la préparation, quelle que soit sa durée (phase, données)
		if (bChanged || Want != Current)
		{
			return Play(Want, WantClip->Length / FMath::Max(In.WindupS, 0.2f), true, Out, FMath::Max(In.WindupS, 0.2f));
		}
		return false;
	}
	if (In.State == BSClipRules::BossIntro)
	{
		if (Want != Current)
		{
			return Play(Want, WantClip->Length / FMath::Max(Config.IntroTimeS, 0.2f), true, Out);
		}
		return false;
	}
	if (Want != Current)
	{
		return Play(Want, 1.f, Want.StartsWith(FString("attack")) || Want == FString("phase"), Out);
	}
	if (Want == FString("move"))
	{
		const bool bPlay = Play(Want, FMath::Clamp(In.GroundSpeedMS / FMath::Max(In.MoveSpeedMS, 0.1f), 0.6f, 1.6f), false, Out);
		Steps(In.Dt);
		return bPlay;
	}
	return false;
}
