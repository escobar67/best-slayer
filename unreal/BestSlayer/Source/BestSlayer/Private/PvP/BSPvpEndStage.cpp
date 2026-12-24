#include "PvP/BSPvpEndStage.h"

#include "BestSlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Misc/Paths.h"
#include "Presentation/BSModelPresenter.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpFanalActor.h"
#include "PvP/BSPvpFx.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "PvP/BSPvpLobbyStage.h"

namespace BSPvpEndStageImpl
{
	/** La coupe vers la scène se fait depuis le noir (s). */
	constexpr float CutFadeS = 0.35f;
	const TCHAR* const GestureKey = TEXT("pvp_fin");
	const TCHAR* const DownKey = TEXT("pvp_fin_terre");
	constexpr float FallS = 0.08f;
	/** Geste introuvable : on cesse de le demander (s). */
	constexpr float GiveUpS = 2.f;

	/** Geste de victoire du héros : sa fiche, sinon presentation.json (mêmes gestes que la fin de partie solo). */
	FString GestureOf(const FString& HeroId)
	{
		TArray<FString> Ignored;
		FString Clip;
		const FString Sheet = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), FString::Printf(TEXT("heroes/%s.json"), *HeroId));
		if (FBSPvpJsonNumbers::FromFile(Sheet, Ignored).Text(TEXT("poses.victory_variant"), Clip) && !Clip.IsEmpty()) { return Clip; }
		const FString Shared = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/presentation.json"));
		return FBSPvpJsonNumbers::FromFile(Shared, Ignored).Text(FString(TEXT("end_stage.victory_clips.")) + HeroId, Clip) ? Clip : FString();
	}

	FString DeathOf(const FString& HeroId)
	{
		TArray<FString> Ignored;
		FString Clip;
		const FBSPvpJsonNumbers Shared = FBSPvpJsonNumbers::FromFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/presentation.json")), Ignored);
		if (!Shared.Text(FString(TEXT("models.")) + HeroId + TEXT(".hero_clips.death"), Clip)) { Shared.Text(TEXT("hero_clips.death"), Clip); }
		return Clip;
	}
}

ABSPvpEndStage::ABSPvpEndStage()
{
	PrimaryActorTick.bCanEverTick = true;
	Center = CreateDefaultSubobject<USceneComponent>(TEXT("Center"));
	Center->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Center);
}

ABSPvpEndStage::~ABSPvpEndStage() = default;

bool ABSPvpEndStage::Build(ABSPvpDirector& Director, EBSPvpEndResult Result, bool bMotion)
{
	UWorld* World = GetWorld();
	APlayerController* Player = World->GetFirstPlayerController();
	ABSPvpFanal* Tower = Director.GetFanal(Director.LocalTeam());
	if (!Player || !Tower)
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* Lens = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), GetActorTransform(), Params);
	if (!Lens)
	{
		return false;
	}
	TArray<FString> Errors;
	const FBSPvpJsonNumbers Data = FBSPvpJsonNumbers::FromFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/pvp_fin.json")), Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Écran de fin : %s"), *Error); }
	const FVector Middle = GetActorLocation();
	const FVector Foot = Tower->GetActorLocation() - Middle;
	Show = MakeUnique<FBSPvpEndShow>(FBSPvpEndShowConfig::Load(Data), Result, FVector2D(Foot.Y / 100.0, -Foot.X / 100.0));
	Show->SetMotion(bMotion);
	Camera = Lens;
	Effects = ABSPvpEffects::Ensure(*World);
	CdPerEnergy = ABSPvpEffects::CandelasPerEnergy();

	Director.ClearCourt();
	if (Result != EBSPvpEndResult::Draw) { Tower->SetVigil(Result == EBSPvpEndResult::Won); }
	const FLinearColor Flame = ABSPvpEffects::Tint(Show->Cfg.Flame);
	const FLinearColor Moon = ABSPvpEffects::Tint(Show->Cfg.Moon);
	const bool bWarm = Result == EBSPvpEndResult::Won;
	for (const FBSPvpEndActor& A : Show->Actors(Director.LocalSlot))
	{
		const FBSPvpFighter* F = Director.FindFighter(A.Slot);
		if (!F) { continue; }
		const FLinearColor Team = Director.TeamColor(F->Team);
		KeyLamps.Add(ABSPvpLobbyStage::AddSpot(*this, Middle, A.Key, FMath::Lerp(bWarm ? Flame : Moon, FLinearColor::White, Show->Cfg.KeyWhite), true));
		RimLamps.Add(ABSPvpLobbyStage::AddSpot(*this, Middle, A.Rim, bWarm ? Flame : Team, false));
		FPosed& W = Posed.AddDefaulted_GetRef();
		W.Place = A;
		W.bLocal = A.Slot == Director.LocalSlot;
		if (A.bDown) { W.DownClip = BSPvpEndStageImpl::DeathOf(F->HeroId); }
		else
		{
			W.GestureClip = BSPvpEndStageImpl::GestureOf(F->HeroId);
			W.GestureWait = Show->Cfg.ClipGapS * static_cast<float>(Posed.Num() - 1);
		}
		W.HeroId = F->HeroId;
		W.Body = ABSPvpLobbyStage::PoseHero(*this, F->HeroId, Middle + A.Feet, A.Facing);
	}
	WashLamp = ABSPvpEffects::AddLamp(*this, bWarm ? Flame : Moon, 16.f);
	WashLamp->SetWorldLocation(Middle + Show->WashPoint());

	// Défaite : la tour qui vient de tomber rend encore ses braises, seul mouvement de l'image avec les vainqueurs
	if (ABSPvpEffects* Brush = Result == EBSPvpEndResult::Lost && Tower->IsFallen() ? Effects.Get() : nullptr)
	{
		Brush->SetLayer(this, [Ground = Tower->GetActorLocation()](const FVector& Eye, float Now, FBSVfxMesh&, FBSVfxMesh& Glow, FBSVfxMesh&)
		{
			BSPvpFx::Embers(Glow, Eye, Ground, Now);
		});
	}
	Lens->GetCameraComponent()->SetConstraintAspectRatio(false);
	Grade(*Lens);
	PlaceCamera();
	Player->SetViewTarget(Lens);
	if (Player->PlayerCameraManager) { Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, BSPvpEndStageImpl::CutFadeS, FLinearColor::Black, false, false); }
	return true;
}

void ABSPvpEndStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const FPosed& W : Posed)
	{
		if (ACharacter* Body = W.Body.Get()) { Body->Destroy(); }
	}
	if (ACameraActor* Lens = Camera.Get()) { Lens->Destroy(); }
	if (ABSPvpEffects* Brush = Effects.Get()) { Brush->SetLayer(this, nullptr); }
	Super::EndPlay(EndPlayReason);
}

void ABSPvpEndStage::Grade(ACameraActor& Lens) const
{
	// Comme la fin de partie solo (UBSEndStage) : couleurs retenues, ombres vers la nuit, coins assombris
	const FBSPvpEndMood& M = Show->Mood();
	const FLinearColor Night = ABSPvpEffects::Tint(Show->Cfg.Moon);
	FPostProcessSettings& P = Lens.GetCameraComponent()->PostProcessSettings;
	P.bOverride_ColorSaturation = true;
	P.ColorSaturation = FVector4(1.0, 1.0, 1.0, M.Saturation);
	P.bOverride_ColorGainShadows = true;
	P.ColorGainShadows = FVector4(1.0, 1.0, 1.0, 1.f - M.Shade);
	P.bOverride_ColorOffsetShadows = true;
	const float Lift = M.Shade * 0.05f;
	P.ColorOffsetShadows = FVector4(Night.R * Lift, Night.G * Lift, Night.B * Lift, 0.0);
	P.bOverride_VignetteIntensity = true;
	P.VignetteIntensity = M.Vignette;
	Lens.GetCameraComponent()->SetPostProcessBlendWeight(1.f);
}

void ABSPvpEndStage::PlaceCamera()
{
	ACameraActor* Lens = Camera.Get();
	if (!Lens)
	{
		return;
	}
	const FBSPvpLobbyShow::FView View = Show->View();
	Lens->SetActorLocationAndRotation(GetActorLocation() + View.Eye, View.Forward.Rotation());
	Lens->GetCameraComponent()->SetFieldOfView(UBSHeroLensComponent::HorizontalFov(View.VerticalFovDeg, UBSHeroLensComponent::ScreenAspect(GetWorld()->GetFirstPlayerController())));
}

TArray<FBSPvpEndName> ABSPvpEndStage::GetNames() const
{
	TArray<FBSPvpEndName> Out;
	for (const FPosed& W : Posed)
	{
		FBSPvpEndName& N = Out.AddDefaulted_GetRef();
		// À terre : au-dessus du corps tel qu'il est vraiment tombé
		const ACharacter* Body = W.Place.bDown ? W.Body.Get() : nullptr;
		const bool bLies = Body && Body->GetMesh() && Body->GetMesh()->GetSkeletalMeshAsset();
		N.At = bLies ? Show->PointAt(Body->GetMesh()->Bounds.Origin + FVector(0.0, 0.0, 38.0) - GetActorLocation()) : Show->LabelAt(W.Place);
		N.Name = W.HeroId;
		N.bMine = W.Place.bMine;
		N.bLocal = W.bLocal;
	}
	return Out;
}

void ABSPvpEndStage::StepGesture(FPosed& W, float Dt)
{
	UBSModelPresenter* Model = W.Body.IsValid() ? W.Body->FindComponentByClass<UBSModelPresenter>() : nullptr;
	if (!Model) { return; }
	if (W.bGesture)
	{
		W.GestureWait -= Dt;
		if (W.GestureWait > 0.f) { return; } // son tour vient
		const float Length = W.GestureClip.IsEmpty() ? 0.f : Model->ResolveClip(W.GestureClip).Length;
		if (Length <= 0.f)
		{
			// Modèle pas encore prêt : redemandé à l'image suivante, puis abandonné
			if (W.GestureWait < -BSPvpEndStageImpl::GiveUpS)
			{
				UE_LOG(LogBestSlayer, Warning, TEXT("Écran de fin : geste « %s » de %s introuvable"), *W.GestureClip, *W.HeroId);
				W.bGesture = false;
			}
			return;
		}
		W.bGesture = false;
		W.GestureLeft = Length;
		Model->SetStagedClip(W.GestureClip, 0.f, BSPvpEndStageImpl::GestureKey, false);
	}
	else if (W.GestureLeft > 0.f)
	{
		W.GestureLeft -= Dt;
		if (W.GestureLeft <= 0.f) { Model->ClearStagedClip(); }
	}
}

void ABSPvpEndStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Show)
	{
		return;
	}
	Show->Update(FMath::Min(DeltaSeconds, 0.05f));
	Raise = FMath::FInterpConstantTo(Raise, bRaised ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(Show->Cfg.TableMoveS, 0.01f));
	Show->SetTable(Raise);
	PlaceCamera();
	for (const FPosed& W : Posed)
	{
		// Redemandé tant que le modèle n'est pas prêt ; ensuite sans effet (même clé)
		UBSModelPresenter* Model = W.DownClip.IsEmpty() || !W.Body.IsValid() ? nullptr : W.Body->FindComponentByClass<UBSModelPresenter>();
		if (Model) { Model->SetStagedClip(W.DownClip, BSPvpEndStageImpl::FallS, BSPvpEndStageImpl::DownKey, false); }
	}
	const float K = Show->LightK();
	for (USpotLightComponent* Lamp : KeyLamps) { Lamp->SetIntensity(Show->Mood().Key * K * CdPerEnergy); }
	for (USpotLightComponent* Lamp : RimLamps) { Lamp->SetIntensity(Show->Mood().Rim * K * CdPerEnergy); }
	if (const ABSPvpEffects* Brush = Effects.Get()) { Brush->Glow(WashLamp, Show->Mood().Wash * K); }
	const bool bGestureDue = Show->TakesClip();
	for (FPosed& W : Posed)
	{
		W.bGesture = W.bGesture || (bGestureDue && !W.Place.bDown);
		StepGesture(W, DeltaSeconds);
	}
}
