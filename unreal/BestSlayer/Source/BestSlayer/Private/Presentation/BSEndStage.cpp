#include "Presentation/BSEndStage.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#include "Presentation/BSModelPresenter.h"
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
	if (!Hero || !PC->PlayerCameraManager || CVarEndStaging.GetValueOnGameThread() <= 0)
	{
		return false;
	}
	TArray<FString> Errors;
	FBSFlatJson Feedback, Hud, Presentation;
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, Errors);
	BSFlatJsonLoader::LoadFile(FPaths::ProjectDir() / TEXT("Data/presentation.json"), Presentation, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Fin de partie : %s"), *Error);
	}
	const FString Block = bWon ? FString(TEXT("victory_stage")) : FString(TEXT("defeat_stage"));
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
	BeatS = Hud.NumberOr(bWon ? TEXT("victory_stage_beat_s") : TEXT("defeat_stage_beat_s"), 1.9f);
	bVariantPlayed = false;
	VariantEnd = -1.f;
	VariantClip.Reset();
	if (const UBSModelPresenter* Model = Hero->FindComponentByClass<UBSModelPresenter>(); Model && bWon && Look.Json.BoolOr(TEXT("play_variant"), true))
	{
		FBSFlatJson Kit;
		TArray<FString> Ignored;
		if (BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Model->ModelId.ToString()), Kit, Ignored))
		{
			VariantClip = Kit.TextOr(TEXT("poses.victory_variant"), FString());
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
	Shot.Begin(Look, FeetOfPawn(Hero), Hero.GetActorForwardVector(), Eye, Turn.Vector(), ToVertical(Lens.GetFOVAngle(), EndAspect(PC)));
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
	GradeCamera(*View);
	PlaceLamps(*View);
	PC.SetViewTargetWithBlend(View, 0.f);
	return true;
}

/** Étalonnage de `fx_death_grade.gdshader` : couleurs retenues, ombres teintées, coins assombris ; plus la netteté sur le héros. */
void UBSEndStage::GradeCamera(ACameraActor& View) const
{
	UCameraComponent* Lens = View.GetCameraComponent();
	FPostProcessSettings& P = Lens->PostProcessSettings;
	const float Mix = Look.N(TEXT("grade.tint_mix"), 0.2f);
	const FLinearColor Tint = Look.Color(TEXT("grade.tint"));
	const float Lift = Mix * Scene.NumberOr(TEXT("tint_lift"), 1.f);
	P.bOverride_ColorSaturation = true;
	P.ColorSaturation = FVector4(1.0, 1.0, 1.0, Look.N(TEXT("grade.saturation"), 0.8f));
	P.bOverride_ColorGainShadows = true;
	P.ColorGainShadows = FVector4(1.0, 1.0, 1.0, 1.f - Mix);
	P.bOverride_ColorOffsetShadows = true;
	P.ColorOffsetShadows = FVector4(Tint.R * Lift, Tint.G * Lift, Tint.B * Lift, 0.0);
	P.bOverride_VignetteIntensity = true;
	P.VignetteIntensity = Scene.NumberOr(TEXT("vignette_base"), 0.4f) + Look.N(TEXT("grade.vignette"), 0.6f) * Scene.NumberOr(TEXT("vignette_gain"), 0.8f);
	if (const float Fstop = Scene.NumberOr(TEXT("focus_fstop"), 0.f); Fstop > 0.f)
	{
		P.bOverride_DepthOfFieldFstop = true;
		P.DepthOfFieldFstop = Fstop;
		P.bOverride_DepthOfFieldFocalDistance = true;
	}
	Lens->SetPostProcessBlendWeight(0.f);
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
	if (!bActive)
	{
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
			if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
			{
				const FVector Middle = Body->Bounds.Origin;
				const float SizeCm = static_cast<float>(Body->Bounds.BoxExtent.X + Body->Bounds.BoxExtent.Y) * 0.5f;
				Vfx->Play(Middle, Duration, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSDissolve::Ash(Sim, Fx, Skin, Middle, SizeCm, Tint); });
			}
		}
		const float K = (Age - One.At) / Duration;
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
	const FBSEndShot::FPose Pose = Shot.At(Age);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BSEndStageEye), false, View);
	Query.AddIgnoredActor(HeroPawn.Get());
	FHitResult Wall;
	float Wanted = 1.f;
	if (GetWorld()->SweepSingleByObjectType(Wall, Pose.Aim, Pose.Eye, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(EyeRadiusCm), Query)
		&& !Wall.bStartPenetrating)
	{
		Wanted = FMath::Clamp(Wall.Time, 0.15f, 1.f);
	}
	Room = Dt > 0.f ? FBSEndShot::EaseRoom(Room, Wanted, Dt) : 1.f;
	const FVector Eye = Pose.Aim + (Pose.Eye - Pose.Aim) * static_cast<double>(Room);
	View->SetActorLocationAndRotation(Eye, (Pose.Aim - Eye).Rotation());
	UCameraComponent* Lens = View->GetCameraComponent();
	Lens->SetFieldOfView(ToHorizontal(Pose.FovDeg, EndAspect(*PC)));
	Lens->PostProcessSettings.DepthOfFieldFocalDistance = static_cast<float>(FVector::Dist(Eye, Pose.Aim));
	Lens->SetPostProcessBlendWeight(FMath::Clamp(Age / FMath::Max(Look.N(TEXT("grade.fade_in_s"), 1.f), 0.01f), 0.f, 1.f));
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
		Vfx->SetOverlay(BSEndStageDetail::MotesKey, [Sheet = Look, Feet = Shot.GetFeet(), Time = Age, Power, Ref = Vfx->GetEnergyRef()](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
		{
			BSEndFx::DrawMotes(Glow, Dust, Sheet, Feet, Time, Power, Eye, Ref);
		});
	}
}
