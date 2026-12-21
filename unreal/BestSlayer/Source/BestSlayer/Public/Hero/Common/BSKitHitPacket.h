#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHittable.h"
#include "Hero/Common/BSHeroWorld.h"

/**
 * Passage d'un coup du kit (FBSKitHit, logique pure) au paquet que la cible résout (FBSHitPacket, IBSHittable).
 * Côté moteur seulement (FName, AActor) : les composants des héros du roster l'appellent dans leur ApplyHit.
 * L'étiquette et le type Godot passent tels quels dans TagName et DamageType ; Tag (enum du Fantassin) devient
 * Finisher pour l'étiquette « finisher », Combo sinon. Le coup est physique si son type est « physique ».
 */
namespace BSKitHitPacket
{
	inline FBSHitPacket Make(const FBSKitHit& Hit, const FVector& TargetFeet, bool bCrit, float CritDamage, float DamageStat,
		AActor* Source)
	{
		FBSHitPacket P;
		P.BaseDamage = Hit.Damage;
		P.Knockback = Hit.Knockback;
		P.From = Hit.From;
		const FVector Flat(TargetFeet.X - Hit.From.X, TargetFeet.Y - Hit.From.Y, 0.0);
		P.Direction = Flat.SizeSquared() > 1e-6 ? Flat.GetSafeNormal() : FVector(1, 0, 0);
		P.Tag = Hit.Tag == TEXT("finisher") ? EBSHitTag::Finisher : EBSHitTag::Combo;
		P.bCrit = bCrit;
		P.CritDamage = CritDamage;
		P.DamageStat = DamageStat;
		P.bArea = Hit.bArea;
		P.bPhysical = Hit.DamageType.IsEmpty() || Hit.DamageType == TEXT("physique");
		P.TagName = FName(*Hit.Tag);
		P.DamageType = FName(*Hit.DamageType);
		P.Source = Source;
		return P;
	}
}
