// ABSMatchDirector, deuxième partie : mutateurs, Double Boss, Uniques et transformations du héros.

#include "BestSlayer.h"
#include "Core/BSLangue.h"
#include "Bosses/BSBossBase.h"
#include "Core/BSHearth.h"
#include "Core/BSProfileSubsystem.h"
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
	if (!Epreuves.IsEmpty() && !bResume)
	{
		// Une reprise les retrouve déjà parmi les mutateurs gardés
		// En coop, « Dernière chance » retire le retour automatique ; en Cauchemar il n'y en a déjà pas
		const FBSMatchConfig& Now = Run->GetState().GetConfig();
		const bool bOneLife = bTeamPlay ? !Now.bCoopAutoRespawn : Now.SoloRespawns <= 0;
		P->AddTrials(P->GetData().Mutators.Trials(Epreuves, bOneLife), static_cast<uint64>(Run->GetChoice().Seed), Mutators.IsEmpty() ? Run->GetChoice().Mode : FString());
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
	Run->SetTwist(FBSMatchTwist::From(Set));
	KillHealPct = static_cast<float>(Set.HookSum(TEXT("on_kill_heal_pct")));
	FBSHeroStats Foe;
	Foe.LoadCatalog(P->GetData().Stats);
	Mutation = Set.EnemyEffect(Foe);
	if (Mutation.AttackCooldownMult != 1.f || Run->GetTwist().bEarlyLessons)
	{
		SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ABSMatchDirector::HandleActorSpawned));
	}
	bNightWaits = Set.HasHook(TEXT("neon_night"));
	BannerIn = P->GetData().Mutators.BannerDelay;
	UE_LOG(LogBestSlayer, Log, TEXT("Mutateurs : %s"), *FString::Join(GetMutatorNames(), TEXT(", ")));
}

int32 ABSMatchDirector::GetBossLeft(FString& OutId) const
{
	int32 Out = 0;
	OutId = FString();
	for (const TWeakObjectPtr<ABSBossBase>& One : Bosses)
	{
		const ABSBossBase* B = One.Get();
		if (!B || B->IsDead() || B->GetMaxHealth() <= 0.f) { continue; }
		const int32 Left = BSMatchPlay::LeftPercent(B->GetHealth() / B->GetMaxHealth());
		if (Out != 0 && Left >= Out) { continue; }
		Out = Left;
		OutId = B->BossId.ToString();
	}
	return Out;
}

FString ABSMatchDirector::GetStriker() const { return Rig.IsValid() ? Rig->GetStriker() : FString(); }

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
	const int32 Stamps = P->Mutators().Stamps();
	int32 Lines = Stamps > 0 ? 1 : 0;
	FString Trials;
	for (const FBSMutatorDef& M : P->Mutators().Active())
	{
		Lines += M.Epreuve > 0 ? 0 : 1;
		if (M.Epreuve > 0) { Trials = Trials.IsEmpty() ? M.Label : BS_PACK("%s, %s", Trials, M.Label); }
	}
	const double Share = static_cast<double>(P->GetData().Mutators.BannerSeconds) / static_cast<double>(FMath::Max(Lines, 1));
	// Les épreuves, choisies par le joueur, tiennent en une seule annonce
	if (Stamps > 0) { Say(Stamps > 1 ? BS_PACK("Banc d'épreuve  ·  %d poinçons", Stamps) : BS_PACK("Banc d'épreuve  ·  %d poinçon", Stamps), Trials, MatchThreatColor(2), true, EBSAnnounce::Event, FMath::Max(Share, FBSMatchToast::BigLifeS)); }
	for (const FBSMutatorDef& M : P->Mutators().Active())
	{
		if (M.Epreuve > 0) { continue; }
		const UBSProfileSubsystem* Kept = bTeamPlay ? nullptr : UBSProfileSubsystem::Get();
		const bool bNew = Kept && BSHearth::IsNew("mutateur", BSSaveJson::ToUtf8(M.Id), Kept->GetStore().Get());
		Say(bNew ? BS_PACK("Nouveau mutateur : %s", M.Label) : BS_PACK("Mutateur : %s", M.Label), M.Description, MatchThreatColor(M.Threat), true, EBSAnnounce::Event, FMath::Max(Share, FBSMatchToast::BigLifeS));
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
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Spawned)) 
	{
		Enemy->AttackCooldownScale = Mutation.AttackCooldownMult;
		Enemy->bEarlyLesson = Run && Run->GetTwist().bEarlyLessons;
	}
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
		Say(T.bAwakening ? BS_PACK("ÉVEIL : %S", T.Name) : BS_PACK("TRANSFORMATION : %S", T.Name), T.Sub, Color, true, EBSAnnounce::Gain);
		if (Toasts.Num() > 0) { Toasts.Last().bPersonal = true; }
		Chime(TEXT("transformation"));
		if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(MatchGainShake); }
		R->RumbleBy(MatchGainShake);
		UE_LOG(LogBestSlayer, Log, TEXT("Transformation gagnée : %s"), *T.Id);
	}
}
