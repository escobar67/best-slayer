// Tests de lecture du HUD : chaque réglage lu doit être celui des JSON du jeu Godot (hud.json, progression.json,
// loot_items.json). Moteur seulement (PC) :
// UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Hud; Quit" -unattended -nullrhi

#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UI/BSHudDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSHudDataTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	TSharedPtr<FJsonObject> Open(const TCHAR* File, TArray<FString>& Errors)
	{
		return FBSGameDataLoader::ReadJsonFile(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), File), Errors);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSHudTuningMatchesJsonTest, "BestSlayer.Hud.Data.TuningMatchesJson", BSHudDataTest::Flags)
bool FBSHudTuningMatchesJsonTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	FBSHudTuning T;
	const bool bOk = FBSHudDataLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), T, Errors);
	for (const FString& E : Errors)
	{
		AddError(E);
	}
	TestTrue(TEXT("hud.json et progression.json se lisent"), bOk);
	const TSharedPtr<FJsonObject> Hud = BSHudDataTest::Open(TEXT("hud.json"), Errors);
	const TSharedPtr<FJsonObject> Prog = BSHudDataTest::Open(TEXT("progression.json"), Errors);
	if (!Hud.IsValid() || !Prog.IsValid())
	{
		return false;
	}
	TestEqual(TEXT("Seuil de vie basse"), T.LowHealth, static_cast<float>(Hud->GetNumberField(TEXT("low_health_threshold"))));
	TestEqual(TEXT("Tenue de la traînée"), T.TrailHold, static_cast<float>(Hud->GetNumberField(TEXT("damage_trail_hold"))));
	TestEqual(TEXT("Fondu de la traînée"), T.TrailFade, static_cast<float>(Hud->GetNumberField(TEXT("damage_trail_fade"))));
	TestEqual(TEXT("Période de la pulsation"), T.PulsePeriod, static_cast<float>(Hud->GetNumberField(TEXT("low_health_pulse_period"))));
	TestEqual(TEXT("Largeur des vitals"), T.VitalsWidthPx,
		static_cast<float>(Hud->GetObjectField(TEXT("forged_hud"))->GetArrayField(TEXT("vitals"))[2]->AsNumber()));
	TestEqual(TEXT("Durée de la bannière de vague"), T.WaveBannerSeconds, static_cast<float>(Hud->GetObjectField(TEXT("announce"))
		->GetObjectField(TEXT("kinds"))->GetObjectField(TEXT("wave"))->GetNumberField(TEXT("seconds"))));
	TestEqual(TEXT("Verrou minimum des cartes"), T.OfferLockMin, static_cast<float>(Prog->GetNumberField(TEXT("offer_lock_min"))));
	TestEqual(TEXT("Verrou maximum des cartes"), T.OfferLockMax, static_cast<float>(Prog->GetNumberField(TEXT("offer_lock_max"))));
	TestEqual(TEXT("Relances par partie"), T.RerollsPerGame, static_cast<int32>(Prog->GetNumberField(TEXT("rerolls_per_game"))));
	TestEqual(TEXT("Largeur de la barre du boss"), T.BossBarWidthPx,
		static_cast<float>(Hud->GetObjectField(TEXT("boss_bar"))->GetNumberField(TEXT("width_px"))));
	TestEqual(TEXT("Vitesse de la traînée du boss"), T.BossTrailSpeed,
		static_cast<float>(Hud->GetObjectField(TEXT("boss_bar"))->GetNumberField(TEXT("trail_speed"))));
	TestEqual(TEXT("Taille d'une capacité"), T.AbilityPx,
		static_cast<float>(Hud->GetObjectField(TEXT("forged_hud"))->GetNumberField(TEXT("ability_px"))));
	TestEqual(TEXT("Haut de la bannière sous la barre du boss"), T.BannerBossTopPx,
		static_cast<float>(Hud->GetObjectField(TEXT("announce"))->GetNumberField(TEXT("boss_top_px"))));
	TestEqual(TEXT("Largeur de la jauge de déséquilibre"), T.StaggerWidthPx,
		static_cast<float>(Hud->GetObjectField(TEXT("boss_stagger"))->GetNumberField(TEXT("width_px"))));
	TestEqual(TEXT("Secondes de recharge affichées au-dessus de"), T.AbilitySecondsMin,
		static_cast<float>(Hud->GetObjectField(TEXT("ability_icon"))->GetNumberField(TEXT("seconds_min_s"))));
	const TSharedPtr<FJsonObject> Fb = BSHudDataTest::Open(TEXT("feedback.json"), Errors);
	if (Fb.IsValid())
	{
		TestEqual(TEXT("Durée de la carte de phase"), T.PhaseCardSeconds,
			static_cast<float>(Fb->GetObjectField(TEXT("boss_show"))->GetNumberField(TEXT("phase_card_seconds"))));
	}
	FBSDangerPalette Palette;
	TestTrue(TEXT("feedback.json > colorblind se lit"), FBSHudDataLoader::LoadPalette(UBSGameDataSubsystem::ResolveDataDirectory(), Palette, Errors));
	TestEqual(TEXT("Protanopie : rouge danger → #FFB000 (vert)"), Palette.Modes[0][0].G, 176.f / 255.f, 1e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSHudCardsLoadTest, "BestSlayer.Hud.Data.CardsLoadFromLootItems", BSHudDataTest::Flags)
bool FBSHudCardsLoadTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	TArray<FBSOfferCard> Cards;
	const bool bOk = FBSHudDataLoader::LoadCards(UBSGameDataSubsystem::ResolveDataDirectory(), Cards, Errors);
	for (const FString& E : Errors)
	{
		AddError(E);
	}
	TestTrue(TEXT("loot_items.json se lit"), bOk);
	const TSharedPtr<FJsonObject> Loot = BSHudDataTest::Open(TEXT("loot_items.json"), Errors);
	if (!Loot.IsValid())
	{
		return false;
	}
	TestEqual(TEXT("Autant de cartes que d'objets"), Cards.Num(), Loot->GetArrayField(TEXT("items")).Num());
	const FBSOfferCard* Sharp = Cards.FindByPredicate([](const FBSOfferCard& C) { return C.Id == TEXT("lame_aiguisee"); });
	if (TestNotNull(TEXT("Puissance brute présente"), Sharp))
	{
		TestEqual(TEXT("Nom"), Sharp->Name, FString(TEXT("Puissance brute")));
		TestTrue(TEXT("Commun"), Sharp->Rarity == EBSRarity::Commun);
		TestTrue(TEXT("Étiquette Attaque (damage_mult)"), BSOfferMath::TagsFor(*Sharp).Contains(EBSCardTag::Attack));
		TestEqual(TEXT("Une ligne d'effet"), Sharp->EffectLines.Num(), 1);
	}
	return true;
}

#endif
