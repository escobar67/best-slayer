#include "Presentation/BSBossExecutionStage.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Blueprint/UserWidget.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSFeedbackModels.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetSubsystem.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSModelPresenter.h"
#include "Tutorial/BSPracticeStage.h"
#include "UI/Hud/BSExecutionSignWidget.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSBossExecutionStageDetail
{
	/** Nom de la mise en scène du geste, pour qu'il ne se confonde pas avec celle de la fin de partie. */
	const TCHAR* const StagedKey = TEXT("execution");
	/** Rendu avant la fin, le héros quitte son geste dès qu'il va plus vite que cela (cm/s). */
	constexpr double FreedSpeedCm = 60.0;
	/** Arrêt sur image, et recouvrement avec le ralenti qui suit (s). */
	constexpr float StopPace = 0.f;
	constexpr float JoinS = 0.05f;
	/** Sans os de torse, le signe et le coup se posent là : part de la demi-hauteur du boss, au-dessus de son milieu. */
	constexpr double SignLift = 0.12;
	constexpr int32 SignZ = 9; // au-dessus de la pince (8), sous le HUD (10)
}

TStatId UBSBossExecutionStage::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSBossExecutionStage, STATGROUP_Tickables);
}

bool UBSBossExecutionStage::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBSBossExecutionStage::Deinitialize()
{
	Acts.Reset();
	Slowed.Reset();
	Super::Deinitialize();
}

void UBSBossExecutionStage::Load()
{
	if (bLoaded)
	{
		return;
	}
	bLoaded = true;
	FBSFlatJson Bosses;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), Bosses, Errors);
	Config.Load(Bosses, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Exécution des boss : %s"), *Error);
	}
}

const FBSBossExecutionConfig* UBSBossExecutionStage::Rules(UWorld* World)
{
	UBSBossExecutionStage* Stage = World ? World->GetSubsystem<UBSBossExecutionStage>() : nullptr;
	if (!Stage)
	{
		return nullptr;
	}
	Stage->Load();
	return Stage->Config.IsOn() ? &Stage->Config : nullptr;
}

float UBSBossExecutionStage::CloseUpOf(const AActor& Hero)
{
	const UWorld* World = Hero.GetWorld();
	const UBSBossExecutionStage* Stage = World ? World->GetSubsystem<UBSBossExecutionStage>() : nullptr;
	if (!Stage || UBSSettingsSubsystem::Current().bReduceMotion)
	{
		return 0.f;
	}
	const FAct* Act = Stage->Acts.FindByPredicate([&Hero](const FAct& One) { return One.bShown && One.Hero.Get() == &Hero; });
	return Act ? Stage->Config.CloseUp(Act->AgeS, Act->BlowS, Act->EndS) : 0.f;
}

bool UBSBossExecutionStage::FocusOf(const AActor& Hero, FVector& OutChest, float& OutRiseM)
{
	const UWorld* World = Hero.GetWorld();
	const UBSBossExecutionStage* Stage = World ? World->GetSubsystem<UBSBossExecutionStage>() : nullptr;
	const FAct* Act = Stage ? Stage->Acts.FindByPredicate([&Hero](const FAct& One) { return One.bShown && One.Hero.Get() == &Hero; }) : nullptr;
	if (!Act || Act->Chest.IsZero())
	{
		return false;
	}
	OutChest = Act->Chest;
	OutRiseM = Act->RiseM;
	return true;
}

FVector UBSBossExecutionStage::ChestOf(const ABSBossBase& Boss, const FBSBossExecutionConfig& Table, const AActor* Toward)
{
	const FBSExecutionChest* Chest = Table.Chests.Find(Boss.BossId);
	const USkeletalMeshComponent* Mesh = Boss.GetMesh();
	FVector At = Boss.GetActorLocation() + FVector(0.0, 0.0, Boss.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * BSBossExecutionStageDetail::SignLift);
	if (Chest && Mesh && Mesh->DoesSocketExist(Chest->Bone)) { At = Mesh->GetSocketLocation(Chest->Bone) + FVector(0.0, 0.0, static_cast<double>(Chest->UpM) * 100.0); }
	if (Toward && Chest)
	{
		const FVector Way = Toward->GetActorLocation() - At;
		const double Far = Way.Size2D();
		if (Far > 1.0) { At += FVector(Way.X, Way.Y, 0.0) / Far * FMath::Min(static_cast<double>(Chest->PadM) * 100.0, Far * 0.5); } // sa peau, du côté du coup
	}
	return At;
}

APlayerController* UBSBossExecutionStage::LocalPlayer() const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PC && PC->IsLocalController() ? PC : nullptr;
}

void UBSBossExecutionStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (SlowFrom >= 0.0 && World->GetRealTimeSeconds() >= SlowFrom)
	{
		SlowFrom = -1.0;
		SetPace(Config.SlowPace, Config.SlowS);
	}
	GiveBackPace();
	for (TActorIterator<ABSBossBase> It(World); It; ++It)
	{
		ABSBossBase* Boss = *It;
		if (IsValid(Boss) && !Acts.ContainsByPredicate([Boss](const FAct& One) { return One.Boss.Get() == Boss; }))
		{
			FAct Fresh;
			Fresh.Boss = Boss;
			Acts.Add(Fresh);
		}
	}
	bool bAnySign = false;
	for (int32 I = Acts.Num() - 1; I >= 0; --I)
	{
		FAct& Act = Acts[I];
		// En ligne, le clip ralentit seul : le geste montré vieillit avec lui, sinon le bond et la fin le coupent
		Act.AgeS += DeltaTime * (Act.bShown && Slowed.Contains(Act.Hero) ? BodyPace : 1.f);
		ABSBossBase* Boss = Act.Boss.Get();
		if (Boss) { Follow(Act, *Boss); }
		else { Act.bFreed = true; }
		if (Act.bShown)
		{
			ACharacter* Hero = Act.Hero.Get();
			const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
			if (!Rig || Rig->IsDead() || Act.AgeS >= Act.EndS || (Act.bFreed && Act.RiseM < 0.2f && Hero->GetVelocity().Size2D() > BSBossExecutionStageDetail::FreedSpeedCm)) { EndGesture(Act); }
			else if (Boss && !Act.bFreed)
			{
				// Les kits tournent encore le corps vers leur dernier geste : il regarde sa victime jusqu'au bout
				const FVector To = Boss->GetActorLocation() - Hero->GetActorLocation();
				if (To.SizeSquared2D() > 1.0) { Hero->SetActorRotation(FRotator(0.0, To.Rotation().Yaw, 0.0)); }
			}
			if (Act.bShown) { MoveBody(Act, Boss); }
		}
		bAnySign |= Act.Step == EBSExecutionStep::Open;
		if (!Boss && !Act.bShown) { Acts.RemoveAt(I); }
	}
	if (bAnySign) { SeatSign(); }
}

void UBSBossExecutionStage::Follow(FAct& Act, ABSBossBase& Boss)
{
	const EBSExecutionStep Now = Boss.GetExecutionStep();
	if (Now == Act.Step)
	{
		return;
	}
	const EBSExecutionStep Before = Act.Step;
	Act.Step = Now;
	if (Now == EBSExecutionStep::Open)
	{
		if (Act.bShown) { EndGesture(Act); }
		Act.AgeS = 0.f;
	}
	else if (Now == EBSExecutionStep::Rush)
	{
		if (ACharacter* Hero = Cast<ACharacter>(Boss.GetExecutioner())) { BeginGesture(Act, Boss, *Hero); }
	}
	else if (Before == EBSExecutionStep::Rush && (Now == EBSExecutionStep::Struck || Now == EBSExecutionStep::Done))
	{
		ShowBlow(Act, Boss); // Done tout de suite : le coup l'a achevé, il est mort dans le même pas
	}
	if (Now == EBSExecutionStep::Cancelled && Act.bShown) { EndGesture(Act); } // coupé avant le coup : le geste n'a plus de sens
	if (Now == EBSExecutionStep::Done || Now == EBSExecutionStep::None) { Act.bFreed = true; } // il s'achève, mais le joueur peut en sortir
}

void UBSBossExecutionStage::BeginGesture(FAct& Act, ABSBossBase& Boss, ACharacter& Hero)
{
	Load();
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(&Hero);
	const FBSExecutionGesture* Gesture = Rig ? Config.Of(Rig->HeroId) : nullptr;
	if (!Gesture)
	{
		return;
	}
	Act.Hero = &Hero;
	Act.AgeS = 0.f;
	Act.BlowS = Gesture->BlowS;
	Act.EndS = Gesture->EndS;
	Act.bShown = true;
	Act.Chest = ChestOf(Boss, Config, &Hero);
	Act.RiseM = 0.f;
	Act.bFreed = false;
	if (UBSModelPresenter* Model = Hero.FindComponentByClass<UBSModelPresenter>())
	{
		const FString Name = Config.ClipFor(Rig->HeroId, [Model](const FString& Asset) { return Model->ResolveClip(Asset).Length > 0.f; });
		const FBSAnimClip Clip = Model->ResolveClip(Name);
		if (Clip.Length > 0.f)
		{
			// Le coup du clip tombe quand le boss le reçoit
			const float HitS = Name == Gesture->Fallback && Gesture->FallbackHitShare > 0.f ? Clip.Length * Gesture->FallbackHitShare : Clip.Impact > 0.f ? Clip.Impact : Clip.Length * Gesture->ClipHitShare;
			Model->SetStagedClip(Name, Clip.Length * Gesture->BlowS / FMath::Max(HitS, 0.05f), BSBossExecutionStageDetail::StagedKey, false);
		}
	}
	const UBSAudioSubsystem::FAside Low(&Boss, Rig->GetAsideDb());
	UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>();
	if (Audio && !Config.RushSound.IsEmpty()) { Audio->PlayEvent(Config.RushSound, Hero.GetActorLocation()); }
}

void UBSBossExecutionStage::ShowBlow(const FAct& Act, ABSBossBase& Boss)
{
	ACharacter* Hero = Act.Hero.Get();
	if (!Hero)
	{
		return;
	}
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	const FVector At = Boss.GetActorLocation();
	const FVector Feet = At - FVector(0.0, 0.0, static_cast<double>(Boss.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
	{
		const UBSAudioSubsystem::FAside Low(&Boss, Rig ? Rig->GetAsideDb() : 0.f);
		for (const FString& Sound : Config.BlowSounds) { Audio->PlayEvent(Sound, At); }
	}
	// Souffle et poussière d'un coup de boss, sous lui : la recette existe déjà
	ABSAaaWorld::Shock(&Boss, TEXT("boss"), Feet, Boss.GetCapsuleComponent()->GetScaledCapsuleRadius());
	// L'entaille à sa taille, dans la couleur du héros, et sa ferraille qui part dans le sens du recul
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss); Vfx && Rig)
	{
		const UCapsuleComponent* Body = Boss.GetCapsuleComponent();
		Vfx->Play(At, 1.1f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			BSVfxRecipes::BossExecution(Sim, Cfg, Rig->HeroId, Feet, Act.Chest, At - Hero->GetActorLocation(), Body->GetScaledCapsuleHalfHeight() * 2.f, Body->GetScaledCapsuleRadius());
		});
	}
	UBSBossStage* Shaker = GetWorld()->GetSubsystem<UBSBossStage>();
	const APlayerController* Player = LocalPlayer();
	const bool bMine = Player && Player->GetPawn() == Hero;
	if (Shaker) { Shaker->AddShake(bMine ? Config.Trauma : Shaker->Felt(Config.Trauma * 0.5f, At)); }
	if (bMine && Rig) { Rig->RumbleBy(Config.Trauma); }
	SlowDown(Boss, *Hero);
}

void UBSBossExecutionStage::EndGesture(FAct& Act)
{
	Act.bShown = false;
	if (const ACharacter* Hero = Act.Hero.Get())
	{
		// La fin de partie a pu prendre le corps entre-temps : sa mise en scène reste
		UBSModelPresenter* Model = Hero->FindComponentByClass<UBSModelPresenter>();
		if (Model) { Model->DropStagedOffset(); } // coupé en plein bond, il retombe
		if (Model && Model->IsStagedAs(BSBossExecutionStageDetail::StagedKey)) { Model->ClearStagedClip(); }
	}
	Act.Hero.Reset();
}

void UBSBossExecutionStage::SlowDown(ABSBossBase& Boss, ACharacter& Hero)
{
	if (!FBSHitstopModel::bAllowed || Config.SlowS <= 0.f || Config.SlowPace >= 1.f)
	{
		return;
	}
	Slowed = {&Boss, &Hero};
	// L'image s'arrête sur l'impact, puis le ralenti prend la suite ; les deux se touchent, sans une image à pleine allure entre eux
	const float StopS = Config.StopMs / 1000.f;
	SlowFrom = GetWorld()->GetRealTimeSeconds() + static_cast<double>(StopS);
	SetPace(BSBossExecutionStageDetail::StopPace, StopS + BSBossExecutionStageDetail::JoinS);
}

void UBSBossExecutionStage::SetPace(float Pace, float RealS)
{
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	if (!Net || !Net->IsOnline())
	{
		// Seul : toute la partie ralentit, règles comprises, donc rien ne se décale
		for (TActorIterator<ABSMatchDirector> It(GetWorld()); It; ++It) { It->SlowFor(Pace, RealS); }
		for (TActorIterator<ABSPracticeStage> It(GetWorld()); It; ++It) { It->SlowFor(Pace, RealS); }
		return;
	}
	// En ligne : l'horloge de la partie ne change jamais, chaque poste ne ralentit que ces deux corps
	SlowUntil = GetWorld()->GetRealTimeSeconds() + static_cast<double>(RealS);
	BodyPace = Pace;
	for (const TWeakObjectPtr<ACharacter>& Each : Slowed)
	{
		if (USkeletalMeshComponent* Mesh = Each.IsValid() ? Each->GetMesh() : nullptr) { Mesh->GlobalAnimRateScale = Pace; }
	}
}

void UBSBossExecutionStage::MoveBody(FAct& Act, const ABSBossBase* Boss)
{
	const ACharacter* Hero = Act.Hero.Get();
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	const FBSExecutionGesture* Gesture = Rig ? Config.Of(Rig->HeroId) : nullptr;
	UBSModelPresenter* Model = Hero ? Hero->FindComponentByClass<UBSModelPresenter>() : nullptr;
	if (!Gesture || !Model)
	{
		return;
	}
	const FVector Feet = Hero->GetActorLocation() - FVector(0.0, 0.0, static_cast<double>(Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	if (Boss && Act.Step == EBSExecutionStep::Rush)
	{
		// Il s'affaisse encore : le torse se suit jusqu'au coup, puis ne bouge plus
		Act.Chest = ChestOf(*Boss, Config, Hero);
		Act.Leap = Config.Leap(Rig->HeroId, static_cast<float>(FVector::Dist2D(Act.Chest, Feet)) / 100.f, static_cast<float>(Act.Chest.Z - Feet.Z) / 100.f);
	}
	const float Share = FBSBossExecutionConfig::LeapAt(*Gesture, Act.AgeS);
	const FVector To = Act.Chest - Feet;
	Act.RiseM = Share * static_cast<float>(Act.Leap.Y);
	// Le corps seul quitte sa capsule : ni l'hôte ni les règles n'en savent rien
	Model->SetStagedOffset(FVector(To.X, To.Y, 0.0).GetSafeNormal() * (static_cast<double>(Share) * Act.Leap.X * 100.0) + FVector(0.0, 0.0, static_cast<double>(Act.RiseM) * 100.0));
}

void UBSBossExecutionStage::GiveBackPace()
{
	if (SlowUntil < 0.0 || GetWorld()->GetRealTimeSeconds() < SlowUntil)
	{
		return;
	}
	SlowUntil = -1.0;
	BodyPace = 1.f;
	for (const TWeakObjectPtr<ACharacter>& Each : Slowed)
	{
		if (USkeletalMeshComponent* Mesh = Each.IsValid() ? Each->GetMesh() : nullptr) { Mesh->GlobalAnimRateScale = 1.f; }
	}
	Slowed.Reset();
}

bool UBSBossExecutionStage::GetSign(const APlayerController& Player, FVector& OutAt, float& OutAgeS, bool& bOutInReach) const
{
	const APawn* Mine = Player.GetPawn();
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Mine);
	if (!Rig || Rig->IsDead() || Rig->IsEndShot() || Player.GetViewTarget() != Mine || UBSBossStage::HoldsView(GetWorld()))
	{
		return false;
	}
	const FBSExecutionGesture* Gesture = Config.Of(Rig->HeroId);
	float Nearest = 0.f;
	const FAct* Best = nullptr;
	for (const FAct& Act : Acts)
	{
		const ABSBossBase* Boss = Act.Boss.Get();
		if (!Boss || Act.Step != EBSExecutionStep::Open) { continue; }
		const float Gap = Boss->GapTo(*Mine);
		if (!Best || Gap < Nearest)
		{
			Best = &Act;
			Nearest = Gap;
		}
	}
	if (!Best || !Gesture)
	{
		return false;
	}
	const ABSBossBase* Boss = Best->Boss.Get();
	OutAt = ChestOf(*Boss, Config, Mine);
	OutAgeS = Best->AgeS;
	bOutInReach = Nearest <= Gesture->ReachM * 100.f;
	return true;
}

void UBSBossExecutionStage::SeatSign()
{
	APlayerController* Player = LocalPlayer();
	if (!Player || !Player->GetLocalPlayer() || (Sign && Sign->GetOwningPlayer() == Player && Sign->IsInViewport()))
	{
		return;
	}
	Sign = CreateWidget<UBSExecutionSignWidget>(Player, UBSExecutionSignWidget::StaticClass());
	if (!Sign) { return; }
	Sign->SetVisibility(ESlateVisibility::HitTestInvisible);
	Sign->AddToViewport(BSBossExecutionStageDetail::SignZ);
}
