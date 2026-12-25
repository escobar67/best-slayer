#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Fichier de l'image d'une carte, d'un objet unique ou d'un mutateur, d'après card_art.json. SANS moteur.
 * Ajouts d'Unreal (Data/reglages/ui/cards/card_art.json), sans effet tant qu'ils manquent :
 *  - folder : dossier des images peintes d'Unreal, à la place d'assets/ui/cards ;
 *  - renamed.<clé> : image qui remplace celle d'une pièce de kit ;
 *  - uniques.<premier mot du nom> : image d'un objet unique ;
 *  - mutators.<id> : image d'un mutateur ;
 *  - ground : fond peint derrière l'objet d'une carte.
 */
namespace BSCardArt
{
	/** Chemin relatif à assets/ui de l'emblème Key. */
	inline FString File(const FBSFlatJson& Art, const FString& Key)
	{
		const FString Folder = Art.TextOr(TEXT("folder"), FString());
		const FString Named = Folder.IsEmpty() ? Key : Art.TextOr(FString(TEXT("renamed.")) + Key, Key);
		return (Folder.IsEmpty() ? FString(TEXT("cards/")) : Folder) + FString(TEXT("emblem_")) + Named + FString(TEXT(".png"));
	}

	/** Objet unique : « Lame de Vael » a l'image des Lames ; sans elle, celle de tous les uniques. */
	inline FString Unique(const FBSFlatJson& Art, const FString& Name)
	{
		const FString Prefix = FString(TEXT("uniques."));
		for (const FBSFlatJson::FEntry& Entry : Art.Entries)
		{
			if (!Entry.bIsNumber && Entry.Key.StartsWith(Prefix) && Name.StartsWith(Entry.Key.Mid(Prefix.Len(), Entry.Key.Len() - Prefix.Len()) + FString(TEXT(" ")))) { return File(Art, Entry.Text); }
		}
		return File(Art, Art.TextOr(TEXT("unique"), TEXT("unique")));
	}

	/** Vide : ce mutateur n'a pas d'image. */
	inline FString Mutator(const FBSFlatJson& Art, const FString& Id)
	{
		const FString Key = Art.TextOr(FString(TEXT("mutators.")) + Id, FString());
		return Key.IsEmpty() ? FString() : File(Art, Key);
	}
}
