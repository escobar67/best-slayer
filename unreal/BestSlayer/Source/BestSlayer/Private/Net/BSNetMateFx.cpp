#include "Net/BSNetMateFx.h"

#include "Audio/BSAudioSubsystem.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Items/BSHeroItemsComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetSpace.h"
#include "Presentation/BSModelPresenter.h"
#include "PvP/BSPvpFighterEcho.h"
#include "Vfx/BSVfxWorld.h"

void BSNetMateFx::Follow(ACharacter& Ally, UBSMatchHeroRig& Rig, const FBSNetConfig& Rules)
{
	UWorld* World = Ally.GetWorld();
	if (!World) { return; }
	Rig.SetAside(Rules.AllySoundDb);
	Rig.FollowToldDeaths();
	ABSVfxWorld::Accompany(*World, Ally, Rules.AllyFxShare);
	UBSPvpFighterEcho::Attach(Ally, Rig);
}

void BSNetMateFx::KeepEars(ACharacter& Mine)
{
	const UWorld* World = Mine.GetWorld();
	if (UBSAudioSubsystem* Audio = World ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr) { Audio->FollowHero(&Mine); }
}

void BSNetMateFx::Landed(ACharacter& Hero, UBSMatchHeroRig& Rig, const FBSMatchHit& Hit)
{
	AActor* Target = Hit.Target.Get();
	if (!Target || Hit.Damage <= 0) { return; }
	UBSHeroCombatComponent* Fantassin = Hit.bItem ? nullptr : Hero.FindComponentByClass<UBSHeroCombatComponent>();
	if (Fantassin)
	{
		// Les deux annonces, comme le vrai coup : effets et relevé d'un côté, sons et recul du touché de l'autre
		FBSHitPacket Packet;
		Packet.BaseDamage = static_cast<float>(Hit.Damage);
		Packet.From = Hero.GetActorLocation() / BSNetSpace::CmPerM;
		Packet.Direction = Hit.Direction;
		Packet.Tag = BSHeroTags::FromName(Hit.Tag.ToString());
		Packet.TagName = Hit.Tag;
		Packet.bCrit = Hit.bCrit;
		Packet.bArea = Hit.bArea;
		Packet.bPhysical = Hit.DamageType == TEXT("physique");
		Packet.DamageType = Hit.DamageType;
		Packet.Source = &Hero;
		Fantassin->OnHitLanded.Broadcast(Target, Packet, Hit.Damage);
		FBSHitLandedInfo Info;
		Info.Target = Target;
		Info.FinalDamage = Hit.Damage;
		Info.bCrit = Hit.bCrit;
		Info.Kind = static_cast<EBSHitKind>(static_cast<uint8>(Packet.Tag));
		Info.Direction = Hit.Direction;
		Info.bArea = Hit.bArea;
		Fantassin->OnHitLandedBP.Broadcast(Info);
		return;
	}
	UBSDemain9KitComponent* Demain = Hit.bItem ? nullptr : Hero.FindComponentByClass<UBSDemain9KitComponent>();
	if (Demain)
	{
		// L'étoile de sa Percée et de son Élan se pose sur le corps touché : il lui faut sa taille
		FBSDemain9HitInfo Info;
		Info.Target = Target;
		Info.FinalDamage = Hit.Damage;
		Info.bCrit = Hit.bCrit;
		Info.bArea = Hit.bArea;
		Info.Tag = Hit.Tag;
		Info.DamageType = Hit.DamageType;
		Info.Direction = Hit.Direction;
		Info.TargetRadius = Target->GetSimpleCollisionRadius();
		Info.TargetHeight = 2.f * Target->GetSimpleCollisionHalfHeight();
		Info.ImpactPoint = Target->GetActorLocation() - Hit.Direction * Info.TargetRadius;
		Info.TargetFeet = Target->GetActorLocation() - FVector(0.0, 0.0, 0.5 * Info.TargetHeight);
		Demain->OnDemain9HitBP.Broadcast(Info); // le volant relaie : son, étoile, compte
		return;
	}
	// Sens du coup, pour le recul du corps touché : ce que le kit de Sévère ou de Brèche dit d'ordinaire
	if (UBSModelPresenter* Struck = Target->FindComponentByClass<UBSModelPresenter>()) { Struck->NotifyStruck(Hit.Direction, Hit.bCrit); }
	Rig.Land(Hit);
	if (UBSHeroItemsComponent* Items = Hit.bItem ? nullptr : Rig.GetItems()) { Items->HearHit(*Target, Hit.Tag.ToString(), Hit.Damage); }
}

void BSNetMateFx::Hurt(ACharacter& Ally, const UBSMatchHeroRig& Rig)
{
	const UBSAudioSubsystem::FAside Low(&Ally, Rig.GetAsideDb());
	UBSAudioSubsystem::Cue(&Ally, FString(TEXT("hero.hurt")), Ally.GetActorLocation(), Rig.HeroId.ToString());
}
