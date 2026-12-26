#pragma once

#include "CoreMinimal.h"
#include "Core/BSLangue.h"

/** Ce qu'on dit au joueur la toute première fois qu'il croise un ennemi à règle. Pur, testé dans le cloud. */
namespace BSBestiaryLines
{
	/** Une ligne par ennemi ; faux si ce type n'a pas de règle à apprendre. */
	inline bool Line(const FString& TypeId, FString& OutTitle, FString& OutSub)
	{
		if (TypeId == TEXT("arpenteur"))
		{
			OutTitle = BS_N("Arpenteur");
			OutSub = BS_N("Il coupe le tracé de ton esquive. Esquive, puis fais un pas de côté.");
			return true;
		}
		if (TypeId == TEXT("bourdon"))
		{
			OutTitle = BS_N("Bourdon");
			OutSub = BS_N("Martelé, il sonne. Laisse-le se taire : ton coup d'après cogne plus fort.");
			return true;
		}
		if (TypeId == TEXT("glaneur"))
		{
			OutTitle = BS_N("Glaneur");
			OutSub = BS_N("Il ramasse les morts pour te les jeter. Frappe sa hotte, dans son dos.");
			return true;
		}
		return false;
	}
	/** Son nom et la règle qui le bat, en une ligne, en français : BSLangue::Tr au dessin ; nul si l'identifiant est inconnu. Mêmes noms que foyer.json > tueurs. */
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
			{TEXT("faucheur"), BS_N("Faucheur"), BS_N("Un Faucheur"), BS_N("Il fonce tout droit : esquive de côté, puis frappe.")},
			{TEXT("tireur"), BS_N("Tireur"), BS_N("Un Tireur"), BS_N("Son orbe file droit : décale-toi dès que son canon recule.")},
			{TEXT("tank"), BS_N("Tank"), BS_N("Un Tank"), BS_N("Son bouclier ne couvre que l'avant : passe dans son dos.")},
			{TEXT("petard"), BS_N("Pétard"), BS_N("Un Pétard"), BS_N("Tue-le de loin, ou sors de sa zone avant la fin de la mèche.")},
			{TEXT("fissureur"), BS_N("Fissureur"), BS_N("Un Fissureur"), BS_N("Quand il plonge, bouge : la fissure s'ouvre où tu étais.")},
			{TEXT("soigneur"), BS_N("Soigneur"), BS_N("Un Soigneur"), BS_N("Tue-le en premier : il soigne les autres, et son fil rouge blesse.")},
			{TEXT("volant"), BS_N("Volant"), BS_N("Un Volant"), BS_N("Il pique tout droit : esquive, puis frappe-le au sol.")},
			{TEXT("arpenteur"), BS_N("Arpenteur"), BS_N("Un Arpenteur"), BS_N("Il coupe le tracé de ton esquive : fais un pas de côté après.")},
			{TEXT("bourdon"), BS_N("Bourdon"), BS_N("Un Bourdon"), BS_N("Ne le martèle pas : laisse-le se taire, puis cogne.")},
			{TEXT("glaneur"), BS_N("Glaneur"), BS_N("Un Glaneur"), BS_N("Il jette les morts : frappe sa hotte, dans son dos.")},
			{TEXT("contremaitre"), BS_N("Contremaître"), BS_N("Le Contremaître"), BS_N("Crochet raté, il reste planté : c'est là qu'il faut frapper.")},
			{TEXT("mere_crachat"), BS_N("Mère-Crachat"), BS_N("La Mère-Crachat"), BS_N("Quand sa visée se fige, quitte la ligne. Casse vite ses œufs.")},
			{TEXT("grand_recycleur"), BS_N("Grand Recycleur"), BS_N("Le Grand Recycleur"), BS_N("Saute ses ondes, et frappe-le quand sa mâchoire se coince.")},
			{TEXT("astrarique"), BS_N("Astrarique"), BS_N("L'Astrarique"), BS_N("Fermée, elle encaisse tout : garde tes gros coups pour l'ouverture.")}};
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
	/** Son portrait, nommé depuis assets/ui (unreal/tools/render_portraits.py) ; vide si l'identifiant est inconnu. */
	inline FString Portrait(const FString& TypeId)
	{
		return Lesson(TypeId) ? FString(TEXT("../../unreal/BestSlayer/Data/portraits/")) + TypeId + TEXT(".png") : FString();
	}
	/** Sous le K.O. : « Un Tireur t'a eu. » et comment le battre ; vide si on ne sait pas qui. */
	inline FString Fell(const FString& TypeId)
	{
		const FLesson* L = Lesson(TypeId);
		return L ? BS_SAY("%s t'a eu. %s", BSLangue::Tr(FString(L->Name)), BSLangue::Tr(FString(L->Rule))) : FString();
	}
	/** Pause : ce que la vague suivante amène de nouveau. NewIds : « tireur,petard », ou EliteId() ; vide : rien de neuf. */
	inline const TCHAR* EliteId() { return TEXT("elites"); }
	inline FString Coming(const FString& NewIds, const FString& LastFoe, FString& OutRule)
	{
		OutRule = FString();
		if (NewIds == EliteId()) { return BS_TR("À partir d'ici : des Élites"); }
		const FString Whole = FString(TEXT(",")) + NewIds + FString(TEXT(","));
		FString Names;
		int32 Known = 0;
		for (int32 No = 0; LessonAt(No) != nullptr; ++No)
		{
			const FLesson* L = LessonAt(No);
			if (!Whole.Contains(FString(TEXT(",")) + L->Id + FString(TEXT(",")))) { continue; }
			const FString Short = BSLangue::Tr(FString(L->Short));
			Names = Names.IsEmpty() ? Short : Names + FString(TEXT(", ")) + Short;
			++Known;
			// La leçon ne sort que pour celui qui en a besoin : l'ennemi qui a fini sa dernière partie
			if (LastFoe == L->Id) { OutRule = BS_SAY("%s t'a eu la dernière fois. %s", BSLangue::Tr(FString(L->Name)), BSLangue::Tr(FString(L->Rule))); }
		}
		// « À partir d'ici » et non « arrive » : le tirage de la vague peut ne pas le sortir tout de suite (une fois sur dix)
		return Known == 0 ? FString() : BS_SAY("À partir d'ici : %s", Names);
	}
	/** Trace gardée dans le profil (guides_seen). */
	inline FString Flag(const FString& TypeId) { return FString(TEXT("ennemi.")) + TypeId; }
	/** Assez près pour le voir et lire, avant son premier coup (cm). */
	inline constexpr double MeetCm = 1700.0;
}
