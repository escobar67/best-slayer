#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHeroCombat.h"

/**
 * Étiquette d'un coup reçu par un boss : elle choisit le gain de déséquilibre (`bosses.json > stagger`, dont `tag_gains`
 * pour Brèche, Sévère et Demain-9). Pur, testé dans le cloud.
 */
namespace BSBossHitTag
{
	/** Coup du Fantassin sans étiquette libre (paquet d'un kit qui ne remplit que Tag). */
	inline FName OfKind(EBSHitTag Tag)
	{
		return FName(BSHeroTags::Name(Tag));
	}

	/**
	 * Étiquette Godot du paquet (`damage_packet.gd > tag`) si elle est remplie, sinon celle de la nature du coup.
	 * Sans cette priorité, tous les coups des trois autres héros comptaient comme « combo ».
	 */
	inline FName Of(FName PacketTag, EBSHitTag Kind)
	{
		return PacketTag.IsNone() ? OfKind(Kind) : PacketTag;
	}
}
