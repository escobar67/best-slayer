#include "Audio/BSAudioRules.h"

#include <cmath>

// --- Tables ---------------------------------------------------------------------------------------------------------

void FBSStringTable::Set(const FString& Key, const FString& Value)
{
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (Keys[I] == Key)
		{
			Values[I] = Value;
			return;
		}
	}
	Keys.Add(Key);
	Values.Add(Value);
}

FString FBSStringTable::Get(const FString& Key) const
{
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (Keys[I] == Key)
		{
			return Values[I];
		}
	}
	return FString();
}

bool FBSStringTable::Has(const FString& Key) const
{
	return Keys.Contains(Key);
}

void FBSStringListTable::Set(const FString& Key, const TArray<FString>& List)
{
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (Keys[I] == Key)
		{
			Values[I] = List;
			return;
		}
	}
	Keys.Add(Key);
	Values.Add(List);
}

const TArray<FString>* FBSStringListTable::Find(const FString& Key) const
{
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (Keys[I] == Key)
		{
			return &Values[I];
		}
	}
	return nullptr;
}

void FBSFloatTable::Set(const FString& Key, float Value)
{
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (Keys[I] == Key)
		{
			Values[I] = Value;
			return;
		}
	}
	Keys.Add(Key);
	Values.Add(Value);
}

float FBSFloatTable::Get(const FString& Key, float Fallback) const
{
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (Keys[I] == Key)
		{
			return Values[I];
		}
	}
	return Fallback;
}

bool FBSFloatTable::Has(const FString& Key) const
{
	return Keys.Contains(Key);
}

const FBSBossPresence* FBSAudioConfig::FindPresence(const FString& BossId) const
{
	for (const FBSBossPresence& P : Presence)
	{
		if (P.BossId == BossId)
		{
			return &P;
		}
	}
	return nullptr;
}

const FBSWalkerDef* FBSBodyRules::Find(const FString& Id) const
{
	for (const FBSWalkerDef& W : Walkers)
	{
		if (W.Id == Id) { return &W; }
	}
	return nullptr;
}

const TArray<FBSPlacePoint>* FBSPlaces::Find(const FString& MapId) const
{
	for (int32 I = 0; I < Maps.Num() && I < Points.Num(); ++I)
	{
		if (Maps[I] == MapId) { return &Points[I]; }
	}
	return nullptr;
}

const FBSSoundEventDef* FBSAudioConfig::FindEvent(const FString& Id) const
{
	if (Id.IsEmpty())
	{
		return nullptr;
	}
	for (const FBSSoundEventDef& Ev : Events)
	{
		if (Ev.Id == Id)
		{
			return &Ev;
		}
	}
	return nullptr;
}

// --- Choix des sons -------------------------------------------------------------------------------------------------

namespace
{
	/** Valeur de la table si l'événement est déclaré, sinon Fallback. */
	FString Declared(const FBSAudioConfig& Cfg, const FBSStringTable& Table, const FString& Key, const FString& Fallback)
	{
		const FString Ev = Table.Get(Key);
		return !Ev.IsEmpty() && Cfg.HasEvent(Ev) ? Ev : Fallback;
	}
}

FString FBSAudioRules::DeathEvent(const FBSAudioConfig& Cfg, const FString& EnemyId)
{
	return Declared(Cfg, Cfg.EnemyDeaths, EnemyId, Cfg.CombatEvents.Get(TEXT("killed")));
}

FString FBSAudioRules::VocalEvent(const FBSAudioConfig& Cfg, const FString& EnemyId)
{
	return Declared(Cfg, Cfg.EnemyVocals, EnemyId, FString());
}

FString FBSAudioRules::TelegraphEvent(const FBSAudioConfig& Cfg, const FString& EnemyId)
{
	return Declared(Cfg, Cfg.EnemyTelegraphs, EnemyId, TEXT("telegraph"));
}

FString FBSAudioRules::StrikeEvent(const FBSAudioConfig& Cfg, const FString& EnemyId)
{
	return Cfg.EnemyStrikes.Get(Cfg.EnemyStrikes.Has(EnemyId) ? EnemyId : FString(TEXT("*")));
}

const TCHAR* FBSAudioRules::FuseCue(float Progress)
{
	return Progress < 0.45f ? TEXT("enemy.fuse_tick") : (Progress < 0.78f ? TEXT("enemy.fuse_tick_2") : TEXT("enemy.fuse_tick_3"));
}

const TCHAR* FBSAudioRules::HurtCue(const FBSAudioConfig& Cfg, float Share)
{
	if (!Cfg.Hurt.bOn || Share < 0.f) { return TEXT("hero.hurt"); }
	return Share >= Cfg.Hurt.Heavy ? TEXT("hero.hurt_heavy") : (Share < Cfg.Hurt.Light ? TEXT("hero.hurt_light") : TEXT("hero.hurt"));
}

const TCHAR* FBSAudioRules::RarityCue(int32 Rank)
{
	return Rank >= 4 ? TEXT("ui.rarity_4") : (Rank == 3 ? TEXT("ui.rarity_3") : (Rank >= 1 ? TEXT("ui.rarity_2") : TEXT("ui.rarity_1")));
}

FString FBSAudioRules::BossTelegraphEvent(const FBSAudioConfig& Cfg, const FString& BossId, const FString& Attack)
{
	if (!Attack.IsEmpty() && Cfg.HasEvent(FString(TEXT("bos_")) + BossId + TEXT("_windup_") + Attack))
	{
		const FString Short = FString(TEXT("telegraph_court_")) + BossId;
		if (Cfg.HasEvent(Short)) { return Short; }
	}
	return Declared(Cfg, Cfg.BossTelegraphs, BossId, TEXT("telegraph"));
}

FString FBSAudioRules::BossVocalEvent(const FBSAudioConfig& Cfg, const FString& BossId)
{
	return Declared(Cfg, Cfg.BossVocals, BossId, FString());
}

FString FBSAudioRules::ShotEvent(const FBSAudioConfig& Cfg, const FString& EnemyId)
{
	return Declared(Cfg, Cfg.EnemyShots, EnemyId, FString());
}

FString FBSAudioRules::DamageTypeEvent(const FBSAudioConfig& Cfg, const FString& DamageType)
{
	// Godot ne vérifie pas que l'événement est déclaré ; jouer un son absent est sans effet, même résultat.
	return Cfg.DamageTypes.Get(DamageType);
}

void FBSAudioRules::ImpactLayers(const FBSAudioConfig& Cfg, EBSImpactTarget Target, const FString& TargetId, bool bSoft,
	bool bFromHero, int32 FinalDamage, TArray<FString>& Out)
{
	Out.Reset();
	if (bSoft || !bFromHero || FinalDamage <= 0)
	{
		return;
	}
	const TArray<FString>* List = Target == EBSImpactTarget::Boss ? Cfg.BossImpacts.Find(TargetId)
		: (Target == EBSImpactTarget::Hero ? Cfg.HeroImpacts.Find(TargetId) : Cfg.EnemyImpacts.Find(TargetId));
	if (List != nullptr)
	{
		for (const FString& Layer : *List)
		{
			Out.Add(Layer);
		}
	}
}

FString FBSAudioRules::VoiceEvent(const FBSAudioConfig& Cfg, const FString& Key, const FString& Who)
{
	if (!Who.IsEmpty())
	{
		const FString Specific = Cfg.VoiceEvents.Get(Key + TEXT("_") + Who);
		if (!Specific.IsEmpty() && Cfg.HasEvent(Specific))
		{
			return Specific;
		}
	}
	const FString Generic = Cfg.VoiceEvents.Get(Key);
	return !Generic.IsEmpty() && Cfg.HasEvent(Generic) ? Generic : FString();
}

bool FBSAudioRules::VoiceAllowed(int64 NowMs, int64 LastVoiceMs, int64 LastP1Ms, int64 GapMs, int64 GuardMs)
{
	if (LastVoiceMs >= 0 && NowMs - LastVoiceMs < GapMs)
	{
		return false;
	}
	return LastP1Ms < 0 || NowMs - LastP1Ms >= GuardMs;
}

float FBSAudioRules::DistanceFloorDb(float DistanceDb, const FBSSoundEventDef& Ev)
{
	return Ev.bHasFloorDb ? FMath::Max(DistanceDb, Ev.FloorDb) : DistanceDb;
}

float FBSAudioRules::PitchVarOf(const FBSAudioConfig& Cfg, const FBSSoundEventDef& Ev)
{
	return Ev.PitchVar >= 0.f ? Ev.PitchVar : Cfg.PitchVariation;
}

float FBSAudioRules::BusTrimDb(const FBSAudioConfig& Cfg, const FString& Bus)
{
	return Cfg.BusTrimDb.Get(Bus, 0.f);
}

bool FBSAudioRules::ArenaSounds(bool bMenuWorld, bool bAwaitMatch, bool bMatchLive)
{
	return !bMenuWorld && (!bAwaitMatch || bMatchLive);
}

bool FBSAudioRules::Ducks(EBSDuckRule Rule, bool bBossPresent)
{
	return Rule == EBSDuckRule::Always || (Rule == EBSDuckRule::BossOnly && bBossPresent);
}

FString FBSAudioRules::HeroSfx(const FBSStringTable& Sfx, const FString& Key, const FString& Fallback)
{
	return Sfx.Has(Key) ? Sfx.Get(Key) : Fallback;
}

EBSHeroSwingKind FBSAudioRules::SwingKind(bool bThrust, bool bMoulinet, bool bFinisher, bool bDashAttack)
{
	if (bThrust)
	{
		return EBSHeroSwingKind::Thrust;
	}
	if (bMoulinet)
	{
		return EBSHeroSwingKind::Spin;
	}
	return bFinisher && !bDashAttack ? EBSHeroSwingKind::Finisher : EBSHeroSwingKind::Swing;
}

float FBSAudioRules::SwingPitch(const FBSAudioConfig& Cfg, int32 Step)
{
	return Cfg.SwingPitch.Num() == 0 ? 1.f : Cfg.SwingPitch[FMath::Clamp(Step, 0, Cfg.SwingPitch.Num() - 1)];
}

const TCHAR* FBSAudioRules::SwingKey(EBSHeroSwingKind Kind)
{
	switch (Kind)
	{
	case EBSHeroSwingKind::Spin: return TEXT("spin");
	case EBSHeroSwingKind::Finisher: return TEXT("finisher");
	case EBSHeroSwingKind::Thrust: return TEXT("thrust");
	default: return TEXT("swing");
	}
}

float FBSAudioRules::FinalVolumeDb(const FBSAudioConfig& Cfg, const FBSSoundEventDef& Ev, float VariationDb,
	float DistanceDb, float DuckDbNow)
{
	float Db = Ev.VolumeDb + BusTrimDb(Cfg, Ev.Bus) + VariationDb + (Ev.bUi ? 0.f : DistanceFloorDb(DistanceDb, Ev));
	if (Ev.Priority >= 4)
	{
		Db += DuckDbNow;
	}
	return Db;
}

float FBSAudioRules::FinalPitch(const FBSSoundEventDef& Ev, float VariationPitch)
{
	return VariationPitch * Ev.Pitch;
}

// --- Déclencheurs (audio_cues.json) ---------------------------------------------------------------------------------

const TArray<FBSCueTerm>* FBSCueTable::Find(const FString& Cue) const
{
	for (int32 I = 0; I < Cues.Num(); ++I)
	{
		if (Cues[I] == Cue)
		{
			return &Terms[I];
		}
	}
	return nullptr;
}

namespace
{
	void AddDeclared(const FBSAudioConfig& Cfg, const FString& Ev, TArray<FString>& Out)
	{
		if (Cfg.HasEvent(Ev) && !Out.Contains(Ev))
		{
			Out.Add(Ev);
		}
	}

	void ResolveTerm(const FBSAudioConfig& Cfg, const FBSCueTerm& Term, const FBSCueContext& Ctx, TArray<FString>& Out)
	{
		switch (Term.Rule)
		{
		case EBSCueRule::HeroSfx:
			AddDeclared(Cfg, Ctx.HeroSfx != nullptr ? FBSAudioRules::HeroSfx(*Ctx.HeroSfx, Term.Arg, Term.Fallback) : Term.Fallback, Out);
			break;
		case EBSCueRule::Telegraph:
		case EBSCueRule::TelegraphOnly:
			AddDeclared(Cfg, Ctx.bBoss ? FBSAudioRules::BossTelegraphEvent(Cfg, Ctx.Who, Ctx.Attack) : FBSAudioRules::TelegraphEvent(Cfg, Ctx.Who), Out);
			if (Term.Rule == EBSCueRule::Telegraph)
			{
				AddDeclared(Cfg, Ctx.bBoss ? FBSAudioRules::BossVocalEvent(Cfg, Ctx.Who) : FBSAudioRules::VocalEvent(Cfg, Ctx.Who), Out);
			}
			break;
		case EBSCueRule::Vocal:
			AddDeclared(Cfg, Ctx.bBoss ? FBSAudioRules::BossVocalEvent(Cfg, Ctx.Who) : FBSAudioRules::VocalEvent(Cfg, Ctx.Who), Out);
			break;
		case EBSCueRule::Death:
			AddDeclared(Cfg, FBSAudioRules::DeathEvent(Cfg, Ctx.Who), Out);
			break;
		case EBSCueRule::Shot:
			AddDeclared(Cfg, FBSAudioRules::ShotEvent(Cfg, Ctx.Who), Out);
			break;
		case EBSCueRule::ReadDodge:
			AddDeclared(Cfg, Ctx.ReadDodgeSound, Out);
			break;
		case EBSCueRule::Voice:
			if (Cfg.HeroVoices.bOn) { AddDeclared(Cfg, FString(TEXT("voix_")) + Ctx.Who + TEXT("_") + Term.Arg, Out); }
			break;
		case EBSCueRule::Who:
			AddDeclared(Cfg, Term.Arg + TEXT("_") + Ctx.Who, Out);
			break;
		case EBSCueRule::Strike:
			AddDeclared(Cfg, FBSAudioRules::StrikeEvent(Cfg, Ctx.Who), Out);
			break;
		default:
			AddDeclared(Cfg, Term.Arg, Out);
			break;
		}
	}
}

void FBSAudioRules::ResolveCue(const FBSAudioConfig& Cfg, const FBSCueTable& Cues, const FString& Cue,
	const FBSCueContext& Ctx, TArray<FString>& Out)
{
	Out.Reset();
	const TArray<FBSCueTerm>* Terms = Cues.Find(Cue);
	if (Terms == nullptr)
	{
		AddDeclared(Cfg, Cue, Out);
		return;
	}
	for (const FBSCueTerm& Term : *Terms)
	{
		ResolveTerm(Cfg, Term, Ctx, Out);
	}
}

// --- Boss -----------------------------------------------------------------------------------------------------------

bool FBSAudioRules::BossOwnsSounds(const FBSCueTable& Cues, const FString& BossId)
{
	return Cues.BossOwnSounds.Contains(BossId);
}

bool FBSAudioRules::BossAnimSoundHere(const FBSCueTable& Cues, const FString& BossId, const FString& Clip)
{
	if (Cues.BossClipsElsewhere.Contains(Clip))
	{
		return false;
	}
	return !BossOwnsSounds(Cues, BossId) || Cues.BossClipsAlwaysHere.Contains(Clip);
}

float FBSAudioRules::PresenceLoopDb(const FBSPresenceLoop& Loop, float MoveShare)
{
	return Loop.Db + Loop.MovingDb * FMath::Clamp(MoveShare, 0.f, 1.f);
}

float FBSAudioRules::PresenceLoopPitch(const FBSPresenceLoop& Loop, float Rpm)
{
	if (!Loop.bPitchFromRpm)
	{
		return 1.f;
	}
	const float Ref = FMath::Max(Loop.RpmRef, 1.f);
	return FMath::Clamp(FMath::Abs(Rpm) / Ref, Loop.PitchMin, Loop.PitchMax);
}

float FBSAudioRules::PresenceVocalDelay(int32 N, float MinS, float MaxS)
{
	const double X = std::sin(static_cast<double>(N) * 91.345 + 7.13) * 43758.5453;
	const float Frac = static_cast<float>(X - std::floor(X));
	return MinS + (MaxS - MinS) * Frac;
}

bool FBSAudioRules::LowHealthBeat(float Life, float Ratio, bool bActive, float Dt, float& LeftS)
{
	if (!bActive || Life <= 0.f || Life > Ratio)
	{
		LeftS = 0.f;
		return false;
	}
	LeftS -= Dt;
	if (LeftS > 0.f)
	{
		return false;
	}
	constexpr float CalmS = 1.15f;
	constexpr float LastS = 0.75f;
	LeftS = FMath::Lerp(LastS, CalmS, FMath::Clamp(Life / FMath::Max(Ratio, 0.001f), 0.f, 1.f));
	return true;
}

float FBSAudioRules::EnginePriority(int32 Priority)
{
	return static_cast<float>(FMath::Clamp(5 - Priority, 1, 4));
}

FBSReverbParams FBSReverbParams::From(const FBSArenaReverb& R)
{
	FBSReverbParams P;
	if (!R.bOn)
	{
		return P;
	}
	const float Room = FMath::Clamp(R.RoomSize, 0.f, 1.f);
	P.DecayTime = 0.3f + 2.7f * Room;
	P.DecayHFRatio = FMath::Clamp(1.f - 0.8f * FMath::Clamp(R.Damping, 0.f, 1.f), 0.1f, 2.f);
	P.Diffusion = FMath::Clamp(R.Spread, 0.f, 1.f);
	P.Density = FMath::Clamp(0.5f + 0.5f * Room, 0.f, 1.f);
	// hipass (passe-haut de Godot) n'a pas d'équivalent dans UReverbEffect : GainHF garde sa valeur par défaut.
	P.ReflectionsDelay = FMath::Clamp(R.PredelayMs / 1000.f, 0.f, 0.3f);
	P.LateDelay = FMath::Clamp(R.PredelayMs / 1000.f * (1.f + FMath::Clamp(R.PredelayFeedback, 0.f, 1.f)), 0.f, 0.1f);
	P.Volume = FMath::Clamp(R.Wet / 0.2f, 0.f, 1.f);
	return P;
}
