#include "Animation/BSRosterAnimator.h"

namespace
{
	const char* const RosterAnimKeys[] = {
		"idle", "run", "air", "jump", "land", "run_start", "run_stop", "guard_idle", "guard_run",
		"attack_1", "attack_2", "attack_3", "pause_finisher", "charge", "charge_release", "jump_cancel", "dash_attack", "plunge",
		"plunge_land", "dive", "dive_bounce", "dive_land", "skill", "skill_alt", "ult_windup", "ultimate", "ult_step", "dash",
		"hit", "hit_heavy", "death"};
	static_assert(sizeof(RosterAnimKeys) / sizeof(RosterAnimKeys[0]) == static_cast<int32>(EBSRosterAnim::Count),
		"Une clé de données par pièce de EBSRosterAnim");

	const FBSAnimClip NoRosterClip;

	/** Priorités de roster_animator.gd : un geste ne coupe jamais plus important que lui. */
	enum ERosterPriority : int32 { RosterFree = 0, RosterBody = 1, RosterStrike = 2, RosterUltimate = 3 };

	/** Parts tenues des clips de course et de réception ; fondus propres à certains gestes (s). */
	constexpr float RosterRunStartPart = 0.9f;
	constexpr float RosterRunStopPart = 0.8f;
	constexpr float RosterLandPart = 0.6f;
	constexpr float RosterRunBlend = 0.08f;
	constexpr float RosterLandBlend = 0.05f;
	constexpr float RosterJumpBlend = 0.06f;
	constexpr float RosterChargeBlend = 0.15f;
	constexpr float RosterPlungeBlend = 0.03f; // la pose de piqué n'a que deux ou trois images pour se lire
}

const char* BSRosterAnim::Key(EBSRosterAnim Anim)
{
	const int32 I = static_cast<int32>(Anim);
	return (I >= 0 && I < static_cast<int32>(EBSRosterAnim::Count)) ? RosterAnimKeys[I] : "";
}

// --- Réglages -------------------------------------------------------------------------------------------------------

FBSRosterAnimConfig::FBSRosterAnimConfig()
{
	for (int32 I = 0; I < static_cast<int32>(EBSRosterAnim::Count); ++I)
	{
		Clips.Add(FBSAnimClip());
		Holds.Add(0.4f);
	}
	SetHold(EBSRosterAnim::Dash, 0.23f);
	SetHold(EBSRosterAnim::Jump, 0.35f);
	SetHold(EBSRosterAnim::JumpCancel, 0.35f);
	SetHold(EBSRosterAnim::Charge, 30.f);   // pose tenue tant que le clic l'est
	SetHold(EBSRosterAnim::DashAttack, 0.42f);
	SetHold(EBSRosterAnim::Plunge, 0.42f);
	SetHold(EBSRosterAnim::PlungeLand, 0.28f);
	SetHold(EBSRosterAnim::Dive, 0.5f);
	SetHold(EBSRosterAnim::DiveLand, 0.2f);
	SetHold(EBSRosterAnim::Skill, 0.38f);
	SetHold(EBSRosterAnim::SkillAlt, 0.38f);
	SetHold(EBSRosterAnim::Ultimate, 0.72f);
	SetHold(EBSRosterAnim::Hit, 0.26f);
	SetHold(EBSRosterAnim::HitHeavy, 0.5f);
}

const FBSAnimClip& FBSRosterAnimConfig::Get(EBSRosterAnim Anim) const
{
	const int32 I = static_cast<int32>(Anim);
	return Clips.IsValidIndex(I) ? Clips[I] : NoRosterClip;
}

FBSAnimClip& FBSRosterAnimConfig::Edit(EBSRosterAnim Anim)
{
	return Clips[static_cast<int32>(Anim)];
}

float FBSRosterAnimConfig::Hold(EBSRosterAnim Anim) const
{
	const int32 I = static_cast<int32>(Anim);
	return Holds.IsValidIndex(I) ? Holds[I] : 0.f;
}

void FBSRosterAnimConfig::SetHold(EBSRosterAnim Anim, float Seconds)
{
	Holds[static_cast<int32>(Anim)] = Seconds;
}

// --- Demain-9 : montée pendant l'ultime -------------------------------------------------------------------------------

float FBSRosterCastLift::Tick(float Dt, bool bWindup, float WindupS, bool bTravelling, bool bDead)
{
	float Target = 0.f;
	if (bWindup && !bDead)
	{
		Elapsed += Dt;
		const float T = FMath::Clamp(Elapsed / FMath::Max(WindupS, 0.01f) / 0.78f, 0.f, 1.f);
		Target = HeightM * T * T * (3.f - 2.f * T);
	}
	else
	{
		Elapsed = 0.f;
		Target = (bTravelling && !bDead) ? HeightM : 0.f;
	}
	const float Step = HeightM * Dt / FMath::Max(LandingS, 0.01f);
	Current += FMath::Clamp(Target - Current, -Step, Step);
	return Current;
}

// --- Gestes -----------------------------------------------------------------------------------------------------------

bool FBSRosterAnimator::Play(EBSRosterAnim Move, float HoldS, int32 InPriority, float From, float InBlend)
{
	const FBSAnimClip& Clip = Config.Get(Move);
	if (bDead || !Clip.IsValid() || InPriority < Priority)
	{
		return false;
	}
	Priority = InPriority;
	Lock = HoldS;
	Tail = FMath::Max(Clip.Length - From - HoldS, 0.f);
	Current = Clip.Clip;
	FBSClipCommand Command;
	Command.Clip = Clip.Clip;
	Command.bLoop = Clip.bLoop;
	Command.Start = From;
	Command.Blend = InBlend;
	Command.bRestart = true;
	Pending.Add(Command);
	return true;
}

bool FBSRosterAnimator::Strike(EBSRosterAnim Move, float HoldS, int32 InPriority, float LeadS)
{
	const FBSAnimClip& Clip = Config.Get(Move);
	return Play(Move, HoldS, InPriority, FMath::Clamp(Clip.Impact - LeadS, 0.f, Clip.Length), Config.Blend);
}

void FBSRosterAnimator::OnSwing(int32 Step, bool bPause, float WindupS, float TotalS)
{
	if (bPause && Strike(EBSRosterAnim::PauseFinisher, TotalS, RosterStrike, WindupS))
	{
		return;
	}
	const int32 Index = FMath::Clamp(Step, 0, 2);
	Strike(static_cast<EBSRosterAnim>(static_cast<int32>(EBSRosterAnim::Attack1) + Index), FMath::Max(TotalS, 0.12f),
		RosterStrike, WindupS);
}

void FBSRosterAnimator::OnMove(EBSRosterAnim Move, float HoldS)
{
	const float HoldTime = HoldS >= 0.f ? HoldS : Config.Hold(Move);
	switch (Move)
	{
	case EBSRosterAnim::Charge:
		Priority = FMath::Min(Priority, static_cast<int32>(RosterStrike));
		Play(Move, HoldTime, RosterStrike, 0.f, RosterChargeBlend);
		break;
	case EBSRosterAnim::Plunge:
		if (Config.PlungeLeadS >= 0.f)
		{
			Strike(Move, HoldTime, RosterStrike, Config.PlungeLeadS);
		}
		else
		{
			Play(Move, HoldTime, RosterStrike, 0.f, RosterPlungeBlend);
		}
		break;
	case EBSRosterAnim::PlungeLand:
		// Chute du rempart et bélier : la frappe tombe avec le signal
		// Sans fondu : l'arrêt sur image du choc suit aussitôt et figerait la pose d'avant
		Play(Move, HoldTime, RosterStrike, Config.Get(Move).Impact, 0.f);
		break;
	case EBSRosterAnim::Dive:
	case EBSRosterAnim::DiveBounce:
	case EBSRosterAnim::DiveLand:
		Play(Move, HoldTime, RosterStrike, 0.f, RosterJumpBlend);
		break;
	case EBSRosterAnim::ChargeRelease:
	{
		const FBSAnimClip& Clip = Config.Get(Move);
		const float Lead = Config.ReleaseLeadS >= 0.f ? Config.ReleaseLeadS : Config.LeadS;
		Play(Move, HoldTime, RosterStrike, FMath::Clamp(Clip.Impact - Lead, 0.f, Clip.Length),
			Config.ReleaseBlendS >= 0.f ? Config.ReleaseBlendS : Config.Blend);
		break;
	}
	case EBSRosterAnim::JumpCancel:
	case EBSRosterAnim::DashAttack:
	case EBSRosterAnim::Skill:
	case EBSRosterAnim::SkillAlt:
		Strike(Move, HoldTime, RosterStrike, Config.LeadS);
		break;
	case EBSRosterAnim::UltWindup:
		Play(Move, HoldTime, RosterUltimate, 0.f, Config.Blend);
		break;
	case EBSRosterAnim::Ultimate:
	case EBSRosterAnim::UltStep:
		Strike(Move, HoldTime, RosterUltimate, Config.LeadS);
		break;
	case EBSRosterAnim::Dash:
		// Écart voulu avec Godot : le dash coupe la fin d'un coup (là-bas le clip du coup restait à l'écran)
		if (Priority < RosterUltimate)
		{
			Priority = RosterFree;
		}
		Play(Move, HoldTime, RosterBody, 0.f, Config.Blend);
		break;
	case EBSRosterAnim::Jump:
		Play(Move, HoldTime, RosterBody, 0.f, RosterJumpBlend);
		break;
	default:
		break;
	}
}

void FBSRosterAnimator::OnReleased(bool bUltimate)
{
	if (!bDead && (bUltimate || Priority < RosterUltimate))
	{
		Lock = 0.f;
		Tail = 0.f;
		Priority = RosterFree;
	}
}

void FBSRosterAnimator::OnHurt(const FVector& PushWorld, float Knockback)
{
	if (bDead)
	{
		return;
	}
	if (Knockback >= Config.HeavyKnockback)
	{
		Play(EBSRosterAnim::HitHeavy, Config.Hold(EBSRosterAnim::HitHeavy), RosterBody, Config.HitHeavyFromS, Config.HitBlend);
		return;
	}
	Play(EBSRosterAnim::Hit, Config.Hold(EBSRosterAnim::Hit), RosterBody, Config.HitFromS, Config.HitBlend);
	Flinch.Push(PushWorld, 1.f);
}

void FBSRosterAnimator::OnDeath()
{
	if (bDead)
	{
		return;
	}
	Priority = RosterFree;
	Play(EBSRosterAnim::Death, BSAnimMath::Forever, RosterUltimate, 0.f, Config.Blend);
	bDead = true;
}

void FBSRosterAnimator::OnRespawn()
{
	bDead = false;
	Priority = RosterFree;
	Lock = 0.f;
	Tail = 0.f;
	MinVy = 0.f;
	bRunning = false;
	Current = FString();
}

TArray<FBSClipCommand> FBSRosterAnimator::ConsumeCommands()
{
	TArray<FBSClipCommand> Out = Pending;
	Pending.Reset();
	return Out;
}

// --- Locomotion -------------------------------------------------------------------------------------------------------

void FBSRosterAnimator::Land(float GroundSpeed)
{
	const float Fall = -MinVy;
	MinVy = 0.f;
	if (Lock > 0.f || Fall < Config.LandMinFallSpeed)
	{
		return;
	}
	// En course, la réception est brève (la course reprend) ; à l'arrêt, les genoux amortissent jusqu'au bout
	const bool bMoving = GroundSpeed > Config.MoveThresholdMS;
	const float HoldTime = bMoving ? Config.LandLockMovingS : Config.Get(EBSRosterAnim::Land).Length * RosterLandPart;
	Priority = RosterFree;
	if (Play(EBSRosterAnim::Land, HoldTime, RosterBody, 0.f, RosterLandBlend))
	{
		bRunning = bMoving;
	}
}

bool FBSRosterAnimator::Loop(EBSRosterAnim Move, float Rate, float InBlend, bool bPlaying, FBSClipCommand& Out)
{
	const FBSAnimClip& Clip = Config.Get(Move);
	if (!Clip.IsValid())
	{
		return false;
	}
	Out = FBSClipCommand();
	Out.Clip = Clip.Clip;
	Out.bLoop = Clip.bLoop;
	Out.Rate = Rate;
	Out.Blend = InBlend;
	Out.bRestart = !(Clip.Clip == Current && bPlaying);
	Current = Clip.Clip;
	return true;
}

bool FBSRosterAnimator::Tick(const FBSHeroAnimInput& In, bool bGuard, FBSClipCommand& Out)
{
	Flinch.Tick(In.Dt, In.bFrozen, FMath::Max(Config.FlinchRiseS, 0.001f), FMath::Max(Config.FlinchDecayS, 0.001f));
	const bool bLanded = !bWasOnFloor && In.bOnFloor;
	bWasOnFloor = In.bOnFloor;
	if (bDead)
	{
		return false;
	}
	if (bLanded)
	{
		Land(In.GroundSpeedMS);
	}
	if (!In.bOnFloor)
	{
		MinVy = FMath::Min(MinVy, In.VerticalSpeedMS);
	}
	// Un clip lancé par un événement de cette image : le lecteur ne l'a pas encore avancé
	const bool bPlaying = !In.bClipFinished || !Pending.IsEmpty();
	const float Dt = In.bFrozen ? 0.f : In.Dt;   // gel sur coup : le clip est en pause, le geste tenu aussi
	if (Lock > 0.f)
	{
		Lock -= Dt;
		return false;
	}
	Priority = RosterFree;
	const bool bFast = In.GroundSpeedMS > Config.MoveThresholdMS;
	if (Tail > 0.f)
	{
		Tail -= Dt;
		const bool bLeaving = bFast || !In.bOnFloor || bGuard;
		if (!(bLeaving && Config.bTailCancel) && bPlaying)
		{
			return false;
		}
		Tail = 0.f;
	}
	if (!In.bOnFloor)
	{
		const FBSAnimClip& Jump = Config.Get(EBSRosterAnim::Jump);
		const bool bJumping = Jump.IsValid() && Current == Jump.Clip && bPlaying;
		// Au sommet du saut la vitesse s'annule : la pose en l'air reste (Godot repassait une image par l'attente)
		const bool bAirborne = FMath::Abs(In.VerticalSpeedMS) > Config.AirSpeedMS || Current == Config.Get(EBSRosterAnim::Air).Clip;
		return !bJumping && bAirborne && Loop(EBSRosterAnim::Air, 1.f, Config.Blend, bPlaying, Out);
	}
	const float Rate = FMath::Clamp(In.GroundSpeedMS / FMath::Max(Config.RunSpeedRefMS, 0.1f), Config.RunRateMin, Config.RunRateMax);
	if (bGuard && Loop(bFast ? EBSRosterAnim::GuardRun : EBSRosterAnim::GuardIdle, bFast ? Rate : 1.f, Config.Blend, bPlaying, Out))
	{
		return true;
	}
	const FBSAnimClip& Run = Config.Get(EBSRosterAnim::Run);
	const FBSAnimClip& RunStart = Config.Get(EBSRosterAnim::RunStart);
	const FBSAnimClip& RunStop = Config.Get(EBSRosterAnim::RunStop);
	if (bFast)
	{
		if (!bRunning)
		{
			bRunning = true;
			const bool bFromRest = Current == Config.Get(EBSRosterAnim::Idle).Clip || (RunStop.IsValid() && Current == RunStop.Clip);
			if (bFromRest && Play(EBSRosterAnim::RunStart, RunStart.Length * RosterRunStartPart, RosterFree, 0.f, RosterRunBlend))
			{
				return false;   // l'ordre est dans ConsumeCommands
			}
		}
		const bool bFromStart = RunStart.IsValid() && Current == RunStart.Clip;
		if (!Loop(EBSRosterAnim::Run, Rate, bFromStart ? RosterRunBlend : Config.Blend, bPlaying, Out))
		{
			return false;
		}
		if (bFromStart)
		{
			// La course reprend au même instant de son cycle que la fin du démarrage (fabriqué ainsi)
			Out.Start = BSAnimMath::Wrap(In.ClipTime, Run.Length);
		}
		return true;
	}
	if (bRunning)
	{
		bRunning = false;
		if (Current == Run.Clip && Play(EBSRosterAnim::RunStop, RunStop.Length * RosterRunStopPart, RosterFree, 0.f, RosterRunBlend))
		{
			return false;
		}
	}
	return Loop(EBSRosterAnim::Idle, 1.f, Config.Blend, bPlaying, Out);
}
