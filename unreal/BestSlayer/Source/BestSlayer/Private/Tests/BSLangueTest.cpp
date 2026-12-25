#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSLangueFixture.h"
#include "Core/BSLangue.h"
#include "Net/BSNetCode.h"

// Règles de la langue (constats U4 et U9) : chacun lit la sienne, nombres et pluriels suivent, rien n'est cherché à chaque image.

namespace BSLangueTestUtil
{
	/** Une langue le temps d'un bloc, avec les tables du jeu. */
	struct FScope
	{
		explicit FScope(EBSLangue Wanted)
		{
			if (BSLangue::State().English.Num() == 0) { BSLangue::LoadEnglish(FString(BSLangueFixture::PoEn())); }
			BSLangue::State().bPacks = true;
			BSLangue::Set(Wanted);
		}
		~FScope()
		{
			BSLangue::Set(EBSLangue::Fr);
			BSLangue::State().bPacks = false;
		}
		FScope(const FScope&) = delete;
		FScope& operator=(const FScope&) = delete;
	};
	inline FString Read(EBSLangue Wanted, const FString& Sent)
	{
		const FScope Mine(Wanted);
		return BSLangue::Show(Sent);
	}
	inline FString Send(const FString& Who)
	{
		const FScope Host(EBSLangue::Fr);
		return BS_PACK("Mutateur : %s", BSLangue::Verbatim(Who));
	}
}

BS_TEST(FBSLangueReseauTest, "BestSlayer.Langue.ChacunLitLaSienne")
{
	using namespace BSLangueTestUtil;
	// L'hôte français envoie un modèle et ses morceaux ; l'invité anglais lit une phrase anglaise, le pseudo reste intact
	const FString Sent = Send(TEXT("Coffre"));
	BS_TRUE("invité français", Read(EBSLangue::Fr, Sent) == FString(TEXT("Mutateur : Coffre")));
	const FString English = Read(EBSLangue::En, Sent);
	BS_TRUE("pseudo jamais traduit", English.Contains(TEXT("Coffre")));
	BS_TRUE("phrase anglaise", !English.Contains(TEXT("Mutateur")) && !English.Contains(BSLangue::Break()));
	// Un morceau traduisible, lui, l'est ; une phrase dans une phrase aussi
	FString Boss;
	{
		const FScope Host(EBSLangue::En); // hôte anglais, invité français : même message
		Boss = BS_PACK("Boss final : %s", FString(TEXT("La Mère-Crachat")));
	}
	BS_TRUE("nom traduit en anglais", Read(EBSLangue::En, Boss).Contains(TEXT("Spitmother")));
	BS_TRUE("nom gardé en français", Read(EBSLangue::Fr, Boss).Contains(TEXT("La Mère-Crachat")));
	// Message abîmé ou coupé : lu tel quel, sans boucle
	BS_TRUE("message mal fermé", Read(EBSLangue::En, FString(TEXT("A\x1f\x1c\x1c\x1d\x1f"))).Len() < 16);
	BS_PASS;
}

BS_TEST(FBSLangueNombresTest, "BestSlayer.Langue.NombresEtPluriels")
{
	using namespace BSLangueTestUtil;
	BS_TRUE("0 au singulier en français", BSLangue::IsOne(0));
	BS_TRUE("espace insécable avant %", BSLangue::Percent(42) == FString(TEXT("42\u00A0%")));
	const FScope Mine(EBSLangue::En);
	BS_TRUE("0 au pluriel en anglais", !BSLangue::IsOne(0) && BSLangue::IsOne(1) && !BSLangue::IsOne(2));
	BS_TRUE("pour-cent collé", BSLangue::Percent(42) == FString(TEXT("42%")));
	BS_TRUE("milliers et décimales", BSLangue::Figure(TEXT("1\u00A0250")) == FString(TEXT("1,250")) && BSLangue::Figure(TEXT("0,85")) == FString(TEXT("0.85")));
	const FString Bonus = BSLangue::ShowBonus(TEXT("+12 % vitesse d'attaque"));
	BS_TRUE("bonus d'objet", Bonus.StartsWith(TEXT("+12% ")) && !Bonus.Contains(TEXT("vitesse")));
	const FString Lines = BSLangue::ShowLines(TEXT("+12 % vitesse d'attaque\n+8 % vitesse d'attaque"));
	BS_TRUE("deux lignes", Lines.Contains(TEXT("\n+8% ")) && !Lines.Contains(TEXT("vitesse")));
	BS_TRUE("nom propre sans anglais", BSLangue::TrName(TEXT("Kenney")) == FString(TEXT("Kenney")));
	BS_PASS;
}

BS_TEST(FBSLangueDuPcTest, "BestSlayer.Langue.CelleDesMenusDeWindows")
{
	BS_TRUE("Windows anglais, région France", BSLangue::OfPc(TEXT("en-US"), TEXT("fr-FR")) == FString(TEXT("en-US")));
	BS_TRUE("Windows français, région États-Unis", BSLangue::OfPc(TEXT("fr-FR"), TEXT("en-US")) == FString(TEXT("fr-FR")));
	BS_TRUE("langue inconnue : la région", BSLangue::OfPc(FString(), TEXT("fr-FR")) == FString(TEXT("fr-FR")));
	BS_PASS;
}

BS_TEST(FBSLangueHudTest, "BestSlayer.Langue.EntiersEtCodesDictes")
{
	using namespace BSLangueTestUtil;
	BS_TRUE("milliers en français", BSLangue::Whole(12500) == FString(TEXT("12\u00A0500")) && BSLangue::Whole(-40) == FString(TEXT("−40")) && BSLangue::Whole(0) == FString(TEXT("0")));
	BS_TRUE("code dicté en français", BSNetCode::Spoken(TEXT("K7MP-4R2X")) == FString(TEXT("Kilo 7 Marteau Piston, 4 Rouille 2 Xylophone")));
	BS_TRUE("la casse compte", BSLangue::SameText(TEXT("Foyer"), TEXT("Foyer")) && !BSLangue::SameText(TEXT("Foyer"), TEXT("FOYER")) && !BSLangue::SameText(TEXT("Foyer"), TEXT("Foye")));
	const FScope Mine(EBSLangue::En);
	BS_TRUE("milliers en anglais", BSLangue::Whole(12500) == FString(TEXT("12,500")) && BSLangue::Whole(999) == FString(TEXT("999")));
	// Deux textes qui ne diffèrent que par la casse gardent chacun le leur
	const FString Low = BSLangue::ShowKept(TEXT("Fissure")), High = BSLangue::ShowKept(TEXT("FISSURE"));
	BS_TRUE("rendus gardés à la casse près", !(*Low == *High) && !BSLangue::SameText(*Low, *High));
	const FString Said = BSNetCode::Spoken(TEXT("K7MP-4R2X"));
	BS_TRUE("code dicté en anglais", Said == FString(TEXT("Kilo 7 Mortar Piston, 4 Rust 2 X-ray")));
	BS_PASS;
}

BS_TEST(FBSLangueCesureTest, "BestSlayer.Langue.EspacesQuiNeCoupentPas")
{
	const TArray<FString> Said = BSLangue::Chunks(TEXT("Prends « Vulcain » : 12 % de vie !"));
	BS_EQ("mots", Said.Num(), 5);
	BS_TRUE("guillemets, deux-points", Said[1] == FString(TEXT("« Vulcain » :")));
	BS_TRUE("pour-cent", Said[2] == FString(TEXT("12 %")));
	BS_TRUE("point d'exclamation", Said.Last() == FString(TEXT("vie !")));
	BS_PASS;
}

BS_TEST(FBSLangueImageTest, "BestSlayer.Langue.RienCherche")
{
	using namespace BSLangueTestUtil;
	const FString Name = TEXT("La Mère-Crachat");
	const FString Effect = TEXT("+12 % vitesse d'attaque");
	FString Before;
	const auto Frame = [&Name, &Effect](int32 Wave)
	{
		return BS_TR("Vendu") + BS_LIVE("Vague %d / %d", Wave, 10) + BSLangue::ShowKept(Name) + BSLangue::ShowLinesKept(Effect);
	};
	{
		const FScope Mine(EBSLangue::En);
		Before = Frame(1);
		const int32 Seen = BSLangue::State().Lookups;
		for (int32 I = 2; I < 60; ++I) { Frame(I); }
		BS_EQ("aucune recherche une fois la phrase connue", BSLangue::State().Lookups, Seen);
	}
	// Retour au français : tout se relit aussitôt
	BS_TRUE("effet immédiat", Frame(1) != Before && Frame(1).Contains(Name) && Frame(1).Contains(TEXT("Vendu")));
	BS_PASS;
}

#endif
