// Bande de cartes du Débordement (GDD multijoueur-pve, Améliorations, règles 4 à 15) : verrou, choix, relance, dessin.
// Aperçus : BS_PVP_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSPvpRecorder.h"
#include "BSPvpTestData.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpOfferBand.h"
#include "PvP/BSPvpVitals.h"

namespace BSPvpOfferBandUtil
{
	constexpr float Dt = 1.f / 60.f;

	inline FBSOfferCard Card(const char* Id, const FString& Name, EBSRarity Rarity, int32 Owned, const TArray<FString>& Lines)
	{
		FBSOfferCard C;
		C.Id = FString(Id);
		C.Name = Name;
		C.Rarity = Rarity;
		C.Owned = Owned;
		C.EffectLines = Lines;
		return C;
	}
	inline FBSRunOfferExtra Extra(const char* Art, const FString& Label, const char* Before, const char* After)
	{
		FBSRunOfferExtra E;
		E.Emblem = FBSPvpVitalsConfig::IconOf(BSPvpTestData::Hud(), TEXT("fantassin"), Art);
		FBSRunHudPreview P;
		P.Label = Label;
		P.Before = FString(Before);
		P.After = FString(After);
		E.Previews.Add(P);
		return E;
	}
	inline FBSPvpBandOffer Offer(int32 Id, int32 Rerolls)
	{
		FBSPvpBandOffer O;
		O.Id = Id;
		O.Level = 7;
		O.Rerolls = Rerolls;
		O.Cards.Add(Card("a", BS_SAMPLE("Lame affûtée", "Honed Blade"), EBSRarity::Rare, 2, {BS_SAMPLE("+12 % de dégâts d'attaque", "+12% attack damage")}));
		O.Cards.Add(Card("b", BS_SAMPLE("Second souffle du veilleur", "Watcher's Second Wind"), EBSRarity::Epique, 0,
			{BS_SAMPLE("Un coup mortel laisse 1 PV et une courte protection, une fois par vie", "A killing blow leaves you at 1 HP with brief protection, once per life"), BS_SAMPLE("+8 % de vitesse d'attaque", "+8% attack speed")}));
		O.Cards.Add(Card("c", BS_SAMPLE("Cœur de braise", "Ember Heart"), EBSRarity::Legendaire, 0, {BS_SAMPLE("+30 PV maximum", "+30 max HP")}));
		O.Extras.Add(Extra("skill", BS_SAMPLE("Dégâts d'attaque", "Attack damage"), "128", "143"));
		FBSRunOfferExtra Form = Extra("ult", BS_SAMPLE("Vitesse d'attaque", "Attack speed"), *BS_SAMPLE("1,10", "1.10"), *BS_SAMPLE("1,19", "1.19"));
		Form.Progress = BS_SAMPLE("Puissance 2/3 → Bourreau", "Power 2/3 → Executioner");
		Form.ProgressColor = FBSMenuColor::Hex(0x9EC6CE);
		O.Extras.Add(Form);
		O.Extras.Add(Extra("dash", BS_SAMPLE("PV maximum", "Max HP"), "120", "150"));
		return O;
	}
	inline FBSPvpBandConfig Config() { return FBSPvpBandConfig::Load(BSPvpTestData::Progression(), FBSHudTuning()); }
	inline void Wait(FBSPvpOfferBand& B, float Seconds)
	{
		for (int32 I = 0; I < FMath::RoundToInt(Seconds / Dt); ++I) { B.Tick(Dt, 0.f, false); }
	}
	inline FString Fault(const BSPvpRec::FCanvas& C)
	{
		return C.bBadNumber ? FString("sommet") : (!C.Outside().IsEmpty() ? C.Outside() : (!C.RawKey().IsEmpty() ? C.RawKey() : (C.Missing.Num() > 0 ? C.Missing[0] : C.Overlap())));
	}
}

BS_TEST(FBSPvpOfferBandChoiceTest, "BestSlayer.PvP.CartesEnBande")
{
	using namespace BSPvpOfferBandUtil;
	// Arrange
	FBSPvpOfferBand B(Config(), BSPvpRec::Texts());
	B.Open(Offer(41, 1), false);
	// Act / Assert : l'appui qui ouvre ne prend rien
	B.Press(EBSPvpBandKey::Take);
	BS_TRUE("verrou anti-clic", B.TakeAsk().Take == -1 && !B.IsUnlocked());
	Wait(B, 1.5f);
	BS_TRUE("déverrouillée", B.IsUnlocked());
	const int32 First = B.Selected();
	B.Press(EBSPvpBandKey::Next);
	BS_TRUE("la sélection bouge", B.Selected() != First);
	B.Press(EBSPvpBandKey::Take);
	BS_EQ("prend la carte choisie", B.TakeAsk().Take, B.Selected());
	BS_EQ("une seule demande", B.TakeAsk().Take, -1);
	B.Press(EBSPvpBandKey::TakeThird);
	BS_EQ("chiffre : prend directement", B.TakeAsk().Take, 2);
	// L'offre suivante s'enchaîne sous verrou, sans rejouer l'ouverture
	B.TakeSounds();
	B.Open(Offer(42, 1), true);
	BS_EQ("enchaînée sans son d'ouverture", B.TakeSounds().Num(), 0);
	BS_FALSE("verrou refermé", B.IsUnlocked());
	B.Close();
	B.Press(EBSPvpBandKey::Take);
	BS_TRUE("fermée : plus aucune commande", !B.IsOpen() && B.TakeAsk().Take == -1);
	BS_PASS;
}

BS_TEST(FBSPvpOfferBandRerollTest, "BestSlayer.PvP.CartesRelance")
{
	using namespace BSPvpOfferBandUtil;
	// Arrange
	const FBSPvpBandConfig Cfg = Config();
	FBSPvpOfferBand B(Cfg, BSPvpRec::Texts());
	B.Open(Offer(7, 1), false);
	Wait(B, 1.5f);
	// Act / Assert : un appui bref ne relance pas, le maintien si, une seule fois
	B.Press(EBSPvpBandKey::RerollDown);
	Wait(B, Cfg.RerollHoldS * 0.5f);
	B.Press(EBSPvpBandKey::RerollUp);
	Wait(B, Cfg.RerollHoldS);
	BS_FALSE("relâchée trop tôt", B.TakeAsk().bReroll);
	B.Press(EBSPvpBandKey::RerollDown);
	Wait(B, Cfg.RerollHoldS + 0.1f);
	BS_TRUE("tenue : relance", B.TakeAsk().bReroll);
	Wait(B, Cfg.RerollHoldS * 2.f);
	BS_FALSE("une seule fois", B.TakeAsk().bReroll);
	// Une question devant annule le maintien
	B.Press(EBSPvpBandKey::RerollDown);
	B.Tick(Dt, 0.f, true);
	Wait(B, Cfg.RerollHoldS * 2.f);
	BS_FALSE("question devant : rien", B.TakeAsk().bReroll);
	B.Replace(Offer(7, 0));
	Wait(B, 1.5f);
	B.Press(EBSPvpBandKey::RerollDown);
	Wait(B, Cfg.RerollHoldS * 2.f);
	BS_FALSE("plus de relance", B.TakeAsk().bReroll);
	BS_PASS;
}

BS_TEST(FBSPvpOfferBandDrawTest, "BestSlayer.PvP.CartesAffichage")
{
	using namespace BSPvpOfferBandUtil;
	// Arrange
	const FBSPvpPalette Pal = FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()).Pal;
	FBSPvpOfferBand B(Config(), BSPvpRec::Texts());
	B.Open(Offer(3, 2), false);
	B.SetWaiting(2);
	Wait(B, 1.5f);
	B.Press(EBSPvpBandKey::Next);
	Wait(B, 0.3f);
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		for (const bool bPad : {false, true})
		{
			// Act
			BSPvpRec::FCanvas C(W);
			B.Draw(C, Pal, bPad);
			if (!bPad) { C.Save(W == 1920.f ? "cartes" : (W < 1920.f ? "cartes_4x3" : "cartes_21x9")); }
			// Assert
			const FString Bad = Fault(C);
			if (!Bad.IsEmpty()) { std::printf("        bande @%d : %s\n", static_cast<int>(W), *Bad); }
			BS_TRUE("rien hors cadre ni superposé", Bad.IsEmpty());
			BS_TRUE("effet et avant/après lisibles", C.HasText(TEXT("1,19")) && C.HasText(TEXT("Bourreau")));
			BS_TRUE("réserve annoncée", C.HasText(TEXT("Encore 2")));
		}
		// Le centre de l'écran reste au combat
		BS_TRUE("bande sous le combat", FBSPvpOfferBand::Bounds(W).Y > 640.f && FBSPvpOfferBand::Bounds(W).X >= 0.f);
	}
	BS_PASS;
}

#endif
