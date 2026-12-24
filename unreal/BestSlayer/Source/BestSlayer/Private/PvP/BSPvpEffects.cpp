#include "PvP/BSPvpEffects.h"

#include "Arena/BSArenaActor.h"
#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSVfxWorld.h"

namespace BSPvpEffectsImpl
{
	const TCHAR* const SolidPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxSolid.M_VfxSolid");
	const TCHAR* const GlowPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxGlow.M_VfxGlow");
	const TCHAR* const DustPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxDust.M_VfxDust");
	constexpr int32 TierFloor = 6144;
	/** Longueur des chaînes du joug (cm) et écart des deux lingots. */
	constexpr double ChainCm = 125.0;
	constexpr double ChainSideCm = 40.0;
	constexpr float FogRiseS = 1.f;
	constexpr float YokeFadeS = 0.4f;
	constexpr float RiftFadeS = 0.4f;

	FVector FeetOf(const AActor& Actor)
	{
		const ACharacter* Body = Cast<ACharacter>(&Actor);
		const float Half = Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
		return Actor.GetActorLocation() - FVector(0.f, 0.f, Half);
	}
}

ABSPvpEffects::ABSPvpEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : les lueurs lui font face
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SolidMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Formes"));
	GlowMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Lueurs"));
	DustMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Poussiere"));
	UProceduralMeshComponent* const Meshes[] = {SolidMesh.Get(), GlowMesh.Get(), DustMesh.Get()};
	for (UProceduralMeshComponent* Mesh : Meshes)
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(Mesh == SolidMesh.Get());
		Mesh->SetCanEverAffectNavigation(false);
	}
	DustMesh->SetTranslucentSortPriority(2);
	GlowMesh->SetTranslucentSortPriority(4);
}

ABSPvpEffects* ABSPvpEffects::Ensure(UWorld& World)
{
	if (World.GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<ABSPvpEffects> It(&World); It; ++It)
	{
		return *It;
	}
	return World.SpawnActor<ABSPvpEffects>();
}

float ABSPvpEffects::CandelasPerEnergy()
{
	static const float Known = []
	{
		FBSArenaRenderCalibration Calib;
		TArray<FString> Errors;
		FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), Calib, Errors);
		return Calib.BrazierCdPerEnergy;
	}();
	return Known;
}

void ABSPvpEffects::BeginPlay()
{
	Super::BeginPlay();
	CdPerEnergy = CandelasPerEnergy();
	Dress(*SolidMesh, BSPvpEffectsImpl::SolidPath);
	Dress(*GlowMesh, BSPvpEffectsImpl::GlowPath);
	Dress(*DustMesh, BSPvpEffectsImpl::DustPath);
}

void ABSPvpEffects::Dress(UProceduralMeshComponent& Mesh, const TCHAR* Path)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
	if (!Material)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Débordement : matériau %s absent (unreal/tools/setup_vfx_materials.py)"), Path);
		Mesh.SetHiddenInGame(true); // pas de damier par défaut à l'écran
		return;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Material, this);
	if (const ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Mid->SetScalarParameterValue(TEXT("Gain"), Vfx->GetConfig().Gain);
	}
	Mesh.SetMaterial(0, Mid);
}

FLinearColor ABSPvpEffects::Tint(const FString& Hex)
{
	return BSVfxMath::HexToLinear(Hex, FLinearColor(1.f, 1.f, 1.f));
}

UPointLightComponent* ABSPvpEffects::AddLamp(AActor& Holder, const FLinearColor& Color, float RangeM, bool bShadows)
{
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(&Holder);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(Holder.GetRootComponent());
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(0.f);
	Lamp->SetLightColor(Color, true);
	Lamp->SetAttenuationRadius(RangeM * 100.f);
	Lamp->SetCastShadows(bShadows);
	Lamp->SetSourceRadius(bShadows ? 20.f : 0.f);
	Lamp->RegisterComponent();
	return Lamp;
}

void ABSPvpEffects::Glow(UPointLightComponent* Lamp, float Energy) const
{
	if (Lamp)
	{
		Lamp->SetIntensity(FMath::Max(Energy, 0.f) * CdPerEnergy);
		Lamp->SetVisibility(Energy > 0.01f);
	}
}

void ABSPvpEffects::SetLayer(const UObject* Holder, FDraw Draw)
{
	Layers.RemoveAll([Holder](const FLayer& L) { return L.Owner.Get() == Holder || !L.Owner.IsValid(); });
	if (Draw)
	{
		FLayer& Layer = Layers.AddDefaulted_GetRef();
		Layer.Owner = Holder;
		Layer.Draw = MoveTemp(Draw);
	}
}

void ABSPvpEffects::PlayArrival(const FVector& Feet, const FLinearColor& Color, bool bAlly, float DelayS)
{
	FMoment& M = Moments.AddDefaulted_GetRef();
	M.Life = DelayS + BSPvpEffectsImpl::RiftFadeS;
	M.Draw = [Feet, Color, bAlly, DelayS](const FVector& Eye, float Now, FBSVfxMesh& S, FBSVfxMesh& G, FBSVfxMesh& D)
	{
		BSPvpFx::Rift(S, G, D, Eye, Feet, Color, bAlly, Now, DelayS, BSPvpEffectsImpl::RiftFadeS);
	};
	UPointLightComponent* Lamp = AddLamp(*this, Color, 9.f);
	Lamp->SetWorldLocation(Feet + FVector(0.f, 0.f, 140.f));
	M.Lamp = Lamp;
	M.Energy = [DelayS](float Age) { return 0.4f * BSPvpFx::RiftLight(Age, DelayS, BSPvpEffectsImpl::RiftFadeS); }; // la déchirure n'éclaire pas, elle accroche
}

void ABSPvpEffects::PlayDust(const FVector& Feet, float RadiusCm, float LifeS)
{
	FMoment& M = Moments.AddDefaulted_GetRef();
	M.Life = LifeS;
	M.Draw = [Feet, RadiusCm, LifeS](const FVector& Eye, float Now, FBSVfxMesh&, FBSVfxMesh&, FBSVfxMesh& D)
	{
		const float K = FMath::Clamp(Now / LifeS, 0.f, 1.f);
		const float Out = 1.f - (1.f - K) * (1.f - K) * (1.f - K); // part vite, puis traîne
		for (int32 I = 0; I < 18; ++I)
		{
			const float Angle = 2.399963f * I; // angle d'or : aucune rangée visible
			const float Reach = RadiusCm * (0.25f + 0.75f * ((I * 7) % 18) / 17.f) * Out;
			const float Size = RadiusCm * (0.22f + 0.03f * (I % 5)) * (0.45f + 0.75f * Out);
			const FVector At = Feet + FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, Size * (0.45f + 0.5f * Out * (I % 3)));
			BSPvpShapes::Puff(D, Eye, At, Size, FLinearColor(0.16f, 0.15f, 0.14f), 0.5f * (1.f - K) * FMath::Min(Now * 12.f, 1.f), I);
		}
	};
}

void ABSPvpEffects::PlayCapped(const FVector& At, const FVector& Away)
{
	FMoment& M = Moments.AddDefaulted_GetRef();
	M.Life = 0.25f;
	const FVector Out = (Away.GetSafeNormal2D() + FVector(0.f, 0.f, 0.5f)).GetSafeNormal();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Out).GetSafeNormal();
	const FLinearColor Grey = Tint(TEXT("#9aa0a8"));
	M.Draw = [At, Out, Side, Grey](const FVector& Eye, float Now, FBSVfxMesh&, FBSVfxMesh& G, FBSVfxMesh&)
	{
		const float Fade = 1.f - Now / 0.25f;
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector Dir = (Out + Side * (0.32 * (I - 2.5)) + FVector(0.0, 0.0, 0.22 * (I % 3))).GetSafeNormal();
			const FVector Head = At + Dir * (400.0 * Now) - FVector(0.0, 0.0, 490.0 * Now * Now);
			const TArray<FVector> Line = {Head - Dir * 14.0, Head};
			const TArray<float> Widths = {0.4f, 1.3f};
			BSPvpShapes::Ribbon(G, Eye, Line, Widths, BSVfxMath::WithAlpha(Grey, 0.f), BSVfxMath::WithAlpha(Grey, 0.6f * Fade), 0.17f * I);
		}
	};
}

void ABSPvpEffects::SetYoke(AActor* Hero, bool bOn, const FLinearColor& Color)
{
	FYoke* Yoke = Yokes.FindByPredicate([Hero](const FYoke& Y) { return Y.Hero.Get() == Hero; });
	if (!Yoke)
	{
		if (!bOn || !Hero) { return; }
		Yoke = &Yokes.AddDefaulted_GetRef();
		Yoke->Hero = Hero;
		Yoke->Look.Fade = 0.f;
	}
	Yoke->bOn = bOn;
	if (bOn) { Yoke->Look.Glow = Color; }
}

void ABSPvpEffects::DrawYokes(const FVector& Eye, float Dt)
{
	using namespace BSPvpEffectsImpl;
	for (int32 I = Yokes.Num() - 1; I >= 0; --I)
	{
		FYoke& Y = Yokes[I];
		const AActor* Hero = Y.Hero.Get();
		Y.Look.Fade = FMath::Clamp(Y.Look.Fade + (Y.bOn ? Dt : -Dt) / YokeFadeS, 0.f, 1.f);
		if (!Hero || (!Y.bOn && Y.Look.Fade <= 0.f))
		{
			Yokes.RemoveAt(I);
			continue;
		}
		if (Hero->IsHidden())
		{
			Y.bPlaced = false;
			continue;
		}
		Y.Look.Time += Dt;
		const FBSPvpFrame Feet = FBSPvpFrame::Upright(FeetOf(*Hero), Hero->GetActorRotation().Yaw);
		for (int32 S = 0; S < 2; ++S)
		{
			// Le lingot ne bouge que tiré : sa chaîne tendue le traîne derrière le héros
			const double Side = S == 0 ? -ChainSideCm : ChainSideCm;
			FVector& Ingot = Y.Look.Ingots[S];
			if (!Y.bPlaced) { Ingot = Feet.P(-ChainCm, Side, 0.0); }
			const FVector Anchor = Feet.P(0.0, Side, 0.0);
			const FVector Pull = Ingot - Anchor;
			const double Length = Pull.Size2D();
			if (Length > ChainCm) { Ingot = Anchor + FVector(Pull.X, Pull.Y, 0.0) * (ChainCm / Length); }
			Ingot.Z = Feet.At.Z;
		}
		Y.bPlaced = true;
		BSPvpFx::Yoke(Solid, Shine, Eye, Feet, Y.Look);
	}
}

void ABSPvpEffects::ClearMoments()
{
	for (const FMoment& M : Moments)
	{
		if (UPointLightComponent* Lamp = M.Lamp.Get()) { Lamp->DestroyComponent(); }
	}
	Moments.Reset();
	FogLevel = bFog ? FogLevel : 0.f; // la Brume retirée ne met pas sa seconde à se lever
}

void ABSPvpEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FVector Eye = GetActorLocation();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player)
	{
		FRotator Unused;
		Player->GetPlayerViewPoint(Eye, Unused);
	}
	Solid.Reset();
	Shine.Reset();
	Dust.Reset();

	Layers.RemoveAll([](const FLayer& L) { return !L.Owner.IsValid(); });
	for (FLayer& Layer : Layers)
	{
		Layer.Age += DeltaSeconds;
		// Porteur caché : sa couche l'est aussi (cadeau oublié dans la cour à l'écran de fin)
		const AActor* Wearer = Cast<AActor>(Layer.Owner.Get());
		if (Wearer && Wearer->IsHidden()) { continue; }
		Layer.Draw(Eye, Layer.Age, Solid, Shine, Dust);
	}
	for (int32 I = Moments.Num() - 1; I >= 0; --I)
	{
		FMoment& M = Moments[I];
		M.Age += DeltaSeconds;
		if (M.Age >= M.Life)
		{
			if (UPointLightComponent* Lamp = M.Lamp.Get()) { Lamp->DestroyComponent(); }
			Moments.RemoveAt(I);
			continue;
		}
		M.Draw(Eye, M.Age, Solid, Shine, Dust);
		if (M.Energy) { Glow(M.Lamp.Get(), M.Energy(M.Age)); }
	}
	DrawYokes(Eye, DeltaSeconds);

	FogLevel = FMath::Clamp(FogLevel + (bFog ? DeltaSeconds : -DeltaSeconds) / BSPvpEffectsImpl::FogRiseS, 0.f, 1.f);
	FogTime = FogLevel > 0.f ? FogTime + DeltaSeconds : 0.f;
	const APawn* Local = Player ? Player->GetPawn() : nullptr;
	if (FogLevel > 0.f && Local)
	{
		BSPvpFx::Fog(Dust, Eye, BSPvpEffectsImpl::FeetOf(*Local), FogLevel, FogTime);
	}

	Push(*SolidMesh, Solid, SolidTier);
	Push(*GlowMesh, Shine, GlowTier);
	Push(*DustMesh, Dust, DustTier);
}

void ABSPvpEffects::Push(UProceduralMeshComponent& Mesh, FBSVfxMesh& Buffer, int32& Tier)
{
	const bool bEmpty = Buffer.Vertices.Num() == 0;
	Mesh.SetVisibility(!bEmpty);
	if (bEmpty || Mesh.bHiddenInGame)
	{
		return;
	}
	const int32 Needed = FBSVfxMesh::Tier(Buffer.Vertices.Num(), BSPvpEffectsImpl::TierFloor);
	const bool bCreate = Needed > Tier;
	Tier = FMath::Max(Tier, Needed);
	Buffer.Pad(Tier);
	TArray<FColor> Colors;
	TArray<FVector2D> UVs;
	Colors.Reserve(Tier);
	UVs.Reserve(Tier);
	for (int32 I = 0; I < Buffer.Vertices.Num(); ++I)
	{
		// Mêmes conventions que ABSVfxWorld::PushMesh : couleur linéaire telle quelle, graine de l'UV resserrée
		Colors.Add(Buffer.Colors[I].ToFColor(false));
		const FVector2D& UV = Buffer.UVs[I];
		const double Cell = UV.Y < 0.0 ? 0.0 : FMath::Max(FMath::FloorToDouble(UV.Y / 10.0), 0.0);
		UVs.Add(FVector2D(UV.X, UV.Y - 10.0 * Cell + 2.0 * FMath::Max(Cell - 1.0, 0.0)));
	}
	const TArray<FVector> NoNormals;
	const TArray<FProcMeshTangent> NoTangents;
	if (bCreate)
	{
		Mesh.CreateMeshSection(0, Buffer.Vertices, Buffer.Triangles, NoNormals, UVs, Colors, NoTangents, false);
	}
	else
	{
		Mesh.UpdateMeshSection(0, Buffer.Vertices, NoNormals, UVs, Colors, NoTangents);
	}
}
