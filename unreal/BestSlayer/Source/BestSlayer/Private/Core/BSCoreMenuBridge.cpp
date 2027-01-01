#include "Core/BSCoreMenuBridge.h"
#include "Core/BSLangue.h"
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
		Link(M.bMono, G.bMono);
		Link(M.bNight, G.bNight);
		Link(M.bBackgroundSound, G.bBackgroundSound);
		Link(M.WindowMode, G.WindowMode);
		Link(M.bVSync, G.bVSync);
		Link(M.FpsLimit, G.FpsCap);
		Link(M.RenderScale, G.RenderScale);
		Link(M.Quality, G.Quality);
		Link(M.HudScale, G.HudScale);
		Link(M.HudOpacity, G.HudOpacity);
		Link(M.Colorblind, G.Colorblind);
		Link(M.TextScale, G.TextScale);
		Link(M.bHighContrast, G.bHighContrast);
		Link(M.KeyArt, G.KeyArt);
		Link(M.Language, G.Language);
		Link(M.bHoldToggle, G.bHoldToggle);
		Link(M.bCaptions, G.bCaptions);
		Link(M.GameSpeed, G.GameSpeed);
		Link(M.Cinematic, G.Cinematic);
		Link(M.bReduceMotion, G.bReduceMotion);
		Link(M.bPhotosensitive, G.bPhotosensitive);
		Link(M.MouseSensitivity, G.MouseSensitivity);
		Link(M.PadSensitivity, G.PadSensitivity);
		Link(M.VerticalLook, G.VerticalLook);
		Link(M.bInvertY, G.bInvertY);
		Link(M.bInvertX, G.bInvertX);
		Link(M.StickDeadZone, G.StickDeadZone);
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
		Link(M.Textures, G.Textures);
		Link(M.ViewDistance, G.ViewDistance);
		Link(M.Reflections, G.Reflections);
		Link(M.GlobalLight, G.GlobalLight);
		Link(M.Sharpness, G.Sharpness);
		Link(M.bMotionBlur, G.bMotionBlur);
		Link(M.bShowFps, G.bShowFps);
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
		return Result == "won" ? BS_N("Victoire") : (Result == "abandoned" ? BS_N("Abandon") : BS_N("Défaite"));
	}

	FString Clock(double Seconds)
	{
		const int32 Whole = static_cast<int32>(Seconds > 0.0 ? Seconds : 0.0);
		const auto Two = [](int32 V) { return (V < 10 ? FString(TEXT("0")) : FString()) + FString::FromInt(V); };
		return Two(Whole / 60) + FString(TEXT(":")) + Two(Whole % 60);
	}

	const TCHAR* Dot = TEXT("  ·  ");

	/** « 2026-12-23T19:04:00 » → « 23/12/2026 », ou « 2026-12-23 » en anglais (jour et mois ne se confondent pas) ; vide si la date manque. */
	FString Day(const std::string& Iso)
	{
		if (Iso.size() >= 10 && !BSLangue::IsFrench()) { return BSSaveJson::FromUtf8(Iso.substr(0, 10)); }
		return Iso.size() < 10 ? FString() : BSSaveJson::FromUtf8(Iso.substr(8, 2) + "/" + Iso.substr(5, 2) + "/" + Iso.substr(0, 4));
	}

	/** Maîtrise des Records : objectifs en cours, titre, déblocages récents (hub_view de meta_ui_model.gd). */
	void AddMastery(FBSMenuProfile& Out, const FBSProfileStore& Store)
	{
		constexpr int32 UnlocksShown = 3;
		for (const FBSMetaObjective& Goal : BSMetaModel::ActiveObjectives(Store.Get(), Store.MetaData()))
		{
			if (!Goal.Id.empty()) { Out.Objectives.Add(FBSMenuObjective{BSSaveJson::FromUtf8(Goal.Id), BSLangue::Tr(BSSaveJson::FromUtf8(Goal.Label)), Goal.Pm}); }
		}
		Out.bHasTitles = Store.Get()["titles"].Num() > 0;
		Out.Title = BSLangue::Tr(BSSaveJson::FromUtf8(BSMetaModel::UnlockEntry(Store.Get()["meta"]["title"].AsText(), Store.MetaData())["name"].AsText()));
		const FBSSaveValue& Recent = Store.Get()["meta"]["recent"];
		for (int32 i = 0; i < FMath::Min(Recent.Num(), UnlocksShown); ++i)
		{
			const FString Name = BSLangue::Tr(BSSaveJson::FromUtf8(Recent.At(i)["name"].AsText(Recent.At(i)["id"].AsText())));
			if (!Name.IsEmpty()) { Out.Unlocks.Add(Recent.At(i)["kind"].AsText() == "hero" ? BS_SAY("héros %s", Name) : BS_SAY("titre « %s »", Name)); }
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
			Row.BestPace = static_cast<float>(H["best_pace"].AsDouble(1.0));
			Row.ShortTime = static_cast<float>(H["best_time_short"].AsDouble());
			Row.ShortPace = static_cast<float>(H["best_pace_short"].AsDouble(1.0));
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
					return FString(Line.Key == "Gamepad_Left2D" ? BS_N("Stick gauche") : BS_N("Stick droit"));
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

FBSLookScale BSCoreMenuBridge::LookOf(const FBSMenuSettings& Menu) { return BSSettingsModel::LookOf(FromMenu(Menu, FBSGameSettings())); }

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
	Out.Add(FCommandLine{BS_TR("Se déplacer"), Four(Keys, Layout, EBSBindSlot::Keyboard, Move, "move"), Four(Keys, Layout, EBSBindSlot::Gamepad, Move, "move")});
	Out.Add(FCommandLine{BS_TR("Viser"), TEXT("Souris"), Four(Keys, Layout, EBSBindSlot::Gamepad, Look, "look")});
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
		Out.Add(FCommandLine{BSLangue::Tr(FString(BSSettingsModel::FindAction(Id)->Label)), Label(Id, EBSBindSlot::Keyboard), Label(Id, EBSBindSlot::Gamepad), Id});
	}
	const std::vector<FBSMappedKey> Mapped = BSSettingsModel::Resolve(Keys, Layout);
	Out.Add(FCommandLine{BS_TR("Acheter à l'étal"), Shop(Mapped, Layout, EBSBindSlot::Keyboard), Shop(Mapped, Layout, EBSBindSlot::Gamepad)});
	FString Pause;
	FString PausePad;
	for (const std::string& Key : BSSettingsModel::FreeKeys(BSSettingsModel::PauseKeys(), Mapped))
	{
		FString& Side = BSSettingsModel::SlotOf(Key) == EBSBindSlot::Gamepad ? PausePad : Pause;
		Side = Side + (Side.IsEmpty() ? FString() : FString(TEXT(", "))) + BSSettingsModel::LabelOf(Layout.ToPhysical(Key), Layout);
	}
	Out.Add(FCommandLine{BS_TR("Pause"), Pause, PausePad});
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
	Out.BestPace = static_cast<float>(Sum.BestPace);
	Out.ShortTime = static_cast<float>(Sum.ShortTime);
	Out.ShortPace = static_cast<float>(Sum.ShortPace);
	Out.Pm = Sum.Pm;
	Out.Damage = Sum.DamageDealt;
	Out.Played = Sum.TimePlayed;
	AddHeroes(Out, Store.Get()["hero_stats"], HeroName);
	AddMastery(Out, Store);
	const FBSSaveValue& History = Store.Get()["history"];
	if (History.Num() > 0)
	{
		const FBSSaveValue& Last = History.At(0);
		Out.LastResult = BSSaveJson::FromUtf8(Last["result"].AsText());
		Out.LastSeconds = static_cast<float>(Last["duration"].AsDouble());
		Out.LastKills = static_cast<int32>(Last["kills"].AsInt());
	}
	for (int32 i = 0; i < FMath::Min(History.Num(), RecentLines); ++i)
	{
		const FBSSaveValue& Entry = History.At(i);
		Out.Recent.Add(BS_PACK("%s  ·  %s  ·  %s", Outcome(Entry["result"].AsText()), HeroName(Entry["hero"].AsText()), Clock(Entry["duration"].AsDouble())));
		const FString When = Day(Entry["date"].AsText());
		Out.RecentInfo.Add(When + (When.IsEmpty() ? TEXT("") : Dot) + BS_SAY("niv. %d", static_cast<int32>(Entry["level"].AsInt())));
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
				? BS_SAY("niveau %d", static_cast<int32>(Info["player"]["level"].AsInt())) + FString(Dot) : FString()) + (Info["wave"].AsInt() > 0
				? BS_SAY("vague %d", static_cast<int32>(Info["wave"].AsInt())) : BS_TR("avant la première vague"))
			: BS_TR("Partie illisible");
		Out.SuspendedMap = BSSaveJson::FromUtf8(Info["map"].AsText());
		Out.SuspendedDifficulty = BSSaveJson::FromUtf8(Info["difficulty"].AsText());
		if (Store.IsSuspendOutdated()) { Out.SuspendedWhy = BS_TR("Jeu mis à jour : perdue, sans abandon compté"); }
		else if (Store.IsSuspendDamaged()) { Out.SuspendedWhy = BS_TR("Fichier abîmé : perdue, comptée en abandon"); }
	}
	Out.Last = LaunchFromSave(Store.Get()["last_launch"]);
	Out.Hearth = Hearth(Store.Get(), Store.HearthData(), HeroName);
	return Out;
}

FBSMenuMasteryReport BSCoreMenuBridge::ToMenu(const FBSMetaReport& Report)
{
	FBSMenuMasteryReport Out;
	Out.bKnown = Report.bValid;
	Out.Gained = Report.Pm.Gained;
	Out.bCapped = Report.Pm.bCapped;
	Out.PmBefore = Report.PmTotal - Report.Pm.Gained;
	Out.Record = FBSMenuRunRecord{Report.Record.bShort, Report.Record.bNew, static_cast<float>(Report.Record.Time), static_cast<float>(Report.Record.Pace)};
	for (const FBSMetaObjective& Goal : Report.Accomplished)
	{
		Out.Done.Add(FBSMenuObjective{BSSaveJson::FromUtf8(Goal.Id), BSLangue::Tr(BSSaveJson::FromUtf8(Goal.Label)), Goal.Pm});
	}
	for (const FBSMetaUnlock& Won : Report.Unlocked)
	{
		Out.Unlocked.Add(BSLangue::Tr(BSSaveJson::FromUtf8(Won.Name)));
	}
	return Out;
}

namespace BSCoreMenuBridgeDetail
{
	FString Fr(const std::string& Utf8) { return BSSaveJson::FromUtf8(Utf8); }
	/** Texte montré : dans la langue du joueur. */
	FString Said(const std::string& Utf8) { return BSLangue::Tr(BSSaveJson::FromUtf8(Utf8)); }

	FBSMenuHearthPiece ToPiece(const FBSHearthPiece& P, const FBSSaveValue& Data)
	{
		FBSMenuHearthPiece Out;
		Out.Kind = Fr(P.Kind);
		Out.Target = Fr(P.Target);
		Out.Name = Said(P.Name);
		Out.Short = Said(P.Short);
		if (P.Kind == "page") { Out.Text = Said(Data["pages"][P.Target]["texte"].AsText()); }
		return Out;
	}

	/** Couleur d'un ouvrage ; le Banc d'épreuve n'a pas de genre : acier pâle. */
	FBSMenuColor WorkColor(const std::string& Genre, const FBSSaveValue& Data)
	{
		const FBSSaveValue& All = Data["ouvrages"];
		for (int32 i = 0; i < All.Num(); ++i)
		{
			if (All.At(i)["id"].AsText() == Genre) { return BSMenuHearth::ParseColor(Fr(All.At(i)["couleur"].AsText())); }
		}
		return FBSMenuColor::Hex(0xCFE3E6);
	}

	/** Texte d'un ouvrage : « nom » (Trait) ou « ouvrage » (La Cible). */
	FString WorkText(const std::string& Genre, const char* Field, const FBSSaveValue& Data)
	{
		const FBSSaveValue& All = Data["ouvrages"];
		for (int32 i = 0; i < All.Num(); ++i)
		{
			if (All.At(i)["id"].AsText() == Genre) { return Said(All.At(i)[Field].AsText()); }
		}
		return FString();
	}

	/** « un Tireur » → « Un Tireur » : aucun nom de tueur ne commence par une lettre accentuée. */
	std::string Raised(std::string Text)
	{
		if (!Text.empty() && Text[0] >= 'a' && Text[0] <= 'z') { Text[0] = static_cast<char>(Text[0] - 'a' + 'A'); }
		return Text;
	}
}

FBSMenuHearth BSCoreMenuBridge::Hearth(const FBSSaveValue& Profile, const FBSSaveValue& HearthData, const std::function<FString(const std::string&)>& HeroName)
{
	using namespace BSCoreMenuBridgeDetail;
	FBSMenuHearth Out;
	Out.bOn = BSHearth::IsOn(HearthData);
	if (!Out.bOn) { return Out; }
	const FBSSaveValue& Block = Profile["foyer"];
	Out.Line = Fr(BSHearth::Line(Profile, HearthData));
	// La Veilleuse brûle de la couleur de la dernière fin : l'or d'une victoire, sinon ce qui a tué
	const std::string Last = Block["derniere"]["result"].AsText() == "won" ? std::string("or") : BSHearth::GenreOf(Block["derniere"]["killer"].AsText(), HearthData);
	Out.Flame = Block["derniere"].IsObject() ? WorkColor(Last, HearthData) : FBSMenuColor::Hex(0xE8B07A);
	for (const FBSHearthWork& W : BSHearth::Works(Profile, HearthData))
	{
		FBSMenuHearthWork Work;
		Work.Genre = Fr(W.Genre);
		Work.Label = Said(W.Label);
		Work.Name = Said(W.Name);
		Work.How = Said(W.How);
		Work.Color = BSMenuHearth::ParseColor(Fr(W.Color));
		Work.Lit = W.Lit;
		Work.Have = W.Have;
		Work.Cost = W.Cost;
		Work.bStoked = W.bStoked;
		Work.bWinsOnly = W.bWinsOnly;
		Work.bChosen = Block["attise"].AsText() == W.Genre;
		for (size_t i = 0; i < W.Pieces.size(); ++i)
		{
			FBSMenuHearthPiece Piece = ToPiece(W.Pieces[i], HearthData);
			Piece.bNew = BSHearth::IsNew(W.Pieces[i].Kind, W.Pieces[i].Target, Profile);
			Piece.bOwned = W.Owned[i];
			Piece.bWorn = Block["porte"][W.Pieces[i].Kind].AsText() == W.Pieces[i].Target && !W.Pieces[i].Target.empty();
			if (W.Pieces[i].Kind == "arene" && !W.Owned[i]) { Out.DarkArenas.Add(FBSMenuDarkArena{Piece.Target, Work.Name}); }
			Work.Pieces.Add(Piece);
		}
		Out.Works.Add(Work);
	}
	std::vector<int32> Needs;
	const std::vector<FBSHearthPiece> Proofs = BSHearth::BenchSteps(HearthData, Needs);
	for (size_t i = 0; i < Proofs.size(); ++i)
	{
		FBSMenuHearthPiece Piece = ToPiece(Proofs[i], HearthData);
		Piece.Stamps = Needs[i];
		Piece.bOwned = BSHearth::Owns(Proofs[i].Kind, Proofs[i].Target, Profile);
		Piece.bWorn = Block["porte"][Proofs[i].Kind].AsText() == Proofs[i].Target;
		Out.Bench.Add(Piece);
	}
	Out.Stamps = static_cast<int32>(std::clamp<int64>(Block["banc"].AsInt(), 0, 99));
	Out.bWon = BSHearth::HasWon(Profile);
	Out.ShortWave = static_cast<int32>(HearthData["banc_court"]["vague"].AsInt());
	Out.ShortStamps = static_cast<int32>(HearthData["banc_court"]["poincons"].AsInt());
	const FBSSaveValue& Trophies = HearthData["trophees"];
	for (int32 i = 0; i < Trophies.Num(); ++i)
	{
		const FBSSaveValue& T = Trophies.At(i);
		Out.Trophies.Add(FBSMenuTrophy{Fr(T["boss"].AsText()), Said(T["nom"].AsText()), Said(T["objet"].AsText()), Said(T["texte"].AsText()), Block["boss"].ContainsText(T["boss"].AsText())});
	}
	const FBSHearthCrown Crown = BSHearth::Crown(Profile, HearthData);
	Out.bCrown = Crown.bOpen;
	Out.CandleTotal = Crown.Total;
	Out.CandleHave = Crown.Have;
	Out.CandleCost = Crown.Cost;
	Out.Nights = Crown.Nights;
	for (const FBSHearthCandle& C : Crown.Lit)
	{
		Out.Candles.Add(FBSMenuCandle{HeroName ? HeroName(C.Hero) : Fr(C.Hero), C.Killer.empty() ? BS_SAY("Vague %d. Partie gagnée.", C.Wave) : BS_SAY("Vague %d. Dernier coup : %s.", C.Wave, Said(C.Killer)), C.Killer.empty()});
	}
	const std::vector<std::string> Veil = BSHearth::WornColors("voile", Profile, HearthData);
	Out.bVeil = !Veil.empty();
	if (Out.bVeil) { Out.Veil = BSMenuHearth::ParseColor(Fr(Veil[0])); }
	return Out;
}

FBSMenuMasteryReport BSCoreMenuBridge::ToMenu(const FBSMetaReport& Report, const FBSSaveValue& HearthData)
{
	using namespace BSCoreMenuBridgeDetail;
	FBSMenuMasteryReport Out = ToMenu(Report);
	const FBSHearthReport& From = Report.Hearth;
	FBSMenuHearthGain& Gain = Out.Hearth;
	Gain.bKnown = From.bValid;
	if (!From.bValid) { return Out; }
	Gain.Killer = Fr(Raised(BSSaveJson::ToUtf8(Said(From.KillerName))));
	Gain.WavesShort = From.WavesShort;
	Gain.bReplayed = From.bReplayed;
	Gain.Candles = From.Candles;
	Gain.bNight = From.bNight;
	for (const FBSHearthEmber& E : From.Embers)
	{
		Gain.Total += E.Count;
		const bool bWax = E.Genre == "bougie";
		const FString Work = bWax ? BS_TR("Bougies") : WorkText(E.Genre, "nom", HearthData);
		FBSMenuHearthEmber* Mine = nullptr;
		for (FBSMenuHearthEmber& Had : Gain.Embers) { if (Had.Work == Work) { Mine = &Had; } }
		if (Mine == nullptr)
		{
			Gain.Embers.Add(FBSMenuHearthEmber{WorkColor(bWax ? std::string("or") : E.Genre, HearthData), Work, 0});
			Mine = &Gain.Embers.Last();
		}
		Mine->Count += E.Count;
	}
	struct FReason { const char* Why; const TCHAR* Text; };
	for (const FReason& One : {FReason{"chute", BS_N("chute")}, FReason{"deja_chaud", BS_N("même chute")}, FReason{"victoire", BS_N("victoire")}, FReason{"chemin", BS_N("chemin")}, FReason{"boss", BS_N("boss")}, FReason{"record", BS_N("record")}})
	{
		int32 Sum = 0;
		for (const FBSHearthEmber& E : From.Embers) { Sum += E.Why == One.Why ? E.Count : 0; }
		if (Sum > 0) { Gain.Why = Gain.Why + (Gain.Why.IsEmpty() ? FString() : FString(Dot)) + BSLangue::Tr(FString(One.Text)) + FString(TEXT(" ")) + FString::FromInt(Sum); }
	}
	for (const FBSHearthPiece& P : From.Lit)
	{
		Gain.Lit.Add(ToPiece(P, HearthData));
		Gain.LitColors.Add(WorkColor(P.Genre, HearthData));
		Gain.LitGenres.Add(Fr(P.Genre));
	}
	if (From.Next.IsValid())
	{
		Gain.Next = ToPiece(From.Next, HearthData);
		Gain.NextColor = WorkColor(From.Next.Genre, HearthData);
		Gain.NextHave = From.NextHave;
		Gain.NextCost = From.NextCost;
		Gain.NextWork = WorkText(From.Next.Genre, "ouvrage", HearthData);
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
	for (const FString& Trial : Launch.Trials) { Out.EditArray("epreuves").Add(FBSSaveValue(BSSaveJson::ToUtf8(Trial))); }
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
	for (int32 i = 0; i < Saved["epreuves"].Num(); ++i) { Out.Trials.Add(BSSaveJson::FromUtf8(Saved["epreuves"].At(i).AsText())); }
	return Out;
}
