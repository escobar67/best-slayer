#pragma once

#include "CoreMinimal.h"

/** Ce qu'on dit au joueur la toute première fois qu'il croise un ennemi à règle. Pur, testé dans le cloud. */
namespace BSBestiaryLines
{
	/** Une ligne par ennemi ; faux si ce type n'a pas de règle à apprendre. */
	inline bool Line(const FString& TypeId, FString& OutTitle, FString& OutSub)
	{
		if (TypeId == TEXT("arpenteur"))
		{
			OutTitle = TEXT("Arpenteur");
			OutSub = TEXT("Il coupe le tracé de ton esquive. Esquive, puis fais un pas de côté.");
			return true;
		}
		if (TypeId == TEXT("bourdon"))
		{
			OutTitle = TEXT("Bourdon");
			OutSub = TEXT("Martelé, il sonne. Laisse-le se taire : ton coup d'après cogne plus fort.");
			return true;
		}
		if (TypeId == TEXT("glaneur"))
		{
			OutTitle = TEXT("Glaneur");
			OutSub = TEXT("Il ramasse les morts pour te les jeter. Frappe sa hotte, dans son dos.");
			return true;
		}
		return false;
	}
	/** Son nom et la règle qui le bat, en une ligne ; nul si l'identifiant est inconnu. Mêmes noms que foyer.json > tueurs. */
	struct FLesson
	{
		const TCHAR* Id;
		const TCHAR* Short;
		const TCHAR* Name;
		const TCHAR* Rule;
	};
	/** Dans l'ordre d'arrivée habituel ; nul après la dernière. */
	inline const FLesson* LessonAt(int32 No)
	{
		static const FLesson All[] = {
			{TEXT("faucheur"), TEXT("Faucheur"), TEXT("Un Faucheur"), TEXT("Il fonce tout droit : esquive de côté, puis frappe.")},
			{TEXT("tireur"), TEXT("Tireur"), TEXT("Un Tireur"), TEXT("Son orbe file droit : décale-toi dès que son canon recule.")},
			{TEXT("tank"), TEXT("Tank"), TEXT("Un Tank"), TEXT("Son bouclier ne couvre que l'avant : passe dans son dos.")},
			{TEXT("petard"), TEXT("Pétard"), TEXT("Un Pétard"), TEXT("Tue-le de loin, ou sors de sa zone avant la fin de la mèche.")},
			{TEXT("fissureur"), TEXT("Fissureur"), TEXT("Un Fissureur"), TEXT("Quand il plonge, bouge : la fissure s'ouvre où tu étais.")},
			{TEXT("soigneur"), TEXT("Soigneur"), TEXT("Un Soigneur"), TEXT("Tue-le en premier : il soigne les autres, et son fil rouge blesse.")},
			{TEXT("volant"), TEXT("Volant"), TEXT("Un Volant"), TEXT("Il pique tout droit : esquive, puis frappe-le au sol.")},
			{TEXT("arpenteur"), TEXT("Arpenteur"), TEXT("Un Arpenteur"), TEXT("Il coupe le tracé de ton esquive : fais un pas de côté après.")},
			{TEXT("bourdon"), TEXT("Bourdon"), TEXT("Un Bourdon"), TEXT("Ne le martèle pas : laisse-le se taire, puis cogne.")},
			{TEXT("glaneur"), TEXT("Glaneur"), TEXT("Un Glaneur"), TEXT("Il jette les morts : frappe sa hotte, dans son dos.")},
			{TEXT("contremaitre"), TEXT("Contremaître"), TEXT("Le Contremaître"), TEXT("Crochet raté, il reste planté : c'est là qu'il faut frapper.")},
			{TEXT("mere_crachat"), TEXT("Mère-Crachat"), TEXT("La Mère-Crachat"), TEXT("Quand sa visée se fige, quitte la ligne. Casse vite ses œufs.")},
			{TEXT("grand_recycleur"), TEXT("Grand Recycleur"), TEXT("Le Grand Recycleur"), TEXT("Saute ses ondes, et frappe-le quand sa mâchoire se coince.")},
			{TEXT("astrarique"), TEXT("Astrarique"), TEXT("L'Astrarique"), TEXT("Fermée, elle encaisse tout : garde tes gros coups pour l'ouverture.")}};
		return No >= 0 && No < static_cast<int32>(sizeof(All) / sizeof(All[0])) ? &All[No] : nullptr;
	}
	inline const FLesson* Lesson(const FString& TypeId)
	{
		for (int32 No = 0; LessonAt(No) != nullptr; ++No)
		{
			if (TypeId == LessonAt(No)->Id) { return LessonAt(No); }
		}
		return nullptr;
	}
	/** Sous le K.O. : « Un Tireur t'a eu. » et comment le battre ; vide si on ne sait pas qui. */
	inline FString Fell(const FString& TypeId)
	{
		const FLesson* L = Lesson(TypeId);
		return L ? FString(L->Name) + FString(TEXT(" t'a eu. ")) + L->Rule : FString();
	}
	/** Pause : ce que la vague suivante amène de nouveau. NewIds : « tireur,petard », ou EliteId() ; vide : rien de neuf. */
	inline const TCHAR* EliteId() { return TEXT("elites"); }
	inline FString Coming(const FString& NewIds, const FString& LastFoe, FString& OutRule)
	{
		OutRule = FString();
		if (NewIds == EliteId()) { return TEXT("À partir d'ici : des Élites"); }
		const FString Whole = FString(TEXT(",")) + NewIds + FString(TEXT(","));
		FString Names;
		int32 Known = 0;
		for (int32 No = 0; LessonAt(No) != nullptr; ++No)
		{
			const FLesson* L = LessonAt(No);
			if (!Whole.Contains(FString(TEXT(",")) + L->Id + FString(TEXT(",")))) { continue; }
			Names = Names.IsEmpty() ? FString(L->Short) : Names + FString(TEXT(", ")) + L->Short;
			++Known;
			// La leçon ne sort que pour celui qui en a besoin : l'ennemi qui a fini sa dernière partie
			if (LastFoe == L->Id) { OutRule = FString(L->Name) + FString(TEXT(" t'a eu la dernière fois. ")) + L->Rule; }
		}
		// « À partir d'ici » et non « arrive » : le tirage de la vague peut ne pas le sortir tout de suite (une fois sur dix)
		return Known == 0 ? FString() : FString(TEXT("À partir d'ici : ")) + Names;
	}
	/** Trace gardée dans le profil (guides_seen). */
	inline FString Flag(const FString& TypeId) { return FString(TEXT("ennemi.")) + TypeId; }
	/** Assez près pour le voir et lire, avant son premier coup (cm). */
	inline constexpr double MeetCm = 1700.0;
}
