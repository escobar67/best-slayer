#include "Presentation/BSEndStage.h"

#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/BSEnemyHit.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Presentation/BSArmEase.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSModelPresenter.h"
#include "Stats/Stats.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "Vfx/BSSoftLamp.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSMatchFeed.h"

namespace BSEndStageDetail
{
	TAutoConsoleVariable<int32> CVarEndStaging(TEXT("bs.End.Staging"), 1,
		TEXT("Fin de partie : 1 = caméra de cinéma, lumière et braises (défaut), 0 = la caméra de jeu reste."), ECVF_Default);

	const TCHAR* const MotesKey = TEXT("fin_partie");
	const TCHAR* const VariantKey = TEXT("fin_victoire");
	const TCHAR* const LampBlocks[] = {TEXT("rim_light"), TEXT("fill_light")};
	/** L'œil s'arrête à cette distance d'un mur (cm). */
	constexpr float EyeRadiusCm = 22.f;
	/** Marge gardée autour du corps d'un boss (cm). */
	constexpr double BulkMarginCm = 40.0;
	/** Épaisseur prêtée à chaque os d'une dépouille : part du plus petit côté du corps, entre deux bornes (cm). */
	constexpr float CorpseBoneShare = 0.8f;
	constexpr float CorpseBoneMinCm = 60.f;
	constexpr float CorpseBoneMaxCm = 230.f;
	/** Une dépouille ne rapproche jamais l'œil sous cette part du plan : plutôt frôler ses pièces que filmer une ceinture. */
	constexpr float CorpseFloor = 0.6f;
	/** Écart tenu entre le héros et les os d'un boss abattu : part du plus petit côté du corps, entre deux bornes (cm), et vitesse de poussée. */
	constexpr float CorpseShoveShare = 1.5f;
	constexpr float CorpseShoveMinCm = 90.f;
	constexpr float CorpseShoveMaxCm = 320.f;
	constexpr float CorpseShoveCmS = 420.f;
	/** Vue plus bouchée que cela en chemin : le plan de fin commence par une coupe. */
	constexpr float CutUnder = 0.7f;
	/** Lacets essayés, du plus proche du plan écrit au plus éloigné. */
	constexpr float Swings[] = {0.f, -35.f, 35.f, -65.f, 65.f, -95.f, 95.f, -125.f, 125.f, 180.f};
	/** Hauteurs essayées quand aucun lacet ne dégage le héros. */
	constexpr float Lifts[] = {0.f, 14.f, 28.f};

	float EndAspect(const APlayerController& PC)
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

	/** Champ horizontal (Unreal) ↔ vertical (Godot, réglages). */
	float ToVertical(float HorizontalDeg, float Aspect)
	{
		return FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HorizontalDeg) * 0.5f) / Aspect));
	}
	float ToHorizontal(float VerticalDeg, float Aspect)
	{
		return FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(VerticalDeg) * 0.5f) * Aspect));
	}

	/** Pieds du héros : bas du volume qui le porte, quel que soit le héros. */
	FVector FeetOfPawn(const APawn& Hero)
	{
		return Hero.GetActorLocation() - FVector(0, 0, Hero.GetSimpleCollisionHalfHeight());
	}

	FVector Triple(const FBSFlatJson& Json, const TCHAR* Block, const TCHAR* Field)
	{
		const FString Key = FBSFlatJson::Key(FString(Block), FString(Field));
		return FVector(Json.NumberOr(FBSFlatJson::Key(Key, 0), 0.f), Json.NumberOr(FBSFlatJson::Key(Key, 1), 0.f), Json.NumberOr(FBSFlatJson::Key(Key, 2), 0.f));
	}
}

TStatId UBSEndStage::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSEndStage, STATGROUP_Tickables);
}

bool UBSEndStage::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBSEndStage::Deinitialize()
{
	if (bFeedBound)
	{
		if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
		{
			Feed->OnPhase.RemoveAll(this);
		}
	}
	Fading.Reset();
	bActive = false;
	Super::Deinitialize();
}

void UBSEndStage::HandlePhase(EBSMatchPhase NewPhase, int32 Wave)
{
	if (NewPhase == EBSMatchPhase::Victory || NewPhase == EBSMatchPhase::Defeat)
	{
		Begin(NewPhase == EBSMatchPhase::Victory);
	}
	else
	{
		Stop();
	}
}

bool UBSEndStage::Begin(bool bWon)
{
	using namespace BSEndStageDetail;
	if (bActive)
	{
		return true;
	}
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	APawn* Hero = PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
	const int32 Cinematic = BSMenuOptions::CinematicOf(BSMenuDataLoader::LoadSettings());
	if (!Hero || Cinematic >= 2 || !PC->PlayerCameraManager || CVarEndStaging.GetValueOnGameThread() <= 0)
	{
		return false;
	}
	TArray<FString> Errors;
	FBSFlatJson Feedback, Hud, Presentation;
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, Errors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/presentation.json")), Presentation, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Fin de partie : %s"), *Error);
	}
	const FString Block = bWon ? FString(TEXT("victory_stage")) : FString(TEXT("defeat_stage"));
	// Victoire héros à terre : lumière de victoire, mais le plan large de la défaite et aucun geste
	const IBSHeroDamageable* Alive = Cast<IBSHeroDamageable>(Hero);
	bHeroDown = !bWon || (Alive && !Alive->IsTargetable());
	Look = FBSVfxSheet();
	Look.Take(Feedback, Block, Block);
	FBSVfxSheet Own;
	Own.Take(Presentation, FString(TEXT("end_stage")), FString(TEXT("end_stage")));
	Scene = Own.Json;
	if (!Look.Json.BoolOr(TEXT("enabled"), true) || Look.Json.ArrayNum(TEXT("shot.keys")) == 0)
	{
		return false;
	}
	bWonStage = bWon;
	Air = FBSEndMotes();
	Air.Load(Look);
	LoadGrade();
	Shot = FBSEndShot();
	Shot.SetStill(Cinematic == 1);
	Shot.SetReach(bHeroDown ? Scene.NumberOr(TEXT("down_reach"), 1.f) : 1.f);
	ShotLook = Look;
	if (bWon && bHeroDown)
	{
		ShotLook = FBSVfxSheet();
		ShotLook.Take(Feedback, FString(TEXT("defeat_stage")), FString(TEXT("defeat_stage")));
	}
	if (bWon) { ClearCorpse(1200.f); } // reste du chemin d'un coup : le plan de fin commence par une coupe
	HeroPawn = Hero;
	Watcher = PC;
	Age = 0.f;
	Room = 1.f;
	LastRealS = W->GetRealTimeSeconds();
	if (!PlaceCamera(*PC, *Hero))
	{
		return false;
	}
	bActive = true;
	BeatS = Scene.NumberOr(bWon ? TEXT("victory_beat_s") : TEXT("defeat_beat_s"),
		Hud.NumberOr(bWon ? TEXT("victory_stage_beat_s") : TEXT("defeat_stage_beat_s"), 1.9f));
	SkipAfterS = Scene.NumberOr(TEXT("skip_after_s"), 0.8f);
	if (bWon)
	{
		UBSAudioSubsystem::Cue(this, TEXT("victory"), FVector::ZeroVector, FString(), false, false);
	}
	bVariantPlayed = false;
	VariantEnd = -1.f;
	VariantClip.Reset();
	if (const UBSModelPresenter* Model = Hero->FindComponentByClass<UBSModelPresenter>(); Model && !bHeroDown && Look.Json.BoolOr(TEXT("play_variant"), true))
	{
		FBSFlatJson Kit;
		TArray<FString> Ignored;
		if (BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Model->ModelId.ToString()), Kit, Ignored))
		{
			VariantClip = Kit.TextOr(TEXT("poses.victory_variant"), FString());
		}
		if (VariantClip.IsEmpty())
		{
			VariantClip = Scene.TextOr(FBSFlatJson::Key(FString(TEXT("victory_clips")), Model->ModelId.ToString()), FString());
		}
	}
	// Seule la partie finie efface les ennemis : un essai par la console les laisse en vie
	const UBSMatchFeed* Feed = UBSMatchFeed::Of(this);
	if (bWon && Feed && Feed->IsOver())
	{
		Dissolve(Shot.GetFeet());
	}
	TickCamera(0.f);
	TickLight();
	UE_LOG(LogBestSlayer, Log, TEXT("Fin de partie mise en scène : %s, %d ennemi(s) à dissoudre"), bWon ? TEXT("victoire") : TEXT("défaite"), Fading.Num());
	return true;
}

void UBSEndStage::Stop()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->SetOverlay(BSEndStageDetail::MotesKey, nullptr);
	}
	if (APlayerController* PC = Watcher.Get(); PC && Camera.IsValid() && PC->GetViewTarget() == Camera.Get())
	{
		PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
	}
	if (ACameraActor* View = Camera.Get())
	{
		View->Destroy(); // ses lumières partent avec elle
	}
	if (APawn* Hero = HeroPawn.Get())
	{
		if (UBSModelPresenter* Model = Hero->FindComponentByClass<UBSModelPresenter>())
		{
			Model->ClearStagedClip();
		}
	}
	Camera.Reset();
	Lamps.Reset();
	LampOffsets.Reset();
	LampPower.Reset();
	Fading.Reset();
}

bool UBSEndStage::PlaceCamera(APlayerController& PC, const APawn& Hero)
{
	using namespace BSEndStageDetail;
	const APlayerCameraManager& Lens = *PC.PlayerCameraManager;
	const FVector Eye = Lens.GetCameraLocation();
	const FRotator Turn = Lens.GetCameraRotation();
	Bulky.Reset();
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		Bulky.Add(*It);
	}
	Shot.Begin(ShotLook, GroundedFeet(), Hero.GetActorForwardVector(), Eye, Turn.Vector(), ToVertical(Lens.GetFOVAngle(), EndAspect(PC)));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* View = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Turn, Eye), Params);
	if (!View)
	{
		return false;
	}
	Camera = View;
	View->GetCameraComponent()->SetFieldOfView(Lens.GetFOVAngle());
	View->GetCameraComponent()->bConstrainAspectRatio = false;
	ChooseSide();
	// La chute était déjà filmée de loin : le plan de fin est une coupe sur le visage du héros, pas un grand tour
	if (FallCamera.IsValid())
	{
		Shot.SetCut(true);
		EndFall(false);
		PC.PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	GradeCamera(*View, 0.f, static_cast<float>(FVector::Dist(Eye, Shot.At(0.f).Aim)));
	PlaceLamps(*View);
	PC.SetViewTargetWithBlend(View, 0.f);
	return true;
}

void UBSEndStage::LoadGrade()
{
	Grade = FGrade();
	Grade.Saturation = Look.N(TEXT("grade.saturation"), 0.8f);
	Grade.Mix = Look.N(TEXT("grade.tint_mix"), 0.2f);
	const FLinearColor Tint = Look.Color(TEXT("grade.tint"));
	const float Lift = Grade.Mix * Scene.NumberOr(TEXT("tint_lift"), 1.f);
	Grade.Lift = FLinearColor(Tint.R * Lift, Tint.G * Lift, Tint.B * Lift);
	Grade.VignetteBase = Scene.NumberOr(TEXT("vignette_base"), 0.4f);
	Grade.Vignette = Grade.VignetteBase + Look.N(TEXT("grade.vignette"), 0.6f) * Scene.NumberOr(TEXT("vignette_gain"), 0.8f);
	Grade.Fstop = Scene.NumberOr(TEXT("focus_fstop"), 0.f);
	Grade.InS = FMath::Max(Look.N(TEXT("grade.fade_in_s"), 1.f), 0.01f);
}

/** Étalonnage de `fx_death_grade.gdshader` : couleurs retenues, ombres teintées, coins assombris ; plus la netteté sur le héros. */
void UBSEndStage::GradeCamera(ACameraActor& View, float K, float FocusCm) const
{
	UCameraComponent* Lens = View.GetCameraComponent();
	FPostProcessSettings& P = Lens->PostProcessSettings;
	P.bOverride_ColorSaturation = true;
	P.ColorSaturation = FVector4(1.0, 1.0, 1.0, FMath::Lerp(1.f, Grade.Saturation, K));
	P.bOverride_ColorGainShadows = true;
	P.ColorGainShadows = FVector4(1.0, 1.0, 1.0, 1.f - Grade.Mix * K);
	P.bOverride_ColorOffsetShadows = true;
	P.ColorOffsetShadows = FVector4(Grade.Lift.R * K, Grade.Lift.G * K, Grade.Lift.B * K, 0.0);
	P.bOverride_VignetteIntensity = true;
	P.VignetteIntensity = FMath::Lerp(Grade.VignetteBase, Grade.Vignette, K);
	if (Grade.Fstop > 0.f)
	{
		// Diaphragme fermé (tout est net) au raccord, puis il s'ouvre en divisions égales
		constexpr float ClosedStop = 22.f;
		P.bOverride_DepthOfFieldFstop = true;
		P.DepthOfFieldFstop = ClosedStop * FMath::Pow(Grade.Fstop / ClosedStop, K);
		P.bOverride_DepthOfFieldFocalDistance = true;
		P.DepthOfFieldFocalDistance = FMath::Max(FocusCm, 50.f);
	}
	Lens->SetPostProcessBlendWeight(1.f);
}

FVector UBSEndStage::GroundedFeet() const
{
	const APawn* Hero = HeroPawn.Get();
	if (!Hero)
	{
		return Shot.GetFeet();
	}
	const FVector Feet = BSEndStageDetail::FeetOfPawn(*Hero);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BSEndStageGround), false, Hero);
	FHitResult Ground;
	const bool bGround = GetWorld()->LineTraceSingleByObjectType(Ground, Feet + FVector(0, 0, 60.0), Feet - FVector(0, 0, 1500.0), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	return bGround && !Ground.bStartPenetrating ? FVector(Feet.X, Feet.Y, Ground.ImpactPoint.Z) : Feet;
}

float UBSEndStage::FreeView(const FVector& Aim, const FVector& Eye, bool bFrank) const
{
	using namespace BSEndStageDetail;
	float Free = 1.f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BSEndStageEye), false, Camera.Get());
	Query.AddIgnoredActor(HeroPawn.Get());
	FHitResult Wall;
	if (GetWorld()->SweepSingleByObjectType(Wall, Aim, Eye, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(EyeRadiusCm), Query)
		&& !Wall.bStartPenetrating)
	{
		Free = Wall.Time;
	}
	for (const TWeakObjectPtr<AActor>& One : Bulky)
	{
		const ACharacter* Boss = Cast<ACharacter>(One.Get());
		if (!Boss || Boss->IsHidden() || !Boss->GetMesh())
		{
			continue;
		}
		if (const ABSBossBase* Fallen = Cast<ABSBossBase>(Boss); Fallen && Fallen->IsDead())
		{
			// Boss effondré : sa boîte englobe le héros venu l'achever et collait l'œil contre lui ; ses os disent où il est
			const USkeletalMeshComponent* Mesh = Boss->GetMesh();
			const float Bone0 = FMath::Clamp(static_cast<float>(Mesh->Bounds.BoxExtent.GetMin()) * CorpseBoneShare, CorpseBoneMinCm, CorpseBoneMaxCm);
			float Past = 1.f;
			for (int32 Bone = 1; Bone < Mesh->GetNumBones(); ++Bone)
			{
				const FVector At = Mesh->GetBoneLocation(Mesh->GetBoneName(Bone));
				Past = FMath::Min(Past, FBSEndShot::FreePast(Aim, Eye, At, FBSEndShot::BoneRadius(Aim, At, Bone0)));
			}
			Free = FMath::Min(Free, bFrank ? Past : FMath::Max(Past, CorpseFloor));
			continue;
		}
		const FBox Body = Boss->GetMesh()->Bounds.GetBox();
		const FVector Margin(BulkMarginCm, BulkMarginCm, BulkMarginCm);
		Free = FMath::Min(Free, FBSEndShot::FreeShare(Aim, Eye, Body.Min - Margin, Body.Max + Margin));
	}
	return Free;
}

void UBSEndStage::ChooseSide()
{
	// Dépouilles : leurs os et leur épaisseur, relevés une fois pour les trente plans essayés
	TArray<TArray<FVector>> Fallen;
	TArray<float> Thick;
	for (const TWeakObjectPtr<AActor>& One : Bulky)
	{
		const ABSBossBase* Boss = Cast<ABSBossBase>(One.Get());
		const USkeletalMeshComponent* Mesh = Boss && Boss->IsDead() && !Boss->IsHidden() ? Boss->GetMesh() : nullptr;
		if (!Mesh) { continue; }
		TArray<FVector> Bones;
		for (int32 Bone = 1; Bone < Mesh->GetNumBones(); ++Bone) { Bones.Add(Mesh->GetBoneLocation(Mesh->GetBoneName(Bone))); }
		Fallen.Add(Bones);
		Thick.Add(FMath::Clamp(static_cast<float>(Mesh->Bounds.BoxExtent.GetMin()) * BSEndStageDetail::CorpseBoneShare, BSEndStageDetail::CorpseBoneMinCm, BSEndStageDetail::CorpseBoneMaxCm));
	}
	const auto See = [&](float T)
	{
		const FBSEndShot::FPose Pose = Shot.At(T);
		float Seen = FreeView(Pose.Aim, Pose.Eye, true);
		for (int32 I = 0; I < Fallen.Num(); ++I) { Seen *= 1.f - 0.6f * FBSEndShot::Foreground(Pose, Fallen[I], Thick[I]); }
		return Seen;
	};
	float Best = -1.f;
	float Chosen = 0.f;
	float Raised = 0.f;
	for (const float Lift : BSEndStageDetail::Lifts)
	{
		Shot.SetLift(Lift);
		for (const float Swing : BSEndStageDetail::Swings)
		{
			Shot.SetSwing(Swing);
			// Milieu, fin et dérive du plan : le trajet compte autant que l'arrivée
			float Score = 1.f;
			for (const float T : {Shot.GetLastKey() * 0.45f, Shot.GetLastKey(), Shot.GetLastKey() + 4.f}) { Score = FMath::Min(Score, See(T)); }
			// À hauteur d'homme d'abord : de haut, il a l'air petit et l'image ne montre que le sol
			Score *= 1.f - 0.006f * FMath::Max(Lift, 0.f);
			if (Score > Best + 0.02f)
			{
				Best = Score;
				Chosen = Swing;
				Raised = Lift;
			}
		}
		if (Best >= 0.98f - 0.006f * FMath::Max(Lift, 0.f))
		{
			break;
		}
	}
	Shot.SetSwing(Chosen);
	Shot.SetLift(Raised);
	// L'épave s'écarte du plan retenu, et le raccord devient une coupe s'il doit traverser le corps : l'œil y passait en gros plan
	const FBSEndShot::FPose End = Shot.At(Shot.GetLastKey());
	bool bCut = UBSBossStage::ClearSight(GetWorld(), Shot.GetFeet() + FVector(0, 0, 100.0), End.Eye);
	if (Fallen.Num() > 0)
	{
		for (int32 Step = 1; Step < 10; ++Step) { bCut = bCut || See(Shot.GetLastKey() * 0.1f * static_cast<float>(Step)) < BSEndStageDetail::CutUnder; }
	}
	Shot.SetCut(bCut);
}

void UBSEndStage::ClearCorpse(float PushCm) const
{
	using namespace BSEndStageDetail;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Hero = PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
	if (!Hero || GetWorld()->GetNetMode() == NM_Client) { return; } // un invité est placé par l'hôte
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		const USkeletalMeshComponent* Mesh = It->GetMesh();
		if (!It->IsDead() || It->IsHidden() || !Mesh || Mesh->GetNumBones() < 2) { continue; }
		const float Thick = FMath::Clamp(static_cast<float>(Mesh->Bounds.BoxExtent.GetMin()) * CorpseShoveShare, CorpseShoveMinCm, CorpseShoveMaxCm);
		TArray<FVector> Points;
		for (int32 Bone = 1; Bone < Mesh->GetNumBones(); ++Bone) { Points.Add(Mesh->GetBoneLocation(Mesh->GetBoneName(Bone))); }
		// Seuls les murs l'arrêtent : pris dans la capsule du mort, il ne bougeait pas et finissait caché sous la dépouille
		const FVector From = Hero->GetActorLocation();
		const float Radius = Hero->GetSimpleCollisionRadius();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(BSEndStageShove), false, Hero);
		Query.AddIgnoredActor(*It);
		const auto Open = [&](const FVector& Go)
		{
			FHitResult Wall;
			return !GetWorld()->SweepSingleByObjectType(Wall, From, From + Go, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(Radius), Query);
		};
		const FVector Way = FBSEndShot::StepOut(FeetOfPawn(*Hero), Points, Thick, Open);
		if (!Way.IsNearlyZero())
		{
			Hero->SetActorLocation(From + Way.GetSafeNormal() * FMath::Min(Way.Size(), static_cast<double>(PushCm)), false, nullptr, ETeleportType::TeleportPhysics);
			return;
		}
	}
}

void UBSEndStage::PlaceLamps(AActor& Holder)
{
	for (const TCHAR* Name : BSEndStageDetail::LampBlocks)
	{
		const FString Block(Name);
		if (!Look.Json.Has(Block + TEXT(".energy")))
		{
			continue;
		}
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(&Holder);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.f);
		Lamp->SetLightColor(Look.Color(Block + TEXT(".color")), true);
		Lamp->SetAttenuationRadius(Look.N(Block + TEXT(".range"), 5.f) * 100.f);
		// Sans elle, le crâne d'un boss couché à un pas du héros virait au blanc
		BSSoftLamp::Dress(*Lamp, Lamp->AttenuationRadius);
		Lamp->SetCastShadows(false);
		Lamp->SetLightingChannels(true, true, false);
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
		LampOffsets.Add(BSEndStageDetail::Triple(Look.Json, Name, TEXT("offset")));
		LampPower.Add(Look.N(Block + TEXT(".energy"), 1.f) * Scene.NumberOr(TEXT("light_candela"), 30.f));
	}
}

void UBSEndStage::Dissolve(const FVector& Feet)
{
	const float Speed = FMath::Max(Look.N(TEXT("dissolve.speed_mps"), 14.f), 0.1f) * 100.f;
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		ABSEnemyBase* Enemy = *It;
		if (!IsValid(Enemy) || Enemy->IsHidden() || Enemy->GetPhase() == EBSEnemyPhase::Dead)
		{
			continue;
		}
		FFading One;
		One.Enemy = Enemy;
		One.At = Look.N(TEXT("dissolve.delay_s"), 0.05f) + static_cast<float>(FVector::Dist(Enemy->GetActorLocation(), Feet)) / Speed;
		Fading.Add(One);
	}
}

void UBSEndStage::ThawCorpses() const
{
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && It->GetPhase() == EBSEnemyPhase::Dead && It->CustomTimeDilation <= 0.f)
		{
			It->CustomTimeDilation = 1.f;
		}
	}
}

void UBSEndStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* W = GetWorld();
	if (!W || !W->HasBegunPlay())
	{
		return;
	}
	if (!bFeedBound)
	{
		if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
		{
			bFeedBound = true;
			Feed->OnPhase.AddUObject(this, &UBSEndStage::HandlePhase);
			if (Feed->IsOver())
			{
				HandlePhase(Feed->GetPhase(), Feed->GetWave());
			}
		}
	}
	if (!DissolveMaster)
	{
		DissolveMaster = FBSDissolveSkin::SharedMaterial();
	}
	if (!bActive)
	{
		const double FallNow = W->GetRealTimeSeconds();
		TickFall(FMath::Clamp(static_cast<float>(FallNow - LastRealS), 0.f, 0.25f));
		LastRealS = FallNow;
		ClearCorpse(BSEndStageDetail::CorpseShoveCmS * DeltaTime);
		return;
	}
	if (!Camera.IsValid() || !HeroPawn.IsValid())
	{
		Stop();
		return;
	}
	// Temps réel : le ralenti de la mort du boss ou du héros ne fige pas le plan
	const double RealNow = W->GetRealTimeSeconds();
	const float Dt = FMath::Clamp(static_cast<float>(RealNow - LastRealS), 0.f, 0.25f);
	LastRealS = RealNow;
	Age += Dt;
	ThawCorpses();
	TickDissolve();
	TickHero();
	TickCamera(Dt);
	TickLight();
}

const ABSBossBase* UBSEndStage::FallingBoss() const
{
	const ABSMatchGameMode* Match = GetWorld()->GetAuthGameMode<ABSMatchGameMode>();
	if (!Match || !Match->GetDirector() || !Match->GetDirector()->IsBossFalling()) { return nullptr; }
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() && It->bFinalBoss && !It->IsHidden()) { return *It; }
	}
	return nullptr;
}

void UBSEndStage::TickFall(float Dt)
{
	const ABSBossBase* Boss = FallingBoss();
	if (!Boss)
	{
		// Le corps parti, l'annonce de la victoire suit : la vue n'est rendue que si rien ne la prend
		const ABSMatchGameMode* Match = GetWorld()->GetAuthGameMode<ABSMatchGameMode>();
		const bool bStillFalling = Match && Match->GetDirector() && Match->GetDirector()->IsBossFalling();
		if (!bStillFalling)
		{
			EndFall(true);
			bFallTried = false;
			FallAge = 0.f;
			return;
		}
	}
	FallAge += Dt;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController() || !PC->GetPawn() || !PC->PlayerCameraManager) { return; }
	if (!bFallRead)
	{
		bFallRead = true;
		TArray<FString> Errors;
		FBSFlatJson Json;
		BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/presentation.json")), Json, Errors);
		const auto Read = [&Json](const TCHAR* Key, float& Out) { Out = Json.NumberOr(FString(TEXT("end_stage.fall.")) + Key, Out); };
		Read(TEXT("delay_s"), FallRules.DelayS);
		Read(TEXT("fov_deg"), FallRules.FovDeg);
		Read(TEXT("fov_max_deg"), FallRules.FovMaxDeg);
		Read(TEXT("air"), FallRules.Air);
		Read(TEXT("aim_up"), FallRules.AimUp);
		Read(TEXT("aim_down"), FallRules.AimDown);
		Read(TEXT("drop_s"), FallRules.DropS);
		Read(TEXT("push_in"), FallRules.PushIn);
	}
	if (!bFallTried && Boss && FallRules.DelayS >= 0.f && FallAge >= FallRules.DelayS)
	{
		bFallTried = true;
		// Une autre mise en scène tient déjà l'image (mort du héros au même instant) : elle la garde
		if (BSEndStageDetail::CVarEndStaging.GetValueOnGameThread() > 0 && PC->GetViewTarget() == PC->GetPawn()) { PlaceFall(*PC, *Boss); }
	}
	ACameraActor* View = FallCamera.Get();
	if (!View) { return; }
	const float T = FallAge - FallRules.DelayS;
	const FBSEndShot::FPose Pose = FBSFallShot::At(FallRules, FallScene, FallPlace, T, bFallStill);
	FVector Eye = Pose.Eye;
	float Share = 1.f;
	FallView(Pose, Eye, Share);
	// Le mur s'approche ou s'éloigne d'un coup, le champ jamais
	FallShare = FallShare <= 0.f ? Share : FMath::Lerp(FallShare, Share, 1.f - FMath::Exp(-6.f * Dt));
	const FRotator Turned = (Pose.Aim - Eye).Rotation();
	// Le choc du corps contre le sol se sent aussi dans ce plan
	const UBSBossStage* Bosses = GetWorld()->GetSubsystem<UBSBossStage>();
	const FVector Felt = Bosses ? Bosses->FeltShake() : FVector::ZeroVector;
	const FRotationMatrix Frame(Turned);
	Eye += Frame.GetUnitAxis(EAxis::Y) * Felt.X + Frame.GetUnitAxis(EAxis::Z) * Felt.Y;
	View->SetActorLocationAndRotation(Eye, Turned + FRotator(0.0, 0.0, Felt.Z));
	View->GetCameraComponent()->SetFieldOfView(BSEndStageDetail::ToHorizontal(FBSFallShot::Widened(FallRules, FallShare), BSEndStageDetail::EndAspect(*PC)));
}

bool UBSEndStage::PlaceFall(APlayerController& PC, const ABSBossBase& Boss)
{
	const int32 Cinematic = BSMenuOptions::CinematicOf(BSMenuDataLoader::LoadSettings());
	const USkeletalMeshComponent* Mesh = Boss.GetMesh();
	if (Cinematic >= 2 || !Mesh) { return false; }
	bFallStill = Cinematic == 1;
	const FVector Hero = BSEndStageDetail::FeetOfPawn(*PC.GetPawn());
	const float Half = Boss.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FallScene.Hero = Hero;
	FallScene.Boss = Boss.GetActorLocation();
	FallScene.GroundZ = static_cast<float>(FMath::Min(Hero.Z, FallScene.Boss.Z - static_cast<double>(Half)));
	// Bras et chaînes levés comptent, un morceau déjà projeté non
	double Top = FallScene.Boss.Z + static_cast<double>(Half) * 0.6;
	for (int32 Bone = 1; Bone < Mesh->GetNumBones(); ++Bone) { Top = FMath::Max(Top, Mesh->GetBoneLocation(Mesh->GetBoneName(Bone)).Z); }
	// Le crâne et les épaules dépassent leurs os
	Top = FMath::Min(Top + static_cast<double>(Half) * 0.25, FallScene.Boss.Z + static_cast<double>(Half) * 2.2);
	FallScene.TallCm = static_cast<float>(Top) - FallScene.GroundZ;

	float Best = -1.f;
	for (const FBSFallShot::FPlace& Place : FBSFallShot::Places())
	{
		FVector Eye;
		float Share = 1.f;
		const float Score = FallView(FBSFallShot::At(FallRules, FallScene, Place, 0.f, bFallStill), Eye, Share) * FBSFallShot::Taste(Place);
		if (Score > Best + 0.01f)
		{
			Best = Score;
			FallPlace = Place;
		}
	}
	// Aucun recul nulle part : la caméra de jeu montre mieux
	constexpr float Least = 0.4f;
	if (Best < Least) { return false; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* View = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(PC.PlayerCameraManager->GetCameraRotation(), PC.PlayerCameraManager->GetCameraLocation()), Params);
	if (!View) { return false; }
	View->GetCameraComponent()->bConstrainAspectRatio = false;
	FallCamera = View;
	FallShare = 0.f;
	PC.SetViewTargetWithBlend(View, 0.f);
	PC.PlayerCameraManager->SetGameCameraCutThisFrame();
	return true;
}

float UBSEndStage::FallView(const FBSEndShot::FPose& Pose, FVector& OutEye, float& OutShare) const
{
	using namespace BSEndStageDetail;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BSEndStageFall), false, FallCamera.Get());
	FVector Goal = Pose.Eye;
	FBSArenaStage Arena;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!BSArenaStage::Describe(*It, Arena)) { continue; }
		// Derrière les balustrades de la Cour, l'image se prend dans le vide
		if (Arena.ViewHalfM > 0.f) { Goal = FBSArmEase::Within(Pose.Aim, Goal, Arena.Center, static_cast<double>(Arena.ViewHalfM * 100.f)); }
		break;
	}
	const auto Seen = [&](const FVector& From, const FVector& To, float RadiusCm)
	{
		FHitResult Hit;
		const bool bHit = GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(RadiusCm), Query);
		return bHit && !Hit.bStartPenetrating ? Hit.Time : 1.f;
	};
	OutEye = Pose.Aim + (Goal - Pose.Aim) * static_cast<double>(FMath::Max(Seen(Pose.Aim, Goal, EyeRadiusCm), 0.1f));
	const double Full = (Pose.Eye - Pose.Aim).Size();
	OutShare = static_cast<float>((OutEye - Pose.Aim).Size() / FMath::Max(Full, 1.0));
	float Free = FBSFallShot::Framed(FallRules, OutShare);
	if (Seen(OutEye, FallScene.Hero + FVector(0, 0, 120.0), 8.f) < 0.95f) { Free *= 0.7f; }
	if (Seen(OutEye, FVector(FallScene.Boss.X, FallScene.Boss.Y, static_cast<double>(FallScene.GroundZ) + 90.0), 8.f) < 0.9f) { Free *= 0.8f; }
	return Free;
}

void UBSEndStage::EndFall(bool bGiveBack)
{
	ACameraActor* View = FallCamera.Get();
	FallCamera.Reset();
	if (!View) { return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (bGiveBack && PC && PC->GetViewTarget() == View)
	{
		PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
		if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	}
	View->Destroy();
}

void UBSEndStage::TickDissolve()
{
	const float Duration = FMath::Max(Look.N(TEXT("dissolve.duration_s"), 0.9f), 0.05f);
	const FLinearColor Tint = Fading.Num() > 0 ? Look.Color(TEXT("dissolve.edge_color")) : FLinearColor(1.f, 1.f, 1.f);
	for (int32 I = Fading.Num() - 1; I >= 0; --I)
	{
		FFading& One = Fading[I];
		ABSEnemyBase* Enemy = One.Enemy.Get();
		USkeletalMeshComponent* Body = Enemy ? Enemy->GetMesh() : nullptr;
		if (!Body)
		{
			Fading.RemoveAt(I);
			continue;
		}
		if (Age < One.At)
		{
			continue;
		}
		if (!One.bStarted)
		{
			One.bStarted = true;
			const FBSDissolveLook& Skin = FBSDissolveSkin::SharedLook();
			One.Skin.Measure(*Body);
			One.Skin.Wear(*Body, Skin, Tint);
		}
		const float K = (Age - One.At) / Duration;
		One.Breath.Tick(*Enemy, *Body, FBSDissolveSkin::SharedLook(), Tint, K, &One.Skin);
		One.Skin.Set(*Body, K);
		if (K >= 1.f)
		{
			Enemy->SetActorHiddenInGame(true);
			Fading.RemoveAt(I);
		}
	}
}

void UBSEndStage::TickHero()
{
	if (VariantClip.IsEmpty() || (bVariantPlayed && VariantEnd < 0.f))
	{
		return;
	}
	UBSModelPresenter* Model = HeroPawn->FindComponentByClass<UBSModelPresenter>();
	if (!Model)
	{
		return;
	}
	if (!bVariantPlayed && Age >= Look.N(TEXT("variant_delay_s"), 0.6f))
	{
		bVariantPlayed = true;
		const FBSAnimClip Clip = Model->ResolveClip(VariantClip);
		if (Clip.Length > 0.f)
		{
			Model->SetStagedClip(VariantClip, 0.f, BSEndStageDetail::VariantKey, false);
			VariantEnd = Age + Clip.Length;
		}
	}
	else if (bVariantPlayed && Age >= VariantEnd)
	{
		VariantEnd = -1.f;
		Model->ClearStagedClip(); // il reprend sa garde
	}
}

void UBSEndStage::TickCamera(float Dt)
{
	using namespace BSEndStageDetail;
	ACameraActor* View = Camera.Get();
	const APlayerController* PC = Watcher.Get();
	if (!View || !PC)
	{
		return;
	}
	Shot.Follow(GroundedFeet(), Dt);
	const FBSEndShot::FPose Pose = Shot.At(Age);
	const float Wanted = FMath::Clamp(FreeView(Pose.Aim, Pose.Eye, false), 0.15f, 1.f);
	Room = Dt > 0.f ? FBSEndShot::EaseRoom(Room, Wanted, Dt) : 1.f;
	const FVector Eye = Pose.Aim + (Pose.Eye - Pose.Aim) * static_cast<double>(Room);
	View->SetActorLocationAndRotation(Eye, (Pose.Aim - Eye).Rotation());
	UCameraComponent* Lens = View->GetCameraComponent();
	Lens->SetFieldOfView(ToHorizontal(Pose.FovDeg, EndAspect(*PC)));
	GradeCamera(*View, FMath::Clamp(Age / Grade.InS, 0.f, 1.f), static_cast<float>(FVector::Dist(Eye, Pose.Aim)));
}

void UBSEndStage::TickLight() const
{
	const ACameraActor* View = Camera.Get();
	if (!View)
	{
		return;
	}
	const float In = FMath::Clamp(Age / FMath::Max(Look.N(TEXT("light_in_s"), 0.8f), 0.01f), 0.f, 1.f);
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		if (UPointLightComponent* Lamp = Lamps[I].Get())
		{
			Lamp->SetWorldLocation(Shot.LampAt(LampOffsets[I], View->GetActorLocation()));
			Lamp->SetIntensity(LampPower[I] * In);
		}
	}
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		const float Power = Scene.NumberOr(bWonStage ? TEXT("ember_energy") : TEXT("ash_alpha"), 0.6f) * In;
		Vfx->SetOverlay(BSEndStageDetail::MotesKey, [Sheet = Air, Feet = Shot.GetFeet(), Time = Age, Power, Ref = Vfx->GetEnergyRef()](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
		{
			BSEndFx::DrawMotes(Glow, Dust, Sheet, Feet, Time, Power, Eye, Ref);
		});
	}
}
