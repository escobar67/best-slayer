#include "UI/Menus/BSMenuCatalog.h"
#include "Core/BSLangue.h"

#include "UI/BSCardArt.h"

namespace BSMenuCatalogDetail
{
	/** Illustration d'un héros : zones en pixels (hero_portraits.gd), fond relevé sur l'image. */
	struct FArt
	{
		const TCHAR* Id;
		const TCHAR* Path;
		float W;
		float H;
		FBSMenuRect Body;
		FBSMenuRect Face;
		uint32 Ground;
		uint32 Accent;
		/** Morceaux des voisins de la planche commune, à fondre dans le fond. */
		TArray<FBSMenuRect> Hide;
	};

	const FArt* FindArt(const FString& Id)
	{
		static const FArt Arts[] = {
			{TEXT("fantassin"), TEXT("roster/fantassin_splash.png"), 1024.f, 1536.f, {0.f, 0.f, 1024.f, 1536.f}, {415.f, 5.f, 250.f, 250.f}, 0x26262Cu, 0x40F2D9u, {}},
			{TEXT("breche"), TEXT("roster/roster_eres_faille.png"), 1536.f, 1024.f, {0.f, 65.f, 506.f, 903.f}, {212.f, 150.f, 140.f, 140.f}, 0x413B3Au, 0xEDCF9Eu, {}},
			{TEXT("severe"), TEXT("roster/roster_eres_faille.png"), 1536.f, 1024.f, {506.f, 10.f, 594.f, 965.f}, {660.f, 50.f, 140.f, 140.f}, 0x423D3Cu, 0xFF5C26u, {{945.f, 480.f, 177.f, 310.f}, {1012.f, 262.f, 110.f, 713.f}}},
			{TEXT("demain_9"), TEXT("roster/roster_eres_faille.png"), 1536.f, 1024.f, {1034.f, 103.f, 502.f, 872.f}, {1270.f, 115.f, 140.f, 140.f}, 0x403A39u, 0xEDF58Au, {{1012.f, 90.f, 70.f, 100.f}}},
		};
		for (const FArt& A : Arts)
		{
			if (Id == A.Id)
			{
				return &A;
			}
		}
		return nullptr;
	}

	FBSMenuRect ToUv(const FBSMenuRect& Px, const FArt& A)
	{
		return FBSMenuRect{Px.X / A.W, Px.Y / A.H, Px.W / A.W, Px.H / A.H};
	}

	/** Sous-clés directes d'un objet, dans l'ordre du fichier. */
	TArray<FString> Children(const FBSFlatJson& Json, const FString& Prefix)
	{
		TArray<FString> Out;
		const FString Head = Prefix + FString(TEXT("."));
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			if (!E.Key.StartsWith(Head))
			{
				continue;
			}
			const TCHAR* P = *E.Key;
			int32 End = Head.Len();
			while (End < E.Key.Len() && P[End] != '.')
			{
				++End;
			}
			const FString Child = E.Key.Mid(Head.Len(), End - Head.Len());
			if (!Out.Contains(Child))
			{
				Out.Add(Child);
			}
		}
		return Out;
	}

	FString Path(const FString& A, const FString& B, const FString& C = FString())
	{
		const FString Two = A + FString(TEXT(".")) + B;
		return C.IsEmpty() ? Two : Two + FString(TEXT(".")) + C;
	}

	/** Vignette d'une carte (map_art.json : « res://assets/ui/… »), relative à assets/ui. */
	FString MapArtPath(const FBSFlatJson& Art, const FString& Id)
	{
		const FString Prefix = FString(TEXT("res://assets/ui/"));
		const FString Raw = Art.TextOr(FString(TEXT("maps.")) + Id, Art.TextOr(TEXT("fallback"), FString()));
		return Raw.StartsWith(Prefix) ? Raw.Mid(Prefix.Len(), Raw.Len() - Prefix.Len()) : Raw;
	}

	bool Allowed(const TArray<FString>& List, const FString& Id)
	{
		return List.Num() == 0 || List.Contains(Id);
	}

	/** Texte d'un JSON (écrit en français), dans la langue du joueur. */
	FString Say(const FBSFlatJson& J, const FString& Key, const FString& Or = FString()) { return BSLangue::Tr(J.TextOr(Key, Or)); }

	void BuildHeroes(const FBSMenuFiles& Files, const FBSMenuAvailability& Available, FBSMenuCatalog& Out, TArray<FString>& Errors)
	{
		const TArray<FString>& Ids = BSMenuCatalog::HeroIds();
		const TArray<FString> StatKeys = {FString(TEXT("max_health")), FString(TEXT("move_speed")), FString(TEXT("armor"))};
		TArray<float> Top = {0.f, 0.f, 0.f};
		for (const FBSFlatJson& J : Files.Heroes)
		{
			for (int32 K = 0; K < 3; ++K)
			{
				Top[K] = FMath::Max(Top[K], J.NumberOr(Path(TEXT("stats"), StatKeys[K]), 0.f));
			}
		}
		for (int32 I = 0; I < Ids.Num(); ++I)
		{
			if (!Files.Heroes.IsValidIndex(I) || Files.Heroes[I].Entries.Num() == 0)
			{
				Errors.Add(FString(TEXT("heroes/")) + Ids[I] + FString(TEXT(".json absent")));
				continue;
			}
			const FBSFlatJson& J = Files.Heroes[I];
			FBSMenuHero& H = Out.Heroes.AddDefaulted_GetRef();
			H.Id = Ids[I];
			H.Name = Say(J, TEXT("name"), Ids[I]);
			H.Role = Say(J, TEXT("role"));
			H.Style = Out.T(Path(TEXT("hero"), H.Id, TEXT("style")));
			H.Difficulty = FMath::Clamp(J.IntOr(TEXT("selection.difficulty"), 1), 1, 3);
			H.DifficultyText = Out.T(FString(TEXT("hero.difficulty.")) + FString::FromInt(H.Difficulty));
			for (int32 K = 0; K < 3; ++K)
			{
				const float V = J.NumberOr(Path(TEXT("stats"), StatKeys[K]), 0.f);
				const FString Value = K == 1 ? BSMenuFormat::OneDecimal(V) + FString(TEXT("\u00A0m/s")) : FString::FromInt(FMath::RoundToInt(V));
				H.Stats.Add(FBSMenuStatBar{Out.T(Path(TEXT("hero.stat"), StatKeys[K])), Value, Top[K] > 0.f ? FMath::Clamp(V / Top[K], 0.f, 1.f) : 0.f});
			}
			const TArray<FString> Pieces = {FString(TEXT("attack")), FString(TEXT("skill")), FString(TEXT("passive")), FString(TEXT("ultimate"))};
			for (const FString& Piece : Pieces)
			{
				H.Kit.Add(FBSMenuKitPiece{Piece, Out.T(Path(TEXT("hero.kit"), Piece)), Say(J, Path(Piece, TEXT("name"))),
					Out.T(Path(TEXT("hero"), H.Id, Piece)), BSCardArt::File(Files.CardArt, H.Id + FString(TEXT("_")) + Piece)});
			}
			const int32 Combos = J.ArrayNum(TEXT("combo_help"));
			for (int32 C = 0; C < Combos; ++C)
			{
				const FString Row = FBSFlatJson::Key(TEXT("combo_help"), C);
				H.Combos.Add(FBSMenuCombo{Say(J, Path(Row, TEXT("name"))), J.TextOr(Path(Row, TEXT("input")), FString()),
					Say(J, Path(Row, TEXT("effect")))});
			}
			if (const FArt* A = FindArt(H.Id))
			{
				H.Art = A->Path;
				H.Cut = FString(TEXT("../../unreal/BestSlayer/Data/heros/")) + H.Id + TEXT(".png");
				H.ArtUv = ToUv(A->Body, *A);
				for (const FBSMenuRect& Px : A->Hide) { H.HideUv.Add(ToUv(Px, *A)); }
				H.FaceUv = ToUv(A->Face, *A);
				H.Ground = FBSMenuColor::Hex(A->Ground);
				H.Color = FBSMenuColor::Hex(A->Accent);
			}
			H.bLocked = !Allowed(Available.Heroes, H.Id);
			H.LockText = H.bLocked ? BS_TR("Bientôt disponible") : FString();
		}
	}

	/** « #9fd8bf » ; un caractère inattendu compte pour 0. */
	FBSMenuColor ParseColor(const FString& Text)
	{
		uint32 Rgb = 0;
		for (int32 I = Text.StartsWith(TEXT("#")) ? 1 : 0; I < Text.Len(); ++I)
		{
			const TCHAR C = (*Text)[I];
			const uint32 Digit = C >= '0' && C <= '9' ? static_cast<uint32>(C - '0') : (C >= 'a' && C <= 'f' ? static_cast<uint32>(C - 'a' + 10) : (C >= 'A' && C <= 'F' ? static_cast<uint32>(C - 'A' + 10) : 0u));
			Rgb = Rgb * 16u + Digit;
		}
		return FBSMenuColor::Hex(Rgb);
	}

	void BuildChoices(const FBSMenuFiles& Files, const FBSMenuAvailability& Available, FBSMenuCatalog& Out, TArray<FString>& Errors)
	{
		Out.DefaultMap = Files.Maps.TextOr(TEXT("default"), FString());
		for (const FString& Id : Files.Maps.Texts(TEXT("order")))
		{
			const FString Key = Path(TEXT("maps"), Id);
			FBSMenuChoice C;
			C.Id = Id;
			C.Label = Out.T(Files.Maps.TextOr(Path(Key, TEXT("label_key")), Id));
			C.Sub = Out.T(Files.Maps.TextOr(Path(Key, TEXT("sub_key")), Id));
			C.Tag = Out.T(Files.Maps.TextOr(Path(Key, TEXT("time_key")), Id));
			C.Art = MapArtPath(Files.MapArt, Id);
			C.bLocked = !Allowed(Available.Maps, Id);
			// Les cartes jouables d'abord
			int32 At = Out.Maps.Num();
			while (!C.bLocked && At > 0 && Out.Maps[At - 1].bLocked)
			{
				--At;
			}
			Out.Maps.Insert(C, At);
		}
		Out.VersusMap.Id = TEXT("debordement");
		Out.VersusMap.Label = Out.T(Files.Maps.TextOr(TEXT("maps.debordement.label_key"), TEXT("map.debordement")));
		Out.VersusMap.Sub = BS_TR("Deux moitiés, un mur bas, un Fanal par camp."); // la phrase de fr.po ne tient pas sur la ligne du salon
		// Même lieu à deux heures : l'heure entre dans le nom, partout où la carte se nomme
		TArray<FString> Twins;
		for (int32 I = 0; I < Out.Maps.Num(); ++I)
		{
			for (int32 J = 0; J < I; ++J)
			{
				if (Out.Maps[I].Label == Out.Maps[J].Label) { Twins.Add(Out.Maps[I].Label); }
			}
		}
		for (FBSMenuChoice& M : Out.Maps)
		{
			if (Twins.Contains(M.Label) && !M.Tag.IsEmpty()) { M.Label = M.Label + FString(TEXT(" · ")) + M.Tag; }
		}
		if (Out.Maps.Num() == 0)
		{
			Errors.Add(TEXT("arena_maps.json > order vide"));
		}

		Out.DefaultDifficulty = Files.Waves.TextOr(TEXT("default_difficulty"), TEXT("normal"));
		struct FLevel
		{
			float Budget = 1.f;
			FBSMenuChoice Choice;
		};
		TArray<FLevel> Levels;
		for (const FString& Id : Children(Files.Waves, TEXT("difficulties")))
		{
			const FString Key = Path(TEXT("difficulties"), Id);
			FLevel L;
			L.Budget = Files.Waves.NumberOr(Path(Key, TEXT("budget_mult")), 1.f);
			L.Choice.Id = Id;
			L.Choice.Label = Say(Files.Waves, Path(Key, TEXT("label")), Id);
			L.Choice.Sub = Say(Files.Waves, Path(Key, TEXT("sub")));
			L.Choice.Lives = Files.Waves.IntOr(Path(Key, TEXT("respawns")), Files.Waves.IntOr(TEXT("solo_respawns"), 0));
			Levels.Add(L);
		}
		Levels.Sort([](const FLevel& A, const FLevel& B) { return A.Budget < B.Budget; });
		for (const FLevel& L : Levels)
		{
			Out.Difficulties.Add(L.Choice);
		}
		if (Out.Difficulties.Num() == 0)
		{
			Errors.Add(TEXT("arena_waves.json > difficulties vide"));
		}

		for (int32 I = 0; I < Files.Waves.ArrayNum(TEXT("revive.marker_colors")); ++I)
		{
			Out.PlayerColors.Add(ParseColor(Files.Waves.TextOr(FString(TEXT("revive.marker_colors.")) + FString::FromInt(I), FString(TEXT("#eeeae0")))));
		}
		Out.DefaultMode = Files.Waves.TextOr(TEXT("default_mode"), TEXT("complete"));
		for (const FBSMenuChoice& Extra : Available.ExtraModes)
		{
			Out.Modes.Add(Extra);
		}
		Out.Versus.Id = TEXT("debordement");
		Out.Versus.Label = Out.T(TEXT("menu.debordement"));
		Out.Versus.Sub = BS_TR("2 contre 2. Un bot tient chaque place libre.");
		Out.VersusLevel.Label = BS_TR("La même pour tous");
		Out.VersusLevel.Sub = BS_TR("Les deux camps affrontent les mêmes vagues.");
		// Le mode PvP « debordement » a sa propre entrée : seuls les modes solo sont proposés ici (launch_model.gd > MODES)
		const TArray<FString> SoloModes = {FString(TEXT("complete")), FString(TEXT("tranche"))};
		for (const FString& Id : SoloModes)
		{
			const FString Key = Path(TEXT("modes"), Id);
			const int32 Waves = Files.Waves.IntOr(Path(Key, TEXT("final_wave")), 0);
			if (Waves <= 0)
			{
				Errors.Add(FString(TEXT("arena_waves.json > ")) + Key + FString(TEXT(" absent")));
				continue;
			}
			const int32 Bosses = 1 + Files.Waves.ArrayNum(Path(Key, TEXT("mid_boss_after_waves")));
			FBSMenuChoice C;
			C.Id = Id;
			C.Label = Say(Files.Waves, Path(Key, TEXT("label")), Id);
			C.Sub = BSLangue::Fill(BSLangue::Plural(Bosses, BS_TR("%d vagues, %d boss"), BS_TR("plusieurs|%d vagues, %d boss")), BSLangue::Words({Waves, Bosses}));
			C.Waves = Waves;
			C.bLocked = !Allowed(Available.Modes, Id);
			Out.Modes.Add(C);
		}
	}

	void BuildEnd(const FBSFlatJson& Hud, FBSMenuCatalog& Out)
	{
		FBSMenuEndTuning& E = Out.End;
		auto Num = [&Hud](const TCHAR* Key, float& V) { V = Hud.NumberOr(FString(TEXT("end_screen_anim.")) + FString(Key), V); };
		E.LockS = Hud.NumberOr(TEXT("end_screen_lock"), E.LockS);
		E.QuietS = Hud.NumberOr(TEXT("end_screen_lock_quiet"), E.QuietS);
		E.LockMaxS = Hud.NumberOr(TEXT("end_screen_lock_max"), E.LockMaxS);
		E.BeatS = Hud.NumberOr(TEXT("victory_beat_s"), E.BeatS);
		Num(TEXT("title_s"), E.TitleS);
		Num(TEXT("title_from"), E.TitleFrom);
		Num(TEXT("flash_at"), E.FlashAt);
		Num(TEXT("flash_s"), E.FlashS);
		Num(TEXT("flash_alpha"), E.FlashAlpha);
		Num(TEXT("head_at"), E.HeadAt);
		Num(TEXT("head_s"), E.HeadS);
		Num(TEXT("left_at"), E.LeftAt);
		Num(TEXT("right_at"), E.RightAt);
		Num(TEXT("col_s"), E.ColS);
		Num(TEXT("slide_px"), E.SlidePx);
		Num(TEXT("count_at"), E.CountAt);
		Num(TEXT("count_s"), E.CountS);
		Num(TEXT("pm_at"), E.PmAt);
		Num(TEXT("pm_s"), E.PmS);
		Num(TEXT("objectives_at"), E.ObjectivesAt);
		Num(TEXT("objective_gap"), E.ObjectiveGap);
		Num(TEXT("objective_s"), E.ObjectiveS);
		Num(TEXT("rank_delay"), E.RankDelay);
		Num(TEXT("rank_s"), E.RankS);
		Num(TEXT("items_at"), E.ItemsAt);
		Num(TEXT("items_gap"), E.ItemsGap);
		Num(TEXT("items_s"), E.ItemsS);
		Num(TEXT("bars_at"), E.BarsAt);
		Num(TEXT("bars_s"), E.BarsS);
		Num(TEXT("buttons_at"), E.ButtonsAt);
		Num(TEXT("buttons_s"), E.ButtonsS);
		E.SourceKeep = Hud.IntOr(TEXT("end_screen_anim.source_keep"), E.SourceKeep);
		E.MaxSources = Hud.IntOr(TEXT("end_recap.max_sources"), E.MaxSources);
		E.MaxItems = Hud.IntOr(TEXT("end_recap.max_items"), E.MaxItems);
		E.MinItemShare = Hud.NumberOr(TEXT("end_recap.min_item_share"), E.MinItemShare);
		Out.StationMarginPx = Hud.NumberOr(TEXT("hub_station_label.margin_px"), Out.StationMarginPx);
		for (const FString& Piece : Children(Hud, TEXT("end_recap.pieces")))
		{
			for (const FString& Tag : Hud.Texts(Path(TEXT("end_recap.pieces"), Piece)))
			{
				Out.TagRules.Add(FBSMenuTagRule{Tag, Piece});
			}
		}
		for (const FString& Tag : Children(Hud, TEXT("end_recap.item_tags")))
		{
			Out.TagRules.Add(FBSMenuTagRule{Tag, FString(TEXT("item:")) + Hud.TextOr(Path(TEXT("end_recap.item_tags"), Tag), FString())});
		}
	}

	void BuildMeta(const FBSFlatJson& Meta, const FBSMenuAvailability& Available, FBSMenuCatalog& Out)
	{
		Out.RankBase = Meta.NumberOr(TEXT("rank.base"), Out.RankBase);
		Out.RankExponent = Meta.NumberOr(TEXT("rank.exponent"), Out.RankExponent);
		Out.RankMax = Meta.IntOr(TEXT("rank.max"), Out.RankMax);
		const int32 N = Meta.ArrayNum(TEXT("objectives"));
		for (int32 I = 0; I < N; ++I)
		{
			const FString Row = FBSFlatJson::Key(TEXT("objectives"), I);
			// Un objectif impossible dans le contenu ouvert (vague trop lointaine, héros verrouillé) ne s'affiche pas
			const FString Who = Meta.TextOr(Path(Row, TEXT("hero")), FString());
			const bool bFar = Available.MaxWave > 0 && Meta.TextOr(Path(Row, TEXT("metric")), FString()) == FString(TEXT("wave"))
				&& Meta.IntOr(Path(Row, TEXT("value")), 0) > Available.MaxWave;
			if (bFar || (!Who.IsEmpty() && Available.Heroes.Num() > 0 && !Available.Heroes.Contains(Who)))
			{
				continue;
			}
			Out.Objectives.Add(FBSMenuObjective{Meta.TextOr(Path(Row, TEXT("id")), FString()), Say(Meta, Path(Row, TEXT("label"))),
				Meta.IntOr(Path(Row, TEXT("pm")), 0)});
		}
	}

	/** Mentions exigées par Epic dans les crédits (EULA d'Unreal Engine, « Proprietary Notices and Attribution »), mot pour mot. */
	FBSMenuCreditEntry UnrealEntry(int32 Year)
	{
		FBSMenuCreditEntry E;
		E.Title = TEXT("Unreal® Engine");
		E.Lines.Add(FString(TEXT("Best Slayer uses the Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.")));
		E.Lines.Add(FString(TEXT("Unreal® Engine, Copyright 1998 – ")) + FString::FromInt(Year) + FString(TEXT(", Epic Games, Inc. All rights reserved.")));
		return E;
	}

	void BuildLicenses(const FBSMenuFiles& Files, FBSMenuCatalog& Out)
	{
		const int32 N = Files.Credits.ArrayNum(TEXT("license_files"));
		for (int32 I = 0; I < N && I < Files.LicenseTexts.Num(); ++I)
		{
			FBSMenuCreditEntry E;
			E.Title = Files.Credits.TextOr(Path(FBSFlatJson::Key(TEXT("license_files"), I), TEXT("title")), FString());
			E.Lines = BSMenuCatalog::Paragraphs(Files.LicenseTexts[I]);
			if (E.Lines.Num() > 0) { Out.Licenses.Add(E); }
		}
	}

	void BuildVersion(const FBSMenuFiles& Files, FBSMenuCatalog& Out)
	{
		const FString Version = Files.Alpha.TextOr(TEXT("version"), FString());
		if (!Version.IsEmpty())
		{
			Out.Version = Out.Texts.Format(TEXT("menu.version_label"), {Version, FString::FromInt(Files.Alpha.IntOr(TEXT("build"), 0)), FString::FromInt(Files.DataVersion)});
		}
		Out.BugUrl = BSMenuCatalog::BugUrl(Files.Alpha, Files.DataVersion);
		FString Names;
		for (const FString& Name : Files.Damaged) { Names = Names.IsEmpty() ? Name : Names + FString(TEXT(", ")) + Name; }
		if (!Names.IsEmpty()) { Out.DataNotice = Out.Texts.Format(TEXT("menu.data_degraded"), {Names}); }
	}

	void BuildCredits(const FBSFlatJson& J, int32 Year, FBSMenuCatalog& Out)
	{
		const int32 N = J.ArrayNum(TEXT("sections"));
		for (int32 I = 0; I < N; ++I)
		{
			const FString Section = FBSFlatJson::Key(TEXT("sections"), I);
			FBSMenuCreditSection S;
			S.Title = Say(J, Path(Section, TEXT("title")));
			const FString List = Path(Section, TEXT("entries"));
			const int32 M = J.ArrayNum(List);
			for (int32 K = 0; K < M; ++K)
			{
				const FString Row = FBSFlatJson::Key(List, K);
				FBSMenuCreditEntry E;
				E.Title = BSLangue::TrName(J.TextOr(Path(Row, TEXT("name")), FString()));
				if (E.Title.Contains(TEXT("Godot")))
				{
					// credits.json est commun aux deux versions du jeu : ici, le moteur est Unreal
					S.Entries.Add(UnrealEntry(Year));
					continue;
				}
				const FString Author = BSLangue::TrName(J.TextOr(Path(Row, TEXT("author")), FString()));
				const FString Role = Say(J, Path(Row, TEXT("role")));
				const FString License = BSLangue::TrName(J.TextOr(Path(Row, TEXT("license")), FString()));
				const FString Url = J.TextOr(Path(Row, TEXT("url")), FString());
				const FString Notice = BSLangue::TrName(J.TextOr(Path(Row, TEXT("notice")), FString()));
				if (!Author.IsEmpty())
				{
					E.Lines.Add(Author);
				}
				if (!Role.IsEmpty())
				{
					E.Lines.Add(Role);
				}
				if (!License.IsEmpty())
				{
					const FString Line = Out.Texts.Format(TEXT("credits.license"), {License});
					E.Lines.Add(Url.IsEmpty() ? Line : Line + FString(TEXT("  ·  ")) + Url);
				}
				if (!Notice.IsEmpty())
				{
					E.Lines.Add(Notice);
				}
				S.Entries.Add(E);
			}
			Out.Credits.Add(S);
		}
	}

	/** Textes des cartes et des mutateurs, et épreuves du Banc d'épreuve dans l'ordre du fichier. */
	void BuildHearth(const FBSMenuFiles& Files, FBSMenuCatalog& Out)
	{
		Out.CardFallback = BSCardArt::File(Files.CardArt, Files.CardArt.TextOr(TEXT("fallback"), TEXT("defaut")));
		const int32 N = Files.Items.ArrayNum(TEXT("items"));
		for (int32 I = 0; I < N; ++I)
		{
			const FString Row = FBSFlatJson::Key(TEXT("items"), I);
			const FString Id = Files.Items.TextOr(Path(Row, TEXT("id")), FString());
			const FString Emblem = Files.CardArt.TextOr(FString(TEXT("items.")) + Id, FString());
			Out.HearthNotes.Add(FBSMenuHearthNote{FString(TEXT("carte:")) + Id, Say(Files.Items, Path(Row, TEXT("description"))),
				Emblem.IsEmpty() ? FString() : BSCardArt::File(Files.CardArt, Emblem)});
		}
		for (const FString& Id : Children(Files.Mutators, TEXT("mutators")))
		{
			const FString Row = FString(TEXT("mutators.")) + Id;
			const FString Text = Say(Files.Mutators, Path(Row, TEXT("desc")));
			Out.HearthNotes.Add(FBSMenuHearthNote{FString(TEXT("mutateur:")) + Id, Text, BSCardArt::Mutator(Files.CardArt, Id)});
			const int32 Stamps = Files.Mutators.IntOr(Path(Row, TEXT("epreuve")), 0);
			if (Stamps > 0) { Out.Trials.Add(FBSMenuTrial{Id, Say(Files.Mutators, Path(Row, TEXT("label")), Id), Text, Stamps, Files.Mutators.NumberOr(Path(Row, TEXT("hooks.no_lives")), 0.f) > 0.f, Say(Files.Mutators, Path(Row, TEXT("desc_coop")), FString())}); }
		}
	}
}

const FBSMenuHero* FBSMenuCatalog::Hero(const FString& Id) const
{
	const int32 I = HeroIndex(Id);
	return I >= 0 ? &Heroes[I] : nullptr;
}

int32 FBSMenuCatalog::HeroIndex(const FString& Id) const
{
	for (int32 I = 0; I < Heroes.Num(); ++I)
	{
		if (Heroes[I].Id == Id)
		{
			return I;
		}
	}
	return -1;
}

const FBSMenuChoice* FBSMenuCatalog::Map(const FString& Id) const
{
	for (const FBSMenuChoice& M : Maps)
	{
		if (M.Id == Id)
		{
			return &M;
		}
	}
	return nullptr;
}

int32 FBSMenuCatalog::RankThreshold(int32 Rank) const
{
	return Rank <= 0 ? 0 : FMath::RoundToInt(RankBase * FMath::Pow(static_cast<float>(Rank), RankExponent));
}

FString FBSMenuCatalog::HearthNote(const FString& Kind, const FString& Target) const
{
	if (Kind == FString(TEXT("arene")))
	{
		const FBSMenuChoice* Place = Map(Target);
		return Place != nullptr ? Place->Sub : FString();
	}
	const FString Id = Kind + FString(TEXT(":")) + Target;
	for (const FBSMenuHearthNote& Note : HearthNotes)
	{
		if (Note.Id == Id) { return Note.Text; }
	}
	return FString();
}

FString FBSMenuCatalog::HearthArt(const FString& Kind, const FString& Target) const
{
	if (Kind == FString(TEXT("arene")))
	{
		const FBSMenuChoice* Place = Map(Target);
		return Place != nullptr ? Place->Art : FString();
	}
	const FString Id = Kind + FString(TEXT(":")) + Target;
	for (const FBSMenuHearthNote& Note : HearthNotes)
	{
		if (Note.Id == Id) { return Note.Art; }
	}
	return FString();
}

TArray<FString> FBSMenuCatalog::TrialArt() const
{
	TArray<FString> Out;
	for (const FBSMenuTrial& Trial : Trials)
	{
		const FString Art = HearthArt(TEXT("mutateur"), Trial.Id);
		if (!Art.IsEmpty()) { if (!Out.Contains(Art)) { Out.Add(Art); } }
	}
	return Out;
}

int32 FBSMenuCatalog::RankFor(int32 Pm) const
{
	int32 Rank = 0;
	while (Rank < RankMax && RankThreshold(Rank + 1) <= Pm)
	{
		++Rank;
	}
	return Rank;
}

const TArray<FString>& BSMenuCatalog::HeroIds()
{
	static const TArray<FString> Ids = {FString(TEXT("fantassin")), FString(TEXT("breche")), FString(TEXT("severe")), FString(TEXT("demain_9"))};
	return Ids;
}

int32 BSMenuCatalog::IndexOf(const TArray<FBSMenuChoice>& Choices, const FString& Id)
{
	for (int32 I = 0; I < Choices.Num(); ++I)
	{
		if (Choices[I].Id == Id)
		{
			return I;
		}
	}
	return 0;
}

FBSMenuAvailability BSMenuCatalog::ShortRun(int32 FinalWave)
{
	FBSMenuAvailability A;
	A.Heroes.Add(TEXT("fantassin"));
	A.Maps.Add(TEXT("fonderie"));
	A.Modes.Add(TEXT("mini"));
	FBSMenuChoice Mini;
	Mini.Id = TEXT("mini");
	Mini.Label = BS_TR("Partie courte");
	Mini.Sub = BS_SAY("%d vagues, 1 boss", FinalWave);
	A.ExtraModes.Add(Mini);
	A.MaxWave = FinalWave;
	// Partie courte de mesure : ni tutoriel, ni entraînement, ni parties en ligne
	A.HiddenEntries.Add(TEXT("tutorial"));
	A.HiddenEntries.Add(TEXT("practice"));
	A.HiddenEntries.Add(TEXT("court"));
	A.HiddenEntries.Add(TEXT("online"));
	A.HiddenEntries.Add(TEXT("versus"));
	return A;
}

void BSMenuCatalog::HideTestEntries(FBSMenuAvailability& Open)
{
	Open.HiddenEntries.Add(TEXT("practice"));
	Open.HiddenEntries.Add(TEXT("court"));
}

FBSMenuAvailability BSMenuCatalog::FullGame(const TArray<FString>& Maps)
{
	FBSMenuAvailability A;
	A.Heroes = HeroIds();
	A.Maps = Maps;
	A.Modes.Add(TEXT("complete"));
	A.Modes.Add(TEXT("tranche"));
	return A;
}

FString BSMenuCatalog::BugUrl(const FBSFlatJson& Alpha, int32 DataVersion)
{
	const FString Base = Alpha.TextOr(TEXT("bug_report_url"), FString());
	// L'adresse vient d'un fichier : rien d'autre qu'une page web sûre ne s'ouvre d'ici
	if (!Base.StartsWith(TEXT("https://"))) { return FString(); }
	const auto Safe = [](const FString& Text)
	{
		return Text.Replace(TEXT("%"), TEXT("%25")).Replace(TEXT(" "), TEXT("%20")).Replace(TEXT("&"), TEXT("%26")).Replace(TEXT("#"), TEXT("%23")).Replace(TEXT("+"), TEXT("%2B")).Replace(TEXT("\""), TEXT("%22"));
	};
	const FString Asked = Alpha.TextOr(TEXT("bug_report_version_param"), FString());
	const FString Id = Alpha.TextOr(TEXT("version"), FString(TEXT("?"))) + FString(TEXT("-b")) + FString::FromInt(Alpha.IntOr(TEXT("build"), 0)) + FString(TEXT("-d")) + FString::FromInt(DataVersion);
	return Base + FString(Base.Contains(TEXT("?")) ? TEXT("&") : TEXT("?")) + Safe(Asked.IsEmpty() ? FString(TEXT("version")) : Asked) + FString(TEXT("=")) + Safe(Id);
}

TArray<FString> BSMenuCatalog::Paragraphs(const TArray<FString>& Lines)
{
	TArray<FString> Out;
	FString Now;
	const auto Close = [&Out, &Now]()
	{
		if (!Now.IsEmpty()) { Out.Add(Now); }
		Now = FString();
	};
	for (const FString& Raw : Lines)
	{
		FString Line = Raw.Replace(TEXT("\r"), TEXT("")).Replace(TEXT("\t"), TEXT(" "));
		while (Line.StartsWith(TEXT(" "))) { Line = Line.Mid(1, Line.Len() - 1); }
		while (Line.EndsWith(TEXT(" "))) { Line = Line.Mid(0, Line.Len() - 1); }
		if (Line.IsEmpty() || Line.StartsWith(TEXT("-----")))
		{
			Close();
			continue;
		}
		Now = Now.IsEmpty() ? Line : Now + FString(TEXT(" ")) + Line;
		// « PREAMBLE », « DEFINITIONS »… : un titre reste seul sur sa ligne
		if (Line == FString(TEXT("PREAMBLE")) || Line == FString(TEXT("DEFINITIONS")) || Line == FString(TEXT("PERMISSION & CONDITIONS")) || Line == FString(TEXT("TERMINATION"))
			|| Line == FString(TEXT("DISCLAIMER"))) { Close(); }
	}
	Close();
	return Out;
}

bool BSMenuCatalog::Build(const FBSMenuFiles& Files, const FBSMenuAvailability& Available, FBSMenuCatalog& Out, TArray<FString>& Errors)
{
	using namespace BSMenuCatalogDetail;
	Out = FBSMenuCatalog();
	Out.HiddenEntries = Available.HiddenEntries;
	if (Out.Texts.ParsePo(Files.Po) == 0)
	{
		Errors.Add(TEXT("assets/i18n/fr.po absent ou illisible"));
	}
	BuildHeroes(Files, Available, Out, Errors);
	BuildChoices(Files, Available, Out, Errors);
	BuildEnd(Files.Hud, Out);
	// Chaque geste compte à son nom, au lieu de se perdre dans « Autres »
	for (const FString& Id : Children(Files.Items, TEXT("gestes")))
	{
		if (!Id.StartsWith(TEXT("_"))) { Out.TagRules.Add(FBSMenuTagRule{Id, FString(TEXT("item:")) + Id}); }
	}
	for (const TCHAR* Kind : {TEXT("transformations.families"), TEXT("transformations.awakenings")})
	{
		for (const FString& Id : Children(Files.Items, Kind))
		{
			const FString Special = Files.Items.TextOr(Path(Path(Kind, Id), TEXT("special")), FString());
			const FString Name = Files.Items.TextOr(Path(Path(Kind, Id), TEXT("name")), FString());
			if (!Special.IsEmpty() && !Name.IsEmpty()) { Out.FormNames.Add(FBSMenuTagRule{Special, Name}); }
		}
	}
	BuildMeta(Files.Meta, Available, Out);
	BuildHearth(Files, Out);
	BuildCredits(Files.Credits, Files.Year, Out);
	BuildLicenses(Files, Out);
	BuildVersion(Files, Out);
	return Out.Heroes.Num() > 0 && Out.Texts.Num() > 0;
}
