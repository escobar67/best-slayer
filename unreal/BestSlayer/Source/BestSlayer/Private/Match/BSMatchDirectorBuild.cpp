// ABSMatchDirector, deuxième partie : mutateurs, Double Boss, Uniques et transformations du héros.

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Match/BSMatchAura.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSMatchNight.h"
#include "Presentation/BSBossStage.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Vfx/BSVfxTypes.h"

namespace
{
	constexpr int32 MatchBuildSlot = 1;
	/** Annonce au sol du jumeau avant qu'il surgisse (s). */
	constexpr float MatchTwinWarnS = 1.2f;
	constexpr float MatchTwinMarkScale = 3.6f;
	/** La barre passe à l'autre boss quand le joueur ne touche plus celui qu'elle montre depuis ce temps (s). */
	constexpr double MatchBossHoldS = 2.0;
	constexpr float MatchGainShake = 0.5f;

	/** Danger en cuivre, aide en or, neutre en acier : jamais les couleurs des attaques. */
	FLinearColor MatchThreatColor(int32 Threat)
	{
		if (Threat > 0) { return FLinearColor(FColor(200, 145, 90)); }
		return Threat < 0 ? FLinearColor(FColor(255, 201, 60)) : FLinearColor(FColor(158, 198, 206));
	}
}

// --- Mutateurs ------------------------------------------------------------------------------------------------------

void ABSMatchDirector::StartMutators()
{
	FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	if (!P)
	{
		return;
	}
	if (!Mutators.IsEmpty())
	{
		TArray<FString> Ids;
		if (Mutators != TEXT("off")) { Mutators.ParseIntoArray(Ids, TEXT(","), true); }
		P->SetMutators(Ids);
	}
	const FBSMutatorSet& Set = P->Mutators();
	if (Set.Active().Num() == 0)
	{
		return;
	}
	TArray<FString> Errors;
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("mutators.json"), MutatorsJson, Errors))
	{
		// Un mutateur qu'on ne peut pas jouer en entier ne se joue pas du tout
		P->SetMutators({});
		return;
	}
	if (Set.HasHook(TEXT("boss_count")))
	{
		Run->SetBossRules(FMath::RoundToInt(Set.Hook(TEXT("boss_count"), 1.0)), static_cast<float>(Set.Hook(TEXT("boss_health_mult"), 1.0)));
	}
	KillHealPct = static_cast<float>(Set.Hook(TEXT("on_kill_heal_pct"), 0.0));
	FBSHeroStats Foe;
	Foe.LoadCatalog(P->GetData().Stats);
	Mutation = Set.EnemyEffect(Foe);
	if (Mutation.AttackCooldownMult != 1.f)
	{
		SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ABSMatchDirector::HandleActorSpawned));
	}
	bNightWaits = Set.HasHook(TEXT("neon_night"));
	BannerIn = P->GetData().Mutators.BannerDelay;
	UE_LOG(LogBestSlayer, Log, TEXT("Mutateurs : %s"), *FString::Join(GetMutatorNames(), TEXT(", ")));
}

TArray<FString> ABSMatchDirector::GetMutatorNames() const
{
	TArray<FString> Out;
	if (const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr)
	{
		for (const FBSMutatorDef& M : P->Mutators().Active()) { Out.Add(M.Label); }
	}
	return Out;
}

void ABSMatchDirector::TickMutators(float Dt)
{
	if (BannerIn < 0.f || bFinished)
	{
		return;
	}
	BannerIn -= Dt;
	if (BannerIn >= 0.f)
	{
		return;
	}
	BannerIn = -1.f;
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	if (!P)
	{
		return;
	}
	// banner_seconds couvre l'annonce entière, comme le bandeau de Godot : à plusieurs, chacun prend sa part
	const double Share = static_cast<double>(P->GetData().Mutators.BannerSeconds) / static_cast<double>(FMath::Max(P->Mutators().Active().Num(), 1));
	for (const FBSMutatorDef& M : P->Mutators().Active())
	{
		Say(FString(TEXT("Mutateur : ")) + M.Label, M.Description, MatchThreatColor(M.Threat), true, FMath::Max(Share, FBSMatchToast::BigLifeS));
	}
	Chime(TEXT("transformation"));
	if (bNightWaits)
	{
		bNightWaits = false;
		Night = ABSMatchNight::Fall(*this, MutatorsJson, BossJson);
	}
}

void ABSMatchDirector::HandleActorSpawned(AActor* Spawned)
{
	// Apparition différée : l'ennemi n'a pas encore lu ses données
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Spawned)) { Enemy->AttackCooldownScale = Mutation.AttackCooldownMult; }
}

void ABSMatchDirector::HealOnKill(int32 Slot)
{
	UBSMatchHeroRig* R = RigOf(Slot);
	if (R && KillHealPct > 0.f && !R->IsDead())
	{
		R->Heal(FBSMutatorSet::KillHeal(R->GetHealth(), R->GetMaxHealth(), KillHealPct) - R->GetHealth());
	}
}

// --- Double Boss ----------------------------------------------------------------------------------------------------

void ABSMatchDirector::TickTwins(float Dt)
{
	if (Twins.Num() == 0 || bFinished)
	{
		return;
	}
	if (TwinIn < 0.f)
	{
		// L'entrée du premier garde la scène pour elle
		if (Boss.IsValid() && Boss->GetBossState() == EBSBossState::Intro)
		{
			return;
		}
		TwinIn = MatchTwinWarnS;
		const FVector Feet = FloorAt(Twins[0].At);
		ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, static_cast<float>(Twins[0].AISeed % 360), MatchTwinWarnS, false, MatchTwinMarkScale);
		Say(TEXT("Ils sont deux"), TEXT("Un second boss entre dans l'arène"), MatchThreatColor(1), true);
		TeamSound(TEXT("match.group_spawn"), false, Feet, true);
		return;
	}
	TwinIn -= Dt;
	if (TwinIn > 0.f)
	{
		return;
	}
	TwinIn = -1.f;
	const FBSMatchBossOrder Order = Twins[0];
	Twins.RemoveAt(0);
	SpawnBoss(Order);
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(RevealBeat.Shake * 0.7f); }
	if (UBSMatchHeroRig* R = Rig.Get()) { R->RumbleBy(RevealBeat.Shake * 0.7f); }
}

void ABSMatchDirector::FollowBoss()
{
	if (bFinished)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Shown = INDEX_NONE;
	int32 Latest = INDEX_NONE;
	for (int32 i = 0; i < Bosses.Num() && i < BossSeen.Num(); ++i)
	{
		const ABSBossBase* B = Bosses[i].Get();
		if (!B)
		{
			continue;
		}
		FBossSeen& Seen = BossSeen[i];
		if (Seen.Health >= 0.f && B->GetHealth() < Seen.Health - 0.01f) { Seen.HitAt = Now; }
		Seen.Health = B->GetHealth();
		if (B == Boss.Get()) { Shown = i; }
		if (Latest == INDEX_NONE || Seen.HitAt > BossSeen[Latest].HitAt) { Latest = i; }
	}
	if (Shown != INDEX_NONE && Latest != Shown && BossSeen[Latest].HitAt > 0.0 && Now - BossSeen[Shown].HitAt > MatchBossHoldS)
	{
		Boss = Bosses[Latest];
	}
}

// --- Objets ---------------------------------------------------------------------------------------------------------

void ABSMatchDirector::TakeItem(const FBSItemDef& Item)
{
	UBSMatchHeroRig* R = Rig.Get();
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Player = P ? P->Player(MatchBuildSlot) : nullptr;
	if (!R)
	{
		return;
	}
	const TArray<FBSTransformationDef> Gained = bLoot && Player && Player->Stats ? Loot.Take(Item, *Player->Stats) : TArray<FBSTransformationDef>();
	SyncStats();
	R->TakeItem(Item);
	ACharacter* Hero = Cast<ACharacter>(R->GetOwner());
	for (const FBSTransformationDef& T : Gained)
	{
		R->TakeSpecial(T.Special, T.Source());
		if (bReplaying) { continue; } // déjà fêtée avant la suspension
		const FLinearColor Color = BSVfxMath::HexToLinear(T.Color, FLinearColor(0.7f, 0.8f, 0.9f));
		if (Hero) { UBSMatchAuraComponent::Gain(*Hero, Color, T.Scale); }
		const FString Kind = T.bAwakening ? FString(TEXT("ÉVEIL : ")) : FString(TEXT("TRANSFORMATION : "));
		Say(Kind + T.Name.ToUpper(), T.Sub, Color, true);
		if (Toasts.Num() > 0) { Toasts.Last().bPersonal = true; }
		Chime(TEXT("transformation"));
		if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(MatchGainShake); }
		R->RumbleBy(MatchGainShake);
		UE_LOG(LogBestSlayer, Log, TEXT("Transformation gagnée : %s"), *T.Id);
	}
}
