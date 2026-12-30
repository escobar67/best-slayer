#pragma once

#include "CoreMinimal.h"

/**
 * Textes français des menus, lus dans `assets/i18n/fr.po` (même fichier que le jeu Godot : une seule source).
 * Seules les clés à points (« pause.resume ») sont gardées ; les msgid en toutes lettres ne servent pas ici.
 * Logique pure : le fichier est lu par BSMenuDataLoader, analysé ici.
 */
class BESTSLAYER_API FBSMenuTexts
{
public:
	/** Remplace les textes par ceux du fichier .po ; renvoie leur nombre. */
	int32 ParsePo(const FString& PoText);
	/** Ajoute ou remplace un texte (complément d'un mode de jeu). */
	void Put(const FString& Key, const FString& Text);
	bool Has(const FString& Key) const { return Find(Key) >= 0; }
	/** Texte de la clé, ou la clé elle-même si elle manque (visible à l'écran, donc corrigé). */
	FString Get(const FString& Key) const;
	/** Texte dont les « %d », « %s », « %.1f »… sont remplacés dans l'ordre par Args ; « %% » devient « % ». */
	FString Format(const FString& Key, const TArray<FString>& Args) const { return Fill(Get(Key), Args); }
	int32 Num() const { return Entries.Num(); }

	static FString Fill(const FString& Template, const TArray<FString>& Args);

private:
	struct FEntry
	{
		FString Key;
		FString Text;
	};
	/** Triées par clé (recherche dichotomique). */
	TArray<FEntry> Entries;
	int32 Find(const FString& Key) const;
};

/** Mise en forme des nombres des menus (end_screen_model.gd, end_recap_model.gd, pause_sheet_model.gd). */
namespace BSMenuFormat
{
	/** « 294 271 » : espace insécable entre les milliers. */
	BESTSLAYER_API FString GroupDigits(int64 Value);
	/** « 12:34 », heures comprises au-delà de 60 min (« 1:02:03 »). */
	BESTSLAYER_API FString Clock(float Seconds);
	/** « 12:34 » ou « — » pour une durée nulle (record jamais posé). */
	BESTSLAYER_API FString ClockOrDash(float Seconds);
	/** Record de temps ; posé en jeu ralenti, il dit à quelle vitesse : « 12:34 à 80 % ». */
	BESTSLAYER_API FString RecordTime(float Seconds, float Pace);
	/** Multiplicateur en pourcentage signé : 1,24 → « +24 % », 0,92 → « −8 % », 1 → « 0 % ». */
	BESTSLAYER_API FString SignedPercent(float Multiplier);
	/** Part 0..1 : « 42 % », « < 1 % » plutôt que « 0 % » pour une part non nulle. */
	BESTSLAYER_API FString Share(float Ratio);
	/** Un chiffre après la virgule, à la française : 6,5. */
	BESTSLAYER_API FString OneDecimal(float Value);
	/** Majuscules françaises (accents compris) pour les accroches : « Le Contremaître » → « LE CONTREMAÎTRE ». */
	BESTSLAYER_API FString Upper(const FString& Text);
	/** Apostrophe typographique partout à l'écran : « l'arme » → « l’arme ». Les fichiers de textes mélangent les deux. */
	inline FString Curly(const FString& Text)
	{
		return Text.Contains(TEXT("'")) ? Text.Replace(TEXT("'"), TEXT("’")) : Text;
	}
}
