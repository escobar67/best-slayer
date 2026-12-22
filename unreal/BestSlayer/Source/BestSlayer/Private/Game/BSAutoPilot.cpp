#include "Game/BSAutoPilot.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSGameMode.h"
#include "Game/BSPlayableHero.h"
#include "Game/BSPlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"

namespace
{
	FString OutDir()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("PlayReport"));
	}

	const TCHAR* PhaseName(EBSMatchPhase Phase)
	{
		switch (Phase)
		{
		case EBSMatchPhase::Prep: return TEXT("preparation");
		case EBSMatchPhase::Wave: return TEXT("vague");
		case EBSMatchPhase::Break: return TEXT("pause");
		case EBSMatchPhase::Boss: return TEXT("boss");
		case EBSMatchPhase::Victory: return TEXT("victoire");
		default: return TEXT("defaite");
		}
	}
}

ABSAutoPilot::ABSAutoPilot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

bool ABSAutoPilot::Requested()
{
	return FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlay"));
}

void ABSAutoPilot::BeginPlay()
{
	Super::BeginPlay();
	bKeepAlive = FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlayKeepAlive"));
	FParse::Value(FCommandLine::Get(), TEXT("BSAutoPlayTimeout="), TimeoutS);
	UE_LOG(LogBestSlayer, Log, TEXT("Partie de contrôle : captures et mesures dans %s"), *OutDir());
}

ABSWaveDirector* ABSAutoPilot::Director() const
{
	const ABSGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSGameMode>() : nullptr;
	return Mode ? Mode->GetDirector() : nullptr;
}

ABSPlayerController* ABSAutoPilot::Controller() const
{
	return GetWorld() ? Cast<ABSPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
}

ABSPlayableHero* ABSAutoPilot::Hero() const
{
	const ABSPlayerController* PC = Controller();
	return PC ? Cast<ABSPlayableHero>(PC->GetPawn()) : nullptr;
}

FString ABSAutoPilot::PhaseKey() const
{
	const ABSWaveDirector* D = Director();
	if (!D)
	{
		return TEXT("sans_partie");
	}
	return D->GetMatchPhase() == EBSMatchPhase::Wave ? FString::Printf(TEXT("vague_%d"), D->GetCurrentWave()) : FString(PhaseName(D->GetMatchPhase()));
}

void ABSAutoPilot::Capture(const FString& Name)
{
	const FString Path = FPaths::Combine(OutDir(), Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	Shots.Add(Path);
	UE_LOG(LogBestSlayer, Log, TEXT("Capture demandée : %s"), *Path);
}

void ABSAutoPilot::Drive(float Dt)
{
	ABSPlayableHero* H = Hero();
	ABSPlayerController* PC = Controller();
	if (!H || !H->Combat || !PC || H->Combat->IsDead())
	{
		return;
	}
	PC->SetAutoPiloted(true);
	UBSHeroCombatComponent* Combat = H->Combat;
	const float Health = Combat->GetHealth();
	if (bKeepAlive && Health < Combat->GetMaxHealth() * 0.6f)
	{
		Combat->ResetCombat();
		++Revives;
	}
	// Touché : esquive au dash, de côté
	const bool bHurt = LastHealth >= 0.f && Health < LastHealth;
	LastHealth = Combat->GetHealth();

	// Cible : l'ennemi frappable le plus proche (boss compris)
	const FVector Me = H->GetActorLocation();
	AActor* Target = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		if (It->CanReceiveHeroHit())
		{
			const float D = FVector::Dist2D(Me, It->GetActorLocation());
			if (D < Best) { Best = D; Target = *It; }
		}
	}
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead())
		{
			const float D = FVector::Dist2D(Me, It->GetActorLocation()) - 200.f;
			if (It->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore)
			{
				ChargeFramesInReach += D <= 280.f ? 1 : 0;
				HitsDuringCharge += LastBossHealth >= 0.f && It->GetHealth() < LastBossHealth ? 1 : 0;
			}
			LastBossHealth = It->GetHealth();
			if (D < Best) { Best = D; Target = *It; }
		}
	}
	FRotator View = PC->GetControlRotation();
	if (!Target)
	{
		Combat->SetMoveInput(FVector::ZeroVector);
		return;
	}
	const FVector To = (Target->GetActorLocation() - Me).GetSafeNormal2D();
	// La caméra suit la cible en douceur (captures lisibles depuis la caméra de jeu)
	View.Yaw = FMath::RInterpTo(FRotator(0.f, View.Yaw, 0.f), To.Rotation(), Dt, 3.f).Yaw;
	PC->SetControlRotation(View);
	Combat->SetAimYaw(To.Rotation().Yaw);
	Combat->SetAimPitch(View.Pitch);
	const float Reach = 220.f;
	Combat->SetMoveInput(Best > Reach ? To : FVector::ZeroVector);
	AttackCooldown -= Dt;
	if (Best <= Reach + 60.f && AttackCooldown <= 0.f)
	{
		Combat->PressAttack();
		AttackCooldown = 0.18f;
	}
	if (bHurt)
	{
		Combat->SetMoveInput(FVector::CrossProduct(To, FVector::UpVector));
		Combat->PressDash();
	}
}

void ABSAutoPilot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bReported)
	{
		return;
	}
	Clock += DeltaSeconds;
	PhaseClock += DeltaSeconds;
	ABSWaveDirector* D = Director();

	// Mesure : temps de chaque image (s'arrête après le rapport), par moment de la partie
	FPhaseStats& S = Stats.FindOrAdd(PhaseKey());
	if (Clock > 2.f)
	{
		S.FrameMs.Add(DeltaSeconds * 1000.f);
	}
	if (D)
	{
		S.MaxAlive = FMath::Max(S.MaxAlive, D->GetAliveCount());
	}

	Drive(DeltaSeconds);
	if (!D)
	{
		if (Clock > 10.f)
		{
			WriteReport(TEXT("pas de directeur de vagues"));
		}
		return;
	}

	// Captures aux moments clés
	const EBSMatchPhase Phase = D->GetMatchPhase();
	if (Phase != LastPhase || D->GetCurrentWave() != LastWave)
	{
		LastPhase = Phase;
		LastWave = D->GetCurrentWave();
		PhaseClock = 0.f;
		CaptureMarks.Reset();
	}
	const FString Key = PhaseKey();
	const TArray<float> Marks = Phase == EBSMatchPhase::Boss ? TArray<float>{3.f, 12.f, 30.f, 60.f}
		: Phase == EBSMatchPhase::Wave ? TArray<float>{10.f, 25.f}
		: Phase == EBSMatchPhase::Prep ? TArray<float>{3.f}
		: (Phase == EBSMatchPhase::Victory || Phase == EBSMatchPhase::Defeat) ? TArray<float>{1.5f}
		: TArray<float>{};
	// Le corps clignote après un coup (invulnérabilité) : la capture attend qu'il soit visible, au plus 3 s
	const ABSPlayableHero* Shown = Hero();
	const bool bBlinking = Shown && Shown->Combat && Shown->Combat->GetHurtIframesLeft() > 0;
	for (const float M : Marks)
	{
		if (PhaseClock >= M && !CaptureMarks.Contains(M) && (!bBlinking || PhaseClock >= M + 3.f))
		{
			CaptureMarks.Add(M);
			Capture(FString::Printf(TEXT("%s_%02ds"), *Key, FMath::RoundToInt(M)));
		}
	}

	if ((Phase == EBSMatchPhase::Victory || Phase == EBSMatchPhase::Defeat) && EndAt < 0.f)
	{
		EndAt = Clock + 4.f;
	}
	if ((EndAt > 0.f && Clock >= EndAt) || Clock >= TimeoutS)
	{
		WriteReport(EndAt > 0.f ? FString(PhaseName(Phase)) : FString(TEXT("temps écoulé")));
	}
}

void ABSAutoPilot::WriteReport(const FString& Outcome)
{
	bReported = true;
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("issue"), Outcome);
	Root->SetNumberField(TEXT("duree_s"), Clock);
	Root->SetNumberField(TEXT("remises_en_vie_aide_capture"), Revives);
	Root->SetNumberField(TEXT("coups_au_boss_pendant_sa_charge"), HitsDuringCharge);
	Root->SetNumberField(TEXT("images_a_portee_pendant_sa_charge"), ChargeFramesInReach);
	const TSharedRef<FJsonObject> Phases = MakeShared<FJsonObject>();
	TArray<float> All;
	for (TPair<FString, FPhaseStats>& Pair : Stats)
	{
		TArray<float>& F = Pair.Value.FrameMs;
		if (F.IsEmpty())
		{
			continue;
		}
		All.Append(F);
		F.Sort();
		float Sum = 0.f;
		for (const float V : F) { Sum += V; }
		const int32 P99 = FMath::Clamp(FMath::FloorToInt(F.Num() * 0.99f), 0, F.Num() - 1);
		const TSharedRef<FJsonObject> P = MakeShared<FJsonObject>();
		P->SetNumberField(TEXT("images"), F.Num());
		P->SetNumberField(TEXT("ms_moyenne"), Sum / F.Num());
		P->SetNumberField(TEXT("ips_moyennes"), 1000.f / FMath::Max(Sum / F.Num(), 0.01f));
		P->SetNumberField(TEXT("ms_99e_centile"), F[P99]);
		P->SetNumberField(TEXT("ms_pire"), F.Last());
		P->SetNumberField(TEXT("ennemis_en_vie_max"), Pair.Value.MaxAlive);
		Phases->SetObjectField(Pair.Key, P);
	}
	Root->SetObjectField(TEXT("moments"), Phases);
	if (!All.IsEmpty())
	{
		All.Sort();
		float Sum = 0.f;
		for (const float V : All) { Sum += V; }
		Root->SetNumberField(TEXT("ips_moyennes"), 1000.f / FMath::Max(Sum / All.Num(), 0.01f));
		Root->SetNumberField(TEXT("ms_99e_centile"), All[FMath::Clamp(FMath::FloorToInt(All.Num() * 0.99f), 0, All.Num() - 1)]);
		Root->SetNumberField(TEXT("images_au_dessus_16_6_ms"), All.FilterByPredicate([](float V) { return V > 16.7f; }).Num());
	}
	TArray<TSharedPtr<FJsonValue>> ShotValues;
	for (const FString& Shot : Shots)
	{
		ShotValues.Add(MakeShared<FJsonValueString>(Shot));
	}
	Root->SetArrayField(TEXT("captures"), ShotValues);
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	const FString Path = FPaths::Combine(OutDir(), TEXT("play_report.json"));
	FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogBestSlayer, Log, TEXT("Partie de contrôle terminée (%s) : %s"), *Outcome, *Path);
	FPlatformMisc::RequestExit(false);
}
