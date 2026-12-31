#include "Presentation/BSBossStage.h"

#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSRecycleur.h"
#include "Camera/CameraComponent.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/BSProfileSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSRosterKitComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlayerController.h"
#include "Presentation/BSBossRemains.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSRecyclerScraps.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSMatchFeed.h"

namespace BSBossStageDetail
{
	/** Hors de la fosse, les secousses du boss s'éteignent en tant de fois son rayon. */
	constexpr float FeltReach = 1.5f;
	TAutoConsoleVariable<int32> CVarBossStaging(TEXT("bs.Boss.Staging"), 1,
		TEXT("Arrivée des boss : 1 = mise en scène complète (défaut), 0 = entrée simple."), ECVF_Default);

	const TCHAR* const RiftKey = TEXT("faille");
	const TCHAR* const ForgeKey = TEXT("forge");
	constexpr double StageCm = 100.0;
	/** Entrée sans mise en scène du Grand Recycleur, et répit rendu au héros qui revient après l'arrivée (s). */
	constexpr float PlainIntroS = 2.5f;
	constexpr float ReturnIntroS = 1.2f;
	/** Énergie de lumière Godot → candelas : même rapport que les lumières de la porte (BSArenaActor). */
	constexpr float CandelaPerEnergy = 30.f;

	/** Le boss joue lui-même son cri et sa secousse. */
	bool RoarsAlone(const FName& BossId)
	{
		return BossId == FName(TEXT("astrarique"));
	}

	FTransform AtFeet(const FVector& Feet, float YawDeg, const FVector& Scale)
	{
		return FTransform(FRotator(0.f, YawDeg, 0.f), Feet, Scale);
	}
}

// --- Vie du sous-système ----------------------------------------------------------------------------------------------

TStatId UBSBossStage::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSBossStage, STATGROUP_Tickables);
}

bool UBSBossStage::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBSBossStage::Deinitialize()
{
	if (ABSVfxWorld* Vfx = BoundVfx.Get())
	{
		Vfx->OnFeltShake.Remove(FeltHandle);
		Vfx->OnBossFeltShake.Remove(BossFeltHandle);
	}
	Shows.Reset();
	Super::Deinitialize();
}

void UBSBossStage::LoadTuning()
{
	if (bLoaded)
	{
		return;
	}
	bLoaded = true;
	TArray<FString> Errors;
	FBSFlatJson Feedback;
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), BossJson, Errors);
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/depouilles.json")), RemainBoxes, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Arrivée des boss : %s"), *Error);
	}
	Risen.Take(Feedback, TEXT("boss_arrival"), TEXT("boss_arrival"));
	Tuning.bEnabled = Feedback.BoolOr(TEXT("boss_focus.enabled"), true);
	Tuning.TurnK = Feedback.NumberOr(TEXT("boss_focus.turn_k"), Tuning.TurnK);
	Tuning.AimUpM = Feedback.NumberOr(TEXT("boss_focus.aim_up_m"), Tuning.AimUpM);
	Tuning.PitchBiasDeg = Feedback.NumberOr(TEXT("boss_focus.pitch_bias_deg"), Tuning.PitchBiasDeg);
	Tuning.MaxUpDeg = Feedback.NumberOr(TEXT("boss_focus.max_up_deg"), Tuning.MaxUpDeg);
	Tuning.MaxExtraS = Feedback.NumberOr(TEXT("boss_focus.max_extra_s"), Tuning.MaxExtraS);
	Tuning.FrameShare = Feedback.NumberOr(TEXT("boss_focus.frame_share"), Tuning.FrameShare);
	Tuning.MinFovDeg = Feedback.NumberOr(TEXT("boss_focus.min_fov_deg"), Tuning.MinFovDeg);
	Tuning.ZoomK = Feedback.NumberOr(TEXT("boss_focus.zoom_k"), Tuning.ZoomK);
	Tuning.GiveBackS = Feedback.NumberOr(TEXT("boss_focus.give_back_s"), Tuning.GiveBackS);
	Release.ReleaseDeg = Feedback.NumberOr(TEXT("boss_focus.release_deg"), 0.f);
	Release.GraceS = Feedback.NumberOr(TEXT("boss_focus.release_grace_s"), 0.f);
	Release.ForgetDegS = Feedback.NumberOr(TEXT("boss_focus.release_forget_deg_s"), Release.ForgetDegS);
	Shake.MaxOffset = Feedback.NumberOr(TEXT("shake_max_offset"), Shake.MaxOffset);
	Shake.MaxRollDeg = Feedback.NumberOr(TEXT("shake_max_roll_deg"), Shake.MaxRollDeg);
	Shake.Decay = Feedback.NumberOr(TEXT("shake_decay_per_s"), Shake.Decay);
}

bool UBSBossStage::HoldsBody(const ABSBossBase* InBoss)
{
	const UWorld* W = InBoss ? InBoss->GetWorld() : nullptr;
	const UBSBossStage* Stage = W ? W->GetSubsystem<UBSBossStage>() : nullptr;
	const FShow* Show = Stage ? Stage->Shows.FindByPredicate([InBoss](const FShow& One) { return One.Actor.Get() == InBoss; }) : nullptr;
	return Show && Show->Remains.IsValid() && Show->Remains->ThrowsPieces();
}

bool UBSBossStage::ClearSight(const UWorld* World, const FVector& Hero, const FVector& Eye)
{
	const UBSBossStage* Stage = World ? World->GetSubsystem<UBSBossStage>() : nullptr;
	bool bAny = false;
	if (Stage)
	{
		for (const FShow& Show : Stage->Shows)
		{
			if (Show.Remains.IsValid()) { bAny = Show.Remains->ClearSight(Hero, Eye) || bAny; }
		}
	}
	return bAny;
}

bool UBSBossStage::CorpseLanded(const ABSBossBase* InBoss, int32 Index, float Age, float PlannedS, FVector& At, float& Share)
{
	const UWorld* W = InBoss ? InBoss->GetWorld() : nullptr;
	const UBSBossStage* Stage = W ? W->GetSubsystem<UBSBossStage>() : nullptr;
	const FShow* Show = Stage ? Stage->Shows.FindByPredicate([InBoss](const FShow& One) { return One.Actor.Get() == InBoss; }) : nullptr;
	if (!Show || !Show->Remains.IsValid() || !Show->Remains->FallsFreely())
	{
		return Age >= PlannedS;
	}
	constexpr float LongestS = 4.f; // une chute qui n'en finit pas ne retient pas la fin de la partie
	if (Show->Remains->NumLandings() <= Index) { return Age >= PlannedS + LongestS; }
	At = Show->Remains->LandingAt(Index);
	Share = Show->Remains->LandingShare(Index);
	return true;
}

const FBSBossChain* UBSBossStage::ChainOf(const ABSBossBase* InBoss)
{
	const UWorld* W = InBoss ? InBoss->GetWorld() : nullptr;
	const UBSBossStage* Stage = W ? W->GetSubsystem<UBSBossStage>() : nullptr;
	const FShow* Show = Stage ? Stage->Shows.FindByPredicate([InBoss](const FShow& One) { return One.Actor.Get() == InBoss; }) : nullptr;
	return Show && Show->Chain.IsValid() && Show->Chain->ShowsThrow() ? Show->Chain.Get() : nullptr;
}

bool UBSBossStage::HoldsView(const UWorld* World)
{
	const UBSBossStage* Stage = World ? World->GetSubsystem<UBSBossStage>() : nullptr;
	return Stage && Stage->bHolding;
}

void UBSBossStage::RepairDoor()
{
	if (!FindDoor()) { return; }
	Door.Repair();
	bDoorMoving = true; // les battants reprennent leur place à la prochaine image
}

bool UBSBossStage::IsStagingOn()
{
	return BSBossStageDetail::CVarBossStaging.GetValueOnGameThread() > 0;
}

float UBSBossStage::RevealOf(const ABSBossBase* InBoss, float Fallback)
{
	const UWorld* W = InBoss ? InBoss->GetWorld() : nullptr;
	const UBSBossStage* Stage = W ? W->GetSubsystem<UBSBossStage>() : nullptr;
	if (Stage)
	{
		for (const FShow& Show : Stage->Shows)
		{
			if (Show.Actor.Get() == InBoss && Show.RevealS >= 0.f)
			{
				return Show.RevealS;
			}
		}
	}
	return Fallback;
}

void UBSBossStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* W = GetWorld();
	if (!W || !W->HasBegunPlay())
	{
		return;
	}
	PlaceScraps();
	for (TActorIterator<ABSBossBase> It(W); It; ++It)
	{
		ABSBossBase* Actor = *It;
		if (IsValid(Actor) && !Shows.ContainsByPredicate([Actor](const FShow& S) { return S.Actor.Get() == Actor; }))
		{
			Watch(*Actor);
		}
	}
	const FShow* Rift = nullptr;
	for (int32 I = Shows.Num() - 1; I >= 0; --I)
	{
		FShow& Past = Shows[I];
		const bool bGone = !Past.Actor.IsValid();
		if (bGone && Past.Recycler.IsValid())
		{
			Past.Recycler->EndBuild(nullptr);
			Past.Recycler->Silence(this);
		}
		if (bGone && (!Past.Recycler.IsValid() || Past.Recycler->TickDeath(Past.LastAt, DeltaTime)))
		{
			Shows.RemoveAt(I);
			continue;
		}
		if (bGone)
		{
			continue;
		}
		TickShow(Shows[I], *Shows[I].Actor, DeltaTime);
	}
	for (const FShow& Show : Shows)
	{
		if (Show.bStaged && Show.Arrival.GetStyle() == EBSArrivalStyle::Rift)
		{
			Rift = &Show;
		}
	}
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this); Vfx && BoundVfx.Get() != Vfx)
	{
		BoundVfx = Vfx;
		FeltHandle = Vfx->OnFeltShake.AddUObject(this, &UBSBossStage::HandleFelt);
		BossFeltHandle = Vfx->OnBossFeltShake.AddUObject(this, &UBSBossStage::HandleBossFelt);
	}
	TickDoor(DeltaTime);
	TickRift(Rift);
	TickCamera(DeltaTime);
}

// --- Un boss apparaît -------------------------------------------------------------------------------------------------

FVector UBSBossStage::FeetOf(const ABSBossBase& Actor) const
{
	return Actor.GetActorLocation() - FVector(0, 0, Actor.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void UBSBossStage::Watch(ABSBossBase& Actor)
{
	LoadTuning();
	ABSVfxWorld::Ensure(*GetWorld());
	Actor.OnShake.AddUniqueDynamic(this, &UBSBossStage::HandleBossShake);
	FShow Show;
	Show.Actor = &Actor;
	Show.LastAt = Actor.GetActorLocation();
	ABSRecyclerScraps* Scraps = nullptr;
	if (ABSGrandRecycleur* Recycleur = Cast<ABSGrandRecycleur>(&Actor))
	{
		// Boss tiré en cours de partie ou scène d'essai : ses morceaux n'étaient pas encore posés
		FVector Center = FVector(Actor.ArenaCenter.X, Actor.ArenaCenter.Y, FeetOf(Actor).Z);
		Scraps = ABSRecyclerScraps::Ensure(*GetWorld(), 1, Center, Actor.ArenaHalfSizeM - 3.f);
		Show.Recycler = MakeShared<FBSRecyclerShow>();
		Show.Recycler->Begin(*Recycleur, Scraps, Actor.bShortArrival ? BSBossArrival::Overlay(BossJson, TEXT("grand_recycleur.arrival"), FString(TEXT("grand_recycleur.")) + BSBossArrival::ShortKey()) : BossJson);
	}
	if (Actor.GetBossState() == EBSBossState::Intro)
	{
		const APlayerController* Watcher = LocalPlayer();
		const APawn* Near = Watcher ? Watcher->GetPawn() : nullptr;
		Show.bFocus = Tuning.bEnabled && !Actor.ActorHasTag(TwinTag) && (FocusWithinCm <= 0.f || (Near && FVector::Dist2D(Near->GetActorLocation(), Actor.GetActorLocation()) <= static_cast<double>(FocusWithinCm)));
		if (Show.bFocus) { Release.Begin(); }
		if (IsStagingOn())
		{
			BeginStage(Show, Actor);
		}
	}
	if (Show.Recycler.IsValid() && !Show.bStaged && Actor.GetBossState() == EBSBossState::Intro)
	{
		// Entrée simple : le corps est déjà complet, l'attente de l'assemblage n'aurait plus rien à montrer
		Actor.IntroTimeOverride = BSBossStageDetail::PlainIntroS;
	}
	if (Scraps && !Show.bStaged)
	{
		Scraps->Swallow();
	}
	Shows.Add(Show);
}

void UBSBossStage::PlaceScraps()
{
	if (bScrapsPlaced)
	{
		return;
	}
	for (TActorIterator<ABSMatchDirector> It(GetWorld()); It; ++It)
	{
		if (!It->IsRunning())
		{
			continue;
		}
		bScrapsPlaced = true;
		const FBSMatchRun& Run = It->GetRun();
		if (Run.GetFinalBoss() == TEXT("grand_recycleur"))
		{
			ABSRecyclerScraps::Ensure(*GetWorld(), static_cast<uint64>(It->Seed), It->GetActorLocation(), Run.GetState().GetConfig().ArenaHalfSize);
		}
		return;
	}
}

void UBSBossStage::BeginStage(FShow& Show, ABSBossBase& Actor)
{
	const FString Id = Actor.BossId.ToString();
	FBSVfxSheet Sheet;
	const FString Block = Id + TEXT(".arrival");
	Sheet.Take(Actor.bShortArrival ? BSBossArrival::Overlay(BossJson, Block, Id + TEXT(".") + BSBossArrival::ShortKey()) : BossJson, Block, Block);
	const bool bWantsDoor = Sheet.Json.TextOr(TEXT("style"), FString()) == TEXT("door");
	const bool bTwin = Actor.ActorHasTag(TwinTag);
	const bool bDoor = bWantsDoor && bUseDoor && !bTwin && FindDoor();
	const EBSArrivalStyle Style = BSBossArrival::StyleOf(Sheet, bDoor);
	// Le Recycleur sans ses morceaux dans l'arène, le Contremaître sans porte : ils sortent de terre
	const ABSRecyclerScraps* Scraps = Style == EBSArrivalStyle::Assemble ? ABSRecyclerScraps::Find(*GetWorld()) : nullptr;
	const bool bNoScraps = Style == EBSArrivalStyle::Assemble && (!Scraps || !Show.Recycler.IsValid() || Scraps->GetHomes().Num() == 0);
	const bool bGround = ((bWantsDoor && !bDoor) || bNoScraps || bTwin) && Risen.Json.BoolOr(TEXT("enabled"), true);
	if ((Style == EBSArrivalStyle::None || bNoScraps) && !bGround)
	{
		return;
	}
	float IntroS = Actor.GetBossData().IntroTime;
	if (IntroS <= 0.5f)
	{
		return;
	}
	FBSArrivalPlace Place;
	Place.Spot = FeetOf(Actor);
	if (const APlayerController* PC = LocalPlayer(); PC && PC->GetPawn())
	{
		Place.Hero = PC->GetPawn()->GetActorLocation();
		Place.bHero = true;
	}
	if (bGround)
	{
		// Rien ne l'amène dans cette arène : il crève le sol à sa place de combat
		Sheet = Risen;
		Place.bGround = true;
		Place.DepthCm = Risen.N(TEXT("depth_per_scale"), 3.4f) * BossJson.NumberOr(Id + TEXT(".model.scale"), 2.f) * static_cast<float>(BSBossStageDetail::StageCm);
		Place.RoarSound = FString(TEXT("bos_")) + Id + TEXT("_intro");
	}
	if (bDoor)
	{
		Place.bDoor = true;
		Place.bDoorBroken = Door.IsBroken();
		Place.Sill = DoorAt.Sill;
		Place.Out = DoorAt.Out;
		// Les vagues le posent sur le seuil : sa place de combat est devant la porte
		const double ExitM = DoorAt.ExitM > 0.0 ? DoorAt.ExitM : static_cast<double>(Sheet.N(TEXT("exit_m"), 7.5f));
		Place.Spot = DoorAt.Sill + DoorAt.Out * (ExitM * BSBossStageDetail::StageCm);
		FHitResult Floor;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBossStageFloor), false, &Actor);
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Place.Spot + FVector(0, 0, 200), Place.Spot - FVector(0, 0, 400),
				FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			Place.Spot = Floor.ImpactPoint;
		}
		if (DoorAt.ExitM > 0.0)
		{
			// longue sortie sur un sol à niveaux : il suit la terrasse et sa marche, au lieu de couper au travers
			const double SheetM = static_cast<double>(Sheet.N(TEXT("exit_m"), 7.5f)), InsideM = static_cast<double>(Sheet.N(TEXT("walk_from_m"), 3.f));
			Place.WalkScale = static_cast<float>((ExitM + InsideM) / FMath::Max(SheetM + InsideM, 0.1));
			Place.Path.Add(FVector2D(0.0, DoorAt.Sill.Z));
			const double EndCm = ExitM * BSBossStageDetail::StageCm;
			for (double AlongCm = 100.0; AlongCm < EndCm; AlongCm += 40.0)
			{
				const FVector Point = DoorAt.Sill + DoorAt.Out * AlongCm;
				FHitResult Step;
				if (GetWorld()->LineTraceSingleByObjectType(Step, Point + FVector(0, 0, 150), Point - FVector(0, 0, 400), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
				{
					BSBossArrival::AddPathPoint(Place.Path, AlongCm, Step.ImpactPoint.Z);
				}
			}
			Place.Path.Add(FVector2D(EndCm, Place.Spot.Z));
			// Arrivée courte : une cour plus profonde que la fiche se traverse à la même allure
			if (Actor.bShortArrival) { IntroS += FMath::Max(Place.WalkScale - 1.f, 0.f) * FMath::Max(Sheet.N(TEXT("walk.1")) - Sheet.N(TEXT("walk.0")), 0.f); }
		}
		Actor.SetActorLocation(Place.Spot + FVector(0, 0, Actor.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), false, nullptr,
			ETeleportType::TeleportPhysics);
	}
	if (Style == EBSArrivalStyle::Assemble && !bGround)
	{
		Place.Scraps = Scraps->GetHomes();
		Place.Facing = Actor.GetActorForwardVector();
	}
	// L'entrée imposée par la partie est trop courte pour cette arrivée : retour à la durée du boss
	Actor.IntroTimeOverride = FMath::Max(Actor.IntroTimeOverride, IntroS);
	Show.Arrival.Setup(Sheet, Actor.IntroTimeOverride, Place, BSBossStageDetail::RoarsAlone(Actor.BossId));
	if (Show.Arrival.GetStyle() == EBSArrivalStyle::None)
	{
		return; // rien à mettre en scène (aucun morceau)
	}
	if (ABSGrandRecycleur* Recycleur = Cast<ABSGrandRecycleur>(&Actor); Recycleur && Show.Arrival.GetStyle() == EBSArrivalStyle::Assemble)
	{
		// Le boss tient les mêmes instants que l'arrivée : montée en régime des scies, pièces
		Recycleur->AssemblePieces = Show.Arrival.GetBuild().PieceNum();
		Show.Recycler->BeginBuild(*Recycleur);
	}
	Show.RevealS = Show.Arrival.RevealS();
	Show.MeshRest = Actor.GetMesh()->GetRelativeTransform();
	Show.bStaged = true;
	UE_LOG(LogBestSlayer, Log, TEXT("Arrivée de %s mise en scène : %.2f s, carte à %.2f s"), *Id, Actor.IntroTimeOverride, Show.RevealS);
	ApplyPose(Show, Actor);
}

void UBSBossStage::TickShow(FShow& Show, ABSBossBase& Actor, float Dt)
{
	Show.Age += Dt;
	ABSGrandRecycleur* Recycleur = Show.Recycler.IsValid() ? Cast<ABSGrandRecycleur>(&Actor) : nullptr;
	if (Recycleur)
	{
		Show.LastAt = FeetOf(Actor);
		// Écran de fin : le boss figé se tait aussi côté scies (sifflement, crépitements ; audit AAA S19)
		const UBSMatchFeed* Feed = GetWorld() ? GetWorld()->GetSubsystem<UBSMatchFeed>() : nullptr;
		if (Feed && Feed->IsOver())
		{
			Show.Recycler->Silence(this);
		}
		else
		{
			Show.Recycler->TickSaws(*Recycleur, Dt);
		}
		if (Recycleur->IsDead())
		{
			Show.Recycler->TickDeath(Show.LastAt, Dt);
		}
	}
	if (!Show.bChainTried && Actor.GetMesh() && Actor.GetMesh()->GetSkeletalMeshAsset())
	{
		Show.bChainTried = true;
		const TSharedPtr<FBSBossChain> Chain = MakeShared<FBSBossChain>();
		if (Chain->Begin(Actor, BossJson)) { Show.Chain = Chain; }
	}
	if (Show.Chain.IsValid())
	{
		if (Show.Remains.IsValid() && Show.Remains->HoldsRope())
		{
			Show.Chain->End();
			Show.Chain.Reset();
		}
		else
		{
			Show.Chain->Tick(Actor, Dt); // mort en plein lancer : elle revient au poing avant de tomber
		}
	}
	if (Actor.IsDead())
	{
		if (!Show.Remains.IsValid())
		{
			Show.Remains = MakeShared<FBSBossRemains>();
			Show.Remains->Begin(Actor, BossJson, RemainBoxes, static_cast<float>(FeetOf(Actor).Z));
		}
		if (Show.Remains->Tick(Actor, Dt))
		{
			Actor.Destroy();
			return;
		}
	}
	const bool bIntro = Actor.GetBossState() == EBSBossState::Intro;
	if (Show.bFocus)
	{
		const float Whole = Actor.IntroTimeOverride >= 0.f ? Actor.IntroTimeOverride : Actor.GetBossData().IntroTime;
		const float Limit = Tuning.GiveBackS > 0.f ? Whole - Tuning.GiveBackS : Whole + Tuning.MaxExtraS;
		// La vue et l'écran de jeu reviennent un peu avant que le boss puisse frapper
		Show.bFocus = bIntro && Show.Age < Limit;
	}
	if (!Show.bNoted && Show.bStaged && Show.Arrival.GetTime() >= Show.RevealS && !Actor.ActorHasTag(TwinTag))
	{
		Show.bNoted = true;
		if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get()) { Profile->GetStore().MarkGuideSeen(TCHAR_TO_UTF8(*SeenFlag(Actor.BossId.ToString()))); }
	}
	if (!Show.bStaged)
	{
		return;
	}
	TArray<FBSArrivalEvent> Events;
	Show.Arrival.Step(Dt, Events);
	for (const FBSArrivalEvent& Event : Events)
	{
		PlayEvent(Show, Event);
	}
	if (!bIntro || Show.Arrival.IsDone())
	{
		if (bIntro)
		{
			// Héros à terre pendant l'entrée (l'horloge du boss repart de zéro) : à son retour, le boss n'attend pas une seconde fois toute sa durée
			Actor.IntroTimeOverride = BSBossStageDetail::ReturnIntroS;
		}
		EndStage(Show);
		return;
	}
	ApplyPose(Show, Actor);
	if (Recycleur && Show.Arrival.GetStyle() == EBSArrivalStyle::Assemble)
	{
		APlayerController* PC = LocalPlayer();
		if (PC && (!MayHold(PC->GetPawn()) || !Show.bFocus)) { PC = nullptr; } // gros plan rendu avec le reste de la vue
		Show.Recycler->TickBuild(*Recycleur, Show.Arrival, PC, Dt, PC ? ShakeNow(PC->GetPawn()) : FVector::ZeroVector);
	}
	if (UBSModelPresenter* Presenter = Actor.FindComponentByClass<UBSModelPresenter>())
	{
		const FBSArrivalClip Clip = Show.Arrival.Clip();
		Presenter->SetStagedClip(Clip.Name, Clip.DurationS, Clip.Key, Clip.bLoop);
	}
}

void UBSBossStage::ApplyPose(FShow& Show, ABSBossBase& Actor) const
{
	using namespace BSBossStageDetail;
	const float RestYaw = static_cast<float>(Actor.GetActorRotation().Yaw);
	const FBSArrivalPose Pose = Show.Arrival.Pose(RestYaw);
	if (Pose.bVisible == Show.bHidden)
	{
		Show.bHidden = !Pose.bVisible;
		Actor.SetActorHiddenInGame(Show.bHidden);
	}
	if (Show.Arrival.GetStyle() == EBSArrivalStyle::Rift)
	{
		// L'Astrarique est fait de pièces qui suivent son corps (sphères, halo, éclats) : c'est lui qui franchit la Faille
		Actor.SetActorLocation(Pose.Feet + FVector(0, 0, Actor.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr,
			ETeleportType::TeleportPhysics);
		return;
	}
	const FTransform Body = AtFeet(FeetOf(Actor), RestYaw, FVector::OneVector);
	const FTransform Wanted = AtFeet(Pose.Feet, Pose.YawDeg, FVector(Pose.ScaleFlat, Pose.ScaleFlat, Pose.ScaleUp));
	const FTransform RestWorld = Show.MeshRest * Actor.GetCapsuleComponent()->GetComponentTransform();
	Actor.GetMesh()->SetWorldTransform(RestWorld * Body.Inverse() * Wanted);
}

void UBSBossStage::EndStage(FShow& Show)
{
	Show.bStaged = false;
	ABSBossBase* Actor = Show.Actor.Get();
	if (Show.Recycler.IsValid())
	{
		Show.Recycler->EndBuild(Cast<ABSGrandRecycleur>(Actor));
	}
	if (!Actor)
	{
		return;
	}
	if (Show.bHidden)
	{
		Show.bHidden = false;
		Actor->SetActorHiddenInGame(false);
	}
	Actor->GetMesh()->SetRelativeTransform(Show.MeshRest);
	if (UBSModelPresenter* Presenter = Actor->FindComponentByClass<UBSModelPresenter>())
	{
		Presenter->ClearStagedClip();
	}
}

void UBSBossStage::PlayEvent(const FShow& Show, const FBSArrivalEvent& Event)
{
	const FBSVfxSheet& Cfg = Show.Arrival.GetConfig();
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	switch (Event.Kind)
	{
	case EBSArrivalBeat::Sound:
		if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
		{
			Audio->PlayEvent(Event.Sound, Event.At);
		}
		return;
	case EBSArrivalBeat::Shake:
		AddShake(Felt(Event.Trauma, Event.At));
		AddKick(Felt(Event.KickM, Event.At), Event.At);
		return;
	case EBSArrivalBeat::DoorStrike:
		Door.Strike(Event.Bomb1, Event.Bomb2, Event.OpenDeg, Event.Glow);
		break;
	case EBSArrivalBeat::DoorBurst:
		Door.Burst(Event.Amount);
		break;
	case EBSArrivalBeat::DoorSettle:
		Door.Settle(Event.Amount);
		return;
	default:
		break;
	}
	if (!Vfx)
	{
		return;
	}
	Vfx->Play(Event.At, 1.5f, [this, &Show, &Event, &Cfg](FBSVfxSim& Sim, const FBSVfxConfig& Fx)
	{
		const FVector Toward = Show.Arrival.GetAway() * -1.0;
		switch (Event.Kind)
		{
		case EBSArrivalBeat::DoorStrike: BSArrivalFx::DoorStrike(Sim, Fx, DoorLook, DoorAt, Event.Index); break;
		case EBSArrivalBeat::DoorBurst: BSArrivalFx::DoorBurst(Sim, Fx, DoorLook, DoorAt); break;
		case EBSArrivalBeat::DoorLand:
		{
			const float Land = DoorLook.N(TEXT("leaf_land_m"), 2.2f);
			BSArrivalFx::DoorLand(Sim, Fx, DoorLook, DoorAt.At(-1.2f, Land, 0.f), DoorAt.At(-1.8f, Land + 9.f, 0.f));
			break;
		}
		case EBSArrivalBeat::Gust: BSArrivalFx::LeapGust(Sim, Fx, Cfg, Event.At); break;
		case EBSArrivalBeat::Impact: BSArrivalFx::LeapImpact(Sim, Fx, Cfg, Event.At); break;
		case EBSArrivalBeat::Tremor: BSArrivalFx::RiftTremor(Sim, Fx, Cfg, Event.At, FVector(-Toward.Y, Toward.X, 0.0), Event.Amount); break;
		case EBSArrivalBeat::Emerge: BSArrivalFx::RiftEmerge(Sim, Fx, Cfg, Event.At, Toward); break;
		case EBSArrivalBeat::GroundPulse: BSArrivalFx::GroundPulse(Sim, Fx, Cfg, Event.At, Event.Index, Event.Amount); break;
		case EBSArrivalBeat::GroundBreak: BSArrivalFx::GroundBreak(Sim, Fx, Cfg, Event.At); break;
		case EBSArrivalBeat::ScrapWait: BSArrivalFx::ScrapWait(Sim, Fx, Cfg, Event.At); break;
		case EBSArrivalBeat::ScrapLift: BSArrivalFx::ScrapLift(Sim, Fx, Cfg, Event.At, Show.Arrival.GetBuild().HomeOf(Event.Index).bBig); break;
		case EBSArrivalBeat::ScrapSnap:
			BSArrivalFx::ScrapSnap(Sim, Fx, Cfg, Event.At, Show.Arrival.GetBuild().DirOf(Event.Index), Show.Arrival.GetBuild().HomeOf(Event.Index).bBig);
			break;
		case EBSArrivalBeat::PartSet: BSArrivalFx::PartSet(Sim, Fx, Cfg, Event.At); break;
		case EBSArrivalBeat::Join: BSArrivalFx::Join(Sim, Fx, Cfg, Event.At); break;
		default: break;
		}
	});
}

// --- Porte de forge ---------------------------------------------------------------------------------------------------

bool UBSBossStage::FindDoor()
{
	if (bDoorFound && DoorOwner.IsValid())
	{
		return true;
	}
	bDoorFound = bDoorMoving = false;
	DoorPieces.Reset();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		FBSArenaStage Stage;
		if (!BSArenaStage::Describe(*It, Stage))
		{
			continue;
		}
		TArray<UMeshComponent*> Meshes;
		It->GetComponents(Meshes);
		FVector Frame = Stage.BossDoor.GetLocation();
		for (UMeshComponent* Mesh : Meshes)
		{
			if (!Mesh || !Mesh->ComponentHasTag(TEXT("PorteForge")))
			{
				continue;
			}
			const FString Name = Mesh->GetName();
			FDoorPiece Piece;
			Piece.Mesh = Mesh;
			Piece.Rest = Mesh->GetComponentTransform();
			if (Name.StartsWith(TEXT("PorteCadre"))) { Frame = Piece.Rest.GetLocation(); continue; }
			if (Name.StartsWith(TEXT("PorteBattantG"))) { Piece.Part = EBSDoorPart::LeafLeft; }
			else if (Name.StartsWith(TEXT("PorteBattantD"))) { Piece.Part = EBSDoorPart::LeafRight; }
			else if (Name.StartsWith(TEXT("PorteBarreG"))) { Piece.Part = EBSDoorPart::BarLeft; }
			else if (Name.StartsWith(TEXT("PorteBarreD"))) { Piece.Part = EBSDoorPart::BarRight; }
			else { continue; }
			Mesh->SetMobility(EComponentMobility::Movable);
			DoorPieces.Add(Piece);
		}
		if (DoorPieces.Num() < 4)
		{
			DoorPieces.Reset();
			continue;
		}
		DoorOwner = *It;
		DoorAt.Sill = Frame;
		DoorAt.Out = BSVfxMath::Flat(Stage.BossDoor.GetRotation().GetForwardVector());
		DoorAt.ExitM = Stage.BossExitM;
		DoorLook.Take(BossJson, TEXT("contremaitre.arrival.door"), TEXT("contremaitre.arrival.door"));
		Door.Setup(DoorLook);
		bDoorFound = true;
		bDoorMoving = true;
		EnsureLamps();
		PlaceDoorLamps(); // la Faille a pu créer les lampes avant que la porte soit connue
		return true;
	}
	return false;
}

void UBSBossStage::TickDoor(float Dt)
{
	if (!bDoorMoving || !DoorOwner.IsValid())
	{
		return;
	}
	Door.Step(Dt);
	const FTransform Frame(FRotationMatrix::MakeFromYZ(DoorAt.Out, FVector::UpVector).Rotator(), DoorAt.Sill);
	for (const FDoorPiece& Piece : DoorPieces)
	{
		UMeshComponent* Mesh = Piece.Mesh.Get();
		if (!Mesh)
		{
			continue;
		}
		const FBSDoorMotion M = Door.Motion(Piece.Part);
		const FTransform Move = FTransform(M.Pivot * -1.0) * FTransform(FQuat(M.AxisA, FMath::DegreesToRadians(static_cast<double>(M.DegA))))
			* FTransform(FQuat(M.AxisB, FMath::DegreesToRadians(static_cast<double>(M.DegB)))) * FTransform(M.Pivot + M.Offset);
		Mesh->SetWorldTransform(Piece.Rest * Frame.Inverse() * Move * Frame);
		if (USkeletalMeshComponent* Leaf = Cast<USkeletalMeshComponent>(Mesh))
		{
			Leaf->SetMorphTarget(TEXT("bombe1"), Door.GetBomb1());
			Leaf->SetMorphTarget(TEXT("bombe2"), Door.GetBomb2());
		}
	}
	if (ForgeLamp && ShaftLamp)
	{
		// Le seuil a déjà sa lueur de repos dans l'arène : seule la poussée s'ajoute
		const float Push = Door.GetGlow() + FMath::Max(Door.GetSill() - DoorLook.N(TEXT("sill_rest"), 1.6f), 0.f) * 0.5f;
		ForgeLamp->SetIntensity(Push * BSBossStageDetail::CandelaPerEnergy);
		ForgeLamp->SetVisibility(Push > 0.02f);
		ShaftLamp->SetIntensity(Door.GetShaft() * BSBossStageDetail::CandelaPerEnergy);
		ShaftLamp->SetVisibility(Door.GetShaft() > 0.02f);
	}
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		const float Ref = Vfx->GetEnergyRef();
		Vfx->SetOverlay(BSBossStageDetail::ForgeKey, [Look = DoorLook, At = DoorAt, Energy = Door.GetBack(), Ref](const FVector&, FBSVfxMesh& Glow, FBSVfxMesh&)
		{
			BSArrivalFx::DrawForgeGlow(Glow, Look, At, Energy, Ref);
		});
	}
}

void UBSBossStage::EnsureLamps()
{
	if (LampActor)
	{
		return;
	}
	LampActor = GetWorld()->SpawnActor<AActor>();
	if (!LampActor)
	{
		return;
	}
	USceneComponent* Root = NewObject<USceneComponent>(LampActor);
	LampActor->SetRootComponent(Root);
	Root->RegisterComponent();
	const auto Ready = [Root](ULocalLightComponent* Lamp, const FLinearColor& Color, float RangeCm)
	{
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(Root);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.f);
		Lamp->SetLightColor(Color, true);
		Lamp->SetAttenuationRadius(RangeCm);
		Lamp->SetLightingChannels(true, true, false);
		Lamp->SetVisibility(false);
		Lamp->RegisterComponent();
	};
	const FLinearColor Forge = BSVfxMath::HexToLinear(TEXT("#FF6A1A"), FLinearColor(1.f, 0.15f, 0.01f));
	ForgeLamp = NewObject<UPointLightComponent>(LampActor);
	ForgeLamp->SetCastShadows(false);
	Ready(ForgeLamp, Forge, 1400.f);
	ShaftLamp = NewObject<USpotLightComponent>(LampActor);
	ShaftLamp->SetInnerConeAngle(16.f);
	ShaftLamp->SetOuterConeAngle(34.f);
	ShaftLamp->SetCastShadows(true); // la silhouette du boss se découpe dans le faisceau
	Ready(ShaftLamp, Forge, 2600.f);
	RiftLamp = NewObject<UPointLightComponent>(LampActor);
	RiftLamp->SetCastShadows(false);
	Ready(RiftLamp, FLinearColor(0.37f, 0.11f, 1.f), 1800.f);
}

void UBSBossStage::PlaceDoorLamps()
{
	if (!ForgeLamp || !ShaftLamp)
	{
		return;
	}
	const FLinearColor Forge = DoorLook.Color(TEXT("glow_color"), BSVfxMath::HexToLinear(TEXT("#FF6A1A"), FLinearColor(1.f, 0.15f, 0.01f)));
	ForgeLamp->SetLightColor(Forge, true);
	ForgeLamp->SetAttenuationRadius(DoorLook.Json.NumberOr(TEXT("glow_range_m"), 14.f) * 100.f);
	ForgeLamp->SetWorldLocation(DoorAt.At(0.f, 1.6f, 3.f));
	ShaftLamp->SetLightColor(Forge, true);
	ShaftLamp->SetVolumetricScatteringIntensity(DoorLook.Json.NumberOr(TEXT("shaft_fog"), 0.8f));
	const FVector From = DoorAt.At(0.f, -5.f, 6.5f);
	ShaftLamp->SetWorldLocationAndRotation(From, (DoorAt.At(0.f, 9.f, 0.f) - From).Rotation());
}

// --- Très grande Faille -----------------------------------------------------------------------------------------------

void UBSBossStage::TickRift(const FShow* Rift)
{
	const float Open = Rift ? Rift->Arrival.RiftOpening() : 0.f;
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	if (Open <= 0.002f)
	{
		if (Vfx) { Vfx->SetOverlay(BSBossStageDetail::RiftKey, nullptr); }
		if (RiftLamp) { RiftLamp->SetVisibility(false); }
		return;
	}
	EnsureLamps();
	const FBSVfxSheet& Cfg = Rift->Arrival.GetConfig();
	BSArrivalFx::FRift R;
	R.Foot = Rift->Arrival.RiftFoot();
	R.Toward = Rift->Arrival.GetAway() * -1.0;
	R.Open = Open;
	R.TimeS = Rift->Arrival.GetTime();
	if (Vfx)
	{
		R.EnergyRef = Vfx->GetEnergyRef();
		Vfx->SetOverlay(BSBossStageDetail::RiftKey, [Cfg, R](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust) { BSArrivalFx::DrawRift(Glow, Dust, Cfg, R, Eye); });
	}
	if (RiftLamp)
	{
		RiftLamp->SetWorldLocation(R.Foot + R.Toward * 200.0 + FVector(0, 0, static_cast<double>(Cfg.N(TEXT("portal.light_height"), 4.5f)) * BSBossStageDetail::StageCm));
		RiftLamp->SetLightColor(Cfg.Color(TEXT("color")), true);
		RiftLamp->SetAttenuationRadius(Cfg.N(TEXT("portal.light_range"), 18.f) * 100.f);
		RiftLamp->SetIntensity(Cfg.N(TEXT("portal.light_energy"), 6.f) * Open * BSBossStageDetail::CandelaPerEnergy * (0.92f + 0.08f * FMath::Sin(R.TimeS * 17.f)));
		RiftLamp->SetVisibility(true);
	}
}

// --- Secousses --------------------------------------------------------------------------------------------------------

void UBSBossStage::HandleBossShake(float Amount)
{
	AddShake(FeltFromBoss(Amount));
}

float UBSBossStage::Felt(float Trauma, const FVector& At) const
{
	const APlayerController* PC = LocalPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (FocusWithinCm <= 0.f || !Pawn)
	{
		return Trauma;
	}
	const float AwayCm = static_cast<float>(FVector::Dist2D(Pawn->GetActorLocation(), At)) - FocusWithinCm;
	return FBSVfxConfig::FeltTrauma(Trauma, FocusWithinCm * BSBossStageDetail::FeltReach, FMath::Max(AwayCm, 0.f), 0.f);
}

float UBSBossStage::FeltFromBoss(float Trauma) const
{
	float Most = -1.f;
	for (const FShow& Show : Shows)
	{
		if (Show.Actor.IsValid()) { Most = FMath::Max(Most, Felt(Trauma, Show.Actor->GetActorLocation())); }
	}
	return Most < 0.f ? Trauma : Most;
}

void UBSBossStage::HandleFelt(float Trauma, const FVector& Direction, float KickM)
{
	// Ennemis, objets (`add_shake`) : s'additionne comme dans Godot (S32)
	AddShake(Trauma);
	const APlayerController* PC = LocalPlayer();
	if (PC && PC->GetPawn())
	{
		if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(PC->GetPawn())) { Rig->RumbleBy(Trauma); }
		AddKick(KickM, PC->GetPawn()->GetActorLocation() - Direction * 100.0);
	}
}

void UBSBossStage::HandleBossFelt(float Trauma, const FVector& Direction, float KickM)
{
	// Choc de boss (`boss_impact_fx.gd > _feel` → `raise_shake`) : un plancher, jamais une somme (S25)
	const float Added = Trauma - FMath::Max(FrameFelt, Shake.Trauma);
	FrameFelt = FMath::Max(FrameFelt, Trauma);
	const APlayerController* PC = LocalPlayer();
	if (PC && PC->GetPawn())
	{
		// La manette ne sent que ce qui s'ajoute, comme l'écran
		if (UBSMatchHeroRig* Rig = Added > 0.f ? UBSMatchHeroRig::Of(PC->GetPawn()) : nullptr) { Rig->RumbleBy(Added); }
		AddKick(KickM, PC->GetPawn()->GetActorLocation() - Direction * 100.0);
	}
}

void UBSBossStage::AddShake(float Trauma)
{
	FrameTrauma = FMath::Max(FrameTrauma, Trauma);
}

void UBSBossStage::AddKick(float AmountM, const FVector& From)
{
	const APlayerController* PC = LocalPlayer();
	if (AmountM <= 0.f || !PC || !PC->GetPawn())
	{
		return;
	}
	const FVector Push = BSVfxMath::Flat(PC->GetPawn()->GetActorLocation() - From);
	const FVector Right = FRotationMatrix(FRotator(0.f, PC->GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	// Un choc venu de face pousse l'image vers le haut, de côté il la pousse de côté
	const double Side = FVector::DotProduct(Push, Right);
	Kick.Kick(static_cast<float>(GetWorld()->GetRealTimeSeconds()), AmountM, FVector2D(Side, FMath::Sqrt(FMath::Max(1.0 - Side * Side, 0.0))));
}

float UBSBossStage::ShakeSetting(const APawn* Pawn)
{
	if (const UBSHeroCombatComponent* Fantassin = Pawn->FindComponentByClass<UBSHeroCombatComponent>()) { return Fantassin->ScreenShakeSetting; }
	if (const UBSRosterKitComponent* Roster = Pawn->FindComponentByClass<UBSRosterKitComponent>()) { return Roster->ScreenShakeSetting; }
	if (const UBSBrecheComponent* Breche = Pawn->FindComponentByClass<UBSBrecheComponent>()) { return Breche->ScreenShakeSetting; }
	if (const UBSDemain9KitComponent* Demain = Pawn->FindComponentByClass<UBSDemain9KitComponent>()) { return Demain->ScreenShakeSetting; }
	return 1.f;
}

// --- Caméra du joueur local -------------------------------------------------------------------------------------------

APlayerController* UBSBossStage::LocalPlayer() const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PC && PC->IsLocalController() ? PC : nullptr;
}

bool UBSBossStage::MayHold(const APawn* Pawn) const
{
	if (!Pawn || Release.IsFree())
	{
		return false;
	}
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Pawn);
	return !Rig || !Rig->IsDead(); // à terre, il regarde ses alliés et son retour
}

float UBSBossStage::AspectOf(const APlayerController& PC) const
{
	if (const ULocalPlayer* Local = PC.GetLocalPlayer(); Local && Local->ViewportClient)
	{
		FVector2D Size;
		Local->ViewportClient->GetViewportSize(Size);
		if (Size.Y > 1.0)
		{
			return static_cast<float>(Size.X / Size.Y);
		}
	}
	return 16.f / 9.f;
}

FVector UBSBossStage::ShakeNow(const APawn* Pawn) const
{
	const float Now = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	const float Setting = Pawn ? ShakeSetting(Pawn) : 1.f;
	const FVector S = Shake.Offset(Now, Setting);
	const FVector2D K = Kick.Offset(Now, Setting);
	return FVector((S.X + K.X) * BSBossStageDetail::StageCm, (S.Y + K.Y) * BSBossStageDetail::StageCm, S.Z);
}

FVector UBSBossStage::FeltShake() const
{
	const APlayerController* PC = LocalPlayer();
	return ShakeNow(PC ? PC->GetPawn() : nullptr);
}

void UBSBossStage::TickCamera(float Dt)
{
	// Temps réel : l'arrêt sur image d'un coup ne fige pas la secousse
	const double RealNow = GetWorld()->GetRealTimeSeconds();
	Shake.Step(FMath::Clamp(static_cast<float>(RealNow - LastRealS), 0.f, 0.1f));
	LastRealS = RealNow;
	if (FrameFelt > 0.f)
	{
		Shake.Trauma = FMath::Max(Shake.Trauma, FMath::Clamp(FrameFelt, 0.f, 1.f));
		FrameFelt = 0.f;
	}
	if (FrameTrauma > 0.f)
	{
		Shake.Add(FrameTrauma);
		FrameTrauma = 0.f;
	}
	APlayerController* PC = LocalPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCameraComponent* Cam = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Cam)
	{
		bHolding = bLensTouched = false;
		return;
	}
	// Le héros repose sa caméra à chaque image ; s'il ne l'a pas fait (figé, mort), nos ajouts de l'image d'avant sont retirés
	const bool bStill = bLensTouched && Lens.Get() == Cam;
	if (!bStill || !Cam->GetRelativeLocation().Equals(LensLeft, 0.001)) { LensBase = Cam->GetRelativeLocation(); }
	if (!bStill || !Cam->GetRelativeRotation().Equals(LensLeftRot, 0.001)) { LensBaseRot = Cam->GetRelativeRotation(); }
	if (!bStill || !FMath::IsNearlyEqual(Cam->FieldOfView, LensLeftFov, 0.001f)) { LensBaseFov = Cam->FieldOfView; }
	Lens = Cam;

	ABSMatchPlayerController* Hand = Cast<ABSMatchPlayerController>(PC);
	if (bHolding)
	{
		// La main du joueur, jamais l'écart de rotation : la foule qui se vide remonte le tangage toute seule
		const FVector2D Asked = Hand ? Hand->TakeLookAsked() : FVector2D::ZeroVector;
		Release.Step(static_cast<float>(Asked.X), static_cast<float>(Asked.Y), Dt);
	}
	const bool bMayHold = MayHold(Pawn);
	const FShow* Star = nullptr;
	for (const FShow& Show : Shows)
	{
		if (bMayHold && Show.bFocus && Show.Actor.IsValid())
		{
			Star = &Show;
		}
	}
	const float Aspect = AspectOf(*PC);
	const float BaseVertical = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(LensBaseFov) * 0.5f) / Aspect));
	float WantedVertical = BaseVertical;
	if (Star)
	{
		const ABSBossBase* Actor = Star->Actor.Get();
		FVector Aim = FeetOf(*Actor) + FVector(0, 0, static_cast<double>(Tuning.AimUpM) * BSBossStageDetail::StageCm
			* FMath::Clamp(Actor->GetMesh()->GetRelativeScale3D().Z, 0.5, 4.0));
		if (Star->bStaged)
		{
			Star->Arrival.Focus(Aim);
			const float FrameM = Star->Arrival.FrameM();
			if (FrameM > 0.f)
			{
				const float DistM = static_cast<float>(FVector::Dist(Cam->GetComponentLocation(), Aim) / BSBossStageDetail::StageCm);
				WantedVertical = BSBossArrival::ZoomFov(FrameM, DistM, Tuning.FrameShare, Tuning.MinFovDeg, BaseVertical);
			}
		}
		if (!bHolding)
		{
			bHolding = true;
			if (Hand) { Hand->TakeLookAsked(); } // les gestes d'avant l'entrée ne comptent pas
			const FRotator Now = PC->GetControlRotation();
			HeldYaw = static_cast<float>(Now.Yaw);
			HeldPitch = static_cast<float>(FRotator::NormalizeAxis(Now.Pitch));
		}
		float Yaw = 0.f, Pitch = 0.f, Unused = 0.f;
		// Lacet depuis le héros (la caméra tourne autour de lui), tangage depuis la caméra
		if (BSBossArrival::LookAngles(Pawn->GetActorLocation(), Aim, Yaw, Unused) && BSBossArrival::LookAngles(Cam->GetComponentLocation(), Aim, Unused, Pitch))
		{
			HeldYaw = BSBossArrival::ApproachDeg(HeldYaw, Yaw, Tuning.TurnK, Dt);
			const float Tilt = static_cast<float>(LensBaseRot.Pitch);
			HeldPitch = BSBossArrival::ApproachDeg(HeldPitch, FMath::Clamp(FMath::Min(Pitch + Tuning.PitchBiasDeg, Tuning.MaxUpDeg) - Tilt, -60.f, 60.f), Tuning.TurnK, Dt);
		}
		PC->SetControlRotation(FRotator(HeldPitch, HeldYaw, 0.f));
		if (UBSHeroViewComponent* Look = Pawn->FindComponentByClass<UBSHeroViewComponent>()) { Look->NotePlacedLook(); }
	}
	else
	{
		bHolding = false;
	}
	ZoomDeg += (FMath::Max(BaseVertical - WantedVertical, 0.f) - ZoomDeg) * (1.f - FMath::Exp(-Tuning.ZoomK * Dt));

	const float Now = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	const bool bShaking = Shake.Trauma > 0.f || Kick.IsActive(Now);
	LensLeft = LensBase;
	LensLeftRot = LensBaseRot;
	LensLeftFov = LensBaseFov;
	if (bShaking)
	{
		const FVector S = ShakeNow(Pawn);
		LensLeft = LensBase + FVector(0.0, S.X, S.Y);
		LensLeftRot = LensBaseRot + FRotator(0.0, 0.0, S.Z);
	}
	if (ZoomDeg > 0.01f)
	{
		const float Vertical = FMath::DegreesToRadians(FMath::Max(BaseVertical - ZoomDeg, 10.f));
		LensLeftFov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(Vertical * 0.5f) * Aspect));
	}
	if (bShaking || ZoomDeg > 0.01f || bLensTouched)
	{
		Cam->SetRelativeLocationAndRotation(LensLeft, LensLeftRot);
		Cam->SetFieldOfView(LensLeftFov);
	}
	bLensTouched = bShaking || ZoomDeg > 0.01f;
}
