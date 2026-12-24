#include "Arena/BSArenaActor.h"

#include "Arena/BSArenaMeshBuilder.h"
#include "Arena/BSFonderieKit.h"
#include "BestSlayer.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationInvokerComponent.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"

using namespace BSArenaDecor;

// ---------------------------------------------------------------------------------------------------------------------
// Calibration du rendu
// ---------------------------------------------------------------------------------------------------------------------

FString FBSArenaRenderCalibration::DefaultPath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/arena_render.json"));
}

bool FBSArenaRenderCalibration::Load(const FString& Path, FBSArenaRenderCalibration& Out, TArray<FString>& OutErrors, bool bKitValues)
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path)
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		OutErrors.Add(FString::Printf(TEXT("Calibration du rendu illisible : %s (valeurs par défaut)"), *Path));
		return false;
	}
	Out.Take(*Root);
	const TSharedPtr<FJsonObject>* Kit = nullptr;
	if (bKitValues && Root->TryGetObjectField(TEXT("kit"), Kit) && Kit)
	{
		Out.Take(**Kit);
	}
	return true;
}

void FBSArenaRenderCalibration::Take(const FJsonObject& Values)
{
	FBSArenaRenderCalibration& Out = *this;
	const FJsonObject* Root = &Values;
	auto Read = [Root](const TCHAR* Key, float& Value)
	{
		double D = 0.0;
		if (Root->TryGetNumberField(Key, D))
		{
			Value = static_cast<float>(D);
		}
	};
	Read(TEXT("exposure_ev100"), Out.ExposureEV100);
	Read(TEXT("moon_lux_per_energy"), Out.MoonLuxPerEnergy);
	Read(TEXT("brazier_cd_per_energy"), Out.BrazierCdPerEnergy);
	Read(TEXT("focal_cd_per_energy"), Out.FocalCdPerEnergy);
	Read(TEXT("alcove_cd_per_energy"), Out.AlcoveCdPerEnergy);
	Read(TEXT("door_cd_per_energy"), Out.DoorCdPerEnergy);
	Read(TEXT("sky_light_per_energy"), Out.SkyLightPerEnergy);
	Read(TEXT("fog_density_scale"), Out.FogDensityScale);
	Read(TEXT("fog_height_falloff"), Out.FogHeightFalloff);
	Read(TEXT("volumetric_extinction_scale"), Out.VolumetricExtinctionScale);
	Read(TEXT("ember_emissive"), Out.EmberEmissive);
	Read(TEXT("molten_emissive"), Out.MoltenEmissive);
	Read(TEXT("fire_source_radius_cm"), Out.FireSourceRadiusCm);
	Read(TEXT("door_mesh_yaw_deg"), Out.DoorMeshYawDeg);
	Read(TEXT("door_sill_energy"), Out.DoorSillEnergy);
	Read(TEXT("bay_fill_cd"), Out.BayFillCd);
	Read(TEXT("bay_fill_range_m"), Out.BayFillRangeM);
	Read(TEXT("court_fill_cd"), Out.CourtFillCd);
	Read(TEXT("court_fill_range_m"), Out.CourtFillRangeM);
	Read(TEXT("moon_specular_scale"), Out.MoonSpecularScale);
	Read(TEXT("moon_yaw_deg"), Out.MoonYawDeg);
	Read(TEXT("character_fill_lux"), Out.CharacterFillLux);
	Read(TEXT("character_key_lux"), Out.CharacterKeyLux);
	FString FillHex;
	if (Root->TryGetStringField(TEXT("bay_fill_color"), FillHex))
	{
		Out.BayFillColor = FLinearColor::FromSRGBColor(FColor::FromHex(FillHex));
	}
	const auto ReadTint = [&Root](const TCHAR* Key, FLinearColor& Tint)
	{
		FString Hex;
		if (Root->TryGetStringField(Key, Hex))
		{
			Tint = FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
		}
	};
	ReadTint(TEXT("alcove_color"), Out.AlcoveColor);
	ReadTint(TEXT("fire_color"), Out.FireColor);
	ReadTint(TEXT("door_color"), Out.DoorColor);
	double Towers = 0.0;
	if (Root->TryGetNumberField(TEXT("backdrop_towers"), Towers))
	{
		Out.BackdropTowers = FMath::Clamp(static_cast<int32>(Towers), 0, 64);
	}
	Read(TEXT("fog_sky_distance_m"), Out.FogSkyDistanceM);
	Read(TEXT("bloom_scale"), Out.BloomScale);
	Read(TEXT("grade_saturation"), Out.GradeSaturation);
	Read(TEXT("grade_contrast"), Out.GradeContrast);
	Root->TryGetBoolField(TEXT("volumetric_fog"), Out.bVolumetricFog);
	FString FogHex;
	if (Root->TryGetStringField(TEXT("fog_color"), FogHex))
	{
		Out.FogColor = FLinearColor::FromSRGBColor(FColor::FromHex(FogHex));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Acteur
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
	/** Sections du décor : une par matière. */
	enum EDecorSection : int32
	{
		Sol, Pierre, PierreSombre, Rouille, Acier, Braise, Gueule, Coulee, Count
	};

	const TCHAR* const SectionMaterials[EDecorSection::Count] = {
		TEXT("MI_Fonderie_Sol"), TEXT("MI_Fonderie_Pierre"), TEXT("MI_Fonderie_PierreSombre"), TEXT("MI_Fonderie_Rouille"),
		TEXT("MI_Fonderie_Acier"), TEXT("MI_Fonderie_Braise"), TEXT("MI_Fonderie_Gueule"), TEXT("MI_Fonderie_Coulee")};

	/** Étiquette des composants construits (voir ClearBuilt). */
	const FName ArenaBuiltTag(TEXT("ArenaConstruit"));

	/** Hauteur sous clé d'une ogive de portée Span (m), comme `fonderie_decor.gd > _arch_height`. */
	float ArchHeight(float Span)
	{
		const float R = Span * 0.85f, W = Span * 0.5f;
		return FMath::Sqrt(R * R - (R - W) * (R - W));
	}
}

FString ABSArenaActor::MaterialPath(const TCHAR* Name)
{
	return FString::Printf(TEXT("/Game/BestSlayer/Arena/Fonderie/%s.%s"), Name, Name);
}

FString ABSArenaActor::KitPath(const FString& Name)
{
	return FString::Printf(TEXT("/Game/BestSlayer/Arena/Fonderie/Kit/%s.%s"), *Name, *Name);
}

ABSArenaActor::ABSArenaActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	RootComponent = Root;

	Decor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Decor"));
	Decor->SetupAttachment(Root);
	Decor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Decor->SetCanEverAffectNavigation(false);
	Decor->bUseAsyncCooking = true;

	PlinthCollision = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CollisionSocles"));
	PlinthCollision->SetupAttachment(Root);
	PlinthCollision->bUseComplexAsSimpleCollision = false;
	PlinthCollision->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	PlinthCollision->SetVisibility(false);

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Lune"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	SkyAtmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("LumiereDuCiel"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Brouillard"));
	Fog->SetupAttachment(Root);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostTraitement"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;

	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("Navigation"));
}

void ABSArenaActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ABSArenaActor::BeginPlay()
{
	Super::BeginPlay();
	if (!bBuilt)
	{
		Rebuild();
	}
	for (const FString& Error : BuildErrors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Arène %s : %s"), *MapId.ToString(), *Error);
	}
}

void ABSArenaActor::Rebuild()
{
	BuildErrors.Reset();
	FBSArenaLayout Loaded;
	if (!FBSArenaLayoutLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), MapId, Loaded, BuildErrors))
	{
		ClearBuilt();
		bBuilt = false;
		return;
	}
	FBSArenaRenderCalibration WithKit, Fallback;
	FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), WithKit, BuildErrors);
	TArray<FString> Same;   // même fichier : ses erreurs sont déjà notées
	FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), Fallback, Same, false);
	BuildFrom(Loaded, &WithKit, &Fallback);
}

void ABSArenaActor::BuildFrom(const FBSArenaLayout& InLayout, const FBSArenaRenderCalibration* Calibration, const FBSArenaRenderCalibration* Fallback)
{
	Layout = InLayout;
	Calib = Calibration ? *Calibration : FBSArenaRenderCalibration();
	ClearBuilt();
	BuildCollisions();
	bKit = BuildKit();
	if (bKit && FMath::Abs(Calib.MoonYawDeg) <= 360.f)
	{
		Layout.Lighting.MoonRotationDeg.Y = Calib.MoonYawDeg;   // même lune que le ciel peint (build_fonderie_kit.py > build_sky)
	}
	if (!bKit)
	{
		if (Fallback)
		{
			Calib = *Fallback;   // l'ancien décor garde ses réglages d'avant le kit
		}
		BuildDecor();
	}
	BuildLighting();
	BuildMarkers();
	bBuilt = true;
}

void ABSArenaActor::ClearBuilt()
{
	for (USceneComponent* C : Built)
	{
		if (IsValid(C))
		{
			C->DestroyComponent();
		}
	}
	Built.Reset();
	// Restes d'une construction enregistrée dans la carte : la liste Built est Transient, ces composants n'y sont plus. Sans
	// ce balayage, une carte rechargée en jeu avait ses lumières et ses collisions en double.
	TArray<USceneComponent*> Leftovers;
	GetComponents(Leftovers);
	for (USceneComponent* C : Leftovers)
	{
		if (IsValid(C) && C->ComponentHasTag(ArenaBuiltTag))
		{
			C->DestroyComponent();
		}
	}
	Decor->ClearAllMeshSections();
	PlinthCollision->ClearAllMeshSections();
	PlinthCollision->ClearCollisionConvexMeshes();
}

void ABSArenaActor::Keep(USceneComponent* Component)
{
	Component->SetFlags(RF_Transient);
	Component->ComponentTags.AddUnique(ArenaBuiltTag);
	Built.Add(Component);
}

UBoxComponent* ABSArenaActor::AddCollisionBox(const FName& Name, const FVector& Center, const FVector& HalfExtent, float YawDeg)
{
	UBoxComponent* Box = NewObject<UBoxComponent>(this, MakeUniqueObjectName(this, UBoxComponent::StaticClass(), Name));
	Box->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Box->SetupAttachment(Root);
	Box->SetBoxExtent(HalfExtent, false);
	Box->SetRelativeLocationAndRotation(Center, FRotator(0.f, YawDeg, 0.f));
	Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Box->SetCanEverAffectNavigation(true);
	Box->SetHiddenInGame(true);
	Box->RegisterComponent();
	Keep(Box);
	return Box;
}

void ABSArenaActor::BuildCollisions()
{
	const float H = Layout.Half * 100.f;
	const float T = Layout.WallThickness * 100.f;
	const float Wh = Layout.WallHeight * 100.f;

	// Sol : dalle de 1 m sous la cour, prolongée sous les alcôves (comme `fonderie_terrain.gd > _build_floor`)
	const float FloorHalf = H + 800.f;
	AddCollisionBox(TEXT("Sol"), FVector(0, 0, -50.f), FVector(FloorHalf, FloorHalf, 50.f), 0.f);

	// Muret invisible : face intérieure à `half`, épaisseur et hauteur de `wall`
	const float Along = H + T;
	AddCollisionBox(TEXT("MuretNord"), FVector(H + T * 0.5f, 0, Wh * 0.5f), FVector(T * 0.5f, Along, Wh * 0.5f), 0.f);
	AddCollisionBox(TEXT("MuretSud"), FVector(-H - T * 0.5f, 0, Wh * 0.5f), FVector(T * 0.5f, Along, Wh * 0.5f), 0.f);
	AddCollisionBox(TEXT("MuretEst"), FVector(0, H + T * 0.5f, Wh * 0.5f), FVector(Along, T * 0.5f, Wh * 0.5f), 0.f);
	AddCollisionBox(TEXT("MuretOuest"), FVector(0, -H - T * 0.5f, Wh * 0.5f), FVector(Along, T * 0.5f, Wh * 0.5f), 0.f);

	// Îlots : boîte de collision de `islands.items[].size`, posée au sol
	for (int32 i = 0; i < Layout.Islands.Num(); ++i)
	{
		const FBSArenaIsland& I = Layout.Islands[i];
		AddCollisionBox(*FString::Printf(TEXT("Ilot_%s"), *I.Kind),
			BSArenaSpace::GroundToUnreal(I.Pos, I.Size.Y * 0.5f),
			FVector(I.Size.Z, I.Size.X, I.Size.Y) * 50.f, BSArenaSpace::YawToUnreal(I.RotDeg));
	}

	// Socles : cylindre de Godot → prisme convexe à 16 côtés, circonscrit comme FBSArenaNavigation
	// (inscrit, il serait jusqu'à 5 cm plus étroit que le cylindre de Godot entre deux sommets)
	const float Circumscribe = 1.f / FMath::Cos(PI / 16.f);
	for (const FBSArenaPlinth& P : Layout.Plinths)
	{
		TArray<FVector> Hull;
		const FVector Base = BSArenaSpace::GroundToUnreal(P.Pos);
		const float Rc = P.Radius * 100.f * Circumscribe;
		for (int32 k = 0; k < 16; ++k)
		{
			const float A = 2.f * PI * k / 16.f;
			const FVector D(FMath::Cos(A) * Rc, FMath::Sin(A) * Rc, 0.f);
			Hull.Add(Base + D);
			Hull.Add(Base + D + FVector(0, 0, P.Height * 100.f));
		}
		PlinthCollision->AddCollisionConvexMesh(Hull);
	}
}

bool ABSArenaActor::BuildKit()
{
	TMap<FString, UStaticMesh*> Meshes;
	FString Missing;
	TArray<FString> Bare;
	const FString Floor = FBSFonderieKit::FloorOf(Layout);
	for (const TCHAR* Module : FBSFonderieKit::Modules())
	{
		if (FString(Module).StartsWith(TEXT("sol")) && Floor != Module)
		{
			continue;   // le dallage de l'autre cour ne se charge pas ici
		}
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *KitPath(FString(TEXT("SM_Fonderie_")) + Module), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			Missing += FString(TEXT(" ")) + Module;
			continue;
		}
		Meshes.Add(Module, Mesh);
		for (int32 i = 0; i < Mesh->GetStaticMaterials().Num(); ++i)
		{
			const UMaterialInterface* Skin = Mesh->GetMaterial(i);
			if (!Skin || !Skin->GetName().StartsWith(TEXT("MI_FonderieKit_")))
			{
				Bare.AddUnique(FString::Printf(TEXT("%s (%s)"), Module, *Mesh->GetStaticMaterials()[i].MaterialSlotName.ToString()));
			}
		}
	}
	if (Bare.Num() > 0)
	{
		// le décor reste posé, mais une matière manquante ne passe pas pour un succès (R39)
		BuildErrors.Add(FString::Printf(TEXT("matières de décor absentes : %s (voir Saved/arena-build.json)"), *FString::Join(Bare, TEXT(", "))));
	}
	if (!Missing.IsEmpty())
	{
		BuildErrors.Add(FString::Printf(TEXT("modules de décor absents :%s (lancer unreal/tools/arena/build_fonderie.py) ; décor de repli"), *Missing));
		return false;
	}

	FBSFonderieKit Kit;
	FBSFonderieKit::Build(Layout, Calib.BackdropTowers > 0, Kit);
	TMap<FString, TArray<FTransform>> Instances;
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		Instances.FindOrAdd(P.Module).Add(FTransform(FRotator(0.f, P.YawDeg, 0.f), P.Location, P.Scale));
	}
	for (const TPair<FString, TArray<FTransform>>& Pair : Instances)
	{
		const FString& Module = Pair.Key;
		if (!FBSFonderieKit::DoorLeafOf(Module).IsEmpty())
		{
			continue;   // posé après la porte, sur son battant
		}
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this,
			MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), FName(*(FString(TEXT("Decor_")) + Module))));
		const bool bEffect = FBSFonderieKit::IsEffect(Module);
		C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		C->SetupAttachment(Root);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Meshes[Module]);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // les seules collisions sont celles de BuildCollisions
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(FBSFonderieKit::CastsShadow(Module));
		C->bAffectDistanceFieldLighting = !bEffect;
		C->bAffectDynamicIndirectLighting = !bEffect;
		C->SetReceivesDecals(!bEffect);
		if (FBSFonderieKit::DimsAtNight(Module))
		{
			C->ComponentTags.AddUnique(FName(FBSFonderieKit::NightTag()));
		}
		Keep(C);
		C->RegisterComponent();
		C->AddInstances(Pair.Value, false, false);
	}

	// Porte de forge du boss, à sa place au fond de l'arcade ; à défaut du modèle, un vantail de fer
	if (Layout.BossDoorSide >= 0)
	{
		const float X = -Layout.Half + Layout.BayWidth() * (Layout.BossDoorBay + 0.5f);
		auto W = [this, X](float Y, float Z) { return BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(Layout.BossDoorSide, Layout.Half, FVector(X, Y, Z))); };
		const FVector Sill = W(0.f, Layout.BossDoorDepth);
		if (!BuildForgeDoor(Sill, (W(0.f, Layout.BossDoorDepth - 1.f) - Sill).GetSafeNormal()))
		{
			FBSArenaMeshBuilder Slab;
			Slab.AddBox(W(4.5f, Layout.BossDoorDepth), FVector(35.f, (Layout.BayWidth() - Pier) * 100.f, 900.f) * 0.5f,
				BSArenaSpace::YawToUnreal(BSArenaSpace::SideYawGodotDeg(Layout.BossDoorSide)));
			Slab.Commit(Decor, 0, LoadObject<UMaterialInterface>(nullptr, *KitPath(TEXT("MI_FonderieKit_Acier")), nullptr, LOAD_NoWarn | LOAD_Quiet));
		}
		// Demi-soleils de fer : enfants des battants, ils bombent, s'ouvrent et tombent avec eux (UBSBossStage::TickDoor)
		for (const TPair<FString, TArray<FTransform>>& Pair : Instances)
		{
			const FString Leaf = FBSFonderieKit::DoorLeafOf(Pair.Key);
			if (Leaf.IsEmpty())
			{
				continue;
			}
			USceneComponent* Holder = Root;
			for (const TObjectPtr<USceneComponent>& C : Built)
			{
				if (C && C->GetName().StartsWith(Leaf)) { Holder = C; }
			}
			UStaticMeshComponent* Iron = NewObject<UStaticMeshComponent>(this,
				MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(*(FString(TEXT("Decor_")) + Pair.Key))));
			Iron->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Iron->SetupAttachment(Holder);
			Iron->SetMobility(EComponentMobility::Movable);
			Iron->SetStaticMesh(Meshes[Pair.Key]);
			Iron->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Iron->SetCanEverAffectNavigation(false);
			// place dans le repère de l'arène, ramenée dans celui du battant (au repos)
			Iron->SetRelativeTransform(Holder == Root ? Pair.Value[0] : Pair.Value[0].GetRelativeTransform(Holder->GetRelativeTransform()));
			Keep(Iron);
			Iron->RegisterComponent();
		}
	}
	return true;
}

void ABSArenaActor::BuildDecor()
{
	FBSArenaMeshBuilder M[EDecorSection::Count];
	const float Half = Layout.Half;
	const int32 Bays = Layout.BayCount();
	const float Bay = Layout.BayWidth();
	const float Span = Bay - Pier;
	const float Key = ArchHeight(Span);
	const float BandY0 = Spring + Key;
	const float Length = Half * 2.f;

	// --- Sol visible (dalle fine posée sur la collision ; elle couvre aussi les alcôves)
	M[Sol].AddBox(FVector(0, 0, -10.f), FVector((Half + 8.f) * 100.f, (Half + 8.f) * 100.f, 10.f));

	// --- Socles octogonaux (CylinderMesh de Godot à 8 segments, base un peu plus large)
	for (const FBSArenaPlinth& P : Layout.Plinths)
	{
		const FVector Base = BSArenaSpace::GroundToUnreal(P.Pos);
		M[Pierre].AddPrism(Base, (P.Radius + 0.1f) * 100.f, P.Radius * 100.f, P.Height * 100.f, 8, 90.f + 22.5f);
		// équerres de fer rouillé aux angles, comme l'habillage de Godot
		for (int32 k = 0; k < 8; ++k)
		{
			const float A = FMath::DegreesToRadians(90.f + 45.f * k);
			const FVector C = Base + FVector(FMath::Cos(A), FMath::Sin(A), 0) * (P.Radius + 0.02f) * 100.f;
			// arrêtées 4 cm sous le dessus : plus de pointes qui dépassent du plateau (relecture du 2026-12-21)
			M[Rouille].AddBox(C + FVector(0, 0, P.Height * 50.f - 2.f), FVector(4.f, 7.f, P.Height * 50.f - 2.f), FMath::RadiansToDegrees(A));
		}
	}

	// --- Îlots (silhouettes basses par sorte, dans leur boîte de collision)
	for (const FBSArenaIsland& I : Layout.Islands)
	{
		const FVector S = I.Size;
		auto Local = [&I](const FVector& L) -> FVector   // repère de l'îlot (Godot, m) → monde (cm)
		{
			const double A = FMath::DegreesToRadians(I.RotDeg);
			const double C = FMath::Cos(A), Sn = FMath::Sin(A);
			return BSArenaSpace::ToUnreal(FVector(I.Pos.X + L.X * C + L.Z * Sn, L.Y, I.Pos.Y - L.X * Sn + L.Z * C));
		};
		const float Yaw = BSArenaSpace::YawToUnreal(I.RotDeg);
		auto Box = [&](EDecorSection Sec, const FVector& C, const FVector& Sz, float ExtraYaw = 0.f)
		{
			M[Sec].AddBox(Local(C), FVector(Sz.Z, Sz.X, Sz.Y) * 50.f, Yaw + ExtraYaw);
		};
		if (I.Kind == TEXT("lingots"))
		{
			Box(Rouille, FVector(0, 0.05f, 0), FVector(S.X * 0.98f, 0.1f, S.Z * 0.98f));   // palette de fonte sous la pile
			// trois lits de lingots croisés, du plus large au plus étroit
			const int32 NumLayers = 3;
			const float LayerH = S.Y / NumLayers;
			for (int32 l = 0; l < NumLayers; ++l)
			{
				const bool bAlongX = l % 2 == 0;
				const float Spread = (bAlongX ? S.Z : S.X) * (1.f - 0.18f * l);
				const int32 Count = 4 - l;
				for (int32 k = 0; k < Count; ++k)
				{
					const float O = (static_cast<float>(k) + 0.5f) / Count - 0.5f;
					const FVector C = bAlongX ? FVector(0, LayerH * (l + 0.5f), O * Spread) : FVector(O * Spread, LayerH * (l + 0.5f), 0);
					const FVector Sz = bAlongX ? FVector(S.X * (0.92f - 0.15f * l), LayerH * 0.9f, Spread / Count * 0.8f)
					                           : FVector(Spread / Count * 0.8f, LayerH * 0.9f, S.Z * (0.9f - 0.15f * l));
					Box(l % 2 == 0 ? Acier : Rouille, C, Sz);   // lits alternés : les gradins se lisent
				}
			}
		}
		else if (I.Kind == TEXT("creuset"))
		{
			const FVector Base = Local(FVector(-S.X * 0.12f, 0, 0));
			const float R = FMath::Min(S.X, S.Z) * 0.42f * 100.f;
			M[Rouille].AddPrism(Base, R * 0.82f, R, S.Y * 80.f, 12, Yaw);
			M[Acier].AddPrism(Base + FVector(0, 0, S.Y * 80.f), R * 1.04f, R * 1.06f, S.Y * 12.f, 12, Yaw);
			M[Coulee].AddPrism(Base + FVector(0, 0, S.Y * 80.f), R * 0.9f, R * 0.9f, S.Y * 8.f, 12, Yaw);
			Box(Acier, FVector(S.X * 0.32f, S.Y * 0.3f, 0), FVector(S.X * 0.3f, S.Y * 0.6f, S.Z * 0.25f));   // berceau
			Box(Rouille, FVector(S.X * 0.12f, S.Y * 0.06f, S.Z * 0.35f), FVector(S.X * 0.5f, S.Y * 0.12f, S.Z * 0.12f), 18.f);
		}
		else if (I.Kind == TEXT("poutrelles"))
		{
			// poutrelles en I, deux lits croisés
			for (int32 l = 0; l < 2; ++l)
			{
				const float Y0 = S.Y * 0.5f * l;
				const float Hh = S.Y * 0.48f;
				for (int32 k = 0; k < 3; ++k)
				{
					const float O = (k - 1) * S.Z * 0.3f;
					const float Lx = S.X * (l == 0 ? 0.95f : 0.7f);
					const FVector C(l == 0 ? 0.f : O * 0.6f, Y0, l == 0 ? O : 0.f);
					const FVector Web = l == 0 ? FVector(Lx, Hh, 0.05f) : FVector(0.05f, Hh, Lx * S.Z / S.X);
					const FVector Fl = l == 0 ? FVector(Lx, 0.05f, 0.3f) : FVector(0.3f, 0.05f, Lx * S.Z / S.X);
					Box(Rouille, C + FVector(0, Hh * 0.5f, 0), Web);
					Box(Rouille, C + FVector(0, 0.025f, 0), Fl);
					Box(Rouille, C + FVector(0, Hh - 0.025f, 0), Fl);
				}
			}
		}
		else
		{
			// caisses de fer cerclées : quatre au sol, plus basses que la hauteur de l'îlot
			for (int32 k = 0; k < 4; ++k)
			{
				const float Sx = (k % 2 == 0 ? -0.25f : 0.25f) * S.X, Sz = (k < 2 ? -0.25f : 0.25f) * S.Z;
				const float Hh = S.Y * (k == 1 ? 0.7f : 0.95f);
				Box(Acier, FVector(Sx, Hh * 0.5f, Sz), FVector(S.X * 0.46f, Hh, S.Z * 0.46f), k * 4.f - 6.f);
				Box(Rouille, FVector(Sx, Hh * 0.82f, Sz), FVector(S.X * 0.48f, 0.06f, S.Z * 0.48f), k * 4.f - 6.f);
				Box(Rouille, FVector(Sx, Hh * 0.2f, Sz), FVector(S.X * 0.48f, 0.06f, S.Z * 0.48f), k * 4.f - 6.f);
				// cornières aux quatre arêtes et couvercle : plus de boîtes nues (relecture du 2026-12-22)
				for (int32 e = 0; e < 4; ++e)
				{
					// coin de la caisse tourné avec elle (lacet k * 4 − 6°, sens de Godot autour de Y)
					const float E0 = (e % 2 == 0 ? -0.23f : 0.23f) * S.X, E1 = (e < 2 ? -0.23f : 0.23f) * S.Z;
					const float Ra = FMath::DegreesToRadians(k * 4.f - 6.f);
					const float Ex = E0 * FMath::Cos(Ra) + E1 * FMath::Sin(Ra), Ez = -E0 * FMath::Sin(Ra) + E1 * FMath::Cos(Ra);
					Box(Rouille, FVector(Sx + Ex, Hh * 0.5f, Sz + Ez), FVector(0.07f, Hh + 0.01f, 0.07f), k * 4.f - 6.f);
				}
				Box(Rouille, FVector(Sx, Hh + 0.02f, Sz), FVector(S.X * 0.4f, 0.04f, S.Z * 0.4f), k * 4.f - 6.f);
			}
			Box(Acier, FVector(0, 0.03f, 0), FVector(S.X * 1.02f, 0.06f, S.Z * 1.02f));   // plaque d'assise
		}
	}

	// --- Les quatre côtés : muret, piliers, ogives, bandeau, créneaux, alcôves, machines (`fonderie_decor.gd > _side`)
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const float SideYaw = BSArenaSpace::YawToUnreal(BSArenaSpace::SideYawGodotDeg(Side));
		auto W = [&](const FVector& L) { return BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(Side, Half, L)); };
		// boîte dans le repère du côté : centre et taille (x le long du mur, y, z vers l'extérieur), m
		auto Box = [&](EDecorSection Sec, const FVector& C, const FVector& Sz, float Roll = 0.f)
		{
			M[Sec].AddBox(W(C), FVector(Sz.Z, Sz.X, Sz.Y) * 50.f, SideYaw, Roll);
		};
		const bool bDoorSide = Layout.BossDoorSide == Side;
		const float DoorX = bDoorSide ? -Half + Bay * (Layout.BossDoorBay + 0.5f) : TNumericLimits<float>::Max();
		const float DoorGap = Span * 0.5f;

		// muret bas et garde-corps (coupés devant la porte du boss)
		TArray<FVector2D> Runs;
		if (bDoorSide)
		{
			Runs = {FVector2D(-Half - 1.5f, DoorX - DoorGap), FVector2D(DoorX + DoorGap, Half + 1.5f)};
		}
		else
		{
			Runs = {FVector2D(-Half - 1.5f, Half + 1.5f)};
		}
		for (const FVector2D& R : Runs)
		{
			const float Mid = (R.X + R.Y) * 0.5f, Len = R.Y - R.X;
			Box(Pierre, FVector(Mid, 0.275f, 0.35f), FVector(Len, 0.55f, 0.7f));
			Box(Rouille, FVector(Mid, 1.2f, 0.2f), FVector(Len, 0.08f, 0.08f));
			Box(Rouille, FVector(Mid, 0.85f, 0.2f), FVector(Len, 0.06f, 0.06f));
		}
		const int32 Posts = FMath::FloorToInt(Length / 1.6f);
		for (int32 i = 0; i <= Posts; ++i)
		{
			const float Px = -Half + i * (Length / Posts);
			if (FMath::Abs(Px - DoorX) < DoorGap)
			{
				continue;
			}
			Box(Rouille, FVector(Px, 0.9f, 0.2f), FVector(0.08f, 0.7f, 0.08f));
		}

		// piliers : fût, socle, imposte, montants d'acier
		for (int32 i = 0; i <= Bays; ++i)
		{
			const float X = -Half + i * Bay;
			Box(Pierre, FVector(X, WallTop * 0.5f, PierZ), FVector(Pier, WallTop, PierDepth));
			Box(Pierre, FVector(X, 0.5f, PierZ), FVector(Pier + 0.35f, 1.f, PierDepth + 0.3f));
			Box(Pierre, FVector(X, Spring, PierZ), FVector(Pier + 0.25f, 0.3f, PierDepth + 0.2f));
			const float Z = PierZ - PierDepth * 0.5f - 0.08f;
			const float Top = Spring + 2.4f;
			for (const float S : {-1.f, 1.f})
			{
				Box(Rouille, FVector(X + 0.58f * S, 1.f + (Top - 1.f) * 0.5f, Z), FVector(0.14f, Top - 1.f, 0.14f));
			}
			for (float Y = 1.2f; Y <= Top + 0.01f; Y += 2.f)
			{
				Box(Rouille, FVector(X, Y, Z), FVector(1.3f, 0.12f, 0.14f));
			}
		}

		// ogives à écoinçons, bandeau, corniche, créneaux et chaperons
		for (int32 i = 0; i < Bays; ++i)
		{
			const float X = -Half + Bay * (i + 0.5f);
			M[Pierre].AddOgive(W, X, Spring, Span, PierZ - PierDepth * 0.5f, PierZ + PierDepth * 0.5f);
		}
		Box(Pierre, FVector(0, (WallTop + BandY0) * 0.5f, PierZ), FVector(Length + 4.f, WallTop - BandY0, PierDepth));
		Box(Pierre, FVector(0, WallTop - 0.2f, PierZ - 0.1f), FVector(Length + 4.f, 0.35f, PierDepth + 0.4f));
		Box(Pierre, FVector(0, BandY0 + 0.1f, PierZ - 0.05f), FVector(Length + 4.f, 0.2f, PierDepth + 0.25f));   // cordon
		const int32 Merlons = FMath::FloorToInt(Length / 3.2f);
		for (int32 i = 0; i <= Merlons; ++i)
		{
			const float Mx = -Half + i * (Length / Merlons);
			Box(Pierre, FVector(Mx, WallTop + 0.5f, PierZ), FVector(1.4f, 1.f, PierDepth));
			Box(Pierre, FVector(Mx, WallTop + 1.08f, PierZ), FVector(1.62f, 0.16f, PierDepth + 0.22f));
		}
		const float Face = PierZ - PierDepth * 0.5f;
		for (float X = -Half - 2.f; X <= Half + 2.f; X += 1.05f)   // corbeaux sous la corniche (`wall_details`)
		{
			Box(Pierre, FVector(X, WallTop - 0.56f, Face - 0.18f), FVector(0.34f, 0.32f, 0.36f));
			Box(Pierre, FVector(X, WallTop - 0.87f, Face - 0.1f), FVector(0.3f, 0.3f, 0.2f));
		}

		// alcôves : fond, voûte, joues, collecteurs de vapeur
		const float RoofD = Alcove - (PierZ + PierDepth * 0.5f);
		Box(PierreSombre, FVector(0, WallTop * 0.5f, Alcove), FVector(Length + 4.f, WallTop, 0.6f));
		Box(PierreSombre, FVector(0, WallTop - 0.3f, Alcove - RoofD * 0.5f), FVector(Length + 4.f, 0.6f, RoofD));
		for (const float Sx : {-1.f, 1.f})
		{
			Box(PierreSombre, FVector(Sx * (Half + 2.f), WallTop * 0.5f, Alcove - RoofD * 0.5f), FVector(0.6f, WallTop, RoofD + 0.6f));
		}
		M[Rouille].AddTube(W(FVector(-Half - 1.5f, 2.8f, Alcove - 0.7f)), W(FVector(Half + 1.5f, 2.8f, Alcove - 0.7f)), 34.f, 14);
		M[Acier].AddTube(W(FVector(-Half - 1.5f, 4.1f, Alcove - 0.6f)), W(FVector(Half + 1.5f, 4.1f, Alcove - 0.6f)), 18.f, 10);

		// contenu des alcôves : porte du boss, haut-fourneau, ou machine (presse, chaudière, cuve)
		for (int32 i = 0; i < Bays; ++i)
		{
			const float X = -Half + Bay * (i + 0.5f);
			if (bDoorSide && i == Layout.BossDoorBay)
			{
				// porte de forge en fer, au fond de l'arcade (le Contremaître l'enfonce) : le modèle du jeu
				// (env_porte_forge.glb, importé par build_fonderie.py) ; à défaut, un vantail de blocage
				const FVector Sill = W(FVector(X, 0.f, Layout.BossDoorDepth));
				if (!BuildForgeDoor(Sill, (W(FVector(X, 0.f, Layout.BossDoorDepth - 1.f)) - Sill).GetSafeNormal()))
				{
					const float DoorH = Spring + Key * 0.85f;
					Box(Acier, FVector(X, DoorH * 0.5f, Layout.BossDoorDepth), FVector(Span - 0.3f, DoorH, 0.35f));
					for (int32 k = 1; k <= 4; ++k)
					{
						Box(Rouille, FVector(X, DoorH * k / 5.f, Layout.BossDoorDepth - 0.2f), FVector(Span - 0.4f, 0.16f, 0.1f));
					}
				}
				continue;
			}
			if (Layout.FurnaceSide == Side && i == Layout.FurnaceBay)
			{
				const float Z = Alcove - 1.7f;
				const float Rb = Layout.FurnaceWidth * 0.5f;
				Box(Pierre, FVector(X, 0.3f, Z), FVector(Layout.FurnaceWidth + 0.4f, 0.6f, 3.f));
				M[Pierre].AddPrism(W(FVector(X, 0.6f, Z)), Rb * 100.f, Rb * 70.f, (Layout.FurnaceHeight - 0.6f) * 100.f, 8, SideYaw + 22.5f);
				for (const float Fy : {1.6f, 3.2f, 4.6f})
				{
					const float Rr = FMath::Lerp(Rb, Rb * 0.7f, (Fy - 0.6f) / (Layout.FurnaceHeight - 0.6f)) * 100.f + 6.f;
					M[Acier].AddPrism(W(FVector(X, Fy, Z)), Rr, Rr, 22.f, 8, SideYaw + 22.5f);
				}
				M[Rouille].AddPrism(W(FVector(X, Layout.FurnaceHeight, Z)), Rb * 50.f, Rb * 38.f, (WallTop - Layout.FurnaceHeight) * 100.f, 12, SideYaw);
				// gueule en métal en fusion (fonderie_molten : langues de chaleur, bords dans l'ombre), linteau et
				// jambages de fonte boulonnés, coulée qui avance vers la cour sous sa croûte (`_furnace` de Godot)
				const float W2 = Layout.FurnaceWidth;
				const float Mh = Layout.FurnaceMouthHeight;
				const float Front = Z - Rb * FMath::Cos(PI / 8.f);
				Box(Acier, FVector(X, 0.4f + Mh + 0.15f, Front - 0.05f), FVector(W2 * 0.62f, 0.3f, 0.3f));
				for (const float S : {-1.f, 1.f})
				{
					Box(Acier, FVector(X + S * W2 * 0.28f, 0.4f + Mh * 0.5f, Front - 0.05f), FVector(0.24f, Mh + 0.3f, 0.3f));
					for (int32 k = 0; k < 3; ++k)
					{
						Box(Rouille, FVector(X + S * W2 * 0.28f, 0.7f + k * Mh * 0.35f, Front - 0.22f), FVector(0.08f, 0.08f, 0.06f));
					}
				}
				// repère de la boîte (X = profondeur, Y = le long du mur, Z = haut) → uv de la face avant (0 en bas)
				const FVector MouthSz(W2 * 0.5f, Mh, 0.1f);
				M[Gueule].AddBoxUV(W(FVector(X, 0.4f + Mh * 0.5f, Front - 0.02f)), FVector(MouthSz.Z, MouthSz.X, MouthSz.Y) * 50.f, SideYaw,
					[](const FVector& L) { return FVector2D(L.Y, L.Z); });
				const float RunFrom = Front - 0.07f, RunTo = Layout.FurnaceRunTo, RunW = Layout.FurnaceRunWidth;
				const float RunLen = FMath::Max(RunFrom - RunTo, 0.1f);
				const float Aspect = RunLen / FMath::Max(RunW, 0.01f);
				// uv.x = travers de la rigole, uv.y = long de la rigole (en largeurs de rigole), vers la cour
				M[Coulee].AddBoxUV(W(FVector(X, 0.02f, (RunFrom + RunTo) * 0.5f)), FVector(RunLen, RunW, 0.03f) * 50.f, SideYaw,
					[Aspect](const FVector& L) { return FVector2D(L.Y, (1.0 - L.X) * Aspect); });
				Box(Acier, FVector(X, 0.f, (RunFrom + RunTo) * 0.5f), FVector(RunW + 0.3f, 0.06f, RunLen));
				continue;
			}
			// socle de fonte commun et conduite qui monte au collecteur de vapeur : les machines tiennent au sol et au mur
			Box(Acier, FVector(X, 0.08f, Alcove - 2.3f), FVector(4.4f, 0.16f, 2.6f));
			M[Acier].AddTube(W(FVector(X + 2.45f, 0.16f, Alcove - 1.1f)), W(FVector(X + 2.45f, 2.8f, Alcove - 1.1f)), 14.f, 10);
			M[Acier].AddTube(W(FVector(X + 2.45f, 2.8f, Alcove - 1.1f)), W(FVector(X + 2.45f, 2.8f, Alcove - 0.7f)), 14.f, 10);
			switch ((i + Side * 2) % 3)
			{
			case 0:   // presse : deux colonnes rivetées, traverse, vérins, mouton, volant d'entraînement
				for (const float S : {-1.f, 1.f})
				{
					Box(Acier, FVector(X + S * 1.6f, 2.6f, Alcove - 2.3f), FVector(0.45f, 5.2f, 0.6f));
					for (float Ry = 0.9f; Ry < 4.9f; Ry += 0.55f)
					{
						Box(Rouille, FVector(X + S * 1.6f, Ry, Alcove - 2.62f), FVector(0.3f, 0.07f, 0.05f));
					}
					// vérin : tige d'acier entre la traverse et le mouton
					M[Acier].AddTube(W(FVector(X + S * 0.7f, 4.1f, Alcove - 2.3f)), W(FVector(X + S * 0.7f, 4.55f, Alcove - 2.3f)), 16.f, 10);
				}
				Box(Rouille, FVector(X, 5.0f, Alcove - 2.3f), FVector(3.9f, 0.9f, 1.1f));
				Box(Acier, FVector(X, 5.0f, Alcove - 2.88f), FVector(4.0f, 0.12f, 0.06f));
				Box(Acier, FVector(X, 3.3f, Alcove - 2.3f), FVector(2.2f, 1.6f, 0.9f));
				Box(Rouille, FVector(X, 2.45f, Alcove - 2.3f), FVector(2.4f, 0.12f, 1.0f));
				Box(Rouille, FVector(X, 0.45f, Alcove - 2.3f), FVector(3.6f, 0.9f, 1.6f));
				// volant sur le côté : disque épais et moyeu, lisible en silhouette depuis la cour
				M[Acier].AddTube(W(FVector(X - 2.55f, 2.9f, Alcove - 2.1f)), W(FVector(X - 2.25f, 2.9f, Alcove - 2.1f)), 105.f, 20);
				M[Rouille].AddTube(W(FVector(X - 2.65f, 2.9f, Alcove - 2.1f)), W(FVector(X - 1.8f, 2.9f, Alcove - 2.1f)), 18.f, 10);
				break;
			case 1:   // chaudière couchée sur berceaux, trou d'homme, manomètre et cheminée
				M[Rouille].AddTube(W(FVector(X - 2.6f, 2.0f, Alcove - 2.0f)), W(FVector(X + 2.6f, 2.0f, Alcove - 2.0f)), 130.f, 18);
				for (const float S : {-1.f, 1.f})
				{
					Box(Acier, FVector(X + S * 1.9f, 0.5f, Alcove - 2.0f), FVector(0.4f, 1.0f, 2.2f));
					M[Acier].AddTube(W(FVector(X + S * 1.2f, 2.0f, Alcove - 2.0f)), W(FVector(X + S * 1.35f, 2.0f, Alcove - 2.0f)), 137.f, 18);
					M[Acier].AddTube(W(FVector(X + S * 2.6f, 2.0f, Alcove - 2.0f)), W(FVector(X + S * 2.72f, 2.0f, Alcove - 2.0f)), 118.f, 18);
				}
				M[Acier].AddTube(W(FVector(X, 2.0f, Alcove - 3.25f)), W(FVector(X, 2.0f, Alcove - 3.4f)), 38.f, 14);
				M[Acier].AddTube(W(FVector(X + 0.9f, 2.9f, Alcove - 2.0f)), W(FVector(X + 0.9f, 3.6f, Alcove - 2.0f)), 7.f, 8);
				M[Acier].AddTube(W(FVector(X + 0.9f, 3.65f, Alcove - 2.1f)), W(FVector(X + 0.9f, 3.65f, Alcove - 2.3f)), 20.f, 12);
				M[Rouille].AddPrism(W(FVector(X - 1.6f, 3.2f, Alcove - 1.6f)), 34.f, 30.f, (WallTop - 3.6f) * 100.f, 12, 0.f);
				break;
			default:  // cuve debout cerclée, dôme, échelle, vanne
				M[Rouille].AddPrism(W(FVector(X, 0.f, Alcove - 2.2f)), 150.f, 150.f, 520.f, 16, 0.f);
				M[Rouille].AddPrism(W(FVector(X, 5.2f, Alcove - 2.2f)), 150.f, 40.f, 70.f, 16, 0.f);
				for (const float Fy : {0.8f, 2.6f, 4.4f})
				{
					M[Acier].AddPrism(W(FVector(X, Fy, Alcove - 2.2f)), 156.f, 156.f, 18.f, 16, 0.f);
				}
				for (const float S : {-1.f, 1.f})
				{
					Box(Acier, FVector(X + 1.1f + S * 0.22f, 2.6f, Alcove - 3.15f), FVector(0.05f, 5.2f, 0.05f));
				}
				for (float Ry = 0.3f; Ry < 5.2f; Ry += 0.35f)
				{
					Box(Acier, FVector(X + 1.1f, Ry, Alcove - 3.15f), FVector(0.44f, 0.04f, 0.04f));
				}
				M[Acier].AddTube(W(FVector(X - 0.9f, 0.6f, Alcove - 3.45f)), W(FVector(X - 0.9f, 0.6f, Alcove - 3.75f)), 12.f, 8);
				M[Rouille].AddTube(W(FVector(X - 0.9f, 0.6f, Alcove - 3.78f)), W(FVector(X - 0.9f, 0.6f, Alcove - 3.86f)), 26.f, 12);
				break;
			}
		}

		// feux de forge : socle, vasque de fonte, braises (`forges`)
		for (const float Fx : Layout.ForgeX)
		{
			const float Bh = Layout.ForgeBaseHeight;
			const float Z = Layout.ForgeZ;
			Box(Pierre, FVector(Fx, Bh * 0.5f, Z), FVector(1.3f, Bh, 1.1f));
			Box(Pierre, FVector(Fx, Bh - 0.07f, Z), FVector(1.5f, 0.14f, 1.3f));
			Box(Pierre, FVector(Fx, 0.1f, Z), FVector(1.5f, 0.2f, 1.3f));
			M[Acier].AddPrism(W(FVector(Fx, Bh, Z)), 22.f, 62.f, 55.f, 12, 0.f);
			M[Braise].AddPrism(W(FVector(Fx, Bh + 0.38f, Z)), 44.f, 50.f, 18.f, 7, 13.f * Fx);
		}
	}

	// --- Forteresse au loin (propre à Unreal) : sans elle, le ciel restait vide au-dessus des créneaux (relecture du
	// 2026-12-22, référence moodboard/arene-industrielle.png). Tours, flèches et cheminées en silhouettes sombres (seule la gueule des cheminées rougeoie : orange = feu), hors de
	// la navigation et sans collision ; le brouillard de hauteur les fond dans la nuit.
	for (int32 k = 0; k < Calib.BackdropTowers; ++k)
	{
		auto Hash = [k](float Salt) { return FMath::Frac(FMath::Sin((k + 1) * 12.9898f + Salt * 78.233f) * 43758.5453f); };
		const float A = 2.f * PI * (k + 0.35f * Hash(1.f)) / Calib.BackdropTowers;
		const float Wd = 4.f + 4.f * Hash(3.f);
		// sur un carré, pas un cercle : l'enceinte (alcôves comprises) est carrée, une tour ne tombe jamais dans un angle
		const float Ring = Half + Alcove + 8.f + Wd * 0.71f + 14.f * Hash(2.f);
		const float Dist = Ring / FMath::Max(FMath::Abs(FMath::Cos(A)), FMath::Abs(FMath::Sin(A)));
		const FVector2D P(FMath::Cos(A) * Dist, FMath::Sin(A) * Dist);
		const float H = 17.f + 16.f * Hash(4.f);
		const float Yaw = 45.f * Hash(5.f);
		const FVector Base = BSArenaSpace::GroundToUnreal(P);
		if (k % 4 == 3)
		{
			// cheminée d'usine : fût de brique sombre, cerclages, gueule rougeoyante (orange = feu)
			const float R = Wd * 22.f;
			M[PierreSombre].AddPrism(Base, R * 1.3f, R, (H + 10.f) * 100.f, 12, Yaw);
			for (const float F : {0.45f, 0.7f, 0.92f})
			{
				M[Rouille].AddPrism(Base + FVector(0, 0, (H + 10.f) * 100.f * F), R * (1.3f - 0.3f * F) + 8.f, R * (1.3f - 0.3f * F) + 8.f, 40.f, 12, Yaw);
			}
			M[Braise].AddPrism(Base + FVector(0, 0, (H + 10.f) * 100.f - 20.f), R * 0.9f, R * 0.9f, 25.f, 12, Yaw);
			continue;
		}
		M[PierreSombre].AddBox(Base + FVector(0, 0, H * 50.f), FVector(Wd, Wd, H) * 50.f, Yaw);
		// mâchicoulis en surplomb et flèche aiguë
		M[PierreSombre].AddBox(Base + FVector(0, 0, H * 100.f + 40.f), FVector(Wd + 0.8f, Wd + 0.8f, 0.8f) * 50.f, Yaw);
		M[PierreSombre].AddPrism(Base + FVector(0, 0, H * 100.f + 80.f), (Wd + 0.4f) * 71.f, 4.f, (6.f + 8.f * Hash(6.f)) * 100.f, 4, Yaw + 45.f);
	}

	// --- Tours d'angle (ferment les angles des arcades)
	for (const FVector2D C : {FVector2D(-1, -1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(1, 1)})
	{
		const FVector2D G = C * (Half + PierZ);
		M[Pierre].AddBox(BSArenaSpace::GroundToUnreal(G, (WallTop + 1.5f) * 0.5f),
			FVector(PierDepth + 1.2f, PierDepth + 1.2f, WallTop + 1.5f) * 50.f);
	}

	for (int32 s = 0; s < EDecorSection::Count; ++s)
	{
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *MaterialPath(SectionMaterials[s]), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mat && !M[s].IsEmpty())
		{
			BuildErrors.Add(FString::Printf(TEXT("matériau %s absent (lancer unreal/tools/arena/build_fonderie.py)"), SectionMaterials[s]));
		}
		M[s].Commit(Decor, s, Mat);
	}
	Decor->SetCastShadow(true);
}

UPointLightComponent* ABSArenaActor::AddPointLight(const FName& Name, const FVector& Location, const FBSArenaLightSpec& Spec,
	float CdPerEnergy, bool bShadows)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this, MakeUniqueObjectName(this, UPointLightComponent::StaticClass(), Name));
	L->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	L->SetupAttachment(Root);
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(Location);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Spec.Energy * CdPerEnergy);
	L->SetLightColor(Spec.Color, true);
	L->SetAttenuationRadius(Spec.RangeM * 100.f);
	L->SetCastShadows(bShadows);
	L->SetSourceRadius(bShadows ? Calib.FireSourceRadiusCm : 0.f);
	if (bKit)
	{
		L->SpecularScale = Spec.Specular;
	}
	if (!bShadows && bKit)
	{
		// Les appoints sans ombre sortent de l'échantillonnage de MegaLights : ils n'y apportaient que du grain (R06). Par le
		// nom de la propriété : absente d'une version du moteur, elle laisse simplement le réglage par défaut.
		if (const FBoolProperty* Allow = FindFProperty<FBoolProperty>(L->GetClass(), TEXT("bAllowMegaLights")))
		{
			Allow->SetPropertyValue_InContainer(L, false);
		}
	}
	L->RegisterComponent();
	Keep(L);
	return L;
}

bool ABSArenaActor::BuildForgeDoor(const FVector& Sill, const FVector& Court)
{
	// pièces du modèle (nœuds de env_porte_forge.glb) et abscisse attendue de leur centre (m, repère de la porte)
	struct FPiece { const TCHAR* Name; float CenterXM; };
	static const FPiece Pieces[] = {
		{TEXT("Cadre"), 0.f}, {TEXT("BattantG"), -1.619f}, {TEXT("BattantD"), 1.619f}, {TEXT("BarreG"), -1.165f}, {TEXT("BarreD"), 1.165f}};
	// Les battants portent les clés de forme « bombe1 » / « bombe2 » du jeu : l'import glTF en fait des maillages
	// squelettiques (SK_Porte_*, PC du 2026-12-21 : SM_Porte_BattantG absent), les autres pièces restent statiques.
	TArray<UStaticMesh*> Statics;
	TArray<USkeletalMesh*> Skeletals;
	for (const FPiece& P : Pieces)
	{
		const FString DoorDir = TEXT("/Game/BestSlayer/Arena/Fonderie/Porte/");
		const FString SmPath = FString::Printf(TEXT("%sSM_Porte_%s.SM_Porte_%s"), *DoorDir, P.Name, P.Name);
		const FString SkPath = FString::Printf(TEXT("%sSK_Porte_%s.SK_Porte_%s"), *DoorDir, P.Name, P.Name);
		UStaticMesh* Sm = LoadObject<UStaticMesh>(nullptr, *SmPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		USkeletalMesh* Sk = Sm ? nullptr : LoadObject<USkeletalMesh>(nullptr, *SkPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Sm && !Sk)
		{
			BuildErrors.Add(FString::Printf(TEXT("porte de forge : %s (ou SK_) absent (lancer build_fonderie.py) ; vantail de blocage à la place"), *SmPath));
			return false;
		}
		Statics.Add(Sm);
		Skeletals.Add(Sk);
	}
	// Repère du modèle importé (glTF → Unreal) : X = travers, Y = côté cour, Z = haut ; `door_mesh_yaw_deg` corrige
	// un import qui l'aurait tourné. La porte regarde la cour.
	const FRotator Rot = (FRotationMatrix::MakeFromYZ(Court, FVector::UpVector).Rotator() + FRotator(0.f, Calib.DoorMeshYawDeg, 0.f));
	for (int32 k = 0; k < UE_ARRAY_COUNT(Pieces); ++k)
	{
		const FBox B = Statics[k] ? Statics[k]->GetBoundingBox() : Skeletals[k]->GetBounds().GetBox();
		// l'import peut garder ou non le décalage des charnières (nœuds à ±3,25 m) et l'échelle : on recale sur le centre
		// attendu de chaque pièce, en mètres du modèle (12,4 m de haut pour le cadre)
		const double Scale = B.GetSize().Z < 100.0 ? 100.0 : 1.0;
		const FVector Offset((Pieces[k].CenterXM * 100.0) - B.GetCenter().X * Scale, 0.0, 0.0);
		const FName CompName = *FString::Printf(TEXT("Porte%s"), Pieces[k].Name);
		UMeshComponent* C = nullptr;
		if (Statics[k])
		{
			UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), CompName));
			S->SetStaticMesh(Statics[k]);
			C = S;
		}
		else
		{
			USkeletalMeshComponent* S = NewObject<USkeletalMeshComponent>(this, MakeUniqueObjectName(this, USkeletalMeshComponent::StaticClass(), CompName));
			S->SetSkeletalMesh(Skeletals[k]);
			C = S;
		}
		C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // présentation seulement (ADR-0005), comme Godot
		C->SetCanEverAffectNavigation(false);
		C->SetRelativeTransform(FTransform(Rot, Sill + Rot.RotateVector(Offset), FVector(Scale)));
		C->ComponentTags.Add(TEXT("PorteForge"));
		C->RegisterComponent();
		Keep(C);
	}
	return true;
}

void ABSArenaActor::BuildLighting()
{
	const FBSArenaLighting& Li = Layout.Lighting;

	// Lune de ciel couvert : direction de Godot, ombre adoucie selon la couverture (`moon_shadow_for_cover`)
	Moon->SetWorldRotation(BSArenaSpace::GodotLightDirectionToUnreal(Li.MoonRotationDeg).Rotation());
	Moon->SetIntensity(Li.MoonEnergy * Calib.MoonLuxPerEnergy);
	Moon->SetLightColor(Li.MoonColor, true);
	Moon->LightSourceAngle = BSArenaSpace::MoonShadowAngleForCover(Li.SkyCover);
	Moon->SetAtmosphereSunLight(!bKit);   // ciel peint : l'atmosphère du moteur (bleue, vide) est éteinte
	Moon->SetCastShadows(true);
	Moon->SpecularScale = bKit ? Calib.MoonSpecularScale : 1.f;
	Moon->MarkRenderStateDirty();

	// Ciel : lumière capturée en temps réel (Lumen la fait rebondir), sol bas de ciel de Godot
	SkyAtmosphere->SetVisibility(!bKit);
	SkyLight->SetIntensity(Li.SkyEnergy * Calib.SkyLightPerEnergy);
	SkyLight->SetLowerHemisphereColor(Li.SkyGround);
	SkyLight->bLowerHemisphereIsBlack = false;

	// Brume grise de ciel couvert : brouillard bas (`fog_height`) et volumétrique (`vol_fog_*`)
	Fog->SetFogDensity(Li.FogDensity * Calib.FogDensityScale);
	Fog->SetFogHeightFalloff(Calib.FogHeightFalloff);
	if (bKit)
	{
		Fog->SetFogInscatteringColor(Calib.FogColor);
		Fog->SetFogCutoffDistance(Calib.FogSkyDistanceM * 100.f);
	}
	Fog->SetVolumetricFog(!bKit || Calib.bVolumetricFog);
	Fog->SetVolumetricFogAlbedo(Li.VolFogAlbedo.ToFColor(true));
	Fog->SetVolumetricFogScatteringDistribution(FMath::Clamp(Li.VolFogAnisotropy, -0.9f, 0.9f));
	Fog->SetVolumetricFogExtinctionScale(Calib.VolumetricExtinctionScale);

	// Exposition fixe (comme Godot), vignette, halo
	FPostProcessSettings& S = PostProcess->Settings;
	S = FPostProcessSettings();
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = Calib.ExposureEV100;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Li.VignetteAlpha * 1.25f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = Li.GlowIntensity * Calib.BloomScale;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, Calib.GradeSaturation);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.0, 1.0, 1.0, Calib.GradeContrast);
	if (bKit)
	{
		// courbe du profil « fonderie » de arena_grade.json (ombres, tons moyens, hautes lumières)
		const FString GradePath = KitPath(TEXT("MI_FonderieKit_Etalonnage"));
		if (UMaterialInterface* GradeMaterial = LoadObject<UMaterialInterface>(nullptr, *GradePath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			S.AddBlendable(GradeMaterial, 1.f);
		}
		else
		{
			BuildErrors.Add(FString::Printf(TEXT("étalonnage %s absent (lancer unreal/tools/arena/build_fonderie.py)"), *GradePath));
		}
	}

	// Lumières locales : places de FBSFonderieKit (sous les lampes modélisées ; sans kit, celles de l'ancien décor), couleurs et énergies des JSON.
	// Seuls les feux et le haut-fourneau portent ombre (énergie ≥ `physique.min_energy`), comme Godot.
	FBSFonderieKit Kit;
	if (bKit)
	{
		FBSFonderieKit::Build(Layout, false, Kit);
	}
	else
	{
		FBSFonderieKit::FallbackLights(Layout, Kit.Lights);
	}
	for (const FBSFonderieLight& Lamp : Kit.Lights)
	{
		FBSArenaLightSpec Spec = Li.Alcove;
		float Cd = Calib.AlcoveCdPerEnergy;
		bool bFire = false;
		FName LampName = TEXT("Alcove");
		switch (Lamp.Kind)
		{
		case EBSFonderieLight::Brazier:
			Spec = Li.Brazier; Cd = Calib.BrazierCdPerEnergy; bFire = true; LampName = TEXT("Brasero");
			break;
		case EBSFonderieLight::Focal:
			Spec = Li.Focal; Cd = Calib.FocalCdPerEnergy; bFire = true; LampName = TEXT("LueurFocale");
			break;
		case EBSFonderieLight::Door:   // la porte du boss rougeoie à la place de sa lampe
			Spec = Li.Door; Cd = Calib.DoorCdPerEnergy; LampName = TEXT("PorteAlcove");
			break;
		case EBSFonderieLight::DoorSill:   // la forge passe sous les battants et lèche le seuil (`forge_door.gd > _sill`, au repos)
			Spec = Li.Door; Spec.Energy = Calib.DoorSillEnergy; Spec.RangeM = 5.f; Cd = Calib.DoorCdPerEnergy; LampName = TEXT("PorteSeuil");
			break;
		case EBSFonderieLight::CourtFill:   // bande de cour à l'ombre du mur
			Spec.Color = Calib.BayFillColor; Spec.Energy = 1.f; Spec.RangeM = Calib.CourtFillRangeM; Spec.Specular = 0.f; Cd = Calib.CourtFillCd; LampName = TEXT("AppointCour");
			break;
		case EBSFonderieLight::BayFill:   // appoint froid devant la machine : du modelé au lieu d'un noir pur
			Spec.Color = Calib.BayFillColor; Spec.Energy = 1.f; Spec.RangeM = Calib.BayFillRangeM; Spec.Specular = 0.f; Cd = Calib.BayFillCd; LampName = TEXT("AppointArcade");
			break;
		default:
			break;
		}
		if (Spec.Energy * Cd > 0.f)
		{
			const bool bDoor = Lamp.Kind == EBSFonderieLight::Door || Lamp.Kind == EBSFonderieLight::DoorSill;
			const FLinearColor Tint = bFire ? Calib.FireColor : bDoor ? Calib.DoorColor
				: Lamp.Kind == EBSFonderieLight::Alcove ? Calib.AlcoveColor : FLinearColor(0.f, 0.f, 0.f, 0.f);
			if (UsesKit() && Tint.A > 0.f)
			{
				Spec.Color = Tint;
			}
			// l'appoint de cour porte ombre : sans lui, personne n'a d'ombre au sol dans la bande privée de lune
			const bool bShadow = Li.bLocalShadows && (Lamp.Kind == EBSFonderieLight::CourtFill || (bFire && Spec.Energy >= Li.LocalShadowMinEnergy));
			AddPointLight(LampName, Lamp.Location, Spec, Cd, bShadow);
		}
	}

	const float Half = Layout.Half;
	NavInvoker->SetGenerationRadii((Half + 10.f) * 150.f, (Half + 10.f) * 200.f);
}

void ABSArenaActor::BuildMarkers()
{
	auto Arrow = [this](const FName& Name, const FTransform& Xf, const FColor& Color)
	{
		UArrowComponent* A = NewObject<UArrowComponent>(this, MakeUniqueObjectName(this, UArrowComponent::StaticClass(), Name));
		A->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		A->SetupAttachment(Root);
		A->SetRelativeTransform(Xf);
		A->SetArrowColor(Color);
		A->ArrowSize = 2.f;
		A->SetHiddenInGame(true);
		A->SetCanEverAffectNavigation(false);
		A->RegisterComponent();
		Keep(A);
	};
	for (const FVector& G : GetGatePoints())
	{
		// flèche tournée vers le centre de la cour
		Arrow(TEXT("Apparition"), FTransform((-G).GetSafeNormal2D().Rotation(), G + FVector(0, 0, 20.f)), FColor(170, 90, 255));
	}
	Arrow(TEXT("DepartHeros"), GetHeroStart(), FColor(80, 200, 255));
	Arrow(TEXT("PorteBoss"), GetBossDoor(), FColor(255, 110, 30));
}

TArray<FVector> ABSArenaActor::GetGatePoints() const
{
	TArray<FVector> Out;
	for (const FVector2D& G : Layout.GatePoints)
	{
		Out.Add(GetActorTransform().TransformPosition(BSArenaSpace::GroundToUnreal(G)));
	}
	return Out;
}

FTransform ABSArenaActor::GetHeroStart() const
{
	// face au nord (+X) : le haut-fourneau et la porte de forge sont devant le héros
	return FTransform(FRotator::ZeroRotator, BSArenaSpace::GroundToUnreal(Layout.HeroStart)) * GetActorTransform();
}

FTransform ABSArenaActor::GetBossDoor() const
{
	if (Layout.BossDoorSide < 0)
	{
		return GetActorTransform();
	}
	const float X = -Layout.Half + Layout.BayWidth() * (Layout.BossDoorBay + 0.5f);
	const FVector Sill = BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(Layout.BossDoorSide, Layout.Half, FVector(X, 0.f, 0.f)));
	return FTransform((-Sill).GetSafeNormal2D().Rotation(), Sill) * GetActorTransform();
}
