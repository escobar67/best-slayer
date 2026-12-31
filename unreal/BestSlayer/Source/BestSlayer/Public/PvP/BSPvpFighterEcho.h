#pragma once

#include "Combat/BSHeroCombatComponent.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Presentation/BSCombatFxSim.h"
#include "BSPvpFighterEcho.generated.h"

class ABSVfxWorld;
class UBSMatchHeroRig;
struct FBSMatchHit;

/**
 * Ce que le joueur voit et entend d'un héros du Débordement qui n'est pas le sien : lame du Fantassin, impacts de tous,
 * et les sons du Fantassin depuis sa place (les trois autres kits jouent déjà les leurs). Les effets de kit viennent
 * d'ABSVfxWorld::Accompany. Présentation seulement : priorité 3, réduite la première quand l'écran est chargé ; ni
 * secousse, ni vibration, ni chiffre de dégâts. Un allié (UBSMatchHeroRig::SetAside) s'entend plus bas et se voit en retrait.
 *
 * Usage (ABSPvpDirector::WireFighter) : UBSPvpFighterEcho::Attach(*Corps, *Volant).
 */
UCLASS()
class BESTSLAYER_API UBSPvpFighterEcho : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Le pose sur Body et l'abonne ; sans effet s'il y est déjà ou sans affichage. */
	static void Attach(ACharacter& Body, UBSMatchHeroRig& Rig);

private:
	void Listen(UBSMatchHeroRig& InRig);
	void ShowHit(const FBSMatchHit& Hit);
	void HandleKit(const FBSFantassinEventData& Event);
	UFUNCTION() void HandleCombat(const FBSCombatEventInfo& Event);
	UFUNCTION() void HandleLanded(const FBSHitLandedInfo& Hit);
	UFUNCTION() void HandleHurt(const FBSHeroHurtInfo& Hurt);
	UFUNCTION() void HandleReflected(int32 Count, FName SoundEvent);
	void Slash(const FVector& Dir, float ReachCm, float HalfDeg, float Side, float TiltDeg, bool bFinisher, float LifeS, float Weight, int32 Step = INDEX_NONE);
	void Say(const FString& CueName, const FVector& At, float Pitch = 1.f) const;
	/** Recul des sons d'un allié (dB) ; 0 pour un adversaire. */
	float AsideDb() const;
	/** Où dessiner : le monde d'effets, ou le compagnon d'un allié, dont les effets sont en retrait. */
	ABSVfxWorld* Stage() const;

	TWeakObjectPtr<UBSHeroCombatComponent> Combat;
	FBSCombatFxConfig Config;
	FLinearColor HeroColor = FLinearColor::White;
	int32 Serial = 0;
	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	/** Étoiles de l'image en cours : une au plus, un balayage dans la foule reste lisible ; trois pour un allié, une par cible. */
	uint64 HitFrame = 0;
	TArray<TWeakObjectPtr<const AActor>> HitStars;
};
