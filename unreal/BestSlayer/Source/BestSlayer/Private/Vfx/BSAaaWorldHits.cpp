// ABSAaaWorld, côté combat : ennemis touchés (éclat, écrasement, liseré), planches d'impact et de mort, gestes des quatre
// héros (ondes d'air, planches, coup de poing à l'écran de Sévère), objets ramassés et orbes.

#include "Vfx/BSAaaWorld.h"

#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/BSHeroCombat.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Combat/BSHittable.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "BestSlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSAaaHeroLook.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSAaaHitDetail
{
	/** En dessous, le télégraphe ne se voit pas : le liseré peut prendre la surbrillance. */
	constexpr float TelegraphFrom = 0.01f;
	/** Deux morts si proches jouent une seule planche, plus grande. */
	constexpr double MergeDeathCm = 250.0;
	constexpr float MergeDeathS = 0.15f;
	constexpr float ElementEveryS = 0.12f;
	const FLinearColor Silver(0.80f, 0.86f, 0.95f);

	using BSAaaRecipes::EMatter;
	using BSAaaRecipes::EWeight;

	FName IdOf(const AActor* Target)
	{
		if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Target)) { return Enemy->EnemyId; }
		if (const ABSBossBase* Boss = Cast<ABSBossBase>(Target)) { return Boss->BossId; }
		return NAME_None;
	}

	/** Point touché : sur le corps, du côté du héros, à hauteur de torse. */
	FVector Contact(const AActor& Target, const FVector& Hero)
	{
		FVector Own;
		const IBSHittable* Hittable = Cast<IBSHittable>(&Target);
		if (Hittable && Hittable->GetStrikePoint(Hero, Own)) { return Own; }
		const FVector At = Target.GetActorLocation();
		return At + (Hero - At).GetSafeNormal2D() * (Target.GetSimpleCollisionRadius() * 0.8) + FVector(0, 0, FMath::Min(Target.GetSimpleCollisionHalfHeight() * 0.15f, 30.f));
	}

	float TelegraphOf(const AActor* Actor)
	{
		if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor)) { return Enemy->GetTelegraphAmount(); }
		if (const ABSBossBase* Boss = Cast<ABSBossBase>(Actor)) { return Boss->GetWindupAmount(); }
		return 0.f;
	}
}

// --- Corps touchés --------------------------------------------------------------------------------------------------

ABSAaaWorld::FBody* ABSAaaWorld::BodyOf(AActor* Actor)
{
	for (FBody& Body : Bodies)
	{
		if (Body.Actor.Get() == Actor)
		{
			return &Body;
		}
	}
	const ACharacter* Character = Cast<ACharacter>(Actor);
	UMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh)
	{
		return nullptr;
	}
	FBody& Body = Bodies.AddDefaulted_GetRef();
	Body.Actor = Actor;
	Body.Mesh = Mesh;
	Body.Original = Mesh->GetOverlayMaterial();
	// Un corps de métal rigide et un boss ne s'écrasent jamais (feedback.json > hit_common.squash.rigid)
	Body.bRigid = !Actor->IsA<ABSEnemyBase>() || HitConfig.Rigid.Contains(BSAaaHitDetail::IdOf(Actor).ToString());
	return &Body;
}

void ABSAaaWorld::Release(FBody& Body)
{
	if (UMeshComponent* Mesh = Body.Mesh.Get())
	{
		if (Body.bWearing && Body.Rim != INDEX_NONE && Mesh->GetOverlayMaterial() == RimMaterials[Body.Rim])
		{
			Mesh->SetOverlayMaterial(Body.Original.Get());
		}
		if (Body.bScaled && Mesh->GetRelativeScale3D().Equals(Body.SetScale, 0.0001))
		{
			Mesh->SetRelativeScale3D(Body.BaseScale);
		}
	}
	Body.bWearing = Body.bScaled = false;
	Body.Rim = INDEX_NONE;
}

void ABSAaaWorld::StepBodies(float Dt)
{
	// Une Élite porte son liseré sans avoir été touchée
	for (const TWeakObjectPtr<ABSEnemyBase>& Alive : Enemies)
	{
		ABSEnemyBase* Enemy = Alive.Get();
		const bool bStunned = Enemy && Enemy->GetPhase() == EBSEnemyPhase::Stunned;
		const UBSEliteComponent* Elite = Enemy ? Enemy->FindComponentByClass<UBSEliteComponent>() : nullptr;
		if (Enemy && !Enemy->IsDead() && (bStunned || (Elite && Elite->IsPromoted())))
		{
			BodyOf(Enemy);
		}
	}
	Enemies.RemoveAll([](const TWeakObjectPtr<ABSEnemyBase>& E) { return !E.IsValid(); });

	for (int32 I = Bodies.Num() - 1; I >= 0; --I)
	{
		FBody& Body = Bodies[I];
		AActor* Actor = Body.Actor.Get();
		UMeshComponent* Mesh = Body.Mesh.Get();
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor);
		const ABSBossBase* Boss = Cast<ABSBossBase>(Actor);
		if (!Actor || !Mesh || (Enemy && Enemy->IsDead()) || (Boss && Boss->IsDead()))
		{
			Release(Body);
			Bodies.RemoveAt(I);
			continue;
		}
		Body.Flash.Age += Dt;
		Body.Squash.Age += Dt;

		const UBSEliteComponent* Elite = Enemy ? Enemy->FindComponentByClass<UBSEliteComponent>() : nullptr;
		const bool bElite = Elite && Elite->IsPromoted();
		const bool bFlash = Body.Flash.IsAlive();
		// Le pic blanc d'un coup passe devant tout (deux images) ; ensuite l'annonce d'une attaque l'emporte toujours
		const bool bPeak = bFlash && Body.Flash.Age < Body.Flash.HoldS;
		const bool bWear = RimMaster && (bPeak || ((bFlash || bElite) && BSAaaHitDetail::TelegraphOf(Actor) <= BSAaaHitDetail::TelegraphFrom));
		if (bWear)
		{
			if (Body.Rim == INDEX_NONE)
			{
				for (int32 M = 0; M < RimMaterials.Num() && Body.Rim == INDEX_NONE; ++M)
				{
					Body.Rim = Bodies.ContainsByPredicate([M](const FBody& B) { return B.Rim == M; }) ? INDEX_NONE : M;
				}
				if (Body.Rim == INDEX_NONE)
				{
					Body.Rim = RimMaterials.Add(UMaterialInstanceDynamic::Create(RimMaster, this));
				}
			}
			UMaterialInstanceDynamic* Mid = RimMaterials[Body.Rim];
			if (Mesh->GetOverlayMaterial() != Mid)
			{
				Body.Original = Mesh->GetOverlayMaterial();
				Mesh->SetOverlayMaterial(Mid);
			}
			Body.bWearing = true;
			const float Level = bFlash ? Body.Flash.Now() : 0.f;
			const float Idle = bElite ? HitConfig.EliteRim : 0.f;
			const bool bHit = Level * Body.Flash.Strength > Idle;
			Mid->SetVectorParameterValue(TEXT("Color"), bHit ? Body.Flash.Color() : bElite ? FMath::Lerp(BSAaaHitDetail::Silver, Elite->GetAffixColor(), 0.6f) : BSAaaHitDetail::Silver);
			Mid->SetScalarParameterValue(TEXT("Strength"), FMath::Max(Level * Body.Flash.Strength, Idle));
			Mid->SetScalarParameterValue(TEXT("Core"), bHit ? Level * Body.Flash.Emission : 0.f);
			Mid->SetScalarParameterValue(TEXT("Sharpness"), bHit ? HitConfig.Sharpness : 3.2f);
			// L'éclat reste autour du point touché ; le liseré permanent d'une Élite fait tout le corps
			Mid->SetVectorParameterValue(TEXT("HitAt"), FLinearColor(Actor->GetActorTransform().TransformPosition(Body.HitLocal)));
			Mid->SetVectorParameterValue(TEXT("HitDir"), FLinearColor(Actor->GetActorTransform().TransformVectorNoScale(Body.HitDirLocal)));
			Mid->SetScalarParameterValue(TEXT("Reach"), bHit ? HitConfig.ReachOf(2.f * Actor->GetSimpleCollisionHalfHeight()) : 0.f);
			Mid->SetScalarParameterValue(TEXT("Far"), HitConfig.FarOf(Level * Body.Flash.Strength, Idle));
		}
		else if (Body.bWearing)
		{
			if (Body.Rim != INDEX_NONE && Mesh->GetOverlayMaterial() == RimMaterials[Body.Rim])
			{
				Mesh->SetOverlayMaterial(Body.Original.Get());
			}
			Body.bWearing = false;
		}

		if (Body.Squash.IsAlive())
		{
			// Le corps enfle aussi pendant une préparation : une échelle qui n'est plus la nôtre devient la référence
			const FVector Now = Mesh->GetRelativeScale3D();
			if (!Body.bScaled || !Now.Equals(Body.SetScale, 0.0001))
			{
				Body.BaseScale = Now;
			}
			Body.SetScale = Body.BaseScale * FBSAaaSquash::ScaleFor(Body.Squash.Now());
			Mesh->SetRelativeScale3D(Body.SetScale);
			Body.bScaled = true;
		}
		else if (Body.bScaled)
		{
			if (Mesh->GetRelativeScale3D().Equals(Body.SetScale, 0.0001))
			{
				Mesh->SetRelativeScale3D(Body.BaseScale);
			}
			Body.bScaled = false;
		}

		const bool bStunned = Enemy && Enemy->GetPhase() == EBSEnemyPhase::Stunned;
		if (!bElite && !bStunned && !bFlash && !Body.bScaled && Clock - Body.SoftAt >= SoftEveryS) // gardé le temps de sa cadence
		{
			Release(Body);
			Bodies.RemoveAt(I);
		}
	}
}

void ABSAaaWorld::Strike(AActor* Target, const FVector& At, const FLinearColor& Color, bool bCrit, bool bHeavy)
{
	FBody* Body = BodyOf(Target);
	if (!Body)
	{
		return;
	}
	if (Body->Flash.Age > 0.f)
	{
		// Un seul éclat demandé par coup, même quand le critique est connu après les dégâts
		const double NowS = GetWorld()->GetTimeSeconds();
		// Un seul compteur d'éclats pour tout l'écran : celui des effets, quand il est là
		FBSVfxFlashGate& Shared = Vfx.IsValid() ? Vfx->GetFlashGate() : Gate;
		Body->Show = Shared.Resolve(Shared.Request(NowS), NowS);
	}
	if (Body->Show.Mix > 0.f)
	{
		Body->Flash = FBSAaaFlash::Hit(HitConfig, Color, bCrit, Body->Show.Mix, Body->Show.bPeak, Body->Show.bRimOnly);
		Body->HitLocal = Target->GetActorTransform().InverseTransformPosition(At);
		Body->HitDirLocal = Target->GetActorTransform().InverseTransformVectorNoScale((At - Target->GetActorLocation()).GetSafeNormal2D());
	}
	if (!Body->bRigid)
	{
		Body->Squash.Hit(bHeavy ? HitConfig.SquashHeavy : HitConfig.SquashLight, HitConfig.SquashInS, HitConfig.SquashBackS);
	}
}

void ABSAaaWorld::EnemyHit(ABSEnemyBase* Enemy, const FVector&, float Applied, bool bReduced, const AActor* By)
{
	ABSAaaWorld* W = Find(Enemy);
	if (W && Applied > 0.f && !bReduced && !Enemy->IsDead())
	{
		// Brûlure, flaque, broyeur : des dégâts en continu ne font pas clignoter le corps à chaque battement
		FBody* Body = W->BodyOf(Enemy);
		if (Body && W->Clock - Body->SoftAt < SoftEveryS) { return; }
		if (Body) { Body->SoftAt = W->Clock; }
		const UBSMatchHeroRig* Other = By && By != W->HeroPawn.Get() ? UBSMatchHeroRig::Of(By) : nullptr;
		const AActor* From = By ? By : W->HeroPawn.Get();
		W->Strike(Enemy, BSAaaHitDetail::Contact(*Enemy, From ? From->GetActorLocation() : Enemy->GetActorLocation() + Enemy->GetActorForwardVector() * 200.0), Other ? BSAaaRecipes::HeroColor(W->Feedback, Other->HeroId.ToString(), W->HeroColor) : W->HeroColor, false, false);
	}
}

void ABSAaaWorld::OnHeroHurt(const FBSHeroHurtInfo& Hurt)
{
	if (Hurt.bLanded && !Hurt.bEvaded) { HurtFlash(Hurt.bSoft); }
}

void ABSAaaWorld::OnBrecheHurt(const FBSBrecheHurtInfo& Hurt)
{
	if (Hurt.bLanded && !Hurt.bEvaded && !Hurt.bAbsorbed) { HurtFlash(Hurt.bSoft); }
}

void ABSAaaWorld::HeroHurt(const AActor* Hero, bool bBurn)
{
	ABSAaaWorld* W = Find(Hero);
	if (W && Hero && W->HeroPawn.Get() == Hero) { W->HurtFlash(bBurn); }
}

void ABSAaaWorld::HurtFlash(bool bBurn)
{
	FBody* Body = BodyOf(HeroPawn.Get());
	if (!Body || (bBurn && Clock - Body->SoftAt < SoftEveryS))
	{
		return; // une brûlure continue bat à sa cadence, elle n'allume pas le corps en permanence
	}
	const double NowS = GetWorld()->GetTimeSeconds();
	FBSVfxFlashGate& Shared = Vfx.IsValid() ? Vfx->GetFlashGate() : Gate;
	const float Mix = Shared.Request(NowS); // mode photosensible : même plafond d'éclats par seconde que les coups portés
	if (Mix <= 0.f)
	{
		return;
	}
	if (bBurn) { Body->SoftAt = Clock; }
	Body->Flash = FBSAaaFlash::Hurt(HitConfig, bBurn, Mix);
}

void ABSAaaWorld::ShieldBlock(const AActor* Tank, const FVector& From)
{
	ABSAaaWorld* W = Find(Tank);
	if (!W || !W->Vfx.IsValid())
	{
		return;
	}
	W->Parry.Note(Tank, W->Clock);
	const FVector At = Tank->GetActorLocation();
	const FVector Out = (From - At).GetSafeNormal2D();
	const FVector Face = At + Out * (Tank->GetSimpleCollisionRadius() + 25.0);
	W->Vfx->Play(Face, 0.4f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::ShieldBlock(Sim, Cfg, Face, Out); });
}

bool ABSAaaWorld::WasBlocked(const AActor* Target, float WithinS)
{
	const ABSAaaWorld* W = Find(Target);
	return W && (W->Parry.Has(Target, W->Clock) || (WithinS > 0.f && W->Parry.Lately(Target, W->Clock, WithinS)));
}

float ABSAaaWorld::HeroStature(const ACharacter* Hero)
{
	if (!Hero || !Hero->GetMesh())
	{
		return 1.f;
	}
	const ABSAaaWorld* W = Find(Hero);
	const FVector Scale = W && W->bHeroSquashed && W->HeroPawn.Get() == Hero ? W->HeroBaseScale : FVector(Hero->GetMesh()->GetRelativeScale3D());
	return static_cast<float>(Scale.X);
}

void ABSAaaWorld::WallSlam(const AActor* Enemy, const FVector& Point, const FVector& Normal, float SpeedMS, float TopCm)
{
	ABSAaaWorld* W = Find(Enemy);
	if (!W || !W->Vfx.IsValid())
	{
		return;
	}
	const float FloorZ = static_cast<float>(Enemy->GetActorLocation().Z) - Enemy->GetSimpleCollisionHalfHeight();
	// Contre un muret, la fracture reste sur la pierre au lieu de flotter au-dessus
	FVector Struck = Point;
	if (TopCm > 0.f) { Struck.Z = FMath::Min(Struck.Z, static_cast<double>(FloorZ + TopCm * 0.8f)); }
	W->Vfx->Play(Struck, 0.7f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::WallSlam(Sim, Cfg, W->SlamSheet, Struck, Normal, TopCm > 0.f ? FloorZ - 100.f : FloorZ, SpeedMS); });
	if (AActor* Body = const_cast<AActor*>(Enemy))
	{
		W->Strike(Body, Struck, FLinearColor(1.f, 0.95f, 0.85f), false, true);
	}
}

void ABSAaaWorld::OnEnemyCue(const FBSEnemyCue& Cue)
{
	// Le délégué est commun à tous les mondes
	const ABSEnemyBase* Enemy = Cue.Enemy.Get();
	if (Enemy && Enemy->GetWorld() == GetWorld() && Cue.Kind == EBSEnemyCue::WallSlam)
	{
		WallSlam(Enemy, Cue.At, Cue.Dir, Cue.Speed, Cue.TopCm);
	}
}

void ABSAaaWorld::HandleEnemyDied(ABSEnemyBase* Enemy, bool)
{
	if (!Enemy)
	{
		return;
	}
	const float SizeM = Enemy->GetSimpleCollisionHalfHeight() * 2.f * 0.01f;
	const FVector At = Enemy->GetActorLocation();
	const bool bElite = Enemy->IsElite();
	const float Wide = bElite ? EliteDeath : 1.f;
	const FString Id = Enemy->EnemyId.ToString();
	const BSAaaRecipes::EMatter Matter = BSAaaRecipes::MatterOf(Id);
	const FBSVfxRemains* const Of = Vfx.IsValid() ? Vfx->GetConfig().RemainsOf(Id) : nullptr;
	if (Vfx.IsValid())
	{
		++HitSerial;
		const int32 Serial = HitSerial;
		const FVector Push = HeroPawn.IsValid() ? (At - HeroPawn->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
		Vfx->Play(At, 0.8f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			const FBSVfxTierScope Low(Sim, EBSVfxTier::Ambient); // une mort récompense, elle ne cache jamais le danger d'à côté
			BSAaaRecipes::Death(Sim, Cfg, Matter, At, SizeM, HeroColor, Serial, Push, Wide, Of);
		}, 3);
	}
	const bool bMerged = !bElite && Clock - LastDeathS < BSAaaHitDetail::MergeDeathS && FVector::Dist(At, LastDeathAt) < BSAaaHitDetail::MergeDeathCm;
	if (!bMerged)
	{
		// Une mort par grappe : les suivantes gardent leur dissolution, sans empiler les gerbes
		PlayFlip(TEXT("death"), At, FVector(0, 0, 1), BSAaaRecipes::DeathTone(Matter, HeroColor, Of), 1.f, FMath::Clamp(SizeM * 0.55f, 0.7f, 1.6f) * Wide);
		LastDeathS = Clock;
		LastDeathAt = At;
		DeathsMerged = 0;
	}
	else
	{
		++DeathsMerged;
		LastDeathAt = (LastDeathAt + At) * 0.5;
		if (DeathsMerged == 2)
		{
			PlayFlip(TEXT("death"), LastDeathAt, FVector(0, 0, 1), BSAaaRecipes::DeathTone(Matter, HeroColor, Of), 1.f, FMath::Clamp(SizeM * 0.9f, 1.3f, 2.2f));
		}
	}
}

// --- Ondes et explosions --------------------------------------------------------------------------------------------

void ABSAaaWorld::Shock(const UObject* Context, const TCHAR* Name, const FVector& At, float HitRadiusCm, float DelayS)
{
	if (ABSAaaWorld* W = Find(Context))
	{
		W->Air.Play(Name, At, HitRadiusCm, W->DustUnder(), DelayS);
	}
}

void ABSAaaWorld::Explosion(const UObject* Context, const FVector& At, float RadiusCm)
{
	if (ABSAaaWorld* W = Find(Context))
	{
		const FVector Up(0, 0, 1);
		W->PlayFlip(TEXT("explosion"), At, Up, W->Flip.Config.ExplosionColor, 1.f, RadiusCm / W->Flip.Config.ExplosionRef);
		W->Air.Play(TEXT("petard"), At, RadiusCm, W->DustUnder());
	}
}

// --- Héros ----------------------------------------------------------------------------------------------------------

FVector ABSAaaWorld::HeroFeet() const
{
	const APawn* Pawn = HeroPawn.Get();
	return Pawn ? Pawn->GetActorLocation() - FVector(0, 0, Pawn->GetSimpleCollisionHalfHeight()) : FVector::ZeroVector;
}

float ABSAaaWorld::DangerNear(const UObject* Context)
{
	const ABSAaaWorld* W = Find(Context);
	if (!W || !W->HeroPawn.IsValid())
	{
		return 0.f;
	}
	const FVector Hero = W->HeroPawn->GetActorLocation();
	float Near = 0.f;
	for (const FZone& Zone : W->Zones)
	{
		if (!Zone.Mark.bDormant) { Near = FMath::Max(Near, BSAaaZone::Presence(Zone.Mark.Gap(Hero))); }
	}
	for (TActorIterator<ABSEnemyBase> It(W->GetWorld()); It; ++It)
	{
		Near = FMath::Max(Near, BSAaaZone::Presence(It->DangerGapCm(Hero)));
	}
	return Near;
}

TFunction<float(const FVector&)> ABSAaaWorld::DangerGap(const UObject* Context)
{
	const ABSAaaWorld* W = Find(Context);
	if (!W)
	{
		return nullptr;
	}
	TArray<FBSAaaZoneMark> Marks;
	TArray<FBSAttackZone> Omens;
	for (const FZone& Zone : W->Zones)
	{
		if (!Zone.Mark.bDormant) { Marks.Add(Zone.Mark); }
	}
	for (TActorIterator<ABSEnemyBase> It(W->GetWorld()); It; ++It)
	{
		Omens.Append(It->DangerZones());
	}
	if (Marks.Num() == 0 && Omens.Num() == 0)
	{
		return nullptr;
	}
	return [Marks, Omens](const FVector& Point)
	{
		float Gap = FBSAttackZone::GapTo(Omens, Point);
		for (const FBSAaaZoneMark& Mark : Marks) { Gap = FMath::Min(Gap, Mark.Gap(Point)); }
		return Gap;
	};
}

FBSVfxSight ABSAaaWorld::SightLines(const UObject* Context)
{
	FBSVfxSight Out;
	const ABSAaaWorld* W = Find(Context);
	const APlayerController* PC = W ? W->GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return Out;
	}
	Out.Eye = PC->PlayerCameraManager->GetCameraLocation();
	for (TActorIterator<ABSEnemyBase> It(W->GetWorld()); It; ++It)
	{
		if (!It->IsDead()) { Out.Points.Add(It->GetActorLocation()); }
		for (const FBSAttackZone& Omen : It->DangerZones()) { Out.Points.Add(Omen.Middle()); }
	}
	for (const FZone& Zone : W->Zones)
	{
		if (!Zone.Mark.bDormant) { Out.Points.Add(Zone.Mark.Center); }
	}
	return Out;
}

bool ABSAaaWorld::IsHitstop(const UObject* Context)
{
	const ABSAaaWorld* W = Find(Context);
	return W && W->IsFrozen();
}

bool ABSAaaWorld::IsFrozen() const
{
	return (Fantassin.IsValid() && Fantassin->IsHitstopFrozen()) || (Severe.IsValid() && Severe->IsHitstopFrozen())
		|| (Demain.IsValid() && Demain->IsHitstopFrozen()) || (Breche.IsValid() && Breche->IsHitstopFrozen());
}

void ABSAaaWorld::BindHero()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn && HeroPawn.Get() != Pawn)
	{
		WatchHero(Pawn);
	}
}

void ABSAaaWorld::WatchHero(APawn* Pawn)
{
	UnbindHero();
	HeroPawn = Pawn;
	if (UBSSevereKitComponent* SevereKit = Pawn->FindComponentByClass<UBSSevereKitComponent>())
	{
		Severe = SevereKit;
		HeroId = TEXT("severe");
		SevereKit->OnSevereEventBP.AddUniqueDynamic(this, &ABSAaaWorld::OnSevere);
		SevereKit->OnHeroHurtBP.AddUniqueDynamic(this, &ABSAaaWorld::OnHeroHurt);
	}
	if (UBSDemain9KitComponent* DemainKit = Pawn->FindComponentByClass<UBSDemain9KitComponent>())
	{
		Demain = DemainKit;
		HeroId = TEXT("demain_9");
		DemainKit->OnDemain9EventBP.AddUniqueDynamic(this, &ABSAaaWorld::OnDemain);
		DemainKit->OnHeroHurtBP.AddUniqueDynamic(this, &ABSAaaWorld::OnHeroHurt);
	}
	if (UBSBrecheComponent* BrecheKit = Pawn->FindComponentByClass<UBSBrecheComponent>())
	{
		Breche = BrecheKit;
		HeroId = TEXT("breche");
		BrecheHandle = BrecheKit->OnBrecheEvent.AddUObject(this, &ABSAaaWorld::OnBreche);
		BrecheKit->OnHeroHurtBP.AddUniqueDynamic(this, &ABSAaaWorld::OnBrecheHurt);
	}
	if (UBSHeroEntranceComponent* Show = Pawn->FindComponentByClass<UBSHeroEntranceComponent>())
	{
		Staging = Show;
		StagingHandle = Show->OnFx.AddUObject(this, &ABSAaaWorld::OnHeroStage);
	}
	UBSMatchHeroRig* MatchRig = UBSMatchHeroRig::Of(Pawn);
	if (UBSHeroCombatComponent* Combat = Pawn->FindComponentByClass<UBSHeroCombatComponent>())
	{
		Fantassin = Combat;
		HeroId = TEXT("fantassin");
		FantassinHandle = Combat->OnCombatEvent.AddUObject(this, &ABSAaaWorld::OnFantassin);
		FantassinKitHandle = Combat->OnFantassinEvent.AddUObject(this, &ABSAaaWorld::OnFantassinKit);
		// Ses coups d'arme viennent d'ici, avec leur étiquette précise ; OnRigHit ne garde de lui que ceux des objets
		FantassinHitHandle = Combat->OnHitLanded.AddUObject(this, &ABSAaaWorld::OnFantassinHit);
		Combat->OnHeroHurtBP.AddUniqueDynamic(this, &ABSAaaWorld::OnHeroHurt);
	}
	if (MatchRig)
	{
		Rig = MatchRig;
		HitHandle = MatchRig->OnHit.AddUObject(this, &ABSAaaWorld::OnRigHit);
	}
	if (UBSProgressionSubsystem* Run = GetWorld()->GetSubsystem<UBSProgressionSubsystem>())
	{
		ItemHandle = Run->OnItemTaken.AddUObject(this, &ABSAaaWorld::OnItem);
		LevelHandle = Run->OnLeveledUp.AddUObject(this, &ABSAaaWorld::OnLevel);
	}
	HeroColor = BSAaaRecipes::HeroColor(Feedback, HeroId.ToString(), FLinearColor(0.9f, 0.9f, 0.95f));
	HeroOwnType = FName(*BSAaaRecipes::OwnType(Feedback, HeroId.ToString()));
	if (Feedback.TextOr(BSAaaRecipes::HeroColorKey(HeroId.ToString()), FString()).IsEmpty())
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Effets : couleur absente pour le héros %s (feedback.json > impact.hero_colors)"), *HeroId.ToString());
	}
}

void ABSAaaWorld::UnbindHero()
{
	if (UBSHeroCombatComponent* Combat = Fantassin.Get())
	{
		Combat->OnCombatEvent.Remove(FantassinHandle);
		Combat->OnFantassinEvent.Remove(FantassinKitHandle);
		Combat->OnHitLanded.Remove(FantassinHitHandle);
		Combat->OnHeroHurtBP.RemoveDynamic(this, &ABSAaaWorld::OnHeroHurt);
	}
	if (UBSSevereKitComponent* SevereKit = Severe.Get())
	{
		SevereKit->OnSevereEventBP.RemoveDynamic(this, &ABSAaaWorld::OnSevere);
		SevereKit->OnHeroHurtBP.RemoveDynamic(this, &ABSAaaWorld::OnHeroHurt);
	}
	if (UBSDemain9KitComponent* DemainKit = Demain.Get())
	{
		DemainKit->OnDemain9EventBP.RemoveDynamic(this, &ABSAaaWorld::OnDemain);
		DemainKit->OnHeroHurtBP.RemoveDynamic(this, &ABSAaaWorld::OnHeroHurt);
	}
	if (UBSBrecheComponent* BrecheKit = Breche.Get())
	{
		BrecheKit->OnBrecheEvent.Remove(BrecheHandle);
		BrecheKit->OnHeroHurtBP.RemoveDynamic(this, &ABSAaaWorld::OnBrecheHurt);
	}
	if (UBSHeroEntranceComponent* Show = Staging.Get()) { Show->OnFx.Remove(StagingHandle); }
	Staging.Reset();
	if (UBSMatchHeroRig* MatchRig = Rig.Get()) { MatchRig->OnHit.Remove(HitHandle); }
	if (UBSProgressionSubsystem* Run = GetWorld() ? GetWorld()->GetSubsystem<UBSProgressionSubsystem>() : nullptr)
	{
		Run->OnItemTaken.Remove(ItemHandle);
		Run->OnLeveledUp.Remove(LevelHandle);
	}
	Punch.Cancel();
	UltStage->Clear();
	bImageDue = false;
	if (const ACharacter* Hero = Cast<ACharacter>(HeroPawn.Get()))
	{
		if (bHeroSquashed && Hero->GetMesh()) { Hero->GetMesh()->SetRelativeScale3D(HeroBaseScale); }
	}
	bHeroSquashed = bHeroAirborne = false;
	HeroSquashAge = 9.f;
	Fantassin.Reset();
	Severe.Reset();
	Demain.Reset();
	Breche.Reset();
	Rig.Reset();
	HeroPawn.Reset();
	HeroId = NAME_None;
}

void ABSAaaWorld::OnHeroStage(const FBSHeroStageFx& Fx)
{
	// ABSVfxWorld lève la pierre et la lumière ; ici l'air et les planches : poussière qui roule, Faille qui se referme
	const FVector Up(0, 0, 1);
	const FVector Chest = Fx.Location + FVector(0, 0, 95);
	if (Fx.Kind == TEXT("slam"))
	{
		Air.Play(TEXT("hero_slam"), Fx.Location, 0.f, DustUnder());
		PlayFlip(TEXT("hero_dust"), Fx.Location, Up, Fx.Color, 1.f, Fx.bFull ? 1.5f : 1.f);
	}
	else if (Fx.Kind == TEXT("rift"))
	{
		PlayFlip(TEXT("hero_rift"), Chest, Up, Fx.Color, Fx.bFull ? 1.f : 0.6f);
		PlayFlip(TEXT("hero_dust"), Fx.Location, Up, Fx.Color);
	}
	else if (Fx.Kind == TEXT("echo"))
	{
		PlayFlip(TEXT("dash"), Fx.Location, Fx.Forward, Fx.Color);
	}
	else if (Fx.Kind == TEXT("rise"))
	{
		PlayFlip(TEXT("hero_rise"), Chest, Up, Fx.Color, Fx.bFull ? 1.f : 0.6f);
	}
	else if (Fx.Kind == TEXT("fall") || Fx.Kind == TEXT("dust"))
	{
		PlayFlip(TEXT("hero_dust"), Fx.Location, Up, Fx.Color, 1.f, Fx.Kind == TEXT("fall") ? 1.1f : 0.8f);
	}
}

void ABSAaaWorld::HeroStruck(AActor* Target, bool bCrit, bool bArea, bool bFinisher, bool bHeavy, FName DamageType, const FVector& Dir, bool bItem)
{
	using namespace BSAaaHitDetail;
	if (!Target || !HeroPawn.IsValid())
	{
		return;
	}
	++HitsHeard;
	if (Parry.Has(Target, Clock))
	{
		return; // paré à cette image : le bouclier a déjà répondu
	}
	const FVector At = Contact(*Target, HeroPawn->GetActorLocation());
	const FVector Along = Dir.IsNearlyZero() ? (Target->GetActorLocation() - HeroPawn->GetActorLocation()).GetSafeNormal2D() : Dir.GetSafeNormal();
	const bool bBig = bCrit || bFinisher || bHeavy;
	// Un objet frappe à la couleur du métal : la teinte du héros reste celle de ses propres gestes
	const FLinearColor Tint = bItem ? BSAaaRecipes::ItemSteel() : HeroColor;
	Strike(Target, At, Tint, bCrit, bBig);
	const EWeight Weight = bFinisher ? EWeight::Finisher : bCrit ? EWeight::Crit : bHeavy ? EWeight::Heavy : EWeight::Light;
	// Un seul coup entier à l'écran : la cible du joueur. Les voisins du même geste et les objets n'en sont que le rappel
	const bool bAimed = !bItem && FBSVfxHitRoles::Aimed(HeroPawn->GetActorLocation(), HeroPawn->GetActorForwardVector(), Target->GetActorLocation());
	const EBSVfxHitRole Part = bItem ? EBSVfxHitRole::Echo : HitRoles.Take(Clock, bAimed, static_cast<int32>(Weight));
	if (Part != EBSVfxHitRole::Mute && !(bItem && LastStruckS == Clock))
	{
		PlayFlip(FBSAaaFlipConfig::HitEffect(bArea, bCrit, bFinisher, bHeavy), At, Along, Tint, 1.f, Part == EBSVfxHitRole::Full ? 1.f : 0.45f);
	}
	LastStruckS = Clock;
	// Le type propre du héros (Brèche, Demain-9) est déjà dans son coup : ni tourbillon ni cristaux de Faille par-dessus
	const bool bOwnType = !bItem && !HeroOwnType.IsNone() && DamageType == HeroOwnType;
	const FString Element = bOwnType ? FString() : Flip.Config.Elements.Json.TextOr(DamageType.ToString(), FString());
	if (!Element.IsEmpty() && (bItem || Part == EBSVfxHitRole::Full) && Clock - LastElementS > ElementEveryS)
	{
		LastElementS = Clock;
		// Couleur de l'élément, jamais celle du héros : feu orange, foudre bleue, Faille violette
		const FLinearColor Own = BSVfxMath::HexToLinear(Feedback.TextOr(FString(TEXT("sparks.colors.")) + DamageType.ToString(), FString()), HeroColor);
		PlayFlip(*Element, At, Along, Own, 0.35f, 0.8f);
		if (Vfx.IsValid())
		{
			const int32 Serial = HitSerial;
			// Durée 0 : l'élément suit la densité du moment, sans être compté une deuxième fois après l'éclat
			Vfx->Play(At, 0.f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::ElementHit(Sim, Cfg, Element, At, Along, Own, Serial); }, 3);
		}
	}
	if (!Vfx.IsValid())
	{
		return;
	}
	const IBSHittable* Hittable = Cast<IBSHittable>(Target);
	const EMatter Matter = Hittable && Hittable->IsStone() ? EMatter::Stone : BSAaaRecipes::MatterOf(IdOf(Target).ToString());
	const FString Id = IdOf(Target).ToString();
	++HitSerial;
	Vfx->PlayHit(At, bBig, bArea, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::Struck(Sim, Cfg, Matter, Weight, At, Along, Tint, HitSerial, bCrit, Cfg.RemainsOf(Id), Part); });
}

void ABSAaaWorld::OnRigHit(const FBSMatchHit& Hit)
{
	if (!Hit.bItem && Fantassin.IsValid())
	{
		return; // déjà montré par OnFantassinHit : le même coup passe aussi par UBSMatchHeroRig
	}
	const bool bFinisher = Hit.Tag == TEXT("finisher");
	const bool bHeavy = Hit.Tag == TEXT("dash_attack") || Hit.Tag == TEXT("plunge") || Hit.Tag == TEXT("plunge_stab") || Hit.Tag == TEXT("ultimate");
	const bool bParried = Parry.Has(Hit.Target.Get(), Clock);
	HeroStruck(Hit.Target.Get(), Hit.bCrit, Hit.bArea, bFinisher, bHeavy, Hit.DamageType, Hit.Direction, Hit.bItem);
	if (!bParried && !Hit.bItem && HeroId == TEXT("severe") && !Hit.bArea && (bFinisher || Hit.Tag == TEXT("combo")) && Hit.Target.IsValid() && HeroPawn.IsValid() && Vfx.IsValid())
	{
		// Croissant de Sévère (`roster_kit.gd > crescent_hit`) : langue de feu dans le sens du coup, plus haute au final
		const FVector At = BSAaaHitDetail::Contact(*Hit.Target, HeroPawn->GetActorLocation());
		Vfx->Play(At, 0.f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::SevereHit(Sim, Cfg, At, Hit.Direction, bFinisher); }, bFinisher ? 1 : 3);
	}
}

// --- Gestes du héros ------------------------------------------------------------------------------------------------

void ABSAaaWorld::ReadDodge(const AActor* Hero)
{
	ABSAaaWorld* W = Find(Hero);
	if (!W || !W->Vfx.IsValid() || !Hero || Hero != W->HeroPawn.Get())
	{
		return;
	}
	const FVector Chest = Hero->GetActorLocation() + FVector(0, 0, 20);
	const FVector Along = Hero->GetVelocity().IsNearlyZero() ? Hero->GetActorForwardVector() : Hero->GetVelocity().GetSafeNormal2D();
	W->Vfx->Play(Chest, 0.4f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::ReadDodge(Sim, Cfg, Chest, Along); });
}

void ABSAaaWorld::Rebound(const AActor* Hero, float Heat, bool bTemper)
{
	ABSAaaWorld* W = Find(Hero);
	if (!W || !W->Vfx.IsValid() || !Hero || Hero != W->HeroPawn.Get())
	{
		return;
	}
	const FVector Along = Hero->GetActorForwardVector();
	const FVector Tip = W->HeroLook->WeaponAt(*W->HeroPawn) + Along * 45.0;
	W->Vfx->Play(Tip, 0.3f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::Rebound(Sim, Cfg, Tip, Along, W->HeroColor, Heat, bTemper); }, bTemper ? 1 : 3);
}

void ABSAaaWorld::CoolWeapon(const AActor* Hero)
{
	ABSAaaWorld* W = Find(Hero);
	if (!W || !W->Vfx.IsValid() || !Hero || Hero != W->HeroPawn.Get())
	{
		return;
	}
	const FVector At = W->HeroLook->WeaponAt(*W->HeroPawn);
	W->Vfx->Play(At, 0.5f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::CoolWeapon(Sim, Cfg, At); }, 3);
}

void ABSAaaWorld::RushBreath(const AActor* Hero, bool bWhole)
{
	ABSAaaWorld* W = Find(Hero);
	if (!W || !W->Vfx.IsValid() || !Hero || Hero != W->HeroPawn.Get())
	{
		return;
	}
	const FVector Along = Hero->GetVelocity().IsNearlyZero() ? Hero->GetActorForwardVector() : Hero->GetVelocity().GetSafeNormal2D();
	const FVector At = bWhole ? W->HeroLook->WeaponAt(*W->HeroPawn) : Hero->GetActorLocation();
	W->Vfx->Play(At, 0.5f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		if (bWhole) { BSAaaRecipes::RushReady(Sim, Cfg, At, Hero->GetActorForwardVector(), W->HeroColor); }
		else { BSAaaRecipes::TiredRush(Sim, Cfg, At, Along); }
	}, 1);
}

void ABSAaaWorld::SetWeaponHeat(const AActor* Hero, float Heat)
{
	ABSAaaWorld* W = Find(Hero);
	if (W && Hero && Hero == W->HeroPawn.Get()) { W->WeaponHeat = Heat; }
}

void ABSAaaWorld::StepWeapon(float Dt)
{
	const APawn* Pawn = HeroPawn.Get();
	if (!Pawn) { WeaponHeat = 0.f; }
	HeroLook->SetWeaponHeat(WeaponHeat);
	if (WeaponHeat < 1.f || IsFrozen() || Pawn->IsHidden()) { return; }
	WeaponDripIn -= Dt;
	if (WeaponDripIn > 0.f) { return; }
	WeaponDripIn = BSAaaRecipes::HotWeaponEveryS;
	const FVector At = HeroLook->WeaponAt(*Pawn) + Pawn->GetActorForwardVector() * 25.0;
	const FVector Travel = Pawn->GetVelocity();
	const int32 Serial = ++WeaponDrips;
	Vfx->Play(At, 0.4f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::HotWeapon(Sim, Cfg, At, Travel, HeroColor, Serial); }, 3);
}

void ABSAaaWorld::SquashHero(float Wide, float Tall)
{
	HeroSquash = FVector(Wide, Wide, Tall);
	HeroSquashAge = 0.f;
}

void ABSAaaWorld::StepHeroBody(float Dt)
{
	const ACharacter* Hero = Cast<ACharacter>(HeroPawn.Get());
	USkeletalMeshComponent* Mesh = Hero ? Hero->GetMesh() : nullptr;
	if (!Mesh)
	{
		bHeroSquashed = bHeroAirborne = false;
		return;
	}
	const bool bAir = Hero->GetCharacterMovement() && Hero->GetCharacterMovement()->IsFalling();
	if (bHeroAirborne && !bAir && HeroId != TEXT("severe")) // elle lévite et se pose sans s'écraser
	{
		SquashHero(1.2f, 0.8f);
	}
	bHeroAirborne = bAir;
	HeroSquashAge += Dt;
	const FVector Now = Mesh->GetRelativeScale3D();
	if (!bHeroSquashed)
	{
		HeroBaseScale = Now;
	}
	else if (!Now.Equals(HeroSetScale, 0.0001))
	{
		// Une transformation a grandi le corps pendant le geste : la taille de repos grandit d'autant
		HeroBaseScale = HeroBaseScale * (Now / HeroSetScale);
	}
	const bool bOn = HeroSquashAge < FBSAaaSquash::HeroBackS;
	if (bOn || bHeroSquashed)
	{
		HeroSetScale = HeroBaseScale * FBSAaaSquash::HeroScale(HeroSquash, HeroSquashAge);
		Mesh->SetRelativeScale3D(HeroSetScale);
	}
	bHeroSquashed = bOn;
}

void ABSAaaWorld::OnFantassinHit(AActor* Target, const FBSHitPacket& Packet, int32)
{
	const bool bHeavy = Packet.Tag == EBSHitTag::DashAttack || Packet.Tag == EBSHitTag::PlungeStab || Packet.Tag == EBSHitTag::ChargeThrust
		|| Packet.Tag == EBSHitTag::RisingSlash || Packet.Tag == EBSHitTag::Devour || Packet.Tag == EBSHitTag::RustBurst;
	HeroStruck(Target, Packet.bCrit, Packet.bArea, Packet.Tag == EBSHitTag::Finisher, bHeavy, NAME_None, Packet.Direction);
}

void ABSAaaWorld::OnFantassin(const FBSCombatEventData& Event)
{
	const FVector Feet = HeroFeet();
	constexpr float M = BSVfxMath::CmPerM;
	switch (Event.Type)
	{
	case EBSCombatEvent::SwingStart:
		HeroLook->Swing(Event.bFinisher || Event.bMoulinet);
		break;
	case EBSCombatEvent::SwingActive:
		if (Event.ActiveIndex == 0 && Event.bMoulinet)
		{
			Air.Play(TEXT("fantassin_moulinet"), Feet, Event.Reach * M, DustUnder(), 0.1f);
		}
		else if (Event.ActiveIndex == 0 && Event.bFinisher)
		{
			Air.Play(TEXT("fantassin_finisher"), Feet + Event.Dir * (Event.Reach * M * 0.6f), Event.Reach * M, DustUnder());
		}
		break;
	case EBSCombatEvent::DashStart:
		SquashHero(1.25f, 0.8f);
		PlayFlip(TEXT("dash"), Feet, Event.Dir, HeroColor);
		break;
	case EBSCombatEvent::Jump:
		SquashHero(0.85f, 1.2f);
		break;
	case EBSCombatEvent::PlungeDive:
		SquashHero(0.8f, 1.25f);
		break;
	case EBSCombatEvent::LungeStart:
		SquashHero(1.3f, 0.8f);
		break;
	case EBSCombatEvent::PlungeLand:
		Air.Play(TEXT("fantassin_plunge"), Event.From * M, Event.Reach * M, DustUnder());
		break;
	default:
		break;
	}
}

void ABSAaaWorld::OnFantassinKit(const FBSFantassinEventData& Event)
{
	// Lancer de lame et ultime (`hero_skill.gd`, `hero_ultimate.gd`) : le corps accompagne le bras
	if (Event.Type == EBSFantassinEvent::BladeThrow) { SquashHero(1.15f, 0.9f); }
	else if (Event.Type == EBSFantassinEvent::UltWindup)
	{
		SquashHero(0.8f, 1.3f);
		UltBegins(Event.Radius); // durée de la préparation (s)
	}
	else if (Event.Type == EBSFantassinEvent::UltRelease) { UltStrikes(); }
	else if (Event.Type == EBSFantassinEvent::UltCancel) { UltFails(); }
}

void ABSAaaWorld::OnSevere(const FBSSevereEventInfo& Event)
{
	const FVector Feet = HeroFeet();
	switch (Event.Kind)
	{
	case EBSSevereEventKind::Attacked:
		HeroLook->Swing(Event.Step >= 2);
		break;
	case EBSSevereEventKind::CrescentThrown:
		if (Event.Step >= 2) { Air.Play(TEXT("severe_cast"), Feet, 0.f, DustUnder()); }
		break;
	case EBSSevereEventKind::CrescentSplit:
		Air.Play(TEXT("severe_split"), Event.Location, 0.f, DustUnder());
		break;
	case EBSSevereEventKind::Eruption:
		Air.Play(TEXT("severe_eruption"), Event.Location, Event.RadiusCm, DustUnder());
		PlayFlip(TEXT("explosion"), Event.Location, FVector(0, 0, 1), Flip.Config.ExplosionColor, 1.f, Event.RadiusCm / Flip.Config.ExplosionRef);
		break;
	case EBSSevereEventKind::FanRelease:
		Air.Play(TEXT("severe_fan"), Feet, 0.f, DustUnder());
		break;
	case EBSSevereEventKind::DashStart:
		SquashHero(1.25f, 0.8f);
		PlayFlip(TEXT("dash"), Feet, Event.Direction, HeroColor);
		break;
	case EBSSevereEventKind::UltimateWindup:
		SquashHero(0.86f, 1.22f); // elle se tend vers le haut, puis tout le corps pousse la vague
		UltBegins(Event.Seconds);
		break;
	case EBSSevereEventKind::UltimateWave:
		if (Event.Name != TEXT("echo"))
		{
			SquashHero(1.24f, 0.8f);
			UltStrikes();
		}
		break;
	case EBSSevereEventKind::UltimateCancel:
	case EBSSevereEventKind::Died:
		UltFails();
		break;
	default:
		break;
	}
}

void ABSAaaWorld::OnDemain(const FBSDemain9EventInfo& Event)
{
	switch (Event.Kind)
	{
	case EBSDemain9EventKind::SwingActive:
		if (Event.ActiveIndex == 0 && Event.bFinisher) { Air.Play(TEXT("demain_finisher"), Event.From + Event.Direction * 120.0, 0.f, DustUnder()); }
		break;
	case EBSDemain9EventKind::DashStart:
		SquashHero(1.25f, 0.8f);
		PlayFlip(TEXT("dash"), Event.From, Event.Direction, HeroColor);
		break;
	case EBSDemain9EventKind::Jump:
		SquashHero(0.85f, 1.2f);
		break;
	case EBSDemain9EventKind::DiveStart:
		SquashHero(0.8f, 1.25f);
		break;
	case EBSDemain9EventKind::LungeStart:
		SquashHero(1.3f, 0.8f);
		break;
	case EBSDemain9EventKind::UltimateWindup:
		SquashHero(1.15f, 0.82f);
		UltBegins(static_cast<float>(Event.Ticks) * FBSDemain9Kit::TickSeconds);
		break;
	case EBSDemain9EventKind::UltimateRelease:
		SquashHero(0.8f, 1.28f);
		UltStrikes();
		bImageDue = true; // elle part, son image reste
		break;
	case EBSDemain9EventKind::UltimateStrike:
		UltStage->Hush.Strike();
		bImageDue = true;
		break;
	case EBSDemain9EventKind::UltimateEcho:
		UltStage->Hush.Strike();
		break;
	case EBSDemain9EventKind::UltimateCancel:
		UltFails();
		break;
	case EBSDemain9EventKind::UltimateLand:
		SquashHero(1.25f, 0.78f);
		break;
	case EBSDemain9EventKind::DiveLand:
		Air.Play(TEXT("demain_dive"), Event.From, FMath::Max(Event.RadiusCm, 160.f), DustUnder());
		break;
	case EBSDemain9EventKind::EchoFired:
		Air.Play(TEXT("demain_echo"), Event.From, FMath::Max(Event.ReachCm, 120.f), DustUnder());
		break;
	default:
		break;
	}
}

void ABSAaaWorld::OnBreche(const FBSBrecheEventInfo& Event)
{
	switch (Event.Kind)
	{
	case EBSBrecheEventKind::SwingStart:
		HeroLook->Swing(Event.Step >= 2);
		break;
	case EBSBrecheEventKind::Wave:
	case EBSBrecheEventKind::GuardBurst:
	case EBSBrecheEventKind::PlungeLand:
		Air.Play(TEXT("breche_wave"), Event.From, Event.RadiusCm, DustUnder());
		break;
	case EBSBrecheEventKind::RempartHit:
	case EBSBrecheEventKind::RamHit:
		Air.Play(TEXT("breche_hit"), Event.From, 0.f, DustUnder());
		break;
	case EBSBrecheEventKind::Jump:
		SquashHero(0.85f, 1.2f);
		break;
	case EBSBrecheEventKind::PlungeStart:
		SquashHero(0.8f, 1.25f);
		break;
	case EBSBrecheEventKind::UltWindup:
		SquashHero(1.12f, 0.84f);
		UltBegins(Event.DurationS);
		break;
	case EBSBrecheEventKind::UltRelease:
		UltStrikes();
		break;
	case EBSBrecheEventKind::UltCancel:
		UltFails();
		break;
	case EBSBrecheEventKind::RamStart:
		SquashHero(1.25f, 0.8f);
		PlayFlip(TEXT("dash"), Event.From, Event.Direction, HeroColor);
		break;
	default:
		break;
	}
}

void ABSAaaWorld::OnItem(int32 Slot, const FBSItemDef& Item)
{
	const UBSProgressionSubsystem* Run = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	if (!Run || Run->IsReplaying() || Slot != Run->LocalSlot || !Vfx.IsValid())
	{
		return;
	}
	FLinearColor Tint(0.7f, 0.72f, 0.75f);
	for (const FBSRarityDef& Rarity : Run->GetData().Items.Rarities)
	{
		if (Rarity.Id == Item.Rarity) { Tint = BSVfxMath::HexToLinear(Rarity.Color, Tint); }
	}
	const float PillarM = Pickup.Json.NumberOr(Item.Rarity + TEXT(".pillar"), 0.f);
	const float Seconds = Pickup.Json.NumberOr(Item.Rarity + TEXT(".seconds"), 0.45f);
	const FVector Feet = HeroFeet();
	Vfx->Play(Feet, Seconds, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		BSAaaRecipes::ItemPickup(Sim, Cfg, Feet, Tint, PillarM, Seconds, Aaa.IntOr(TEXT("pickup.embers"), 14), Aaa.NumberOr(TEXT("pickup.light_energy"), 2.4f),
			Aaa.NumberOr(TEXT("pickup.light_range"), 3.5f) * BSVfxMath::CmPerM, Aaa.NumberOr(TEXT("pickup.pillar_width"), 0.34f) * BSVfxMath::CmPerM);
	});
}

void ABSAaaWorld::OnLevel(int32 Slot, int32)
{
	const UBSProgressionSubsystem* Run = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	const AActor* Hero = Run && !Run->IsReplaying() ? Run->HeroOf(Slot) : nullptr;
	if (!Hero)
	{
		return;
	}
	// Un signal par niveau : ceux de la même image font un seul effet, joué au prochain Tick
	for (FNewLevels& L : NewLevels)
	{
		if (L.Hero.Get() == Hero)
		{
			++L.Count;
			return;
		}
	}
	FNewLevels& L = NewLevels.AddDefaulted_GetRef();
	L.Hero = Hero;
	L.Count = 1;
}

void ABSAaaWorld::StepLevels()
{
	for (const FNewLevels& L : NewLevels)
	{
		if (const AActor* Hero = L.Hero.Get()) { LevelUp(Hero, L.Count); }
	}
	NewLevels.Reset();
}

void ABSAaaWorld::LevelUp(const AActor* Hero, int32 Levels)
{
	ABSAaaWorld* W = Find(Hero);
	if (!W || !W->Vfx.IsValid() || Levels <= 0)
	{
		return;
	}
	const bool bAlly = Hero != W->HeroPawn.Get();
	const FBSAaaLevelUpLook Look = W->LevelLook.For(Levels, bAlly);
	const FVector Feet = Hero->GetActorLocation() - FVector(0, 0, Hero->GetSimpleCollisionHalfHeight());
	const APlayerController* PC = Hero->GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Feet - Hero->GetActorForwardVector() * 500.0;
	W->Vfx->Play(Feet, Look.Seconds, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::LevelUp(Sim, Cfg, Feet, Look, Eye); }, bAlly ? 3 : 1);
	if (!bAlly) { W->Air.Play(TEXT("level_up"), Feet, 0.f, W->DustUnder()); }
}

// --- Orbes ----------------------------------------------------------------------------------------------------------

void ABSAaaWorld::StepOrbs(float Dt)
{
	for (int32 I = Orbs.Num() - 1; I >= 0; --I)
	{
		const ABSEnemyProjectile* Shot = Orbs[I].Actor.Get();
		const bool bLive = Shot && !Shot->IsActorBeingDestroyed() && (Shot->IsReflected() ? Shot->IsActorTickEnabled() : Shot->CanReceiveHeroHit());
		if (!bLive)
		{
			Orbs.RemoveAt(I);
			continue;
		}
		Flip.FeedOrb(Orbs[I].Key, Shot->GetActorLocation(), Flip.Config.OrbRef * FBSAaaFlip::OrbScale(static_cast<float>((Shot->GetActorLocation() - View.At).Size())), Shot->IsReflected() ? OrbReflected : OrbColor, Dt);
	}
}
