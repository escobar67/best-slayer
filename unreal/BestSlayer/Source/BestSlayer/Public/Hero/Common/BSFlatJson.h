#pragma once

#include "CoreMinimal.h"

/**
 * JSON du jeu aplati en clés à points, pour que la logique pure des héros lise ses réglages sans moteur.
 * Règle (la même côté moteur, FBSFlatJsonLoader, et côté cloud, `modules/heros_commun.fixture.sh`) :
 *  - un objet ajoute « <clé>. » au préfixe, une liste « <index>. » (à partir de 0) ;
 *  - un nombre est gardé tel quel, un booléen devient 1 ou 0, une chaîne est gardée comme texte ;
 *  - les clés qui commencent par « _ » (documentation) sont ignorées, ainsi que tout ce qu'elles contiennent.
 * Exemples (`heroes/severe.json`) : « attack.combo_damage.0 » = 11, « orbit.patterns.1.name » = « taille »,
 * « combos.charge.blast_on_contact » = 1.
 */
class BESTSLAYER_API FBSFlatJson
{
public:
	struct FEntry
	{
		FString Key;
		float Number = 0.f;
		FString Text;
		bool bIsNumber = true;
	};

	TArray<FEntry> Entries;

	void AddNumber(const FString& Key, float Value);
	/** Remplace un nombre déjà lu, ou l'ajoute. */
	void SetNumber(const FString& Key, float Value);
	void AddText(const FString& Key, const FString& Value);

	bool Has(const FString& Key) const { return Find(Key) != nullptr; }
	/** Nombre à Key ; faux si absent ou texte. */
	bool Number(const FString& Key, float& Out) const;
	float NumberOr(const FString& Key, float Default) const;
	int32 IntOr(const FString& Key, int32 Default) const;
	bool BoolOr(const FString& Key, bool Default) const;
	/** Texte à Key ; faux si absent ou nombre. */
	bool Text(const FString& Key, FString& Out) const;
	FString TextOr(const FString& Key, const FString& Default) const;
	/** Longueur d'une liste : nombre d'index consécutifs i tels qu'une clé « Prefix.i » ou « Prefix.i.… » existe. */
	int32 ArrayNum(const FString& Prefix) const;
	/** Vrai si une clé commence par « Prefix. » (un objet présent). */
	bool HasObject(const FString& Prefix) const;
	/** Liste de nombres « Prefix.0 », « Prefix.1 »… */
	TArray<float> Numbers(const FString& Prefix) const;
	/** Liste de textes « Prefix.0 », « Prefix.1 »… */
	TArray<FString> Texts(const FString& Prefix) const;
	/** Valeur [min, max] ou nombre seul (`hero_moves.gd > scaled`) : renvoie (min, max), égaux pour un nombre seul. */
	bool Range(const FString& Key, float& OutMin, float& OutMax) const;

	/** Clé d'un élément de liste : « Prefix.Index ». */
	static FString Key(const FString& Prefix, int32 Index);
	/** Clé d'un champ : « Prefix.Field » (Prefix vide : Field). */
	static FString Key(const FString& Prefix, const FString& Field);

	const FEntry* Find(const FString& Key) const;
};

/**
 * Lecture de réglages avec erreurs nommées : une clé obligatoire absente est signalée par « fichier > clé ».
 * Usage : FBSFlatReader R(Json, TEXT("severe.json"), Errors); C.Range = R.Num(TEXT("attack.range"));
 */
class BESTSLAYER_API FBSFlatReader
{
public:
	FBSFlatReader(const FBSFlatJson& InJson, const FString& InFile, TArray<FString>& InErrors)
		: Json(InJson), File(InFile), Errors(InErrors) {}

	/** Nombre obligatoire (0 et une erreur s'il manque). */
	float Num(const FString& Key) const;
	/** Nombre facultatif. */
	float Opt(const FString& Key, float Default) const { return Json.NumberOr(Key, Default); }
	int32 Int(const FString& Key) const;
	int32 OptInt(const FString& Key, int32 Default) const { return Json.IntOr(Key, Default); }
	bool OptBool(const FString& Key, bool Default) const { return Json.BoolOr(Key, Default); }
	/** Liste de nombres obligatoire (au moins MinCount éléments). */
	TArray<float> Nums(const FString& Key, int32 MinCount) const;
	const FBSFlatJson& Raw() const { return Json; }

private:
	const FBSFlatJson& Json;
	FString File;
	TArray<FString>& Errors;
};
