#include "Arena/Radome/BSRadomeArenaActor.h"

#include "Arena/BSArenaLayout.h"
#include "Arena/Radome/BSRadomeDust.h"
#include "BestSlayer.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "NavigationInvokerComponent.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaZoneDecal.h"

namespace BSRadomeActorImpl
{
	FLinearColor RadomeLinear(const FBSRadomeRgb& C)
	{
		return FLinearColor(FBSRadomeRgb::ToLinear(C.R), FBSRadomeRgb::ToLinear(C.G), FBSRadomeRgb::ToLinear(C.B));
	}

	template <typename TComponent>
	TComponent* RadomeNew(AActor* Owner, const FName& Name)
	{
		TComponent* C = NewObject<TComponent>(Owner, MakeUniqueObjectName(Owner, TComponent::StaticClass(), Name));
		C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		return C;
	}

	/** Boîte de l'ensemble des îlots de modules : ombre portée seulement pour ce qui se tient debout. */
	bool RadomeIsFarModule(const FString& Module)
	{
		return Module.StartsWith(TEXT("montagne"));
	}
}

FString ABSRadomeArenaActor::MaterialPath(const FString& Name)
{
	return FString::Printf(TEXT("/Game/BestSlayer/Arena/Radome/MI_Radome_%s.MI_Radome_%s"), *Name, *Name);
}

FString ABSRadomeArenaActor::ModulePath(const FString& Module, const FString& Node)
{
	const FString Asset = FString::Printf(TEXT("SM_%s_%s"), *Module, *Node);
	return FString::Printf(TEXT("/Game/BestSlayer/Arena/Radome/Modules/%s.%s"), *Asset, *Asset);
}

FString ABSRadomeArenaActor::CalibrationPath()
{
	return BSGamePaths::Project(TEXT("Data/arena_render_radome.json"));
}

ABSRadomeArenaActor::ABSRadomeArenaActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	RootComponent = Root;

	auto SetupMesh = [this](UProceduralMeshComponent* Mesh, bool bShadow)
	{
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->bUseAsyncCooking = true;
		Mesh->SetCastShadow(bShadow);
	};
	Decor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Decor"));
	SetupMesh(Decor, true);
	DecorFlat = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DecorSansOmbre"));
	SetupMesh(DecorFlat, false);
	SkyDome = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CielPeint"));
	SetupMesh(SkyDome, false);
	SkyDome->bAffectDynamicIndirectLighting = false;
	SkyDome->bAffectDistanceFieldLighting = false;
	Dust = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Poussiere"));
	SetupMesh(Dust, false);
	Dust->bAffectDynamicIndirectLighting = false;
	Dust->bAffectDistanceFieldLighting = false;
	Dust->BoundsScale = 3.f;   // les grains dérivent hors de leur point de naissance : ne pas les couper au bord de l'écran

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Soleil"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Rim = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("ContreJour"));
	Rim->SetupAttachment(Root);
	Rim->SetMobility(EComponentMobility::Movable);
	ColdFill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("AppointFroid"));
	ColdFill->SetupAttachment(Root);
	ColdFill->SetMobility(EComponentMobility::Movable);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	SkyAtmosphere->SetupAttachment(Root);
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("LumiereDuCiel"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Brume"));
	Fog->SetupAttachment(Root);
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostTraitement"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;

	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("Navigation"));
}

void ABSRadomeArenaActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ABSRadomeArenaActor::BeginPlay()
{
	Super::BeginPlay();
	if (!bBuilt)
	{
		Rebuild();
	}
	BSAaaZoneDecal::SetPlace(GetWorld(), TEXT("radome"), bBuilt && Layout.Look.bDayZones);
	for (const FString& Error : BuildErrors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Radôme : %s"), *Error);
	}
}

void ABSRadomeArenaActor::Rebuild()
{
	BuildErrors.Reset();
	FBSFlatJson Arena, Maps, Grade;
	bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_radome.json"), Arena, BuildErrors);
	bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Maps, BuildErrors) && bRead;
	bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_grade.json"), Grade, BuildErrors) && bRead;
	FBSRadomeLayout Loaded;
	if (!bRead || !FBSRadomeLayout::Parse(Arena, Maps, Grade, Loaded, BuildErrors))
	{
		ClearBuilt();
		bBuilt = false;
		return;
	}
	FBSFlatJson Render;
	BSFlatJsonLoader::LoadFile(CalibrationPath(), Render, BuildErrors);   // absent : valeurs par défaut, signalé
	BuildFrom(Loaded, FBSRadomeCalibration::Parse(Render));
}

void ABSRadomeArenaActor::BuildFrom(const FBSRadomeLayout& InLayout, const FBSRadomeCalibration& InCalibration)
{
	Layout = InLayout;
	Calib = InCalibration;
	ClearBuilt();
	BuildCollisions();
	TUniquePtr<FBSRadomeDecor> Source = MakeUnique<FBSRadomeDecor>();   // plusieurs Mo : pas sur la pile
	FBSRadomeDecor::Build(Layout, FindModules(), *Source);
	const bool bPaintedSky = BuildDecor(*Source);
	BuildModules(*Source);
	BuildLighting(*Source, bPaintedSky);
	BuildDust();
	BuildMarkers();
	bBuilt = true;
}

void ABSRadomeArenaActor::ClearBuilt()
{
	for (USceneComponent* C : Built)
	{
		if (IsValid(C))
		{
			C->DestroyComponent();
		}
	}
	Built.Reset();
	// composants enregistrés dans une carte : la liste Built est Transient et ne les connaît plus (même cas que La Fonderie)
	TArray<USceneComponent*> Leftovers;
	GetComponents(Leftovers);
	for (USceneComponent* C : Leftovers)
	{
		if (IsValid(C) && C->ComponentHasTag(TEXT("RadomeConstruit")))
		{
			C->DestroyComponent();
		}
	}
	Decor->ClearAllMeshSections();
	DecorFlat->ClearAllMeshSections();
	SkyDome->ClearAllMeshSections();
	Dust->ClearAllMeshSections();
}

void ABSRadomeArenaActor::Adopt(USceneComponent* Component)
{
	Component->SetFlags(RF_Transient);   // la carte enregistre l'acteur, pas ce qu'il construit
	Component->ComponentTags.AddUnique(TEXT("RadomeConstruit"));
	Component->SetupAttachment(Root);
	Component->RegisterComponent();
	Built.Add(Component);
}

void ABSRadomeArenaActor::BuildCollisions()
{
	for (const FBSRadomeCollisionBox& B : FBSRadomeDecor::Collisions(Layout))
	{
		UBoxComponent* Box = BSRadomeActorImpl::RadomeNew<UBoxComponent>(this, FName(B.Name));
		Box->SetBoxExtent(B.HalfExtent, false);
		Box->SetRelativeLocationAndRotation(B.Center, FRotator(0.f, B.YawDeg, 0.f));
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Box->SetCanEverAffectNavigation(true);
		Box->SetHiddenInGame(true);
		Adopt(Box);
	}
}

FBSRadomeModules ABSRadomeArenaActor::FindModules()
{
	FBSRadomeModules Found;
	for (const FBSRadomeModulePiece& Piece : FBSRadomeDecor::ModulePieces())
	{
		const FString Path = ModulePath(Piece.Module, Piece.Node);
		if (LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			continue;
		}
		BuildErrors.Add(FString::Printf(TEXT("module %s absent (lancer unreal/tools/arena/radome/build_radome.py) ; volumes simples à la place"), *Path));
		const FString Module(Piece.Module);
		if (Module.StartsWith(TEXT("socle")))
		{
			Found.bSocle = false;
		}
		else if (Module.StartsWith(TEXT("annexe")))
		{
			Found.bAnnexes = false;
		}
		else if (Module.StartsWith(TEXT("breche")))
		{
			Found.bBreach = false;
		}
		else if (Module.StartsWith(TEXT("montagne")))
		{
			Found.bMountains = false;
		}
		else if (Module == TEXT("caisses") || Module == TEXT("poutrelles"))
		{
			Found.bIslands = false;
		}
		else
		{
			Found.bNature = false;
		}
	}
	return Found;
}

UMaterialInterface* ABSRadomeArenaActor::LoadRadomeMaterial(EBSRadomeMat Mat)
{
	const FString Path = MaterialPath(FBSRadomeDecor::MaterialName(Mat));
	UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Loaded)
	{
		BuildErrors.AddUnique(FString::Printf(TEXT("matière %s absente (lancer unreal/tools/arena/radome/build_radome.py)"), *Path));
	}
	return Loaded;
}

bool ABSRadomeArenaActor::BuildDecor(const FBSRadomeDecor& Source)
{
	bool bPaintedSky = false;
	for (int32 i = 0; i < static_cast<int32>(EBSRadomeMat::Count); ++i)
	{
		const EBSRadomeMat Mat = static_cast<EBSRadomeMat>(i);
		const FBSRadomeSection& S = Source.Section(Mat);
		if (S.IsEmpty())
		{
			continue;
		}
		UMaterialInterface* Material = LoadRadomeMaterial(Mat);
		const bool bSky = Mat == EBSRadomeMat::Sky;
		if (bSky && !Material)
		{
			continue;   // pas de matière : le ciel atmosphérique prend sa place, pas une coque grise
		}
		TArray<FLinearColor> Colors;
		TArray<FProcMeshTangent> Tangents;
		Colors.Reserve(S.Shade.Num());
		Tangents.Reserve(S.Tangents.Num());
		for (const float Value : S.Shade)
		{
			Colors.Emplace(Value, 0.f, 0.f, 1.f);
		}
		for (const FVector& T : S.Tangents)
		{
			Tangents.Emplace(T, false);
		}
		UProceduralMeshComponent* Mesh = bSky ? SkyDome : (FBSRadomeDecor::CastsShadow(Mat) ? Decor : DecorFlat);
		const TArray<FVector2D> NoUV;
		// bSRGBConversion à faux : la variation reste linéaire dans le canal rouge
		Mesh->CreateMeshSection_LinearColor(i, S.Vertices, S.Triangles, S.Normals, S.UV0, S.UV1, NoUV, NoUV, Colors, Tangents, false, false);
		Mesh->SetMaterial(i, Material);
		bPaintedSky = bPaintedSky || bSky;
	}
	return bPaintedSky;
}

void ABSRadomeArenaActor::BuildModules(const FBSRadomeDecor& Source)
{
	// une instance groupée par pièce : 1 800 touffes = quelques appels de dessin
	const FQuat MeshFix = FRotator(0.f, Calib.ModuleMeshYawDeg, 0.f).Quaternion();
	for (const FBSRadomeModulePiece& Piece : FBSRadomeDecor::ModulePieces())
	{
		const FString Module(Piece.Module);
		TArray<FTransform> Instances;
		for (const FBSRadomePlacement& P : Source.Placements)
		{
			if (P.Module == Module)
			{
				Instances.Add(FTransform(P.AxisX, P.AxisY, P.AxisZ, P.Origin));
			}
		}
		UStaticMesh* Mesh = Instances.IsEmpty() ? nullptr
			: LoadObject<UStaticMesh>(nullptr, *ModulePath(Module, Piece.Node), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			continue;
		}
		for (FTransform& Instance : Instances)
		{
			Instance = FTransform(MeshFix) * Instance;
		}
		UHierarchicalInstancedStaticMeshComponent* C =
			BSRadomeActorImpl::RadomeNew<UHierarchicalInstancedStaticMeshComponent>(this, FName(Piece.Node));
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetMaterial(0, LoadRadomeMaterial(Piece.Material));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(FBSRadomeDecor::CastsShadow(Piece.Material) && !BSRadomeActorImpl::RadomeIsFarModule(Module));
		if (Piece.Material == EBSRadomeMat::Grass)
		{
			C->SetCullDistances(5500, 7500);   // au-delà, une touffe fait moins de quelques pixels
		}
		Adopt(C);
		C->AddInstances(Instances, false, false);
	}
}

void ABSRadomeArenaActor::BuildLighting(const FBSRadomeDecor& Source, bool bPaintedSky)
{
	using namespace BSRadomeActorImpl;
	const FBSRadomeLook& L = Layout.Look;

	Sun->SetRelativeRotation(BSArenaSpace::GodotLightDirectionToUnreal(L.SunRotationDeg).Rotation());
	Sun->SetIntensity(L.SunEnergy * Calib.SunLuxPerEnergy);
	Sun->SetLightColor(RadomeLinear(L.SunColor), true);
	Sun->LightSourceAngle = L.SunSoftDeg;
	Sun->SetAtmosphereSunLight(!bPaintedSky);
	Sun->SetCastShadows(true);
	Sun->DynamicShadowDistanceMovableLight = 14000.f;   // piste de 60 m, muret et annexes nets ; au-delà, l'ombre du dôme part vers le nord-est
	Sun->DynamicShadowCascades = 4;
	Sun->SetVolumetricScatteringIntensity(L.SunFogEnergy);
	Sun->MarkRenderStateDirty();

	Rim->SetRelativeRotation(BSArenaSpace::GodotLightDirectionToUnreal(L.RimRotationDeg).Rotation());
	Rim->SetIntensity(L.RimEnergy * Calib.RimLuxPerEnergy);
	Rim->SetLightColor(RadomeLinear(L.RimColor), true);
	Rim->SpecularScale = L.RimSpecular;
	Rim->SetAtmosphereSunLight(false);
	Rim->ForwardShadingPriority = -1;   // le soleil reste la lumière principale
	Rim->SetCastShadows(false);
	Rim->SetVolumetricScatteringIntensity(0.f);
	Rim->MarkRenderStateDirty();

	// tout est orange au couchant : l'ombre passe au bleu, et le feu comme le rouge des coups ressortent
	const FVector SunDir = BSArenaSpace::GodotLightDirectionToUnreal(L.SunRotationDeg);
	ColdFill->SetVisibility(Calib.ColdFillLux > 0.f);
	ColdFill->SetRelativeRotation(FRotator(-Calib.ColdFillElevationDeg, FVector(-SunDir.X, -SunDir.Y, 0.0).Rotation().Yaw, 0.f));
	ColdFill->SetIntensity(Calib.ColdFillLux);
	ColdFill->SetLightColor(Calib.ColdFillTint, true);
	ColdFill->SpecularScale = 0.f;
	ColdFill->SetAtmosphereSunLight(false);
	ColdFill->ForwardShadingPriority = -2;
	ColdFill->SetCastShadows(false);
	ColdFill->SetVolumetricScatteringIntensity(0.f);
	ColdFill->SetIndirectLightingIntensity(0.f);
	ColdFill->MarkRenderStateDirty();

	SkyAtmosphere->SetVisibility(!bPaintedSky);
	SkyLight->SetIntensity(L.AmbientEnergy * Calib.SkyLightPerEnergy);
	SkyLight->SetLightColor(Calib.SkyLightTint);
	SkyLight->bLowerHemisphereIsBlack = false;
	SkyLight->SetLowerHemisphereColor(RadomeLinear(L.FogColor) * 0.25f);
	SkyLight->MarkRenderStateDirty();

	Fog->SetFogDensity(L.FogDensity * Calib.FogDensityScale);
	Fog->SetFogHeightFalloff(Calib.FogHeightFalloff);
	Fog->SetFogInscatteringColor(RadomeLinear(L.FogColor));
	Fog->SetFogMaxOpacity(0.85f);
	Fog->SetFogCutoffDistance(bPaintedSky ? 250000.f : 0.f);   // le ciel peint garde ses couleurs, les montagnes sont voilées
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogDistance(L.VolFogLength * 100.f);
	Fog->SetVolumetricFogAlbedo(RadomeLinear(L.VolFogAlbedo).ToFColor(true));
	Fog->SetVolumetricFogScatteringDistribution(FMath::Clamp(L.VolFogAnisotropy, -0.9f, 0.9f));
	Fog->SetVolumetricFogExtinctionScale(Calib.VolumetricExtinctionScale);

	for (const FBSRadomeLight& Li : Source.Lights)
	{
		UPointLightComponent* P = RadomeNew<UPointLightComponent>(this, TEXT("Lampe"));
		P->SetMobility(EComponentMobility::Movable);
		P->SetRelativeLocation(Li.Location);
		P->SetIntensityUnits(ELightUnits::Candelas);
		const float Cd = Li.Kind == EBSRadomeLightKind::Accent ? Calib.AccentCdPerEnergy
			: (Li.Kind == EBSRadomeLightKind::Dome ? Calib.DomeCdPerEnergy : Calib.LampCdPerEnergy);
		P->SetIntensity(Li.Energy * Cd);
		P->SetLightColor(RadomeLinear(Li.Color), true);
		P->SetAttenuationRadius(Li.RangeM * 100.f);
		P->SetCastShadows(false);   // comme Godot : seul le soleil porte ombre, le budget va aux personnages
		P->SpecularScale = Li.Kind == EBSRadomeLightKind::Accent ? Layout.Decor.FloodSpecular : 0.5f;
		P->SourceRadius = 12.f;
		Adopt(P);
	}

	FPostProcessSettings& S = PostProcess->Settings;
	S = FPostProcessSettings();
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = FMath::Log2(FMath::Max(L.Exposure, 0.01f)) + Calib.ExposureEV;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, L.Saturation);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.0, 1.0, 1.0, L.Contrast);
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = L.GlowIntensity * Calib.BloomScale;
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = L.GlowThreshold;
	S.bOverride_AmbientOcclusionRadius = true;
	S.AmbientOcclusionRadius = L.SsaoRadius * 100.f;
	S.bOverride_AmbientOcclusionIntensity = true;
	S.AmbientOcclusionIntensity = FMath::Clamp(L.SsaoIntensity * 0.4f, 0.f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Calib.VignetteIntensity;
	// étalonnage du profil (ombres, tons moyens, hautes lumières), matière créée par build_radome.py
	const FString GradePath = MaterialPath(TEXT("Etalonnage"));
	if (UMaterialInterface* GradeMaterial = LoadObject<UMaterialInterface>(nullptr, *GradePath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		S.AddBlendable(GradeMaterial, 1.f);
	}
	else
	{
		BuildErrors.Add(FString::Printf(TEXT("étalonnage %s absent (lancer unreal/tools/arena/radome/build_radome.py)"), *GradePath));
	}

	const float Radius = Layout.PlayRadius * 100.f;
	NavInvoker->SetGenerationRadii(Radius * 1.5f, Radius * 2.f);
}

void ABSRadomeArenaActor::BuildDust()
{
	int32 Section = 0;
	for (const FBSRadomeMotes& System : Layout.Look.Atmosphere)
	{
		const FString Path = MaterialPath(System.Name);
		UMaterialInterface* MoteMaterial = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!MoteMaterial)
		{
			// sans la matière qui les ouvre, les grains n'ont pas de surface : rien à poser
			BuildErrors.Add(FString::Printf(TEXT("poussière %s absente (lancer unreal/tools/arena/radome/build_radome.py)"), *Path));
			continue;
		}
		FBSRadomeMoteMesh Motes;
		FBSRadomeDust::Build(System, Calib.DustAmountScale, Motes);
		if (Motes.Num() == 0)
		{
			continue;
		}
		TArray<FVector> Normals;
		Normals.Init(FVector(0.0, 0.0, 1.0), Motes.Vertices.Num());
		Dust->CreateMeshSection_LinearColor(Section, Motes.Vertices, Motes.Triangles, Normals, Motes.Corner, Motes.PhaseScale,
			Motes.VelocityXY, Motes.VelocityZSwirl, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
		Dust->SetMaterial(Section, MoteMaterial);
		++Section;
	}
}

FTransform ABSRadomeArenaActor::OnGround(const FVector2D& Point, const FVector2D& LookAt) const
{
	const FVector From = BSRadomeSpace::ToUnreal(FVector(Point.X, 0.0, Point.Y));
	const FVector To = BSRadomeSpace::ToUnreal(FVector(LookAt.X, 0.0, LookAt.Y));
	return FTransform((To - From).GetSafeNormal2D().Rotation(), From) * GetActorTransform();
}

void ABSRadomeArenaActor::BuildMarkers()
{
	const FTransform ToLocal = GetActorTransform().Inverse();
	auto Arrow = [this, &ToLocal](const TCHAR* Name, const FTransform& World, const FColor& Color)
	{
		UArrowComponent* A = BSRadomeActorImpl::RadomeNew<UArrowComponent>(this, FName(Name));
		A->SetRelativeTransform(World * ToLocal);
		A->SetArrowColor(Color);
		A->ArrowSize = 2.f;
		A->SetHiddenInGame(true);
		Adopt(A);
	};
	for (const FVector2D& G : Layout.GatePoints)
	{
		Arrow(TEXT("Apparition"), OnGround(G, FVector2D::ZeroVector), FColor(170, 90, 255));
	}
	for (const FTransform& H : GetHeroStarts())
	{
		Arrow(TEXT("DepartHeros"), H, FColor(80, 200, 255));
	}
	Arrow(TEXT("PorteBoss"), GetBossDoor(), FColor(255, 110, 30));
}

TArray<FVector> ABSRadomeArenaActor::GetGatePoints() const
{
	TArray<FVector> Out;
	for (const FVector2D& G : Layout.GatePoints)
	{
		Out.Add(OnGround(G, FVector2D::ZeroVector).GetLocation());
	}
	return Out;
}

TArray<FTransform> ABSRadomeArenaActor::GetHeroStarts() const
{
	TArray<FTransform> Out;
	for (const FVector2D& H : Layout.HeroSpawns)
	{
		Out.Add(OnGround(H, H + FVector2D(0.0, -1.0)));   // −z = nord : le dôme en face
	}
	return Out;
}

FTransform ABSRadomeArenaActor::GetHeroStart() const
{
	return OnGround(Layout.SoloSpawn, Layout.SoloSpawn + FVector2D(0.0, -1.0));
}

TArray<FVector> ABSRadomeArenaActor::GetEnemySpawns() const
{
	TArray<FVector> Out;
	for (const FVector2D& P : Layout.EnemySpawns)
	{
		Out.Add(OnGround(P, FVector2D::ZeroVector).GetLocation());
	}
	return Out;
}

FTransform ABSRadomeArenaActor::GetBossDoor() const
{
	return OnGround(Layout.BossEntry(), FVector2D::ZeroVector);
}
