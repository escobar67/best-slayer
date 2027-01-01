#pragma once

// Réglages du Débordement pour les tests : les scénarios tournent sur les VRAIES données du jeu.
//  - Unreal (PC) : lus par FBSPvpJsonNumbers dans assets/data (UBSGameDataSubsystem::ResolveDataDirectory).
//  - Cloud (g++) : BSPvpJsonFixture.h, généré par modules/pvp.fixture.sh avec les mêmes règles de clés.

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"
#include "PvP/BSPvpMatchConfig.h"
#include "PvP/BSPvpOutlineLook.h"

#ifdef BS_CLOUD_TESTS

#include "BSPvpJsonFixture.h"

namespace BSPvpTestData
{
	/** Source de nombres sur un fichier aplati de la fixture. */
	class FFixtureNumbers : public IBSPvpNumbers
	{
	public:
		explicit FFixtureNumbers(const char* File) : Entries(BSPvpJsonFixture::Files().at(File)) {}

		virtual bool Number(const FString& Key, double& Out) const override
		{
			for (const BSPvpJsonFixture::FEntry& E : Entries)
			{
				if (!E.Text && Key == FString(E.Key)) { Out = E.Number; return true; }
			}
			return false;
		}
		virtual bool Text(const FString& Key, FString& Out) const override
		{
			for (const BSPvpJsonFixture::FEntry& E : Entries)
			{
				if (E.Text && Key == FString(E.Key)) { Out = FString(E.Text); return true; }
			}
			return false;
		}
		virtual TArray<FString> Children(const FString& Prefix) const override
		{
			TArray<FString> Out;
			const std::string P = std::string(*Prefix) + ".";
			for (const BSPvpJsonFixture::FEntry& E : Entries)
			{
				const std::string K = E.Key;
				if (K.compare(0, P.size(), P) != 0) { continue; }
				const std::string Rest = K.substr(P.size());
				const FString Child(Rest.substr(0, Rest.find('.')).c_str());
				if (!Out.Contains(Child)) { Out.Add(Child); }
			}
			return Out;
		}

	private:
		const std::vector<BSPvpJsonFixture::FEntry>& Entries;
	};

	inline const IBSPvpNumbers& Pvp() { static const FFixtureNumbers N("pvp.json"); return N; }
	inline const IBSPvpNumbers& Arena() { static const FFixtureNumbers N("arena_debordement.json"); return N; }
	inline const IBSPvpNumbers& Waves() { static const FFixtureNumbers N("arena_waves.json"); return N; }
	inline const IBSPvpNumbers& Enemies() { static const FFixtureNumbers N("enemies.json"); return N; }
	inline const IBSPvpNumbers& Hud() { static const FFixtureNumbers N("hud.json"); return N; }
	/** Réglages propres à Unreal (BestSlayer/Data). */
	inline const IBSPvpNumbers& EndStage() { static const FFixtureNumbers N("pvp_fin.json"); return N; }
	inline const IBSPvpNumbers& Outline() { static const FFixtureNumbers N("vfx_aaa.json"); return N; }
	inline const IBSPvpNumbers& Progression() { static const FFixtureNumbers N("progression.json"); return N; }
	inline const IBSPvpNumbers& Items() { static const FFixtureNumbers N("pvp_items.json"); return N; }
	inline const IBSPvpNumbers& Hero(const char* Id) { static std::map<std::string, FFixtureNumbers> M; return M.try_emplace(Id, (std::string("heroes/") + Id + ".json").c_str()).first->second; }
	/** Tels que le jeu Unreal les lit, Data/reglages compris. */
	inline const IBSPvpNumbers& TunedHero(const char* Id) { static std::map<std::string, FFixtureNumbers> M; return M.try_emplace(Id, (std::string("reglages/heroes/") + Id + ".json").c_str()).first->second; }
	inline const IBSPvpNumbers& TunedPvp() { static const FFixtureNumbers N("reglages/pvp.json"); return N; }
	inline const IBSPvpNumbers& TunedItems() { static const FFixtureNumbers N("reglages/pvp_items.json"); return N; }
	inline const IBSPvpNumbers& TunedHud() { static const FFixtureNumbers N("reglages/hud.json"); return N; }
}

#else

#include "Data/BSDataTuning.h"
#include "Data/BSGameDataSubsystem.h"
#include "Misc/Paths.h"
#include "PvP/BSPvpJsonNumbers.h"

namespace BSPvpTestData
{
	/** bTuned : avec Data/reglages, même sous -BSSansReglages ; sinon comme le reste de la passe. */
	inline const IBSPvpNumbers& File(const TCHAR* Name, bool bTuned = false)
	{
		static TMap<FString, TSharedPtr<FBSPvpJsonNumbers>> Cache[2];
		TSharedPtr<FBSPvpJsonNumbers>& Slot = Cache[bTuned ? 1 : 0].FindOrAdd(Name);
		if (!Slot.IsValid())
		{
			const TUniquePtr<BSDataTuning::FScopedOn> On = bTuned ? MakeUnique<BSDataTuning::FScopedOn>() : nullptr;
			TArray<FString> Errors;
			Slot = MakeShared<FBSPvpJsonNumbers>(FBSPvpJsonNumbers::FromFile(UBSGameDataSubsystem::ResolveDataDirectory() / Name, Errors));
		}
		return *Slot;
	}
	inline const IBSPvpNumbers& Pvp() { return File(TEXT("pvp.json")); }
	inline const IBSPvpNumbers& Arena() { return File(TEXT("arena_debordement.json")); }
	inline const IBSPvpNumbers& Waves() { return File(TEXT("arena_waves.json")); }
	inline const IBSPvpNumbers& Enemies() { return File(TEXT("enemies.json")); }
	inline const IBSPvpNumbers& Hud() { return File(TEXT("hud.json")); }
	inline const IBSPvpNumbers& EndStage() { return File(TEXT("../../unreal/BestSlayer/Data/pvp_fin.json")); }
	inline const IBSPvpNumbers& Outline()
	{
		static const FBSPvpJsonNumbers N = [] { TArray<FString> Errors; return FBSPvpJsonNumbers::FromFile(FPaths::ProjectDir() / FBSPvpOutlineLook::File, Errors); }();
		return N;
	}
	inline const IBSPvpNumbers& Progression() { return File(TEXT("progression.json")); }
	inline const IBSPvpNumbers& Items() { return File(TEXT("pvp_items.json")); }
	inline const IBSPvpNumbers& Hero(const char* Id) { return File(*(FString(TEXT("heroes/")) + UTF8_TO_TCHAR(Id) + TEXT(".json"))); }
	/** Tels que le jeu Unreal les lit, Data/reglages compris. */
	inline const IBSPvpNumbers& TunedHero(const char* Id) { return File(*(FString(TEXT("heroes/")) + UTF8_TO_TCHAR(Id) + TEXT(".json")), true); }
	inline const IBSPvpNumbers& TunedPvp() { return File(TEXT("pvp.json"), true); }
	inline const IBSPvpNumbers& TunedItems() { return File(TEXT("pvp_items.json"), true); }
	inline const IBSPvpNumbers& TunedHud() { return File(TEXT("hud.json"), true); }
}

#endif

namespace BSPvpTestData
{
	inline FBSDebordementConfig Debordement() { return BSPvpConfig::LoadDebordement(Pvp(), Arena()); }
	inline FBSPvpEconomyConfig Economy() { return BSPvpConfig::LoadEconomy(Pvp(), Waves()); }
	inline FBSPvpCombatConfig Combat() { return BSPvpConfig::LoadCombat(Pvp()); }
	inline FBSPvpMatchConfig Match() { return BSPvpMatchConfig::Load(Pvp(), Waves(), Enemies()); }
	inline float Half()
	{
		double H = 40.0;
		Arena().Number(TEXT("half"), H);
		return static_cast<float>(H);
	}
}
