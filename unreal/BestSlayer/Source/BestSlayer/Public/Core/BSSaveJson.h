#pragma once

#include "CoreMinimal.h"
#include <string>
#include <vector>

/**
 * Valeur JSON ordonnée des fichiers du joueur (profil, partie suspendue, réglages), en logique pure.
 *
 * Pourquoi pas FJsonObject : la somme de contrôle du profil porte sur le texte exact que le jeu Godot écrit (clés triées,
 * « 3.0 », 15 chiffres significatifs). Ici, le même contenu donne le même texte à l'octet près, donc un profil Godot s'ouvre
 * dans Unreal et sa somme de contrôle reste vérifiable. Textes en UTF-8 (std::string) : FString compare sans tenir compte de
 * la casse, ce qui confondrait deux clés.
 *
 *   FBSSaveValue P = FBSSaveValue::Object();
 *   P.Set("kills", 12);
 *   P["stats"]["played"];             // lecture : valeur nulle si la clé manque, jamais de plantage
 *   P.Edit("stats").Set("played", 3); // écriture : crée l'objet au besoin
 */
class BESTSLAYER_API FBSSaveValue
{
public:
	enum class EType : uint8 { Null, Bool, Int, Float, Text, Array, Object };

	FBSSaveValue() = default;
	FBSSaveValue(bool V) : Type(EType::Bool), Whole(V ? 1 : 0) {}
	FBSSaveValue(int32 V) : Type(EType::Int), Whole(V) {}
	FBSSaveValue(int64 V) : Type(EType::Int), Whole(V) {}
	FBSSaveValue(double V) : Type(EType::Float), Real(V) {}
	FBSSaveValue(float V) : Type(EType::Float), Real(V) {}
	FBSSaveValue(const char* V) : Type(EType::Text), Str(V) {}
	FBSSaveValue(const std::string& V) : Type(EType::Text), Str(V) {}
	/** Un const TCHAR* deviendrait un booléen sans rien dire : passer par BSSaveJson::ToUtf8. */
	FBSSaveValue(const void*) = delete;
	static FBSSaveValue Array() { return FBSSaveValue(EType::Array); }
	static FBSSaveValue Object() { return FBSSaveValue(EType::Object); }

	EType GetType() const { return Type; }
	bool IsNull() const { return Type == EType::Null; }
	bool IsNumber() const { return Type == EType::Int || Type == EType::Float; }
	bool IsBool() const { return Type == EType::Bool; }
	bool IsText() const { return Type == EType::Text; }
	bool IsArray() const { return Type == EType::Array; }
	bool IsObject() const { return Type == EType::Object; }

	/** Lecture tolérante : une valeur d'un autre type (ou un nombre non fini) rend le repli. */
	int64 AsInt(int64 Fallback = 0) const;
	double AsDouble(double Fallback = 0.0) const;
	bool AsBool(bool bFallback = false) const { return Type == EType::Bool ? Whole != 0 : bFallback; }
	std::string AsText(const std::string& Fallback = std::string()) const { return Type == EType::Text ? Str : Fallback; }

	// --- Listes et objets ---------------------------------------------------------------------------------------------
	int32 Num() const { return static_cast<int32>(Items.size()); }
	/** Élément d'une liste ou d'un objet, dans l'ordre ; nul hors bornes. */
	const FBSSaveValue& At(int32 Index) const;
	FBSSaveValue* AtMutable(int32 Index) { return Index >= 0 && Index < Num() ? &Items[static_cast<size_t>(Index)] : nullptr; }
	/** Clé d'un objet, dans l'ordre d'insertion. */
	const std::string& KeyAt(int32 Index) const { return Keys[static_cast<size_t>(Index)]; }
	bool Has(const std::string& Key) const { return IndexOf(Key) >= 0; }
	/** Valeur d'une clé ; nulle si elle manque ou si ce n'est pas un objet. */
	const FBSSaveValue& operator[](const std::string& Key) const;
	/** Pose une clé (devient un objet si ce n'en est pas un). */
	void Set(const std::string& Key, const FBSSaveValue& V);
	/** Objet rangé sous Key, à modifier ; créé vide s'il manque ou s'il est d'un autre type. */
	FBSSaveValue& Edit(const std::string& Key) { return Child(Key, EType::Object); }
	/** Liste rangée sous Key, à modifier ; créée vide s'il le faut. */
	FBSSaveValue& EditArray(const std::string& Key) { return Child(Key, EType::Array); }
	void Remove(const std::string& Key);
	void Add(const FBSSaveValue& V);
	void AddFront(const FBSSaveValue& V);
	void RemoveAt(int32 Index);
	void Clear();
	/** La liste contient ce texte. */
	bool ContainsText(const std::string& V) const;
	void RemoveText(const std::string& V);

	/** Égalité profonde ; 3 et 3.0 sont égaux, l'ordre des clés ne compte pas. */
	bool operator==(const FBSSaveValue& O) const;
	bool operator!=(const FBSSaveValue& O) const { return !(*this == O); }

private:
	explicit FBSSaveValue(EType InType) : Type(InType) {}
	int32 IndexOf(const std::string& Key) const;
	FBSSaveValue& Child(const std::string& Key, EType Wanted);

	EType Type = EType::Null;
	int64 Whole = 0;
	double Real = 0.0;
	std::string Str;
	std::vector<std::string> Keys;
	std::vector<FBSSaveValue> Items;
};

namespace BSSaveJson
{
	/** Lit un texte JSON (UTF-8). Faux si le texte est abîmé ; Out est alors nul. Tout nombre lu est un réel, comme dans Godot. */
	BESTSLAYER_API bool Parse(const std::string& Text, FBSSaveValue& Out);
	/** Écrit comme JSON.stringify de Godot 4.7 : sans espace, ou une ligne par valeur avec des tabulations. */
	BESTSLAYER_API std::string Write(const FBSSaveValue& V, bool bIndent = false, bool bSortKeys = false);
	/** Texte d'un réel tel que Godot l'écrit (« 3.0 », « 0.1 », « 1450.3 »). */
	BESTSLAYER_API std::string NumberText(double V);
	/** Empreinte SHA-256 en hexadécimal minuscule. */
	BESTSLAYER_API std::string Sha256Hex(const std::string& Bytes);
	/** Somme de contrôle d'un fichier du joueur : SHA-256 du JSON sans espace, clés triées, sans la clé « checksum ». */
	BESTSLAYER_API std::string Checksum(const FBSSaveValue& V);

	/** Entiers au-delà de 2^53 (graines) écrits « #i64:<valeur> » : le JSON ne garde que 53 bits exacts. */
	BESTSLAYER_API FBSSaveValue EncodeBigInts(const FBSSaveValue& V);
	BESTSLAYER_API FBSSaveValue DecodeBigInts(const FBSSaveValue& V);

	/** Ce que le fichier contiendra une fois relu : grands entiers en texte, autres nombres en réels. */
	BESTSLAYER_API FBSSaveValue Normalize(const FBSSaveValue& V);
	/** Texte d'un fichier avec sa somme de contrôle. */
	BESTSLAYER_API std::string Seal(const FBSSaveValue& V, bool bIndent);
	/** Relit un fichier scellé : JSON lisible, objet, somme de contrôle juste. Out sans la clé « checksum ». */
	BESTSLAYER_API bool Unseal(const std::string& Text, FBSSaveValue& Out);

	BESTSLAYER_API std::string ToUtf8(const FString& S);
	BESTSLAYER_API FString FromUtf8(const std::string& S);
}
