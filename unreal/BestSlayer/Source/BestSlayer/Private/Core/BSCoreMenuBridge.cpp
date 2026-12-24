#include "Core/BSCoreMenuBridge.h"
#include "UI/Menus/BSMenuSeed.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace BSCoreMenuBridgeDetail
{
	constexpr int32 RecentLines = 5;

	/** Un seul parcours pour les deux sens : un réglage ajouté ne peut pas être lu sans être écrit. */
	template <typename TMenu, typename TGame, typename TLink>
	void Pair(TMenu& M, TGame& G, TLink&& Link)
	{
		Link(M.Master, G.Master);
		Link(M.Music, G.Music);
		Link(M.Effects, G.Sfx);
		Link(M.Ambience, G.Ambience);
		Link(M.Voices, G.Voices);
		Link(M.Interface, G.Interface);
		Link(M.WindowMode, G.WindowMode);
		Link(M.bVSync, G.bVSync);
		Link(M.FpsLimit, G.FpsCap);
		Link(M.RenderScale, G.RenderScale);
		Link(M.Quality, G.Quality);
		Link(M.HudScale, G.HudScale);
		Link(M.HudOpacity, G.HudOpacity);
		Link(M.Colorblind, G.Colorblind);
		Link(M.Cinematic, G.Cinematic);
		Link(M.bReduceMotion, G.bReduceMotion);
		Link(M.bPhotosensitive, G.bPhotosensitive);
		Link(M.MouseSensitivity, G.MouseSensitivity);
		Link(M.PadSensitivity, G.PadSensitivity);
		Link(M.bInvertY, G.bInvertY);
		Link(M.bAimAssist, G.bAimAssist);
		Link(M.LockMode, G.LockMode);
		Link(M.bLockNext, G.bLockNext);
		Link(M.bBossFraming, G.bBossFraming);
		Link(M.bOfferReserve, G.bOfferReserve);
		Link(M.bAimCursor, G.bAimCursor);
		Link(M.bHitstop, G.bHitstop);
		Link(M.NumberSize, G.NumberSize);
		Link(M.Fov, G.Fov);
		Link(M.bNativeResolution, G.bNativeResolution);
		Link(M.RenderLines, G.RenderLines);
		Link(M.bAdaptive, G.bAdaptive);
		Link(M.bHardwareRays, G.bHardwareRays);
		Link(M.Brightness, G.Brightness);
		Link(M.WindowLines, G.WindowLines);
		Link(M.Profile, G.Profile);
		Link(M.bTemporalAA, G.bTemporalAA);
		Link(M.bGlow, G.bGlow);
		Link(M.bAmbientOcclusion, G.bAmbientOcclusion);
		Link(M.Shadows, G.Shadows);
		Link(M.EffectsQuality, G.Effects);
		Link(M.ScreenShake, G.ScreenShake);
		Link(M.Vibration, G.Vibration);
	}

	struct FToMenu
	{
		void operator()(float& M, const double& G) const { M = static_cast<float>(G); }
		template <typename T> void operator()(T& M, const T& G) const { M = G; }
	};

	struct FToGame
	{
		// 0,7f vaut 0,699999988 : sans arrondi, ouvrir puis fermer l'écran réécrirait tout le fichier
		void operator()(const float& M, double& G) const { G = std::round(static_cast<double>(M) * 10000.0) / 10000.0; }
		template <typename T> void operator()(const T& M, T& G) const { G = M; }
	};

	const TCHAR* Outcome(const std::string& Result)
	{
		return Result == "won" ? TEXT("Victoire") : (Result == "abandoned" ? TEXT("Abandon") : TEXT("Défaite"));
	}

	FString Clock(double Seconds)
	{
		const int32 Whole = static_cast<int32>(Seconds > 0.0 ? Seconds : 0.0);
		const auto Two = [](int32 V) { return (V < 10 ? FString(TEXT("0")) : FString()) + FString::FromInt(V); };
		return Two(Whole / 60) + FString(TEXT(":")) + Two(Whole % 60);
	}

	const TCHAR* Dot = TEXT("  ·  ");

	/** « 2026-12-23T19:04:00 » → « 23/12/2026 » ; vide si la date manque. */
	FString Day(const std::string& Iso)
	{
		return Iso.size() < 10 ? FString() : BSSaveJson::FromUtf8(Iso.substr(8, 2) + "/" + Iso.substr(5, 2) + "/" + Iso.substr(0, 4));
	}

	/** Maîtrise des Records : objectifs en cours, titre, déblocages récents (hub_view de meta_ui_model.gd). */
	void AddMastery(FBSMenuProfile& Out, const FBSProfileStore& Store)
	{
		constexpr int32 UnlocksShown = 3;
		for (const FBSMetaObjective& Goal : BSMetaModel::ActiveObjectives(Store.Get(), Store.MetaData()))
		{
			if (!Goal.Id.empty()) { Out.Objectives.Add(FBSMenuObjective{BSSaveJson::FromUtf8(Goal.Id), BSSaveJson::FromUtf8(Goal.Label), Goal.Pm}); }
		}
		Out.bHasTitles = Store.Get()["titles"].Num() > 0;
		Out.Title = BSSaveJson::FromUtf8(BSMetaModel::UnlockEntry(Store.Get()["meta"]["title"].AsText(), Store.MetaData())["name"].AsText());
		const FBSSaveValue& Recent = Store.Get()["meta"]["recent"];
		for (int32 i = 0; i < FMath::Min(Recent.Num(), UnlocksShown); ++i)
		{
			const FString Name = BSSaveJson::FromUtf8(Recent.At(i)["name"].AsText(Recent.At(i)["id"].AsText()));
			if (!Name.IsEmpty()) { Out.Unlocks.Add(Recent.At(i)["kind"].AsText() == "hero" ? FString(TEXT("héros ")) + Name : FString(TEXT("titre «\u00A0")) + Name + TEXT("\u00A0»")); }
		}
	}

	/** Héros joués, du plus au moins joué, puis par identifiant (hero_records_lines de launch_model.gd). */
	void AddHeroes(FBSMenuProfile& Out, const FBSSaveValue& Played, const std::function<FString(const std::string&)>& HeroName)
	{
		std::vector<std::pair<int64, std::string>> Order;
		for (int32 i = 0; i < Played.Num(); ++i)
		{
			if (Played.At(i)["played"].AsInt() > 0) { Order.emplace_back(-Played.At(i)["played"].AsInt(), Played.KeyAt(i)); }
		}
		std::sort(Order.begin(), Order.end());
		for (const std::pair<int64, std::string>& One : Order)
		{
			const FBSSaveValue& H = Played[One.second];
			FBSMenuHeroRecord Row;
			Row.Name = HeroName(One.second);
			Row.Games = static_cast<int32>(-One.first);
			Row.Victories = static_cast<int32>(H["won"].AsInt());
			Row.BestTime = static_cast<float>(H["best_time"].AsDouble());
			Row.BestLevel = static_cast<int32>(H["best_level"].AsInt());
			Out.Heroes.Add(Row);
		}
	}

	/** Quatre sens en une étiquette : « Z Q S D », ou le nom du stick quand ils y sont tous. */
	FString Four(const FBSBindings& Keys, const FBSKeyLayout& Layout, EBSBindSlot Slot, const char* const (&Ids)[4], const char* Axis)
	{
		if (Slot == EBSBindSlot::Gamepad)
		{
			for (const FBSMappedKey& Line : BSSettingsModel::Resolve(Keys, Layout))
			{
				if (Line.Action == Axis && Line.Kind == EBSMapKind::Stick)
				{
					return FString(Line.Key == "Gamepad_Left2D" ? TEXT("Stick gauche") : TEXT("Stick droit"));
				}
			}
		}
		FString Out;
		for (const char* Id : Ids)
		{
			const std::string Key = Keys.Get(Id, Slot);
			if (!Key.empty())
			{
				Out = Out + (Out.IsEmpty() ? FString() : FString(TEXT(" "))) + BSSettingsModel::LabelOf(Key, Layout);
			}
		}
		return Out.IsEmpty() ? BSSettingsModel::LabelOf(std::string(), Layout) : Out;
	}

	/** « 1 2 3 » : la touche à montrer pour chacun des trois articles de l'étal. */
	FString Shop(const std::vector<FBSMappedKey>& Mapped, const FBSKeyLayout& Layout, EBSBindSlot Slot)
	{
		FString Out;
		for (int32 i = 0; i < 3; ++i)
		{
			const std::string Key = BSSettingsModel::BestKey(BSSettingsModel::FreeKeys(BSSettingsModel::ShopKeys(i), Mapped), Slot);
			Out = Out + (i == 0 ? FString() : FString(TEXT("  "))) + BSSettingsModel::LabelOf(Layout.ToPhysical(Key), Layout);
		}
		return Out;
	}
}

FBSMenuSettings BSCoreMenuBridge::ToMenu(const FBSGameSettings& S)
{
	FBSMenuSettings Out;
	BSCoreMenuBridgeDetail::Pair(Out, S, BSCoreMenuBridgeDetail::FToMenu());
	return Out;
}

FBSGameSettings BSCoreMenuBridge::FromMenu(const FBSMenuSettings& Menu, const FBSGameSettings& Base)
{
	FBSGameSettings Out = Base;
	BSCoreMenuBridgeDetail::Pair(Menu, Out, BSCoreMenuBridgeDetail::FToGame());
	return Out;
}

FBSGameSettings BSCoreMenuBridge::Merge(const FBSMenuSettings& Menu, const FBSMenuSettings& Seen, const FBSGameSettings& Base)
{
	FBSSaveValue Mine = FBSSaveValue::Object();
	FBSSaveValue Before = FBSSaveValue::Object();
	FBSSaveValue Out = FBSSaveValue::Object();
	BSSettingsModel::Write(FromMenu(Menu, Base), Mine);
	BSSettingsModel::Write(FromMenu(Seen, Base), Before);
	BSSettingsModel::Write(Base, Out);
	for (int32 i = 0; i < Mine.Num(); ++i)
	{
		const std::string& Section = Mine.KeyAt(i);
		for (int32 k = 0; k < Mine.At(i).Num(); ++k)
		{
			const std::string& Name = Mine.At(i).KeyAt(k);
			if (Mine.At(i).At(k) != Before[Section][Name])
			{
				Out.Edit(Section).Set(Name, Mine.At(i).At(k));
			}
		}
	}
	return BSSettingsModel::Read(Out);
}

TArray<BSCoreMenuBridge::FCommandLine> BSCoreMenuBridge::Commands(const FBSBindings& Keys, const FBSKeyLayout& Layout)
{
	using namespace BSCoreMenuBridgeDetail;
	// Ordre de lecture d'une main : Z Q S D
	static const char* const Move[4] = {"move_forward", "move_left", "move_back", "move_right"};
	static const char* const Look[4] = {"look_up", "look_left", "look_down", "look_right"};
	TArray<FCommandLine> Out;
	Out.Add(FCommandLine{TEXT("Se déplacer"), Four(Keys, Layout, EBSBindSlot::Keyboard, Move, "move"), Four(Keys, Layout, EBSBindSlot::Gamepad, Move, "move")});
	Out.Add(FCommandLine{TEXT("Viser"), TEXT("Souris"), Four(Keys, Layout, EBSBindSlot::Gamepad, Look, "look")});
	// Le second bouton du dash et le bouton de souris des cartes comptent aussi, tant qu'aucune action ne les prend
	const auto Label = [&Keys, &Layout](const char* Id, EBSBindSlot Slot)
	{
		const std::string Main = Keys.Get(Id, Slot);
		FString Text = Main.empty() ? FString() : BSSettingsModel::LabelOf(Main, Layout);
		for (const std::string& Extra : BSSettingsModel::EffectiveExtras(Keys, Id))
		{
			if (BSSettingsModel::SlotOf(Extra) == Slot)
			{
				Text = Text + (Text.IsEmpty() ? FString() : FString(TEXT(", "))) + BSSettingsModel::LabelOf(Extra, Layout);
			}
		}
		return Text.IsEmpty() ? BSSettingsModel::LabelOf(std::string(), Layout) : Text;
	};
	for (const char* Id : {"attack", "skill", "ultimate", "jump", "dash", "interact", "open_offer", "sheet", "team_signal", "lock_target"})
	{
		Out.Add(FCommandLine{FString(BSSettingsModel::FindAction(Id)->Label), Label(Id, EBSBindSlot::Keyboard), Label(Id, EBSBindSlot::Gamepad), Id});
	}
	const std::vector<FBSMappedKey> Mapped = BSSettingsModel::Resolve(Keys, Layout);
	Out.Add(FCommandLine{TEXT("Acheter à l'étal"), Shop(Mapped, Layout, EBSBindSlot::Keyboard), Shop(Mapped, Layout, EBSBindSlot::Gamepad)});
	FString Pause;
	FString PausePad;
	for (const std::string& Key : BSSettingsModel::FreeKeys(BSSettingsModel::PauseKeys(), Mapped))
	{
		FString& Side = BSSettingsModel::SlotOf(Key) == EBSBindSlot::Gamepad ? PausePad : Pause;
		Side = Side + (Side.IsEmpty() ? FString() : FString(TEXT(", "))) + BSSettingsModel::LabelOf(Layout.ToPhysical(Key), Layout);
	}
	Out.Add(FCommandLine{TEXT("Pause"), Pause, PausePad});
	return Out;
}

FBSMenuProfile BSCoreMenuBridge::ToMenu(const FBSProfileStore& Store, const std::function<FString(const std::string&)>& HeroName)
{
	using namespace BSCoreMenuBridgeDetail;
	const FBSProfileSummary Sum = Store.Summary();
	FBSMenuProfile Out;
	Out.Games = Sum.Played;
	Out.Victories = Sum.Won;
	// L'écran compte les abandons à part ; le profil les range dans les défaites
	Out.Defeats = FMath::Max(Sum.Lost - Sum.Abandoned, 0);
	Out.Abandons = Sum.Abandoned;
	Out.Kills = static_cast<int32>(std::clamp<int64>(Sum.Kills, 0, std::numeric_limits<int32>::max()));
	Out.BestLevel = Sum.BestLevel;
	Out.BestTime = static_cast<float>(Sum.BestTime);
	Out.Pm = Sum.Pm;
	Out.Damage = Sum.DamageDealt;
	Out.Played = Sum.TimePlayed;
	AddHeroes(Out, Store.Get()["hero_stats"], HeroName);
	AddMastery(Out, Store);
	const FBSSaveValue& History = Store.Get()["history"];
	for (int32 i = 0; i < FMath::Min(History.Num(), RecentLines); ++i)
	{
		const FBSSaveValue& Entry = History.At(i);
		Out.Recent.Add(FString(Outcome(Entry["result"].AsText())) + FString(Dot) + HeroName(Entry["hero"].AsText()) + FString(Dot)
			+ Clock(Entry["duration"].AsDouble()));
		const FString When = Day(Entry["date"].AsText());
		Out.RecentInfo.Add(When + (When.IsEmpty() ? TEXT("") : Dot) + TEXT("niv. ") + FString::FromInt(static_cast<int32>(Entry["level"].AsInt())));
		// Une partie d'avant (ou du jeu Godot, au hasard différent) n'a pas de quoi être rejouée : pas de graine affichée
		FBSMenuLaunch Past;
		if (Entry["launch"].IsObject())
		{
			Past = LaunchFromSave(Entry["launch"]);
			Past.Hero = BSSaveJson::FromUtf8(Entry["hero"].AsText());
			Past.SeedText = BSMenuSeed::Encode(Entry["seed"].AsInt());
		}
		Out.RecentRuns.Add(Past);
	}
	if (Store.HasSuspend() && !Store.IsReadOnly()) // tenue ailleurs : ni reprise ni avertissement de perte
	{
		const FBSSaveValue Info = Store.SuspendInfo();
		Out.Suspended = Info.IsObject()
			? HeroName(Info["hero"].AsText()) + FString(Dot) + (Info["player"]["level"].AsInt() > 0
				? FString(TEXT("niveau ")) + FString::FromInt(static_cast<int32>(Info["player"]["level"].AsInt())) + FString(Dot) : FString()) + (Info["wave"].AsInt() > 0
				? FString(TEXT("vague ")) + FString::FromInt(static_cast<int32>(Info["wave"].AsInt())) : FString(TEXT("avant la première vague")))
			: FString(TEXT("Partie illisible"));
		Out.SuspendedMap = BSSaveJson::FromUtf8(Info["map"].AsText());
		Out.SuspendedDifficulty = BSSaveJson::FromUtf8(Info["difficulty"].AsText());
		if (Store.IsSuspendOutdated()) { Out.SuspendedWhy = TEXT("Jeu mis à jour : perdue, sans abandon compté"); }
		else if (Store.IsSuspendDamaged()) { Out.SuspendedWhy = TEXT("Fichier abîmé : perdue, comptée en abandon"); }
	}
	Out.Last = LaunchFromSave(Store.Get()["last_launch"]);
	return Out;
}

FBSMenuMasteryReport BSCoreMenuBridge::ToMenu(const FBSMetaReport& Report)
{
	FBSMenuMasteryReport Out;
	Out.bKnown = Report.bValid;
	Out.Gained = Report.Pm.Gained;
	Out.bCapped = Report.Pm.bCapped;
	Out.PmBefore = Report.PmTotal - Report.Pm.Gained;
	for (const FBSMetaObjective& Goal : Report.Accomplished)
	{
		Out.Done.Add(FBSMenuObjective{BSSaveJson::FromUtf8(Goal.Id), BSSaveJson::FromUtf8(Goal.Label), Goal.Pm});
	}
	for (const FBSMetaUnlock& Won : Report.Unlocked)
	{
		Out.Unlocked.Add(BSSaveJson::FromUtf8(Won.Name));
	}
	return Out;
}

FBSSaveValue BSCoreMenuBridge::LaunchToSave(const FBSMenuLaunch& Launch)
{
	FBSSaveValue Out = FBSSaveValue::Object();
	Out.Set("hero", BSSaveJson::ToUtf8(Launch.Hero));
	Out.Set("map", BSSaveJson::ToUtf8(Launch.Map));
	Out.Set("mode", BSSaveJson::ToUtf8(Launch.Mode));
	Out.Set("difficulty", BSSaveJson::ToUtf8(Launch.Difficulty));
	return Out;
}

FBSMenuLaunch BSCoreMenuBridge::LaunchFromSave(const FBSSaveValue& Saved)
{
	// Ni la graine ni son texte : la partie suivante doit être neuve
	FBSMenuLaunch Out;
	Out.Hero = BSSaveJson::FromUtf8(Saved["hero"].AsText());
	Out.Map = BSSaveJson::FromUtf8(Saved["map"].AsText());
	Out.Mode = BSSaveJson::FromUtf8(Saved["mode"].AsText());
	Out.Difficulty = BSSaveJson::FromUtf8(Saved["difficulty"].AsText());
	return Out;
}
