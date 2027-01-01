#include "Animation/BSHeroAnimator.h"

#include "Animation/BSCrowdVariety.h"

namespace
{
	const char* const HeroAnimKeys[] = {
		"idle", "run", "air", "jump", "land", "run_start", "run_stop",
		"attack_1", "attack_2", "attack_3", "spin", "charge", "charge_release", "rising", "dash_attack", "plunge", "plunge_land",
		"skill", "ultimate", "dash", "hit", "hit_heavy", "death"};
	static_assert(sizeof(HeroAnimKeys) / sizeof(HeroAnimKeys[0]) == static_cast<int32>(EBSHeroAnim::Count),
		"Une clé de données par pièce de EBSHeroAnim");

	const FBSAnimClip NoHeroClip;
}

const char* BSHeroAnim::Key(EBSHeroAnim Anim)
{
	const int32 I = static_cast<int32>(Anim);
	return (I >= 0 && I < static_cast<int32>(EBSHeroAnim::Count)) ? HeroAnimKeys[I] : "";
}

// --- Réglages ---------------------------------------------------------------------------------------------------

FBSHeroAnimConfig::FBSHeroAnimConfig()
{
	for (int32 I = 0; I < static_cast<int32>(EBSHeroAnim::Count); ++I)
	{
		Clips.Add(FBSAnimClip());
	}
}

const FBSAnimClip& FBSHeroAnimConfig::Get(EBSHeroAnim Anim) const
{
	const int32 I = static_cast<int32>(Anim);
	return Clips.IsValidIndex(I) ? Clips[I] : NoHeroClip;
}

FBSAnimClip& FBSHeroAnimConfig::Edit(EBSHeroAnim Anim)
{
	return Clips[static_cast<int32>(Anim)];
}

// --- Réaction au coup (hero_flinch.gd) ----------------------------------------------------------------------------

float FBSHeroFlinch::Envelope(float InT, float Rise, float Decay)
{
	if (InT < 0.f || InT >= Rise + Decay)
	{
		return 0.f;
	}
	if (InT < Rise)
	{
		return InT / Rise;
	}
	const float K = 1.f - (InT - Rise) / Decay;
	return K * K;
}

void FBSHeroFlinch::Push(const FVector& PushWorld, float InStrength)
{
	const FVector Flat(PushWorld.X, PushWorld.Y, 0.0);
	Dir = Flat.Size() > 0.001 ? Flat.GetSafeNormal() : FVector::ZeroVector;
	Strength = FMath::Clamp(InStrength, 0.f, 1.f);
	T = 0.f;
}

void FBSHeroFlinch::Tick(float Dt, bool bFrozen, float Rise, float Decay)
{
	if (!IsActive())
	{
		return;
	}
	if (!bFrozen)
	{
		T += Dt;
	}
	if (T >= Rise + Decay)
	{
		T = BSAnimMath::Forever;
	}
}

float FBSHeroFlinch::Amount(float MaxDeg, float Rise, float Decay) const
{
	if (!IsActive())
	{
		return 0.f;
	}
	return Envelope(T, FMath::Max(Rise, 0.001f), FMath::Max(Decay, 0.001f)) * FMath::DegreesToRadians(MaxDeg) * Strength;
}

bool FBSHeroFlinch::AxisAngle(const FVector& Forward, const FVector& Up, float MaxDeg, float Rise, float Decay, float SideShare,
	FVector& OutAxis, float& OutAngle) const
{
	const float A = Amount(MaxDeg, Rise, Decay);
	if (A <= 0.f)
	{
		return false;
	}
	const FVector Fwd = Forward.GetSafeNormal();
	// Attaquant inconnu : le buste part en arrière (de face)
	const FVector PushDir = Dir.SizeSquared() > 0.0 ? Dir : -Fwd;
	const FVector Right = BSAnimMath::Cross(Fwd, Up);
	const FVector D = Fwd * FVector::DotProduct(PushDir, Fwd) + Right * (FVector::DotProduct(PushDir, Right) * SideShare);
	if (D.Size() < 0.001)
	{
		return false;
	}
	// Tourner autour de Up × D penche le buste vers D
	OutAxis = BSAnimMath::Cross(Up, D.GetSafeNormal()).GetSafeNormal();
	OutAngle = A * static_cast<float>(D.Size());
	return true;
}

// --- Animateur ----------------------------------------------------------------------------------------------------

FBSHeroAnimator::FBSHeroAnimator(const FBSHeroAnimConfig& InConfig, int64 InCosmeticSeed)
	: Config(InConfig), Seed(InCosmeticSeed)
{
}

float FBSHeroAnimator::NextUnit()
{
	// Hasard cosmétique (ADR-0007) : n'influe que sur l'image, jamais sur la partie
	return BSCrowdVariety::Unit(Seed, 1000 + Draws++);
}

void FBSHeroAnimator::Emit(const FBSAnimClip& Clip, float Rate, float Start, float Blend, bool bRestart)
{
	FBSClipCommand C;
	C.Clip = Clip.Clip;
	C.bLoop = Clip.bLoop;
	C.Rate = Rate;
	C.Start = Start;
	C.Blend = Blend;
	C.bRestart = bRestart;
	Pending.Add(C);
}

TArray<FBSClipCommand> FBSHeroAnimator::ConsumeCommands()
{
	TArray<FBSClipCommand> Out = Pending;
	Pending.Reset();
	return Out;
}

TArray<FBSHeroAnimCue> FBSHeroAnimator::ConsumeCues()
{
	TArray<FBSHeroAnimCue> Out = Cues;
	Cues.Reset();
	return Out;
}

bool FBSHeroAnimator::KitPlay(EBSHeroAnim Anim, float Hold, float From, float Blend)
{
	const FBSAnimClip& Clip = Config.Get(Anim);
	if (bSuspended || bDead || !Clip.IsValid())
	{
		return false;
	}
	Variant = FString();
	Current = Clip.Clip;
	Emit(Clip, 1.f, From, Blend, true);
	Lock = Hold;
	Tail = Hold < BSAnimMath::Forever ? FMath::Max(0.f, Clip.Length - From - Hold) : 0.f;
	return true;
}

void FBSHeroAnimator::KitAction(EBSHeroAnim Anim, float Hold)
{
	KitPlay(Anim, Hold, 0.f, Config.Blend);
}

void FBSHeroAnimator::KitSynced(EBSHeroAnim Anim, float WindupS, float TotalS)
{
	// L'impact du clip (méta « impact ») tombe au premier tick actif du coup ; geste tenu tout le coup
	const FBSAnimClip& Clip = Config.Get(Anim);
	if (!Clip.IsValid())
	{
		return;
	}
	// Fondu jamais plus long que l'armement : la pose de frappe est entière à l'impact (écart voulu avec Godot)
	KitPlay(Anim, TotalS, FMath::Clamp(Clip.Impact - WindupS, 0.f, Clip.Length), FMath::Min(Config.Blend, FMath::Max(WindupS, Config.SwingBlendMinS)));
}

void FBSHeroAnimator::OnSwing(int32 Step, bool bMoulinet, float WindupS, float TotalS)
{
	if (bMoulinet && !bSuspended && !bDead)
	{
		// Moulinet : tour complet du modèle, avec ou sans clip dédié (comme Godot)
		FBSHeroAnimCue Cue;
		Cue.bSpinModel = true;
		// Le tour porte la frappe : après un long armement, il attend et part juste avant elle, avec sa traînée
		Cue.SpinDelayS = FMath::Max(Config.SpinDelayS, WindupS - Config.SpinLeadS);
		Cue.SpinTurnS = Config.SpinTurnS;
		Cues.Add(Cue);
	}
	if (bMoulinet && Config.Get(EBSHeroAnim::Spin).IsValid())
	{
		KitSynced(EBSHeroAnim::Spin, WindupS, TotalS);
		return;
	}
	const int32 Index = FMath::Clamp(Step, 0, 2);
	const EBSHeroAnim Anim = Index == 0 ? EBSHeroAnim::Attack1 : (Index == 1 ? EBSHeroAnim::Attack2 : EBSHeroAnim::Attack3);
	KitSynced(Anim, WindupS, TotalS);
}

void FBSHeroAnimator::OnDashAttack(float WindupS, float HoldS)
{
	KitSynced(EBSHeroAnim::DashAttack, WindupS, HoldS);
}

void FBSHeroAnimator::OnDashAttackEnd()
{
	if (!bDead && Current == Config.Get(EBSHeroAnim::DashAttack).Clip)
	{
		Lock = FMath::Min(Lock, Config.DashAttackEndHoldS);
	}
}

void FBSHeroAnimator::OnDash()
{
	KitAction(EBSHeroAnim::Dash, Config.HoldDash);
}

bool FBSHeroAnimator::IsUltimateLanded() const
{
	return Config.UltimateLandedS > 0.f && Current == Config.Get(EBSHeroAnim::Ultimate).Clip && Lock <= Config.HoldUltimate - Config.UltimateLandedS;
}

void FBSHeroAnimator::OnJump()
{
	if (Lock <= 0.f || IsUltimateLanded())
	{
		KitPlay(EBSHeroAnim::Jump, 0.f, 0.f, Config.JumpBlend);
	}
}

void FBSHeroAnimator::OnPlungeStart()
{
	// Estoc plongeant : lame pointée vers le sol, tenue jusqu'à la réception
	const FBSAnimClip& Dive = Config.Get(EBSHeroAnim::Plunge);
	if (bSuspended || bDead || !Dive.IsValid() || Current == Dive.Clip)
	{
		return;
	}
	Variant = FString();
	Lock = BSAnimMath::Forever;
	Tail = 0.f;
	Current = Dive.Clip;
	Emit(Dive, 1.f, 0.f, Config.DiveBlendS, true);
}

void FBSHeroAnimator::OnPlungeLand()
{
	// La lame se plante : un genou à terre, le temps de la récupération
	const FBSAnimClip& Plant = Config.Get(EBSHeroAnim::PlungeLand);
	if (bSuspended || bDead || !Plant.IsValid() || Current != Config.Get(EBSHeroAnim::Plunge).Clip)
	{
		return;
	}
	Current = Plant.Clip;
	Emit(Plant, 1.f, 0.f, Config.PlantBlendS, true);
	Lock = Config.PlantHoldS;
}

void FBSHeroAnimator::OnChargeStart()
{
	KitPlay(EBSHeroAnim::Charge, BSAnimMath::Forever, 0.f, Config.ChargeBlend);
}

void FBSHeroAnimator::OnChargeCancel()
{
	if (Current != Config.Get(EBSHeroAnim::Charge).Clip)
	{
		return; // un coup reçu a déjà pris la place de la charge : son geste reste (écart voulu avec Godot)
	}
	Lock = 0.f;
	Tail = 0.f;
}

void FBSHeroAnimator::OnChargeRelease(float WindupS, float TotalS)
{
	KitSynced(EBSHeroAnim::ChargeRelease, WindupS, TotalS);
}

void FBSHeroAnimator::OnRising(float WindupS, float TotalS)
{
	KitSynced(EBSHeroAnim::Rising, WindupS, TotalS);
}

void FBSHeroAnimator::OnSkill()
{
	KitAction(EBSHeroAnim::Skill, Config.HoldSkill);
}

void FBSHeroAnimator::OnRecall()
{
	const FBSAnimClip& Clip = Config.Get(EBSHeroAnim::Skill);
	if (bSuspended || bDead || (Lock > 0.f && !IsUltimateLanded()) || !Clip.IsValid())
	{
		return;
	}
	constexpr float PullS = 0.25f;
	constexpr float PullRate = 1.6f;
	Variant = FString();
	Current = Clip.Clip;
	Emit(Clip, -PullRate, FMath::Min(PullS * PullRate, Clip.Length), Config.Blend * 0.6f, true);
	Lock = PullS;
	Tail = 0.f;
}

void FBSHeroAnimator::OnCatch(const FVector& PushWorld)
{
	if (!bSuspended && !bDead)
	{
		Flinch.Push(PushWorld, 0.45f);
	}
}

void FBSHeroAnimator::OnUltimate()
{
	KitAction(EBSHeroAnim::Ultimate, Config.HoldUltimate);
}

void FBSHeroAnimator::OnAttackCancelled()
{
	Lock = 0.f;
}

void FBSHeroAnimator::OnHealthDrop()
{
	if (!bDead)
	{
		bHitPending = true;
	}
}

void FBSHeroAnimator::OnHurt(const FVector& PushWorld, float Knockback)
{
	if (bSuspended || bDead)
	{
		return;
	}
	bHitPending = false;
	if (Knockback >= Config.HeavyKnockback && Config.Get(EBSHeroAnim::HitHeavy).IsValid())
	{
		KitPlay(EBSHeroAnim::HitHeavy, Config.HoldHitHeavy, Config.HitFromS, Config.HitBlend);
		return;
	}
	KitPlay(EBSHeroAnim::Hit, Config.HoldHit, Config.HitFromS, Config.HitBlend);
	Flinch.Push(PushWorld, 1.f);
}

void FBSHeroAnimator::OnDeath()
{
	if (bDead)
	{
		return;
	}
	const FBSAnimClip& Death = Config.Get(EBSHeroAnim::Death);
	bDead = true;
	bHitPending = false;
	Variant = FString();
	Lock = BSAnimMath::Forever;
	Tail = 0.f;
	if (!bSuspended && Death.IsValid())
	{
		Current = Death.Clip;
		Emit(Death, 1.f, 0.f, Config.Blend, true);
	}
}

void FBSHeroAnimator::OnRespawn()
{
	bDead = false;
	Lock = 0.f;
	Tail = 0.f;
	MinVy = 0.f;
	Current = FString();
	bRunning = false;
}

void FBSHeroAnimator::Suspend()
{
	bSuspended = true;
	Lock = BSAnimMath::Forever;
	Variant = FString();
}

void FBSHeroAnimator::Resume()
{
	bSuspended = false;
	Lock = 0.f;
	MinVy = 0.f;
	Current = FString();
}

void FBSHeroAnimator::OnLanded(float GroundSpeed)
{
	const float Fall = -MinVy;
	MinVy = 0.f;
	if (bSuspended || bDead || Lock > 0.f || Fall < Config.LandMinFallSpeed)
	{
		return;
	}
	const bool bMoving = GroundSpeed > Config.MoveThresholdMS;
	// En course, la réception est brève (la course reprend) ; à l'arrêt, les genoux amortissent jusqu'au bout
	const float Hold = bMoving ? Config.LandLockMovingS : Config.Get(EBSHeroAnim::Land).Length * Config.LandHoldStill;
	KitPlay(EBSHeroAnim::Land, Hold, 0.f, Config.LandBlend);
	bRunning = bMoving;
}

bool FBSHeroAnimator::PlayLoop(const FBSAnimClip& Clip, float Rate, float Blend, bool bPlaying, FBSClipCommand& Out)
{
	if (!Clip.IsValid())
	{
		return false;
	}
	Out = FBSClipCommand();
	Out.Clip = Clip.Clip;
	Out.bLoop = Clip.bLoop;
	Out.Rate = Rate;
	Out.Blend = Blend;
	Out.bRestart = !(Clip.Clip == Current && bPlaying);
	Current = Clip.Clip;
	return true;
}

bool FBSHeroAnimator::Tick(const FBSHeroAnimInput& In, FBSClipCommand& Out)
{
	Flinch.Tick(In.Dt, In.bFrozen, FMath::Max(Config.FlinchRiseS, 0.001f), FMath::Max(Config.FlinchDecayS, 0.001f));
	const bool bLanded = !bWasOnFloor && In.bOnFloor;
	bWasOnFloor = In.bOnFloor;
	if (bSuspended || bDead)
	{
		return false;
	}
	if (bLanded)
	{
		OnLanded(In.GroundSpeedMS);
	}
	if (bHitPending)
	{
		// Vie perdue sans direction (dégâts doux, réseau) : coup de face, réaction atténuée
		bHitPending = false;
		KitPlay(EBSHeroAnim::Hit, Config.HoldHit, Config.HitFromS, Config.HitBlend);
		Flinch.Push(FVector::ZeroVector, Config.SoftFlinchStrength);
	}
	if (!In.bOnFloor)
	{
		MinVy = FMath::Min(MinVy, In.VerticalSpeedMS);
	}
	// Un clip lancé par un événement de cette image : le lecteur ne l'a pas encore avancé
	const bool bPlaying = !In.bClipFinished || !Pending.IsEmpty();
	if (Lock > 0.f)
	{
		// Gel sur coup : le clip est en pause, le geste tenu aussi (écart voulu avec Godot)
		if (!In.bFrozen)
		{
			Lock -= In.Dt;
		}
		return false;
	}
	const float V = In.GroundSpeedMS;
	if (Tail > 0.f)
	{
		if (!In.bFrozen)
		{
			Tail -= In.Dt;
		}
		const bool bMoving = V > Config.MoveThresholdMS || !In.bOnFloor;
		if (!(bMoving && Config.bTailCancel) && bPlaying)
		{
			return false;
		}
		Tail = 0.f;
	}
	if (!In.bOnFloor)
	{
		if (Current == Config.Get(EBSHeroAnim::Jump).Clip && !Current.IsEmpty() && bPlaying)
		{
			return false;
		}
		const FBSAnimClip& Air = Config.Get(EBSHeroAnim::Air);
		if (Air.IsValid() && Current != Air.Clip)
		{
			Variant = FString();
			return PlayLoop(Air, 1.f, Config.AirBlend, bPlaying, Out);
		}
		return false;
	}
	const FBSAnimClip& Run = Config.Get(EBSHeroAnim::Run);
	const FBSAnimClip& Idle = Config.Get(EBSHeroAnim::Idle);
	if (V > Config.MoveThresholdMS)
	{
		if (!bRunning)
		{
			bRunning = true;
			const bool bFromRest = Current == Idle.Clip || (!Variant.IsEmpty() && Current == Variant)
				|| Current == Config.Get(EBSHeroAnim::RunStop).Clip;
			if (bFromRest && KitPlay(EBSHeroAnim::RunStart, Config.Get(EBSHeroAnim::RunStart).Length * Config.RunStartHold, 0.f, Config.RunBlend))
			{
				return false;   // l'ordre est dans ConsumeCommands
			}
		}
		Variant = FString();
		const float Rate = FMath::Clamp(V / FMath::Max(Config.RunSpeedRefMS, 0.1f), 0.6f, 1.6f);   // cadence des pieds
		if (!Current.IsEmpty() && Current == Config.Get(EBSHeroAnim::RunStart).Clip && Run.IsValid())
		{
			// La course reprend au même instant de son cycle que la fin du démarrage (fabriqué ainsi)
			Out = FBSClipCommand();
			Out.Clip = Run.Clip;
			Out.bLoop = Run.bLoop;
			Out.Rate = Rate;
			Out.Start = BSAnimMath::Wrap(In.ClipTime, Run.Length);
			Out.Blend = Config.RunBlend;
			Out.bRestart = true;
			Current = Run.Clip;
			return true;
		}
		return PlayLoop(Run, Rate, Config.Blend, bPlaying, Out);
	}
	if (bRunning)
	{
		bRunning = false;
		if (Current == Run.Clip && KitPlay(EBSHeroAnim::RunStop, Config.Get(EBSHeroAnim::RunStop).Length * Config.RunStopHold, 0.f, Config.RunBlend))
		{
			return false;
		}
	}
	return Rest(In, Out);
}

// --- Repos : idle ancré et variantes d'attente -------------------------------------------------------------------

void FBSHeroAnimator::ArmVariant()
{
	Still = 0.f;
	if (Config.RestDelayMin >= 0.f && Config.RestDelayMax >= Config.RestDelayMin && !Config.RestVariants.IsEmpty())
	{
		Wait = BSAnimMath::Lerp(Config.RestDelayMin, Config.RestDelayMax, NextUnit());
	}
	else
	{
		Wait = BSAnimMath::Forever;
	}
}

bool FBSHeroAnimator::StartVariant(FBSClipCommand& Out)
{
	// Une variante au hasard selon son poids, jamais deux fois la même de suite
	TArray<int32> Names;
	float Total = 0.f;
	for (int32 I = 0; I < Config.RestVariants.Num(); ++I)
	{
		const FBSRestVariant& R = Config.RestVariants[I];
		if (R.Clip.IsValid() && (R.Clip.Clip != LastVariant || Config.RestVariants.Num() == 1))
		{
			Names.Add(I);
			Total += FMath::Max(R.Weight, 0.f);
		}
	}
	if (Names.IsEmpty())
	{
		Wait = BSAnimMath::Forever;
		return false;
	}
	float Roll = NextUnit() * Total;
	int32 Pick = Names[Names.Num() - 1];
	for (const int32 I : Names)
	{
		Roll -= FMath::Max(Config.RestVariants[I].Weight, 0.f);
		if (Roll <= 0.f)
		{
			Pick = I;
			break;
		}
	}
	const FBSAnimClip& Clip = Config.RestVariants[Pick].Clip;
	Variant = Clip.Clip;
	LastVariant = Clip.Clip;
	Current = Clip.Clip;
	Out = FBSClipCommand();
	Out.Clip = Clip.Clip;
	Out.bLoop = false;
	Out.Blend = Config.RestBlendInS;
	Out.bRestart = true;
	return true;
}

bool FBSHeroAnimator::Rest(const FBSHeroAnimInput& In, FBSClipCommand& Out)
{
	const FBSAnimClip& Idle = Config.Get(EBSHeroAnim::Idle);
	const bool bPlaying = !In.bClipFinished;
	if (!Variant.IsEmpty())
	{
		if (Current == Variant && bPlaying)
		{
			return false;
		}
		Variant = FString();
		const bool bPlay = PlayLoop(Idle, 1.f, Config.RestBlendOutS, false, Out);
		ArmVariant();
		return bPlay;
	}
	if (Current != Idle.Clip)
	{
		ArmVariant();
	}
	const bool bPlay = PlayLoop(Idle, 1.f, Config.RestBlendInS, bPlaying, Out) && Out.bRestart;
	Still += In.Dt;
	if (Still >= Wait)
	{
		FBSClipCommand VariantCmd;
		if (StartVariant(VariantCmd))
		{
			Out = VariantCmd;
			return true;
		}
	}
	return bPlay;
}
