// Effets de l'Astrarique : reprise de boss_guard_shell.gd et des visuels d'astrarique.gd et boss_zones.gd, en volume et
// sans cercle plat net au sol (règle « sol sans cercles », 2026-12-10).
// Les tailles qui disent où ça frappe viennent de bosses.json ; les constantes ci-dessous ne règlent que l'allure.

#include "Bosses/Astrarique/BSAstrariqueVisuals.h"

#include "BestSlayer.h"
#include "Bosses/Astrarique/BSAstrarique.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

#include <initializer_list>

namespace
{
	/** Côté des formes de base du moteur (/Engine/BasicShapes). */
	constexpr float AstraShapeCm = 100.f;
	/** Part de blanc du cœur des lueurs et du bord des quartiers. */
	constexpr float AstraPaleShare = 0.55f;
	constexpr float AstraRimShare = 0.2f;
	/** Coque : la surbrillance multiplie déjà par 4 (Gain de M_TelegraphOverlay) ; ramenée au dosage du jeu Godot. */
	constexpr float AstraShellGain = 1.f;
	/** Coque : part de l'éclat (ouverture, coup encaissé) dans la lumière. */
	constexpr float AstraShellFlash = 1.5f;

	/** Coque : gonflement à l'ouverture (part de sa taille, s), maille d'hexagones (colonnes, rangées, °/s). */
	constexpr float AstraShellSwell = 0.35f;
	constexpr float AstraShellSwellS = 0.25f;
	/** Changement de phase : elle enfle puis se referme (part de sa taille, s). */
	constexpr float AstraPhaseSwell = 0.3f;
	constexpr float AstraPhaseSwellS = 0.45f;
	constexpr int32 AstraLatticeCols = 12;
	constexpr int32 AstraLatticeRows = 8;
	constexpr float AstraLatticeTurnDeg = 9.f;

	/** Halos sur la pierre : lueur de face faible, tout sur le pourtour (sinon la lune devient une boule violette). */
	constexpr float AstraHaloGain = 1.f;
	/** Orbites : halo un peu plus grand que la lune ; traînée courte (diamètres), pour laisser voir les passages ; extinction (s). */
	constexpr float AstraMoonHalo = 1.14f;
	constexpr float AstraMoonTailLength = 1.5f;
	constexpr int32 AstraMoonTailSteps = 6;
	/** Bandes au sol : retrait maximal de leur bord cassé (cm), hauteur de leurs éclats. */
	constexpr float AstraBandInsetCm = 10.f;
	constexpr float AstraBandSpikeCm = 38.f;
	/** Part du liseré laissée vide : des plaques séparées, jamais un cercle net. */
	constexpr float AstraBandRimGap = 0.42f;
	/** Lueur des lunes et du poids en course : le cœur reste de la pierre sombre. */
	constexpr float AstraMoonGlow = 1.5f;
	constexpr float AstraWeightGlowLow = 0.4f;
	constexpr float AstraWeightGlowHigh = 1.1f;
	constexpr float AstraMoonTailGlow = 0.9f;
	constexpr float AstraMoonFadeS = 0.25f;

	/** Pendule : rayon du poids de repli (astrarique.gd > _spawn_weight), hauteur d'accroche du fil, entrée et sortie (s). */
	constexpr float AstraWeightRadiusCm = 110.f;
	constexpr float AstraCordHeightCm = 1800.f;
	/** Au-dessus de cette hauteur (cm), le poids revient sans frapper : sa lueur s'éteint. */
	constexpr float AstraWeightSafeCm = 280.f;
	constexpr float AstraWeightFadeS = 0.16f;

	/** Alignement : colonnes des marques, fil de visée et hauteur du laser (cm), ouverture et fermeture (s). */
	constexpr float AstraPillarCm = 900.f;
	constexpr float AstraPillarRadiusCm = 9.f;
	/** Lunes, colonnes et rayon s'effacent contre l'objectif : tout à fait à moins de AstraLensNearCm, pleins AstraLensFadeCm plus loin. */
	constexpr float AstraLensNearCm = 90.f;
	constexpr float AstraLensFadeCm = 180.f;
	constexpr float AstraPillarGrowS = 0.12f;
	constexpr float AstraThreadRadiusCm = 5.f;
	constexpr float AstraBeamHeightCm = 110.f;
	constexpr float AstraBeamOpenS = 0.06f;
	constexpr float AstraBeamCloseS = 0.2f;

	/** Cadran : plaques du bord, retrait maximal, éclats dressés, extinction après la détonation. */
	constexpr float AstraDialPlateRad = 0.07f;
	constexpr float AstraDialInset = 0.03f;
	constexpr float AstraDialBandCm = 22.f;
	constexpr float AstraDialSpikeCm = 85.f;
	/** Éclats des arêtes, rentrés dans le quartier menacé ; éclats semés dans le quartier. */
	constexpr float AstraDialEdgeInsetCm = 45.f;
	constexpr int32 AstraDialSown = 34;
	constexpr float AstraDialFadeS = 0.15f;
	constexpr float AstraDialLiftCm = 8.f;
	constexpr float AstraDialBlastS = 0.4f;
	constexpr float AstraDialBlastRise = 4.f;

	/** Débris : places (pierres, braises). */
	constexpr int32 AstraRubblePlaces = 150;
	constexpr int32 AstraEmberPlaces = 90;

	/** Lumière des chocs : intensité (candelas), portée (cm), durée (s). */
	constexpr float AstraStrobeCd = 90.f;
	constexpr float AstraStrobeRangeCm = 1800.f;
	constexpr float AstraStrobeS = 0.28f;

	float AstraEase(float U)
	{
		const float C = FMath::Clamp(U, 0.f, 1.f);
		return C * C * (3.f - 2.f * C);
	}

	/** Lumière d'un matériau de lueur ; nul si le matériau n'est pas encore créé. */
	void AstraLit(UMaterialInstanceDynamic* Material, float Intensity)
	{
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Intensity"), Intensity);
		}
	}

	/** Maillage additif visible des deux côtés : chaque triangle est doublé, normale retournée ; l'ordre des sommets suit la normale. */
	struct FAstraMesh
	{
		TArray<FVector> Points;
		TArray<int32> Indices;
		TArray<FVector> Normals;

		void Triangle(const FVector& A, const FVector& B, const FVector& C, const FVector& Normal, bool bFlat)
		{
			const FVector Back = bFlat ? Normal : -Normal;
			// Unreal montre la face dont les sommets tournent dans le sens horaire : (C - A) x (B - A) sort vers l'œil.
			const bool bTurned = FVector::DotProduct(FVector::CrossProduct(C - A, B - A), Normal) < 0.f;
			const FVector& Second = bTurned ? C : B;
			const FVector& Third = bTurned ? B : C;
			const int32 First = Points.Num();
			for (const FVector& P : {A, Second, Third}) { Points.Add(P); Normals.Add(Normal); }
			for (const FVector& P : {A, Third, Second}) { Points.Add(P); Normals.Add(Back); }
			for (int32 i = 0; i < 6; ++i) { Indices.Add(First + i); }
		}

		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D)
		{
			Triangle(A, B, C, FVector::UpVector, true);
			Triangle(A, C, D, FVector::UpVector, true);
		}

		/** Gerbe de cristaux semée entre A et B : trois aiguilles étroites à facettes, inégales, écartées. Jamais une plaque dressée. */
		void Spike(const FVector& A, const FVector& B, float HeightCm, float Lean)
		{
			const FVector Along = B - A;
			const FVector Way = Along.GetSafeNormal();
			const FVector Across(-Way.Y, Way.X, 0.f);
			const float Half = FMath::Clamp(static_cast<float>(Along.Size()) * 0.09f, 2.f, 6.f);
			for (int32 i = 0; i < 3; ++i)
			{
				const float Luck = FMath::Frac(Lean * 7.31f + 0.37f * static_cast<float>(i));
				const float Size = i == 1 ? 1.f : 0.35f + 0.4f * Luck;
				const FVector Foot = A + Along * (0.2f + 0.3f * static_cast<float>(i) + 0.12f * (Luck - 0.5f)) + Across * (Half * 3.f * (Luck - 0.5f));
				const FVector Tip = Foot + (Way * (Lean - 0.5f) + Across * (Luck - 0.5f)) * (HeightCm * Size * 0.55f) + FVector(0.f, 0.f, HeightCm * Size);
				const FVector P[3] = {Foot + Way * (Half * Size), Foot + (Across * 0.87f - Way * 0.5f) * (Half * Size), Foot - (Across * 0.87f + Way * 0.5f) * (Half * Size)};
				for (int32 k = 0; k < 3; ++k)
				{
					const FVector Middle = (P[k] + P[(k + 1) % 3]) * 0.5f - Foot;
					Triangle(P[k], P[(k + 1) % 3], Tip, Middle.GetSafeNormal(), true);
				}
			}
		}

		/** Voile d'un quartier en plaques disjointes, plus serrées vers le bord : le sol reste visible entre elles. */
		void Cracked(const FVector& A, const FVector& B, float RadiusCm, int32 Seed)
		{
			constexpr int32 Rows = 10;
			for (int32 i = 1; i < Rows; ++i)
			{
				const float K = static_cast<float>(i) / static_cast<float>(Rows);
				if (BSAstrariqueMath::VisualHash(Seed * 13 + i) > 0.35f + 0.6f * K) { continue; }
				const float R0 = RadiusCm * (K + 0.02f * BSAstrariqueMath::VisualHash(Seed * 17 + i));
				const float R1 = RadiusCm * (K + 1.f / static_cast<float>(Rows) - 0.03f * BSAstrariqueMath::VisualHash(Seed * 19 + i));
				const float S0 = 0.04f + 0.16f * BSAstrariqueMath::VisualHash(Seed * 23 + i), S1 = 0.96f - 0.16f * BSAstrariqueMath::VisualHash(Seed * 29 + i);
				Quad(FMath::Lerp(A, B, S0) * R0, FMath::Lerp(A, B, S0 * 0.4f) * R1, FMath::Lerp(A, B, S1) * R1, FMath::Lerp(A, B, S1 * 0.92f) * R0);
			}
		}

		/** Tétraèdre à facettes. */
		void Chunk(const FVector& At, const FQuat& Turn, float SizeCm)
		{
			const FVector P[4] = {At + Turn.RotateVector(FVector(0.62f, 0.f, -0.33f)) * SizeCm, At + Turn.RotateVector(FVector(-0.31f, 0.54f, -0.33f)) * SizeCm,
				At + Turn.RotateVector(FVector(-0.31f, -0.54f, -0.33f)) * SizeCm, At + Turn.RotateVector(FVector(0.1f, 0.f, 0.75f)) * SizeCm};
			const int32 Faces[4][3] = {{0, 1, 2}, {0, 1, 3}, {1, 2, 3}, {2, 0, 3}};
			for (const int32 (&Face)[3] : Faces)
			{
				const FVector Middle = (P[Face[0]] + P[Face[1]] + P[Face[2]]) / 3.f;
				Triangle(P[Face[0]], P[Face[1]], P[Face[2]], (Middle - At).GetSafeNormal(), true);
			}
		}

		/** Même nombre de sommets qu'à la création : seules les positions changent, le rendu n'est pas recréé. */
		void Refresh(UProceduralMeshComponent* Target, int32 Section) const
		{
			Target->UpdateMeshSection(Section, Points, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
		}

		void Send(UProceduralMeshComponent* Target, int32 Section, UMaterialInterface* Material) const
		{
			TArray<FVector2D> Uvs;
			Uvs.SetNumZeroed(Points.Num());
			Target->CreateMeshSection(Section, Points, Indices, Normals, Uvs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			Target->SetMaterial(Section, Material);
		}
	};
}

UBSAstrariqueVisuals::UBSAstrariqueVisuals()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // après le pas du boss : jamais une image de retard
}

// --- Mise en place --------------------------------------------------------------------------------------------------

UMaterialInstanceDynamic* UBSAstrariqueVisuals::MakeGlow(UMaterialInterface* Parent, const FLinearColor& Color, float Gain) const
{
	if (!Parent)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, GetOwner());
	Mid->SetVectorParameterValue(TEXT("Color"), Color);
	Mid->SetScalarParameterValue(TEXT("Intensity"), 0.f);
	if (Gain > 0.f)
	{
		Mid->SetScalarParameterValue(TEXT("Gain"), Gain);
	}
	return Mid;
}

UProceduralMeshComponent* UBSAstrariqueVisuals::MakeSculpt()
{
	UProceduralMeshComponent* Sculpt = NewObject<UProceduralMeshComponent>(GetOwner());
	Sculpt->SetupAttachment(this);
	Sculpt->SetUsingAbsoluteLocation(true);
	Sculpt->SetUsingAbsoluteRotation(true);
	Sculpt->SetUsingAbsoluteScale(true);
	Sculpt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sculpt->SetGenerateOverlapEvents(false);
	Sculpt->SetCanEverAffectNavigation(false);
	Sculpt->SetCastShadow(false);
	Sculpt->SetVisibility(false);
	Sculpt->RegisterComponent();
	return Sculpt;
}

UStaticMeshComponent* UBSAstrariqueVisuals::MakeShape(UStaticMesh* Mesh, UMaterialInterface* Material)
{
	// Sans son matériau de lueur, la forme resterait un damier gris : on ne la montre pas.
	if (!Mesh || !Material)
	{
		return nullptr;
	}
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(GetOwner());
	Shape->SetupAttachment(this);
	Shape->SetUsingAbsoluteLocation(true);
	Shape->SetUsingAbsoluteRotation(true);
	Shape->SetUsingAbsoluteScale(true);
	Shape->SetStaticMesh(Mesh);
	Shape->SetMaterial(0, Material);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetGenerateOverlapEvents(false);
	Shape->SetCanEverAffectNavigation(false);
	Shape->SetCastShadow(false);
	Shape->SetVisibility(false);
	Shape->RegisterComponent();
	return Shape;
}

void UBSAstrariqueVisuals::PlaceShape(UStaticMeshComponent* Shape, const FVector& At, const FRotator& Rotation, const FVector& SizeCm) const
{
	if (!Shape)
	{
		return;
	}
	const bool bShown = SizeCm.GetMin() > 0.5;
	Shape->SetVisibility(bShown);
	if (bShown)
	{
		Shape->SetWorldTransform(FTransform(Rotation, At, SizeCm / AstraShapeCm));
	}
}

float UBSAstrariqueVisuals::LensRoom(const FVector& From, const FVector& To, float RadiusCm) const
{
	const UWorld* World = GetWorld();
	const APlayerController* Seer = World ? World->GetFirstPlayerController() : nullptr;
	if (!Seer || !Seer->PlayerCameraManager) { return 1.f; }
	const FVector Eye = Seer->PlayerCameraManager->GetCameraLocation();
	const FVector Way = To - From;
	const double Length = FMath::Max(Way.Size(), 0.01);
	const double Along = FMath::Clamp(FVector::DotProduct(Eye - From, Way) / Length, 0.0, Length);
	const float Away = static_cast<float>(FVector::Dist(Eye, From + Way * (Along / Length))) - RadiusCm;
	return FMath::SmoothStep(0.f, 1.f, FMath::Clamp((Away - AstraLensNearCm) / AstraLensFadeCm, 0.f, 1.f));
}

void UBSAstrariqueVisuals::PlaceRod(UStaticMeshComponent* Rod, const FVector& From, const FVector& To, float RadiusCm) const
{
	const FVector Along = To - From;
	const float LengthCm = static_cast<float>(Along.Size());
	const FRotator Rotation = LengthCm > 1.f ? FRotationMatrix::MakeFromZ(Along).Rotator() : FRotator::ZeroRotator;
	PlaceShape(Rod, From + Along * 0.5f, Rotation, FVector(RadiusCm * 2.f, RadiusCm * 2.f, LengthCm));
}

void UBSAstrariqueVisuals::Begin(ABSAstrarique& InBoss)
{
	Boss = &InBoss;
	OmenMode = static_cast<int32>(BSVfxDanger::Mode());
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}
	SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	RodMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	GlowParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Play/M_Orb.M_Orb"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	RimParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Play/M_TelegraphOverlay.M_TelegraphOverlay"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!GlowParent || !RimParent)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : matériaux des effets absents (unreal/tools/setup_play_materials.py)"), *GetNameSafe(GetOwner()));
	}
	const FLinearColor Violet = BSVfxDanger::Seen(InBoss.GetAstralColor());
	const FLinearColor Pale = FMath::Lerp(Violet, FLinearColor::White, AstraPaleShare);

	// Pierre des lunes et du poids de repli : presque noire, le violet n'est que sur le pourtour.
	if (UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		StoneMaterial = UMaterialInstanceDynamic::Create(Stone, GetOwner());
		StoneMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.017f, 0.032f));
		// Débris : plus clairs que le sol sombre de l'arène, sinon la gerbe ne se voit pas.
		RubbleMaterial = UMaterialInstanceDynamic::Create(Stone, GetOwner());
		RubbleMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.13f, 0.115f, 0.16f));
	}

	// Coque
	const FBSBossData Data = InBoss.GetBossData();
	ShellSizeCm = FVector(BSUnits::Meters(Data.GetNumber(TEXT("guard.shell_size_0"), 5.8f)),
		BSUnits::Meters(Data.GetNumber(TEXT("guard.shell_size_2"), 5.8f)), BSUnits::Meters(Data.GetNumber(TEXT("guard.shell_size_1"), 7.f)));
	ShellHeightCm = BSUnits::Meters(Data.GetNumber(TEXT("guard.shell_y"), 2.9f));
	ShellEnergy = Data.GetNumber(TEXT("guard.shell_energy"), 1.2f);
	Shell.FadeS = Data.GetNumber(TEXT("guard.shell_fade_s"), 0.25f);
	Shell.HitFlashS = Data.GetNumber(TEXT("guard.shell_hit_flash_s"), 0.3f);
	Shell.OpenBurst = Data.GetNumber(TEXT("guard.open_burst"), 1.6f);
	LastHealth = InBoss.GetHealth();
	ShellMaterial = MakeGlow(RimParent, InBoss.GetAstralData().ShellColor, AstraShellGain);
	ShellShape = MakeShape(SphereMesh, ShellMaterial);
	LatticeMaterial = MakeGlow(GlowParent, InBoss.GetAstralData().ShellColor);
	ShellLattice = MakeSculpt();
	BuildShellLattice();

	// Lunes : créées à la demande (17 au plus en phase 2), matériaux partagés
	MoonHaloMaterial = MakeGlow(RimParent, Violet, AstraHaloGain);
	MoonTailMaterial = MakeGlow(GlowParent, Violet);
	BandVeilMaterial = MakeGlow(GlowParent, Violet);
	BandRimMaterial = MakeGlow(GlowParent, Violet);
	OrbitBands = MakeSculpt();

	// Poids : modèle du jeu (props > weight), sinon une sphère de pierre
	UStaticMesh* WeightMesh = nullptr;
	if (const FString* Path = Data.Props.Find(TEXT("weight")); Path && !Path->IsEmpty())
	{
		WeightMesh = LoadObject<UStaticMesh>(nullptr, **Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	bWeightIsProp = WeightMesh != nullptr;
	WeightShape = bWeightIsProp ? MakeShape(WeightMesh, WeightMesh->GetMaterial(0)) : MakeShape(SphereMesh, StoneMaterial);
	if (WeightShape)
	{
		WeightShape->EmptyOverrideMaterials();
		if (!bWeightIsProp)
		{
			WeightShape->SetMaterial(0, StoneMaterial);
		}
		WeightShape->SetCastShadow(true); // son ombre au sol dit où il passe
	}
	WeightGlow = MakeGlow(RimParent, Violet, AstraHaloGain);
	WeightHalo = MakeShape(SphereMesh, WeightGlow);
	WeightCord = MakeShape(RodMesh, WeightGlow);
	WeightCordTop = MakeShape(RodMesh, WeightGlow);

	// Laser
	PillarMaterial = MakeGlow(GlowParent, Violet);
	BeamCoreMaterial = MakeGlow(GlowParent, Pale);
	BeamSheathMaterial = MakeGlow(RimParent, Violet);
	AimThread = MakeShape(RodMesh, PillarMaterial);
	BeamCore = MakeShape(RodMesh, BeamCoreMaterial);
	BeamSheath = MakeShape(RodMesh, BeamSheathMaterial);
	for (int32 i = 0; i < 2; ++i)
	{
		BeamEnds.Add(MakeShape(SphereMesh, BeamCoreMaterial));
	}

	// Quartiers du Cadran : deux étapes
	for (int32 Stage = 0; Stage < 2; ++Stage)
	{
		DialVeils.Add(MakeGlow(GlowParent, Violet));
		DialRims.Add(MakeGlow(GlowParent, FMath::Lerp(Violet, FLinearColor::White, AstraRimShare)));
		DialBodies.Add(MakeSculpt());
		DialFronts.Add(MakeSculpt());
	}

	// Débris
	Rubble.Reserve(AstraRubblePlaces);
	Embers.Reserve(AstraEmberPlaces);
	EmberMaterial = MakeGlow(GlowParent, Pale);
	AstraLit(EmberMaterial, 14.f);
	DebrisSculpt = MakeSculpt();

	StrikeLight = NewObject<UPointLightComponent>(GetOwner());
	StrikeLight->SetupAttachment(this);
	StrikeLight->SetUsingAbsoluteLocation(true);
	StrikeLight->SetIntensityUnits(ELightUnits::Candelas);
	StrikeLight->SetIntensity(0.f);
	StrikeLight->SetLightColor(Violet);
	StrikeLight->SetAttenuationRadius(AstraStrobeRangeCm);
	StrikeLight->SetCastShadows(false);
	StrikeLight->SetVisibility(false);
	StrikeLight->RegisterComponent();
}

void UBSAstrariqueVisuals::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Boss.IsValid() || !StrikeLight)
	{
		return;
	}
	if (!bShowEffects)
	{
		TArray<USceneComponent*> Children;
		GetChildrenComponents(true, Children);
		for (USceneComponent* Child : Children)
		{
			Child->SetVisibility(false);
		}
		return;
	}
	TintOmens();
	TickShell(DeltaTime);
	TickMoons(DeltaTime);
	TickWeight(DeltaTime);
	TickAlignment(DeltaTime);
	TickDial(DeltaTime);
	TickDebris(DeltaTime);
	TickLight(DeltaTime);
}

void UBSAstrariqueVisuals::TintOmens()
{
	if (OmenMode == static_cast<int32>(BSVfxDanger::Mode()))
	{
		return;
	}
	OmenMode = static_cast<int32>(BSVfxDanger::Mode());
	const FLinearColor Violet = BSVfxDanger::Seen(Boss->GetAstralColor());
	const auto Paint = [&Violet](UMaterialInstanceDynamic* Mid, float White)
	{
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Violet, FLinearColor::White, White));
		}
	};
	for (UMaterialInstanceDynamic* Mid : {MoonHaloMaterial.Get(), MoonTailMaterial.Get(), BandVeilMaterial.Get(), BandRimMaterial.Get(), WeightGlow.Get(),
		PillarMaterial.Get(), BeamSheathMaterial.Get()})
	{
		Paint(Mid, 0.f);
	}
	Paint(BeamCoreMaterial, AstraPaleShare);
	Paint(EmberMaterial, AstraPaleShare);
	for (UMaterialInstanceDynamic* Mid : DialVeils) { Paint(Mid, 0.f); }
	for (UMaterialInstanceDynamic* Mid : DialRims) { Paint(Mid, AstraRimShare); }
	StrikeLight->SetLightColor(Violet);
}

void UBSAstrariqueVisuals::Strobe(const FVector& At, float Candelas)
{
	StrobeCandelas = FMath::Max(StrobeCandelas, Candelas);
	if (StrikeLight)
	{
		StrikeLight->SetWorldLocation(At);
	}
}

void UBSAstrariqueVisuals::TickLight(float Dt)
{
	StrobeCandelas = FMath::Max(StrobeCandelas - AstraStrobeCd * Dt / AstraStrobeS, 0.f);
	StrikeLight->SetVisibility(StrobeCandelas > 0.f);
	StrikeLight->SetIntensity(StrobeCandelas);
}

// --- Coque de garde -------------------------------------------------------------------------------------------------

void UBSAstrariqueVisuals::TickShell(float Dt)
{
	const float Health = Boss->GetHealth();
	const bool bHit = Health < LastHealth - 0.001f;
	LastHealth = Health;
	const float FlashBefore = Shell.Flash;
	Shell.Tick(Boss->IsGuardClosed(), Boss->GetBossState() == EBSBossState::Intro, Boss->IsDead(), bHit, Dt);
	const FVector At = FVector(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Boss->GetGroundZ() + ShellHeightCm);
	if (Shell.Flash > 1.f && FlashBefore <= 1.f)
	{
		Strobe(At, AstraStrobeCd); // elle s'ouvre : le sol s'éclaire, c'est le moment de frapper
	}
	// Ouverture : la coque éclate vers l'extérieur en s'effaçant, au lieu de s'éteindre sur place.
	ShellOpenAge = Boss->IsGuardClosed() ? 0.f : ShellOpenAge + Dt;
	PhaseSwell = FMath::Max(PhaseSwell - Dt / AstraPhaseSwellS, 0.f);
	const float Swell = 1.f + AstraShellSwell * AstraEase(ShellOpenAge / AstraShellSwellS) + AstraPhaseSwell * FMath::Sin(UE_PI * PhaseSwell);
	const float Shown = Shell.ShownAlpha();
	const FVector Size = Shell.IsVisible() ? ShellSizeCm * Swell : FVector::ZeroVector;
	AstraLit(ShellMaterial, ShellEnergy * Shown * (1.f + AstraShellFlash * Shell.Flash));
	PlaceShape(ShellShape, At, FRotator::ZeroRotator, Size);
	// Maille d'hexagones : discrète fermée, elle flambe à chaque coup encaissé.
	ShellYaw += AstraLatticeTurnDeg * Dt;
	AstraLit(LatticeMaterial, ShellEnergy * Shown * (0.35f + 3.f * Shell.Flash));
	ShellLattice->SetVisibility(Shell.IsVisible() && LatticeMaterial != nullptr);
	ShellLattice->SetWorldTransform(FTransform(FRotator(0.f, ShellYaw, 0.f), At, Size * 0.5f));
}

bool UBSAstrariqueVisuals::DrawsOrbitBands() const
{
	return bShowEffects && BandVeilMaterial && BandRimMaterial;
}

// --- Orbites --------------------------------------------------------------------------------------------------------

void UBSAstrariqueVisuals::BuildShellLattice()
{
	if (!LatticeMaterial)
	{
		return;
	}
	// Hexagones tracés sur la sphère unité (longitude, latitude), sans les pôles ; chaque cellule porte trois de ses arêtes.
	FAstraMesh Lattice;
	const float CellU = UE_TWO_PI / static_cast<float>(AstraLatticeCols);
	const float CellV = UE_PI * 0.78f / static_cast<float>(AstraLatticeRows);
	const auto OnSphere = [](float U, float V)
	{
		return FVector(FMath::Cos(V) * FMath::Cos(U), FMath::Cos(V) * FMath::Sin(U), FMath::Sin(V));
	};
	for (int32 Row = 0; Row < AstraLatticeRows; ++Row)
	{
		for (int32 Col = 0; Col < AstraLatticeCols; ++Col)
		{
			const float U = CellU * (static_cast<float>(Col) + (Row % 2 == 0 ? 0.f : 0.5f));
			const float V = CellV * (static_cast<float>(Row) - static_cast<float>(AstraLatticeRows - 1) * 0.5f);
			const FVector Corners[4] = {OnSphere(U - CellU * 0.5f, V + CellV * 0.33f), OnSphere(U, V + CellV * 0.67f),
				OnSphere(U + CellU * 0.5f, V + CellV * 0.33f), OnSphere(U + CellU * 0.5f, V - CellV * 0.33f)};
			for (int32 i = 0; i < 3; ++i)
			{
				const FVector A = Corners[i];
				const FVector B = Corners[i + 1];
				const FVector Side = FVector::CrossProduct(B - A, A).GetSafeNormal() * 0.006f;
				Lattice.Triangle(A - Side, A + Side, B + Side, A, false);
				Lattice.Triangle(A - Side, B + Side, B - Side, B, false);
			}
		}
	}
	Lattice.Send(ShellLattice, 0, LatticeMaterial);
}

void UBSAstrariqueVisuals::BuildOrbitBands()
{
	const FBSAstrariqueOrbits& Orbits = Boss->GetOrbits();
	const float OrbCm = BSUnits::Meters(Boss->GetAttackValue(TEXT("orbits"), TEXT("orb_radius"), 0.7f));
	const float ReachCm = OrbCm + BSUnits::Meters(Boss->GetAttackValue(TEXT("orbits"), TEXT("hero_radius"), 0.5f));
	const float OrbZ = BSUnits::Meters(Boss->GetAttackValue(TEXT("orbits"), TEXT("orb_height"), 1.f));
	FAstraMesh Veil;
	FAstraMesh Rim;
	while (MoonTails.Num() < Orbits.Rings.Num())
	{
		MoonTails.Add(MakeSculpt());
	}
	TailSpeeds.Reset();
	for (int32 r = 0; r < Orbits.Rings.Num(); ++r)
	{
		const FBSAstrariqueRing& Ring = Orbits.Rings[r];
		TailSpeeds.Add(Ring.SpeedDeg);
		// Bande = ce que l'orbe touche vraiment (son rayon et celui du héros) : entre deux bandes, on est à l'abri.
		const int32 Plates = FMath::Max(FMath::CeilToInt(UE_TWO_PI * Ring.Radius / 75.f), 12);
		for (int32 i = 0; i < Plates; ++i)
		{
			const int32 Plate = r * 401 + i;
			const FVector A = BSAstrariqueMath::DirFromAngle(UE_TWO_PI * static_cast<float>(i) / static_cast<float>(Plates));
			const FVector B = BSAstrariqueMath::DirFromAngle(UE_TWO_PI * static_cast<float>(i + 1) / static_cast<float>(Plates));
			const float In = FMath::Max(Ring.Radius - ReachCm, 0.f) + AstraBandInsetCm * BSAstrariqueMath::VisualHash(Plate);
			const float Out = Ring.Radius + ReachCm - AstraBandInsetCm * BSAstrariqueMath::VisualHash(Plate + 17);
			// Dalles disjointes : le sol reste visible entre elles, jamais un aplat
			constexpr int32 Rows = 3;
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				const int32 Slab = Plate * 7 + Row;
				if (BSAstrariqueMath::VisualHash(Slab) < 0.3f) { continue; }
				const float R0 = FMath::Lerp(In, Out, (static_cast<float>(Row) + 0.05f + 0.1f * BSAstrariqueMath::VisualHash(Slab + 3)) / static_cast<float>(Rows));
				const float R1 = FMath::Lerp(In, Out, (static_cast<float>(Row) + 0.95f - 0.1f * BSAstrariqueMath::VisualHash(Slab + 11)) / static_cast<float>(Rows));
				const float S0 = 0.04f + 0.12f * BSAstrariqueMath::VisualHash(Slab + 19), S1 = 0.96f - 0.12f * BSAstrariqueMath::VisualHash(Slab + 23);
				Veil.Quad(FMath::Lerp(A, B, S0) * R0, FMath::Lerp(A, B, S0 * 0.5f) * R1, FMath::Lerp(A, B, S1) * R1, FMath::Lerp(A, B, S1 * 0.95f) * R0);
			}
			const float Band = 7.f + 9.f * BSAstrariqueMath::VisualHash(Plate + 29);
			if (BSAstrariqueMath::VisualHash(Plate + 67) > AstraBandRimGap)
			{
				Rim.Quad(A * In, A * (In + Band), B * (In + Band * 0.4f), B * In);
			}
			if (BSAstrariqueMath::VisualHash(Plate + 79) > AstraBandRimGap)
			{
				Rim.Quad(A * (Out - Band * 0.4f), A * Out, B * Out, B * (Out - Band));
			}
			if (i % 2 == 0)
			{
				const float Lean = BSAstrariqueMath::VisualHash(Plate + 41);
				Rim.Spike(A * (In + 14.f), B * (In + 14.f), AstraBandSpikeCm * (0.3f + Lean), Lean);
				Rim.Spike(A * (Out - 14.f), B * (Out - 14.f), AstraBandSpikeCm * (0.3f + BSAstrariqueMath::VisualHash(Plate + 53)), Lean);
			}
		}
		// Traînées courbées sur l'anneau, derrière chaque lune ; la sculpture tourne avec lui.
		FAstraMesh Tail;
		const float Back = Ring.SpeedDeg >= 0.f ? -1.f : 1.f;
		const float Arc = AstraMoonTailLength * OrbCm * 2.f / FMath::Max(Ring.Radius, 1.f);
		for (int32 o = FMath::Max(Ring.Gaps, 0); o < Ring.Count; ++o)
		{
			const float Slot = FBSAstrariqueOrbits::StartAngle + UE_TWO_PI * static_cast<float>(o) / static_cast<float>(Ring.Count);
			for (int32 i = 0; i < AstraMoonTailSteps; ++i)
			{
				const float K0 = static_cast<float>(i) / static_cast<float>(AstraMoonTailSteps);
				const float K1 = static_cast<float>(i + 1) / static_cast<float>(AstraMoonTailSteps);
				const FVector D0 = BSAstrariqueMath::DirFromAngle(Slot + Back * Arc * K0);
				const FVector D1 = BSAstrariqueMath::DirFromAngle(Slot + Back * Arc * K1);
				const float W0 = OrbCm * 0.8f * (1.f - K0);
				const float W1 = OrbCm * 0.8f * (1.f - K1);
				Tail.Quad(D0 * (Ring.Radius - W0), D0 * (Ring.Radius + W0), D1 * (Ring.Radius + W1), D1 * (Ring.Radius - W1));
				const FVector H0(0.f, 0.f, W0);
				const FVector H1(0.f, 0.f, W1);
				Tail.Triangle(D0 * Ring.Radius - H0, D0 * Ring.Radius + H0, D1 * Ring.Radius + H1, D0, false);
				Tail.Triangle(D0 * Ring.Radius - H0, D1 * Ring.Radius + H1, D1 * Ring.Radius - H1, D0, false);
			}
		}
		if (MoonTailMaterial)
		{
			Tail.Send(MoonTails[r], 0, MoonTailMaterial);
		}
		MoonTails[r]->SetWorldLocation(Orbits.Center + FVector(0.f, 0.f, OrbZ));
	}
	if (BandVeilMaterial && BandRimMaterial)
	{
		Veil.Send(OrbitBands, 0, BandVeilMaterial);
		Rim.Send(OrbitBands, 1, BandRimMaterial);
	}
	OrbitBands->SetWorldLocation(Orbits.Center + FVector(0.f, 0.f, AstraDialLiftCm));
}

void UBSAstrariqueVisuals::TickMoons(float Dt)
{
	const FBSAstrariqueOrbits& Orbits = Boss->GetOrbits();
	const float RadiusCm = BSUnits::Meters(Boss->GetAttackValue(TEXT("orbits"), TEXT("orb_radius"), 0.7f));
	const int32 Count = Orbits.Orbs.Num();
	const float Clock = Boss->GetOrbitClock();
	const bool bTurning = Count > 0 && Clock >= 0.f;
	if (Count > 0)
	{
		if (Moons.Num() != Count)
		{
			Moons.SetNum(Count);
			MoonRiseS = FMath::Max(-Clock, 0.1f);
			BuildOrbitBands();
		}
		MoonRise = AstraEase(1.f + FMath::Min(Clock, 0.f) / MoonRiseS);
		MoonGrow = MoonRise;
		for (int32 i = 0; i < Count; ++i)
		{
			Moons[i] = Boss->GetOrbLocation(i);
		}
	}
	else if (Moons.Num() > 0)
	{
		MoonGrow -= Dt / AstraMoonFadeS;
		if (MoonGrow <= 0.f)
		{
			Moons.Reset();
		}
	}
	while (MoonBodies.Num() < Moons.Num())
	{
		MoonBodies.Add(MakeShape(SphereMesh, StoneMaterial));
		MoonHalos.Add(MakeShape(SphereMesh, MoonHaloMaterial));
		if (UStaticMeshComponent* Body = MoonBodies.Last())
		{
			Body->SetCastShadow(true); // son ombre dit où elle passe
		}
	}
	// Bandes au sol : montent avec la préparation, s'effacent quand les lunes partent (elles disent alors le danger).
	BandGrow = Count > 0 && !bTurning ? 1.f : BSAstrariqueMath::Approach(BandGrow, 0.f, Dt, AstraMoonFadeS);
	AstraLit(BandVeilMaterial, (0.05f + 0.08f * MoonRise) * BandGrow);
	AstraLit(BandRimMaterial, (0.6f + 0.9f * MoonRise) * BandGrow);
	OrbitBands->SetVisibility(BandGrow > 0.f && BandVeilMaterial != nullptr);

	AstraLit(MoonHaloMaterial, AstraMoonGlow * FMath::Clamp(MoonGrow, 0.f, 1.f));
	// Traînées : pleines en rotation, elles s'effacent avec les lunes au lieu de disparaître d'un coup.
	if (bTurning)
	{
		TailClock = Clock;
	}
	TailGrow = bTurning ? 1.f : (Count > 0 ? 0.f : BSAstrariqueMath::Approach(TailGrow, 0.f, Dt, AstraMoonFadeS));
	AstraLit(MoonTailMaterial, AstraMoonTailGlow * TailGrow);
	for (int32 r = 0; r < MoonTails.Num(); ++r)
	{
		const bool bTail = TailGrow > 0.f && r < TailSpeeds.Num();
		MoonTails[r]->SetVisibility(bTail && MoonTailMaterial != nullptr);
		if (bTail)
		{
			MoonTails[r]->SetWorldRotation(FRotator(0.f, TailSpeeds[r] * TailClock, 0.f));
		}
	}
	for (int32 i = 0; i < MoonBodies.Num(); ++i)
	{
		const bool bShown = i < Moons.Num();
		const float Size = bShown ? RadiusCm * 2.f * FMath::Clamp(MoonGrow, 0.f, 1.f) : 0.f;
		const FVector At = bShown ? Moons[i] - FVector(0.f, 0.f, (1.f - MoonRise) * RadiusCm * 2.f) : FVector::ZeroVector;
		// Collée à l'objectif, la lune se retire : elle bouchait le bas de l'écran, barre de vie comprise
		const float Room = LensRoom(At, At, RadiusCm);
		PlaceShape(MoonBodies[i], At, FRotator::ZeroRotator, FVector(Size * Room));
		PlaceShape(MoonHalos[i], At, FRotator::ZeroRotator, FVector(Size * AstraMoonHalo * Room));
	}
}

// --- Pendule --------------------------------------------------------------------------------------------------------

void UBSAstrariqueVisuals::TickWeight(float Dt)
{
	FVector Now;
	const bool bOut = Boss->GetWeightLocation(Now);
	float Threat = 1.f;
	if (bOut)
	{
		if (WeightGrow <= 0.f)
		{
			WeightAt = Now;
		}
		// Il roule dans le sens de sa course.
		const FVector Step = Now - WeightAt;
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Step).GetSafeNormal();
		if (!Axis.IsNearlyZero())
		{
			WeightSpin = FQuat(Axis, static_cast<float>(Step.Size()) / AstraWeightRadiusCm * 0.35f) * WeightSpin;
			WeightSpin.Normalize();
		}
		WeightAt = Now;
		const FVector Anchor = Boss->GetWeightAnchor();
		WeightPivot = FVector(Anchor.X, Anchor.Y, Boss->GetAttackCenter().Z + AstraCordHeightCm);
		// Très haut entre deux lignes, il ne frappe pas : sa lueur s'éteint.
		Threat = 1.f - AstraEase((static_cast<float>(Now.Z - Boss->GetAttackCenter().Z) - AstraWeightSafeCm) / 150.f);
	}
	WeightGrow = BSAstrariqueMath::Approach(WeightGrow, bOut ? 1.f : 0.f, Dt, AstraWeightFadeS);
	const float Grow = AstraEase(WeightGrow);
	const float DiameterCm = AstraWeightRadiusCm * 2.f * Grow;
	// Le modèle est importé à sa taille réelle (échelle 1) ; la sphère du moteur est mise au diamètre voulu.
	PlaceShape(WeightShape, WeightAt, WeightSpin.Rotator(), bWeightIsProp ? FVector(AstraShapeCm * Grow) : FVector(DiameterCm));
	AstraLit(WeightGlow, Grow * (AstraWeightGlowLow + AstraWeightGlowHigh * Threat));
	PlaceShape(WeightHalo, WeightAt, FRotator::ZeroRotator, FVector(DiameterCm * 1.12f * (Threat > 0.05f ? 1.f : 0.f)));
	const FVector Knot = FMath::Lerp(WeightAt, WeightPivot, 0.55f);
	PlaceRod(WeightCord, WeightAt, Knot, 6.f * Grow);
	PlaceRod(WeightCordTop, Knot, WeightPivot, 2.f * Grow);
}

// --- Alignement -----------------------------------------------------------------------------------------------------

void UBSAstrariqueVisuals::TickAlignment(float Dt)
{
	const bool bBeam = Boss->IsBeamOn();
	const int32 Lit = Boss->GetMarksLit();
	while (Pillars.Num() < Lit)
	{
		Pillars.Add(MakeShape(RodMesh, PillarMaterial));
		Links.Add(MakeShape(RodMesh, PillarMaterial));
		PillarGrow.Add(0.f);
	}
	AstraLit(PillarMaterial, 3.f);
	const FVector Up(0.f, 0.f, 1.f);
	for (int32 i = 0; i < Pillars.Num(); ++i)
	{
		PillarGrow[i] = BSAstrariqueMath::Approach(PillarGrow[i], i < Lit ? 1.f : 0.f, Dt, AstraPillarGrowS);
		const FVector Foot = Boss->GetMarkLocation(i);
		// La lumière tombe du ciel : la colonne descend jusqu'à la marque.
		PlaceRod(Pillars[i], Foot + Up * (AstraPillarCm * (1.f - AstraEase(PillarGrow[i]))), Foot + Up * AstraPillarCm, AstraPillarRadiusCm * PillarGrow[i] * LensRoom(Foot, Foot + Up * AstraPillarCm, AstraPillarRadiusCm));
		const FVector Crown = FVector(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Boss->GetGroundZ() + ShellSizeCm.Z * 0.95f);
		const FVector Star = Foot + Up * AstraPillarCm;
		PlaceRod(Links[i], Crown, Crown + (Star - Crown) * AstraEase(PillarGrow[i]), AstraThreadRadiusCm * 0.7f * PillarGrow[i]);
	}

	const FVector Dir = Boss->GetAxisDirection();
	const FVector Start = Boss->GetAxisStart() + Up * AstraBeamHeightCm;
	const float LengthCm = BSUnits::Meters(Boss->GetAttackValue(TEXT("alignment"), TEXT("length"), 30.f));
	const float HalfWidthCm = BSUnits::Meters(Boss->GetAttackValue(TEXT("alignment"), TEXT("width"), 2.2f)) * 0.5f;
	const float Aim = Boss->GetCurrentAttack() == FName(TEXT("alignment")) && Lit > 0 ? BSAstrariqueMath::AlignLineProgress(Boss->GetWindupAmount()) : -1.f;
	// Fil de visée : il court d'un bout à l'autre de la droite et l'atteint juste avant le tir.
	PlaceRod(AimThread, Start, Start + Dir * (LengthCm * FMath::Max(Aim, 0.f)), Aim > 0.f ? AstraThreadRadiusCm : 0.f);

	if (bBeam && !bBeamWasOn)
	{
		BeamAge = 0.f;
		Strobe(Start + Dir * (LengthCm * 0.5f), AstraStrobeCd * 1.6f);
	}
	bBeamWasOn = bBeam;
	BeamAge += Dt;
	BeamFade = bBeam ? 1.f : FMath::Max(BeamFade - Dt / AstraBeamCloseS, 0.f);
	// La gaine tient la largeur EXACTE qui frappe ; seul le cœur, plus mince, claque au départ puis frémit.
	const float Open = FMath::Clamp(BeamAge / AstraBeamOpenS, 0.f, 1.f);
	const float Kick = 1.f + 0.8f * FMath::Clamp(1.f - (BeamAge - AstraBeamOpenS) / 0.12f, 0.f, 1.f);
	const float Shiver = 1.f + 0.05f * FMath::Sin(BeamAge * 70.f);
	const float Width = HalfWidthCm * Open * AstraEase(BeamFade);
	const float Seen = LensRoom(Start, Start + Dir * LengthCm, HalfWidthCm); // il garde sa largeur au loin, et s'ouvre devant l'objectif
	AstraLit(BeamCoreMaterial, 16.f * BeamFade);
	AstraLit(BeamSheathMaterial, 2.2f * BeamFade);
	PlaceRod(BeamCore, Start, Start + Dir * LengthCm, Width * 0.3f * Shiver * Kick * Seen);
	PlaceRod(BeamSheath, Start, Start + Dir * LengthCm, Width * Seen);
	BeamTearIn -= Dt;
	if (bBeam && BeamTearIn <= 0.f)
	{
		BeamTearIn = 0.07f;
		++BeamTears;
		if (ABSVfxWorld* Fx = ABSVfxWorld::Find(this))
		{
			Fx->Sustain(Boss->GetGroundZ(), [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::AstralBeam(Sim, Cfg, Start, Dir, LengthCm, HalfWidthCm, BeamTears); });
		}
	}
	// Un astre à chaque bout : le rayon va de l'un à l'autre, jamais de section nette dans le vide.
	for (int32 i = 0; i < BeamEnds.Num(); ++i)
	{
		PlaceShape(BeamEnds[i], Start + Dir * (LengthCm * static_cast<float>(i)), FRotator::ZeroRotator, FVector(Width * 1.5f * Shiver * LensRoom(Start + Dir * (LengthCm * static_cast<float>(i)), Start + Dir * (LengthCm * static_cast<float>(i)), Width)));
	}
}

// --- Cadran ---------------------------------------------------------------------------------------------------------

void UBSAstrariqueVisuals::BuildDialStage(int32 Stage, float RadiusCm)
{
	FAstraMesh Veil;
	FAstraMesh Rim;
	FAstraMesh Front;
	const int32 Sectors = Boss->GetDialSectors();
	const float Width = UE_TWO_PI / static_cast<float>(FMath::Max(Sectors, 1));
	const int32 Steps = FMath::Max(FMath::CeilToInt(Width / AstraDialPlateRad), 4);
	for (int32 s = 0; s < Sectors; ++s)
	{
		if (!BSAstrariqueMath::InDialStage(s, Stage))
		{
			continue;
		}
		const float From = Boss->GetDialStartAngle() + Width * static_cast<float>(s);
		for (int32 i = 0; i < Steps; ++i)
		{
			const int32 Plate = s * 97 + i;
			const FVector A = BSAstrariqueMath::DirFromAngle(From + Width * static_cast<float>(i) / static_cast<float>(Steps));
			const FVector B = BSAstrariqueMath::DirFromAngle(From + Width * static_cast<float>(i + 1) / static_cast<float>(Steps));
			// Bord en plaques cassées : chacune s'arrête à son propre rayon, jamais plus loin que la zone qui frappe.
			const float Edge = RadiusCm * BSAstrariqueMath::BrokenEdge(Plate, AstraDialInset);
			const float Band = AstraDialBandCm * (0.6f + BSAstrariqueMath::VisualHash(Plate + 31));
			Veil.Cracked(A, B, Edge, Plate);
			Rim.Quad(A * (Edge - Band), A * Edge, B * Edge, B * (Edge - Band));
			Rim.Spike(A * Edge, B * Edge, AstraDialSpikeCm * (0.25f + BSAstrariqueMath::VisualHash(Plate + 7)), BSAstrariqueMath::VisualHash(Plate + 13));
			// Front du télégraphe, dessiné au rayon plein puis réduit par l'échelle : un trait brisé, pas un arc net.
			const float Inner = Edge - Band * 1.6f;
			Front.Quad(A * Inner, A * (Edge - Band * 0.3f), B * Edge, B * (Inner + Band * 0.5f));
		}
		// Éclats semés dans le quartier : on voit de loin quel côté est dangereux.
		for (int32 i = 0; i < AstraDialSown; ++i)
		{
			const int32 Plate = s * 307 + i * 5;
			const float Angle = From + Width * (0.08f + 0.84f * BSAstrariqueMath::VisualHash(Plate));
			const float Ray = RadiusCm * (0.16f + 0.78f * FMath::Sqrt(BSAstrariqueMath::VisualHash(Plate + 1)));
			const FVector Spot = BSAstrariqueMath::DirFromAngle(Angle) * Ray;
			const FVector Along = BSAstrariqueMath::DirFromAngle(UE_TWO_PI * BSAstrariqueMath::VisualHash(Plate + 2)) * (22.f + 34.f * BSAstrariqueMath::VisualHash(Plate + 3));
			const FVector Across = FVector(-Along.Y, Along.X, 0.f) * 0.16f;
			Rim.Quad(Spot - Along, Spot - Across, Spot + Along, Spot + Across);
			Rim.Spike(Spot - Along * 0.5f, Spot + Along * 0.5f, AstraDialSpikeCm * (0.2f + 0.4f * BSAstrariqueMath::VisualHash(Plate + 4)), 0.5f);
		}
		// Les deux arêtes, rentrées dans le quartier menacé : le côté hérissé est celui qui frappe.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FVector Out = BSAstrariqueMath::DirFromAngle(From + (Side == 0 ? 0.f : Width));
			const FVector In = FVector(-Out.Y, Out.X, 0.f) * (Side == 0 ? 1.f : -1.f);
			const int32 Shards = FMath::Max(FMath::CeilToInt(RadiusCm / 90.f), 2);
			for (int32 i = 2; i < Shards; ++i)
			{
				const int32 Plate = s * 211 + Side * 53 + i;
				const FVector P0 = Out * (RadiusCm * static_cast<float>(i) / static_cast<float>(Shards));
				const FVector P1 = Out * (RadiusCm * (static_cast<float>(i) + 0.88f) / static_cast<float>(Shards));
				const FVector Shift = In * (AstraDialEdgeInsetCm * (0.7f + 0.6f * BSAstrariqueMath::VisualHash(Plate + 19)));
				const float Band = AstraDialBandCm * (0.5f + BSAstrariqueMath::VisualHash(Plate));
				Rim.Quad(P0, P1, P1 + In * Band * 0.4f, P0 + In * Band);
				Rim.Spike(P0 + Shift, P1 + Shift, AstraDialSpikeCm * (0.2f + BSAstrariqueMath::VisualHash(Plate + 5)), BSAstrariqueMath::VisualHash(Plate + 11));
			}
		}
	}
	Veil.Send(DialBodies[Stage], 0, DialVeils[Stage]);
	Rim.Send(DialBodies[Stage], 1, DialRims[Stage]);
	Front.Send(DialFronts[Stage], 0, DialRims[Stage]);
	const FVector At = Boss->GetAttackCenter() + FVector(0.f, 0.f, AstraDialLiftCm);
	DialBodies[Stage]->SetWorldLocation(At);
	DialFronts[Stage]->SetWorldLocation(At);
}

void UBSAstrariqueVisuals::BuildDial()
{
	const float RadiusCm = BSUnits::Meters(Boss->GetAttackValue(TEXT("dial"), TEXT("radius"), 14.f));
	for (int32 Stage = 0; Stage < 2; ++Stage)
	{
		DialBlastLeft[Stage] = 0.f;
		DialLevel[Stage] = 0.f;
		if (DialVeils[Stage] && DialRims[Stage])
		{
			BuildDialStage(Stage, RadiusCm);
		}
	}
}

void UBSAstrariqueVisuals::DialBlast(int32 Stage)
{
	if (!Boss.IsValid() || !StrikeLight || Stage < 0 || Stage > 1)
	{
		return;
	}
	DialBlastLeft[Stage] = 1.f;
	Strobe(Boss->GetAttackCenter() + FVector(0.f, 0.f, 250.f), AstraStrobeCd * 1.4f);
	// Gerbes dans les seuls quartiers qui frappent.
	const float RadiusCm = BSUnits::Meters(Boss->GetAttackValue(TEXT("dial"), TEXT("radius"), 14.f));
	const int32 Sectors = Boss->GetDialSectors();
	const float Width = UE_TWO_PI / static_cast<float>(FMath::Max(Sectors, 1));
	const int32 Spots = FMath::Max(24 / FMath::Max(Sectors / 2, 1), 4);
	for (int32 s = 0; s < Sectors; ++s)
	{
		if (!BSAstrariqueMath::InDialStage(s, Stage))
		{
			continue;
		}
		for (int32 i = 0; i < Spots; ++i)
		{
			const int32 Seed = DebrisSeed + s * 71 + i;
			const float Angle = Boss->GetDialStartAngle() + Width * (static_cast<float>(s) + 0.12f + 0.76f * BSAstrariqueMath::VisualHash(Seed));
			const float Ray = RadiusCm * (0.2f + 0.7f * FMath::Sqrt(BSAstrariqueMath::VisualHash(Seed + 9)));
			ThrowDebris(Boss->GetAttackCenter() + BSAstrariqueMath::DirFromAngle(Angle) * Ray, 1.2f, Seed);
		}
	}
}

void UBSAstrariqueVisuals::TickDial(float Dt)
{
	const int32 Stage = Boss->GetDialStage();
	if (Stage == 0 && (DialShown != 0 || !FMath::IsNearlyEqual(DialBuiltAngle, Boss->GetDialStartAngle())))
	{
		DialBuiltAngle = Boss->GetDialStartAngle();
		BuildDial();
	}
	DialShown = Stage;
	for (int32 s = 0; s < 2; ++s)
	{
		const bool bAnnounced = Stage == s;
		const float Blast = DialBlastLeft[s];
		DialBlastLeft[s] = FMath::Max(Blast - Dt / AstraDialBlastS, 0.f);
		DialLevel[s] = bAnnounced ? 1.f : BSAstrariqueMath::Approach(DialLevel[s], 0.f, Dt, AstraDialFadeS);
		const bool bShown = (DialLevel[s] > 0.f || Blast > 0.f) && DialVeils[s] && DialRims[s];
		DialBodies[s]->SetVisibility(bShown);
		const float Progress = Boss->GetDialProgress();
		DialFronts[s]->SetVisibility(bShown && bAnnounced && Progress > 0.02f);
		if (!bShown)
		{
			continue;
		}
		if (Blast > 0.f)
		{
			// Détonation : les éclats jaillissent, le voile flambe un instant puis tout s'éteint (jamais une flaque qui reste).
			const float Fade = Blast * Blast;
			AstraLit(DialVeils[s], 0.9f * Fade * Fade);
			AstraLit(DialRims[s], 6.f * Fade);
			DialBodies[s]->SetWorldScale3D(FVector(1.f, 1.f, 1.f + AstraDialBlastRise * (1.f - Fade)));
			continue;
		}
		// Annonce : voile qui dit le côté dangereux sans cacher le sol ni les ennemis, bord franc, qui monte vers le coup.
		// Interrompue (Étourdi, phase), elle s'éteint en un souffle à sa taille du moment.
		if (!bAnnounced)
		{
			AstraLit(DialVeils[s], 0.2f * DialLevel[s]);
			AstraLit(DialRims[s], 3.f * DialLevel[s]);
			continue;
		}
		const float Pulse = 0.85f + 0.15f * FMath::Sin(Progress * Progress * 40.f);
		AstraLit(DialVeils[s], 0.08f + 0.12f * Progress);
		AstraLit(DialRims[s], (0.8f + 1.2f * Progress) * Pulse);
		DialBodies[s]->SetWorldScale3D(FVector(1.f, 1.f, 0.35f + 0.65f * AstraEase(Progress)));
		DialFronts[s]->SetWorldScale3D(FVector(FMath::Max(Progress, 0.02f), FMath::Max(Progress, 0.02f), 1.f));
	}
}

// --- Débris, fissures, phase et mort --------------------------------------------------------------------------------

void UBSAstrariqueVisuals::ThrowDebris(const FVector& At, float Power, int32 Seed)
{
	for (int32 i = 0; i < 3; ++i)
	{
		Rubble.Throw(At, 520.f * Power, 26.f * Power, Seed * 13 + i);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		Embers.Throw(At, 700.f * Power, 9.f, Seed * 17 + i);
	}
}

void UBSAstrariqueVisuals::LineBlast(const FVector& From, const FVector& Dir, float LengthCm, float Power)
{
	if (!Boss.IsValid() || !StrikeLight)
	{
		return;
	}
	++DebrisSeed;
	const FVector Side(-Dir.Y, Dir.X, 0.f);
	const int32 Spots = FMath::Max(FMath::CeilToInt(LengthCm / 150.f), 2);
	for (int32 i = 0; i < Spots; ++i)
	{
		const int32 Seed = DebrisSeed * 131 + i;
		const float Along = LengthCm * (static_cast<float>(i) + BSAstrariqueMath::VisualHash(Seed)) / static_cast<float>(Spots);
		ThrowDebris(From + Dir * Along + Side * (60.f * (BSAstrariqueMath::VisualHash(Seed + 3) - 0.5f)), 0.85f * Power, Seed);
	}
	if (Power < 1.2f)
	{
		Strobe(From + Dir * (LengthCm * 0.5f) + FVector(0.f, 0.f, 150.f), AstraStrobeCd);
	}

	if (ABSVfxWorld* Fx = ABSVfxWorld::Find(this))
	{
		const FVector Ground(From.X, From.Y, Boss->GetAttackCenter().Z);
		Fx->Play(Ground, 1.6f, [&Ground, &Dir, LengthCm, Power](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::AstralLine(Sim, Cfg, Ground, Dir, LengthCm, Power); });
	}
}

void UBSAstrariqueVisuals::PhasePulse()
{
	if (!Boss.IsValid() || !StrikeLight)
	{
		return;
	}
	Shell.Flash = FMath::Max(Shell.Flash, Shell.OpenBurst);
	PhaseSwell = 1.f;
	Strobe(Boss->GetActorLocation(), AstraStrobeCd * 2.f);
	++DebrisSeed;
	const FVector Feet(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Boss->GetGroundZ());
	for (int32 i = 0; i < 18; ++i)
	{
		ThrowDebris(Feet + BSAstrariqueMath::DirFromAngle(UE_TWO_PI * static_cast<float>(i) / 18.f) * 260.f, 1.3f, DebrisSeed * 131 + i);
	}
}

void UBSAstrariqueVisuals::Shatter()
{
	if (!Boss.IsValid() || !StrikeLight)
	{
		return;
	}
	Strobe(Boss->GetActorLocation(), AstraStrobeCd * 3.f);
	++DebrisSeed;
	const FVector Feet(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Boss->GetGroundZ());
	for (int32 i = 0; i < 45; ++i)
	{
		const int32 Seed = DebrisSeed * 131 + i;
		const FVector Out = BSAstrariqueMath::DirFromAngle(UE_TWO_PI * BSAstrariqueMath::VisualHash(Seed)) * (180.f * BSAstrariqueMath::VisualHash(Seed + 1));
		ThrowDebris(Feet + Out + FVector(0.f, 0.f, ShellSizeCm.Z * 0.8f * BSAstrariqueMath::VisualHash(Seed + 2)), 1.5f, Seed);
	}
}

void UBSAstrariqueVisuals::DrawDebris(int32 Section, const FBSAstrariqueDebris& Source, UMaterialInterface* Material)
{
	if (!Material)
	{
		return;
	}
	FAstraMesh Chunks;
	const FVector Origin = DebrisSculpt->GetComponentLocation();
	for (int32 i = 0; i < Source.Pieces.Num(); ++i)
	{
		const FBSAstrariqueDebris::FPiece& Piece = Source.Pieces[i];
		// Un éclat éteint garde ses sommets, réduits à un point : le maillage ne change jamais de forme.
		const float SizeCm = FBSAstrariqueDebris::ShownSize(Piece);
		const FVector Axis = FVector(BSAstrariqueMath::DirFromAngle(static_cast<float>(i) * 2.4f) + FVector(0.f, 0.f, 0.4f)).GetSafeNormal();
		const FVector At = SizeCm > 0.f ? Piece.At - Origin + FVector(0.f, 0.f, SizeCm * 0.3f) : FVector::ZeroVector;
		Chunks.Chunk(At, FQuat(Axis, Piece.Turn), SizeCm);
	}
	if (DebrisSculpt->GetNumSections() > Section && DebrisSculpt->GetProcMeshSection(Section)->ProcVertexBuffer.Num() == Chunks.Points.Num())
	{
		Chunks.Refresh(DebrisSculpt, Section);
	}
	else
	{
		Chunks.Send(DebrisSculpt, Section, Material);
	}
}

void UBSAstrariqueVisuals::TickDebris(float Dt)
{
	const float Ground = Boss->GetGroundZ();
	if (Rubble.AnyAlive() || Embers.AnyAlive())
	{
		if (!DebrisSculpt->IsVisible())
		{
			DebrisSculpt->SetWorldLocation(FVector(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Ground));
			DebrisSculpt->SetVisibility(true);
		}
		Rubble.Tick(Dt, Ground);
		Embers.Tick(Dt, Ground);
		DrawDebris(0, Rubble, RubbleMaterial);
		DrawDebris(1, Embers, EmberMaterial);
	}
	else if (DebrisSculpt->IsVisible())
	{
		DebrisSculpt->SetVisibility(false);
	}
}
