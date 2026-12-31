#include "Progression/BSGroundPickup.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "BestSlayer.h"
#include "Progression/BSWallet.h"
#include "Vfx/BSVfxConfig.h"
#include "Vfx/BSVfxSim.h"
#include "Vfx/BSVfxWorld.h"

namespace BSGroundPickupDetail
{
	const TCHAR* LootPath = TEXT("/Game/BestSlayer/Materials/Play/M_Butin.M_Butin");
	const TCHAR* PlainPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	constexpr float HoverSpinDegPerS = 50.f;
	constexpr float PulledSpinDegPerS = 420.f;
	constexpr float HopCm = 9.f;
	constexpr float GrowPulseS = 0.2f;
	/** Jaillissement : distance au corps (cm), hauteur de départ et de tenue au-dessus du sol. */
	constexpr double PopCm = 75.0, BossPopCm = 230.0, PopFromCm = 45.0, PopToCm = 70.0, BossPopToCm = 150.0;
	/** Gerbe d'un boss : départs étalés sur ce temps. */
	constexpr float BossSpreadS = 0.45f;
	/** Traînée d'un objet en vol : rayon (part de sa taille), durée (s), lumière. */
	constexpr float TrailShare = 0.32f, TrailS = 0.13f, TrailEnergy = 1.1f;
	/** Clés de traînée réservées au butin. */
	constexpr int32 TrailKeys = 0x40000000;
	constexpr float GlintEveryS = 1.1f;
	/** Fin de vague : au-delà de NearCm, le départ attend selon la distance (cm/s), au plus WaveSpreadS. */
	constexpr double NearCm = 600.0;
	constexpr float WavePaceCm = 7000.f, WaveSpreadS = 0.35f;
	/** Retour au sol d'un objet dont le héros est tombé (1/s). */
	constexpr float RestPerS = 7.f;
	constexpr float VanishS = 0.3f;
	constexpr double ProbeUpCm = 100.0;
	constexpr double ProbeDownCm = 600.0;
}

ABSGroundPickup::ABSGroundPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Eclat"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
}

UMaterialInterface* ABSGroundPickup::MakePaint(UObject* Owner, const FBSPickupModel& Look, float LitPower, bool bAttracted)
{
	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, BSGroundPickupDetail::LootPath);
	if (!Parent)
	{
		static bool bSaid = false;
		if (!bSaid) { UE_LOG(LogBestSlayer, Warning, TEXT("Butin : M_Butin absente, matière simple. Relancer setup_play_materials.py.")); }
		bSaid = true;
	}
	if (!Parent) { Parent = LoadObject<UMaterialInterface>(nullptr, BSGroundPickupDetail::PlainPath); }
	if (!Parent) { return nullptr; }
	UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Parent, Owner);
	Made->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(FColor::FromHex(Look.Color)));
	Made->SetScalarParameterValue(TEXT("Metal"), Look.Metal);
	Made->SetScalarParameterValue(TEXT("Rough"), Look.Rough);
	Made->SetScalarParameterValue(TEXT("Glow"), bAttracted ? LitPower : Look.Idle);
	return Made;
}

void ABSGroundPickup::Build(const FBSPickupModel& InModel, const FBSPickupTuning& Tuning, UMaterialInterface* InRest, UMaterialInterface* InLit)
{
	Model = InModel;
	Rest = InRest;
	Lit = InLit;
	RevealDelay = Tuning.RevealDelay;
	RevealTime = Tuning.RevealTime;
	EarlyDelay = Tuning.EarlyDelay;
	BossDelay = Tuning.BossDelay;
	HoverCm = Tuning.Hover * 100.f;
	BobCm = Tuning.Bob * 100.f;
	// Un objet posé porte une ombre ; les éclats d'XP, nombreux et mobiles, s'en passent
	Mesh->SetCastShadow(Model.Shape != EBSPickupShape::Gem);
	// Décalage tiré de la position : deux objets voisins ne se ressemblent pas, sans toucher au hasard de la partie
	Home = GetActorLocation();
	Clock = FMath::Fmod(FMath::Abs(static_cast<float>(Home.X * 0.031 + Home.Y * 0.013)), UE_TWO_PI);
	Yaw = FMath::Fmod(FMath::Abs(static_cast<float>(Home.X * 3.1 + Home.Y * 1.7)) + static_cast<float>(Model.Shape) * 97.f, 360.f);
	if (Model.Shape == EBSPickupShape::Gem) { Aside = FRotator(0.0, static_cast<double>(Yaw), 0.0).Vector() * static_cast<double>(BSPickupLook::GemAsideCm); }
	GlintIn = GlintEvery();
	Ground = FindGround();
	Shape();
	Animate(0.f);
}

void ABSGroundPickup::Shape()
{
	const int32 Wanted = static_cast<int32>(Model.Shape) * 100 + Model.Pieces;
	if (Wanted != Drawn)
	{
		Drawn = Wanted;
		// Taillée une fois par forme : une vague laisse des dizaines d'objets semblables
		static TMap<int32, FBSPickupFacets> Cut;
		if (!Cut.Contains(Wanted)) { Cut.Add(Wanted, FBSPickupFacets::Make(Model.Shape, Model.Pieces)); }
		const FBSPickupFacets& F = Cut[Wanted];
		TArray<FColor> Tones;
		Tones.Reserve(F.Shades.Num());
		for (const FVector2D& S : F.Shades) { Tones.Add(FColor(static_cast<uint8>(S.X * 255.0), static_cast<uint8>(S.Y * 255.0), 0, 255)); }
		Mesh->CreateMeshSection(0, F.Points, F.Indices, F.Normals, TArray<FVector2D>(), Tones, TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		if (UMaterialInterface* Skin = bLit ? Lit : Rest) { Mesh->SetMaterial(0, Skin); }
		Bottom = F.Bottom;
	}
	RestZ = Ground + BSPickupLook::RestCm(Model, Bottom, HoverCm + BobCm);
}

float ABSGroundPickup::FindGround()
{
	const FVector At = Home + Aside;
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("BSButin")), false, this);
	if (GetWorld() && GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, BSGroundPickupDetail::ProbeUpCm),
			At - FVector(0.0, 0.0, BSGroundPickupDetail::ProbeDownCm), FCollisionObjectQueryParams(ECC_WorldStatic), Params)
		&& !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.6)
	{
		Slope = Hit.ImpactNormal;
		return static_cast<float>(Hit.ImpactPoint.Z - Home.Z);
	}
	return -Model.BirthCm;
}

void ABSGroundPickup::Grow(int32 Amount, const FBSPickupModel& InModel)
{
	Value += FMath::Max(Amount, 0);
	Next = InModel;
	if (GrowIn < 0.f) { GrowIn = RevealDelay; }
}

void ABSGroundPickup::Finish()
{
	SetActorHiddenInGame(true);
	SetLifeSpan(0.2f);
}

FBSVfxRamp ABSGroundPickup::Ramp() const
{
	const FLinearColor Hue = FLinearColor::FromSRGBColor(FColor::FromHex(Model.Color));
	FBSVfxRamp R;
	R.Body = Hue;
	R.Core = FMath::Lerp(Hue, FLinearColor(1.f, 1.f, 1.f), 0.55f);
	R.Deep = Hue * 0.45f;
	R.Dust = Hue * 0.2f;
	return R;
}

float ABSGroundPickup::GlintEvery() const
{
	return BSGroundPickupDetail::GlintEveryS * (0.8f + 0.1f * FMath::Fmod(Clock, 4.f));
}

void ABSGroundPickup::Glint(float Dt)
{
	GlintIn -= Dt;
	if (GlintIn > 0.f || IsHidden()) { return; }
	GlintIn = GlintEvery();
	ABSVfxWorld* Fx = ABSVfxWorld::Find(this);
	if (!Fx) { return; }
	const FVector At = Mesh->GetComponentLocation() + FVector(0.0, 0.0, static_cast<double>(Model.SizeCm));
	const FLinearColor Hue = Ramp().Core;
	Fx->Play(At, 0.6f, [&At, &Hue](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		FBSVfxEmit E;
		E.Count = 2;
		E.Speed = 0.3f;
		E.Size = 0.8f;
		E.Life = 1.6f;
		Sim.Burst(Cfg.Bursts.Sparks, E, At, FVector(0.0, 0.0, 1.0), Hue);
	}, 4);
}

void ABSGroundPickup::Flash() const
{
	ABSVfxWorld* Fx = IsHidden() ? nullptr : ABSVfxWorld::Find(this);
	if (!Fx) { return; }
	const FVector At = Target;
	const FBSVfxRamp Tone = Ramp();
	const bool bRich = Model.bRare || Model.Shape == EBSPickupShape::Coins;
	Fx->Play(At, 0.25f, [&At, &Tone, bRich](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		FBSVfxEmit E;
		E.Count = bRich ? 6 : 3;
		E.Speed = 0.5f;
		E.Size = 0.8f;
		E.Life = 0.7f;
		E.Radius = 12.f;
		Sim.Burst(Cfg.Bursts.Sparks, E, At, FVector(0.0, 0.0, 1.0), Tone.Core);
		FBSVfxLight L;
		L.At = At;
		L.Color = Tone.Body;
		L.Energy = bRich ? 1.4f : 0.8f;
		L.RangeCm = 220.f;
		L.Life = 0.16f;
		Sim.Add(L);
	}, 4);
}

void ABSGroundPickup::Fly(float Dt, bool bTrail, const FVector& Lying, float Seen)
{
	using namespace BSGroundPickupDetail;
	if (!Flight.bOn)
	{
		if (Seen > 0.6f && !bBossDrop)
		{
			// Fin de vague : tout le sol part, le plus proche d'abord ; sous l'aimant, aucun retard
			const double Far = bAimed ? (Target - Lying).Size() - NearCm : 0.0;
			Flight.Leave(Lying, Far > 0.0 ? FMath::Min(static_cast<float>(Far) / WavePaceCm, WaveSpreadS) + 0.1f * FMath::Frac(Yaw / 137.5f) : 0.f);
		}
		else
		{
			// Attiré avant d'être apparu : il jaillit du corps, qu'on voie ce qu'on a gagné
			const FVector Floor = Home + FVector(0.0, 0.0, static_cast<double>(Ground));
			const FVector Side = FRotator(0.0, static_cast<double>(Yaw), 0.0).Vector();
			const float Wait = bBossDrop ? BossDelay + BossSpreadS * FMath::Frac(Yaw / 137.5f) : EarlyDelay;
			Flight.Burst(Floor + FVector(0.0, 0.0, PopFromCm), Floor + Side * (bBossDrop ? BossPopCm : PopCm) + FVector(0.0, 0.0, bBossDrop ? BossPopToCm : PopToCm), Wait - Age);
		}
	}
	if (!bAimed)
	{
		// Plus de héros debout : l'objet se repose et s'éteint, comme les autres, jusqu'à son retour
		if (Flight.bFlying && !bResting)
		{
			bResting = true;
			bLanded = bLit = false;
			Flight.Show = 1.f;
			if (Rest) { Mesh->SetMaterial(0, Rest); }
		}
		if (bResting) { Flight.At = FMath::VInterpTo(Flight.At, Lying, Dt, RestPerS); }
		return;
	}
	if (bResting)
	{
		bResting = false;
		Flight.Leave(Flight.At);
	}
	bLanded = Flight.Step(Dt, Target) || bLanded;
	if (!Flight.bFlying) { return; }
	if (!bLit)
	{
		bLit = true;
		if (Lit) { Mesh->SetMaterial(0, Lit); }
		Mesh->SetCastShadow(false);
	}
	ABSVfxWorld* Fx = bTrail && !bLanded && !IsHidden() ? ABSVfxWorld::Find(this) : nullptr;
	if (Fx)
	{
		const FBSVfxRamp Tone = Ramp();
		const int32 Key = TrailKeys | static_cast<int32>(GetUniqueID() & 0x0FFFFFFF);
		Fx->Sustain(static_cast<float>(Home.Z) + Ground, [this, &Tone, Key](FBSVfxSim& Sim, const FBSVfxConfig&)
		{
			Sim.FeedTrail(Key, Flight.At, Model.SizeCm * TrailShare, TrailS, TrailEnergy, Tone, 0.f, 150.f);
		});
	}
}

void ABSGroundPickup::Animate(float Dt, bool bTrail)
{
	using namespace BSGroundPickupDetail;
	Clock += Dt;
	Age += Dt;
	SinceGrow += Dt;
	if (GrowIn >= 0.f && ((GrowIn -= Dt) < 0.f || Magnet.bPulled))
	{
		GrowIn = -1.f;
		Model = Next;
		SinceGrow = 0.f;
		Shape();
	}
	const float Seen = BSPickupLook::Reveal(Age, RevealDelay, RevealTime);
	const float Rise = FMath::Clamp((Age - RevealDelay) / FMath::Max(RevealTime, 0.001f), 0.f, 1.f);
	const float Bob = Model.bHover ? BobCm * FMath::Sin(Clock * 2.2f) : 0.f;
	FVector At = Home + Aside + FVector(0.0, 0.0, static_cast<double>(RestZ + Bob + HopCm * FMath::Sin(UE_PI * Rise)));
	float Show = Seen;
	if (Magnet.bPulled)
	{
		Fly(Dt, bTrail, At, Seen);
		At = Flight.At;
		Show = bLanded ? 0.f : Flight.Show;
	}
	else if (Model.bRare && Seen >= 1.f) { Glint(Dt); }
	bAimed = false;
	const bool bAir = Flight.bOn && !bResting;
	Yaw = FMath::Fmod(Yaw + Dt * (bAir ? PulledSpinDegPerS : (Model.bHover ? HoverSpinDegPerS : 0.f)), 360.f);
	const float Pulse = FMath::Max(1.f - SinceGrow / GrowPulseS, 0.f);
	Mesh->SetVisibility(Show > 0.01f);
	Mesh->SetWorldScale3D(FVector(static_cast<double>(FMath::Max(Model.SizeCm * Show * (1.f + 0.3f * Pulse) * Shrink, 0.01f))));
	// Posé, il épouse la pente ; en l'air ou flottant, il reste droit
	const FQuat Spin = FRotator(0.0, static_cast<double>(Yaw), Model.Shape == EBSPickupShape::Gem ? 14.0 : 0.0).Quaternion();
	const FQuat Lean = bAir || Model.bHover ? FQuat::Identity : FQuat::FindBetweenNormals(FVector(0.0, 0.0, 1.0), Slope);
	Mesh->SetWorldLocationAndRotation(At, Lean * Spin);
}

bool ABSGroundPickup::Vanish(float Dt)
{
	Shrink = FMath::Max(Shrink - Dt / BSGroundPickupDetail::VanishS, 0.f);
	Animate(Dt, false);
	return Shrink <= 0.f;
}
