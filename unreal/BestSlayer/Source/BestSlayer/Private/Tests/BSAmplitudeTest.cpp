#include "BSTestMacros.h"

// Amplitude des gestes : aucun coup ne redevient une pose fixe, aucune annonce ne ressemble au repos. Chaque coup est rejoué tel que
// le jeu le lance (unreal/tools/body-motion/frappes.py). Cloud seulement : le banc lit des fichiers extraits des GLB.
#if defined(BS_CLOUD_TESTS)

#include "BSBodyFixture.h"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <fstream>

namespace
{
	struct FAmplitudeBench
	{
		FBSFlatJson Body = BodyFlat(BS_BODY_DIR "animation.flat");
		FBSFlatJson Written = BodyFlat(BS_BODY_DIR "gestes_ecrits.flat");
		FBSFlatJson Bosses = BodyFlat(BS_BODY_DIR "gestes.flat");
		std::vector<FStrikePlay> All = FStrikePlay::Read(BS_BODY_DIR "frappes.txt");

		static FAmplitudeBench& Get()
		{
			static FAmplitudeBench Bench;
			return Bench;
		}

		static std::string Pose(const FStrikePlay& S) { return std::string(BS_BODY_DIR) + S.Model + ".txt"; }

		/** Les modèles du soigneur et du volant sont des exports du jeu : pas dans le dépôt. */
		static std::string Skin(const FStrikePlay& S) { return std::string(BS_BODY_DIR) + S.Model + ".peau"; }
		static bool Here(const FStrikePlay& S) { return std::ifstream(Pose(S)).good(); }

		FStrikeSize Size(const FStrikePlay& S, bool bWritten = true) const { return MeasureStrike(S, Pose(S), Body, bWritten ? &Written : nullptr, Bosses); }

		const FStrikePlay* Find(const std::string& Id, const std::string& Name) const
		{
			for (const FStrikePlay& S : All)
			{
				if (S.Id == Id && S.Name == Name) { return &S; }
			}
			return nullptr;
		}
	};

	bool AmplitudeHero(const std::string& Id) { return Id == "fantassin" || Id == "severe" || Id == "demain_9" || Id == "breche"; }

	/** Ce qu'un geste doit bouger au moins : part de la taille (%), buste et bassin (degrés). */
	struct FAmplitudeFloor
	{
		double Whole, Chest, Pelvis;
	};

	FAmplitudeFloor AmplitudeFloor(const FStrikePlay& S)
	{
		if (S.Name == "touche") { return {24.0, 30.0, 14.0}; }
		if (S.Name == "choc_lourd") { return {40.0, 60.0, 40.0}; }
		// Le pas de l'ultime dure 0,14 s et se répète : il s'accroupit d'un bloc
		if (S.Name == "ultime_pas") { return {35.0, 40.0, 25.0}; }
		// Ces trois-là poussent droit devant ou droit vers le bas : c'est la hauteur du corps qui change, pas sa torsion
		if (S.Id == "fantassin" && S.Name == "plongeon") { return {40.0, 30.0, 14.0}; }
		if (S.Id == "breche" && (S.Name == "charge" || S.Name == "saut")) { return {40.0, 25.0, 20.0}; }
		if (S.Id == "breche" && S.Name == "competence") { return {40.0, 45.0, 20.0}; }
		return {40.0, 45.0, 35.0};
	}
}

BS_TEST(FBSAmplitudeHeroesTest, "BestSlayer.Body.AmplitudeCoups")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	int Seen = 0;
	for (const FStrikePlay& S : Bench.All)
	{
		if (!AmplitudeHero(S.Id)) { continue; }
		const FStrikeSize M = Bench.Size(S);
		const FAmplitudeFloor Floor = AmplitudeFloor(S);
		const std::string Name = S.Id + " " + S.Name;
		BS_TRUE((Name + " se joue").c_str(), M.bOk);
		if (M.Whole * 100.0 < Floor.Whole || M.ChestDeg < Floor.Chest || M.PelvisDeg < Floor.Pelvis)
		{
			std::printf("  %s : corps %.0f %% (%.0f), buste %.0f° (%.0f), bassin %.0f° (%.0f)\n", Name.c_str(), M.Whole * 100.0, Floor.Whole, M.ChestDeg, Floor.Chest, M.PelvisDeg, Floor.Pelvis);
		}
		BS_TRUE((Name + " engage le corps").c_str(), M.Whole * 100.0 >= Floor.Whole);
		BS_TRUE((Name + " engage le buste").c_str(), M.ChestDeg >= Floor.Chest);
		BS_TRUE((Name + " engage le bassin").c_str(), M.PelvisDeg >= Floor.Pelvis);
		++Seen;
	}
	BS_TRUE("tous les coups des quatre héros", Seen >= 44);
	// L'ultime vaut au moins le troisième coup ; sans les gestes écrits il était une pose fixe
	const FStrikePlay* Ultimate = Bench.Find("fantassin", "ultime");
	const FStrikePlay* Third = Bench.Find("fantassin", "coup_3");
	BS_TRUE("ultime et troisième coup", Ultimate != nullptr && Third != nullptr);
	const FStrikeSize Before = Bench.Size(*Ultimate, false), After = Bench.Size(*Ultimate), Three = Bench.Size(*Third);
	std::printf("  ultime du Fantassin : bassin %.0f° -> %.0f° (3e coup %.0f°), buste %.0f° -> %.0f°, main %.0f -> %.0f cm\n", Before.PelvisDeg, After.PelvisDeg,
		Three.PelvisDeg, Before.ChestDeg, After.ChestDeg, Before.HandCm, After.HandCm);
	BS_TRUE("l'ultime tourne plus le bassin que le troisième coup", After.PelvisDeg > Three.PelvisDeg);
	BS_TRUE("l'ultime tourne le buste autant que le troisième coup", After.ChestDeg > Three.ChestDeg * 0.95);
	BS_TRUE("sans gestes écrits, la pose fixe d'avant", Before.PelvisDeg < 30.0 && Before.ChestDeg < 40.0);
	BS_PASS;
}

BS_TEST(FBSAmplitudeWarningTest, "BestSlayer.Body.AmplitudeAnnonces")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	int Seen = 0;
	for (const FStrikePlay& S : Bench.All)
	{
		if (AmplitudeHero(S.Id) || !Bench.Here(S)) { continue; }
		const FStrikeSize M = Bench.Size(S);
		const std::string Name = S.Id + " " + S.Name;
		BS_TRUE((Name + " se joue").c_str(), M.bOk && M.bHasReady);
		// En noir, à la distance de jeu : la surface gagnée ou perdue depuis le repos, pas le chemin d'un point
		const FStrikeShade Shade = ShadeOf(S, Bench.Pose(S), Bench.Skin(S), Bench.Body, &Bench.Written, Bench.Bosses);
		BS_TRUE((Name + " a sa silhouette").c_str(), Shade.bOk);
		const bool bClear = Shade.Mean() >= 0.33 && Shade.Least() >= 0.27;
		if (!bClear) { std::printf("  %s : silhouette changée de %.0f, %.0f et %.0f %%\n", Name.c_str(), Shade.Views[0] * 100.0, Shade.Views[1] * 100.0, Shade.Views[2] * 100.0); }
		BS_TRUE((Name + " se lit en noir").c_str(), bClear);
		// Scies, vannes, roues et anneaux tournent sur eux-mêmes : eux seuls ont le droit de filer
		const FStrikePeak Jump = JumpOf(S, Bench.Pose(S), Bench.Body, &Bench.Written, Bench.Bosses);
		bool bSpins = false;
		for (const char* Free : {"saw_", "valve", "ring", "Wheel"}) { bSpins = bSpins || Jump.Where.find(Free) != std::string::npos; }
		BS_TRUE((Name + " : aucun membre ne saute d'une image à l'autre").c_str(), bSpins || Jump.Value <= 60.0);
		++Seen;
	}
	BS_TRUE("ennemis et boss", Seen >= 40);
	const struct { const char* Id; const char* Name; } Cited[] = {{"arpenteur", "trace"}, {"mere_crachat", "jet"}, {"astrarique", "dial"}};
	for (const auto& C : Cited)
	{
		const FStrikePlay* S = Bench.Find(C.Id, C.Name);
		BS_TRUE("annonce citée par l'audit", S != nullptr);
		const double Ready = Bench.Size(*S).Ready * 100.0;
		std::printf("  %s %s : préparation à %.0f %% de la taille\n", C.Id, C.Name, Ready);
		BS_TRUE("annonce citée par l'audit, nette", Ready >= 50.0);
	}
	// Le deuxième coup de Demain-9 part d'une vrille opposée, prise dans le retour du premier
	const FStrikePlay* Spin = Bench.Find("demain_9", "coup_2");
	const auto Coil = [&](const FBSFlatJson* Written)
	{
		FStrikeRun Run;
		double Most = -1e9, Begin = 0.0;
		for (const FStrikeSeg& Seg : Spin->Segs) { if (Seg.Kind == 'A') { Begin += Seg.Dur; } }
		Run.Play(*Spin, Bench.Pose(*Spin), Bench.Body, Written, Bench.Bosses, [&](const FBodyRig& Rig, char, double T)
		{
			if (std::fabs(T - Begin) > 0.034) { return; }
			const FBSPoseSkeleton& K = Rig.Model.Skeleton;
			const FVector Across = K.Global(Rig.Pose, K.Find(TEXT("LeftArm"))).Pos - K.Global(Rig.Pose, K.Find(TEXT("RightArm"))).Pos;
			Most = FMath::Max(Most, std::atan2(Across.Y, Across.X) * 57.29577951);
		});
		return Most;
	};
	const double Was = Coil(nullptr), Now = Coil(&Bench.Written);
	std::printf("  Demain-9, épaules à droite avant le deuxième coup : %.0f° -> %.0f°\n", Was, Now);
	BS_TRUE("élan du deuxième coup", Now > Was + 40.0);
	BS_PASS;
}

BS_TEST(FBSAmplitudeSyncTest, "BestSlayer.Body.AmplitudeSynchro")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	// Les lames partent à 0,30 s (ultimate.windup) : c'est là que l'épée fauche, ni avant ni après
	const FStrikePlay* S = Bench.Find("fantassin", "ultime");
	BS_TRUE("ultime", S != nullptr);
	FStrikeRun Run;
	const FVector Axis = FBSGestureTrack::LoadBlade(Bench.Written, TEXT("fantassin"));
	double Rest = 0.0, Peak = 0.0, PeakAt = 0.0, Swept = 0.0, Around = 0.0;
	for (const FStrikeSeg& Seg : S->Segs) { if (Seg.Kind == 'A') { Rest += Seg.Dur; } }
	FVector Last = FVector::ZeroVector;
	Run.Play(*S, Bench.Pose(*S), Bench.Body, &Bench.Written, Bench.Bosses, [&](const FBodyRig& Rig, char, double T)
	{
		const FBSPoseSkeleton& K = Rig.Model.Skeleton;
		const FVector Blade = K.Global(Rig.Pose, K.Find(TEXT("RightHand"))).Rot.Rotate(Axis);
		if (T > Rest + 0.05 && T < Rest + 0.6)
		{
			const double Step = std::acos(FMath::Clamp(FVector::DotProduct(Blade, Last), -1.0, 1.0)) * 57.29577951;
			Swept += Step;
			if (std::fabs(T - Rest - 0.3) < 0.085) { Around += Step; }
			if (Step > Peak) { Peak = Step; PeakAt = T - Rest; }
		}
		Last = Blade;
	});
	std::printf("  ultime du Fantassin : la lame va le plus vite à %.2f s (lames lâchées à 0,30 s), %.0f %% du fauchage à moins de 0,085 s\n", PeakAt, Around / Swept * 100.0);
	BS_NEAR("la lame fauche quand les lames partent", PeakAt, 0.30, 0.05);
	BS_TRUE("le fauchage tient autour du lâcher", Around > Swept * 0.5);
	BS_PASS;
}

BS_TEST(FBSAmplitudeBeatTest, "BestSlayer.Body.AmplitudeInstantDuCoup")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	int Seen = 0;
	for (const FStrikePlay& S : Bench.All)
	{
		// Rien ne frappe à la fin de ces préparations : garde levée, corps qui tombe, temps suspendu
		if (!AmplitudeHero(S.Id) || S.Name == "plongeon" || S.Name == "touche" || S.Name == "choc_lourd" || S.Name.rfind("competence", 0) == 0) { continue; }
		if (S.Id == "demain_9" && S.Name.rfind("ultime", 0) == 0) { continue; }
		const FStrikeBeat Beat = BeatOf(S, Bench.Pose(S), Bench.Body, &Bench.Written, Bench.Bosses);
		if (!Beat.bOk) { continue; }
		const std::string Name = S.Id + " " + S.Name;
		// Trois images : l'élan du Fantassin et le bond de Sévère, clips d'origine
		if (Beat.Late > 0.055) { std::printf("  %s : le membre le plus rapide culmine %.2f s après le coup\n", Name.c_str(), Beat.Late); }
		BS_TRUE((Name + " frappe à son instant").c_str(), Beat.Late <= 0.055);
		if (S.Name == "ultime") { BS_TRUE((Name + " : une main devant quand le coup part").c_str(), Beat.AheadCm >= 25.0); }
		++Seen;
	}
	BS_TRUE("les coups des quatre héros", Seen >= 20);
	BS_PASS;
}

BS_TEST(FBSAmplitudeFlawsTest, "BestSlayer.Body.AmplitudeCorpsEntier")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	const auto Flaws = [&](const FStrikePlay& S, bool bWritten, double Speed) { return FlawsOf(S, Bench.Pose(S), Bench.Body, bWritten ? &Bench.Written : nullptr, Bench.Bosses, Bench.Written, Speed); };
	for (const std::string Hero : {"fantassin", "severe", "demain_9", "breche"})
	{
		for (const double Speed : {0.0, 4.0})
		{
			// Ce que les clips d'origine de ce héros plient au plus : un geste écrit n'a pas le droit d'aller au-delà
			double Neck = 0.0, Wrist = 0.0;
			std::vector<std::pair<const FStrikePlay*, FStrikeFlaws>> Clips;
			for (const FStrikePlay& S : Bench.All)
			{
				if (S.Id != Hero) { continue; }
				Clips.push_back({&S, Flaws(S, false, Speed)});
				Neck = FMath::Max(Neck, Clips.back().second.Neck.Value);
				Wrist = FMath::Max(Wrist, Clips.back().second.Wrist.Value);
			}
			for (const auto& Each : Clips)
			{
				const FStrikeFlaws& Was = Each.second;
				const FStrikeFlaws Now = Flaws(*Each.first, true, Speed);
				const std::string Name = Hero + " " + Each.first->Name;
				const struct { const char* What; const FStrikePeak& Peak; double Most; } Rules[] = {
					{"tourne d'un bloc en une image", Now.Turn, FMath::Max(60.0, Was.Turn.Value + 2.0)},
					{"se tord le cou", Now.Neck, FMath::Max(70.0, Neck + 1.0)},
					{"se casse la cheville", Now.Ankle, FMath::Max(75.0, Was.Ankle.Value + 2.0)},
					{"se casse le poignet", Now.Wrist, Wrist + 2.0},
					{"a une main dans le corps", Now.Hand, FMath::Max(2.0, Was.Hand.Value + 0.5)},
					{"a la lame dans le corps", Now.Blade, FMath::Max(2.0, Was.Blade.Value + 0.5)}};
				BS_TRUE((Name + " se joue").c_str(), Now.bOk && Was.bOk);
				for (const auto& Rule : Rules)
				{
					if (Rule.Peak.Value > Rule.Most) { std::printf("  %s à %.0f m/s %s : %.0f (%.0f au plus), %s à %.2f s\n", Name.c_str(), Speed, Rule.What, Rule.Peak.Value, Rule.Most, Rule.Peak.Where.c_str(), Rule.Peak.At); }
					BS_TRUE((Name + " : jamais « " + Rule.What + " »").c_str(), Rule.Peak.Value <= Rule.Most);
				}
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSAmplitudeWallsTest, "BestSlayer.Body.AmplitudeRemparts")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	FBrecheWalls Walls;
	BS_TRUE("remparts lus", Walls.Read(BS_BODY_DIR "remparts.txt"));
	int Seen = 0;
	for (const FStrikePlay& S : Bench.All)
	{
		if (S.Id != "breche") { continue; }
		for (const double Speed : {0.0, 4.0})
		{
			const FWallMargin M = WallMarginOf(S, Bench.Pose(S), BS_BODY_DIR "breche_bras.peau", Walls, Bench.Body, &Bench.Written, Bench.Bosses, Speed);
			if (M.Cm < 2.0) { std::printf("  breche %s à %.0f m/s : %.1f cm entre %s et le bras à %.3f s\n", S.Name.c_str(), Speed, M.Cm, M.Where.c_str(), M.At); }
			BS_TRUE((S.Name + " se joue").c_str(), M.bOk);
			BS_TRUE((S.Name + " : aucun bras ne touche un rempart").c_str(), M.Cm >= 2.0);
		}
		++Seen;
	}
	BS_TRUE("les treize gestes de Brèche", Seen >= 13);
	// Sans les gestes écrits, les clips seuls traversent : le contrôle voit bien quelque chose
	const FStrikePlay* Leap = Bench.Find("breche", "saut");
	BS_TRUE("le clip seul du bond traverse", WallMarginOf(*Leap, Bench.Pose(*Leap), BS_BODY_DIR "breche_bras.peau", Walls, Bench.Body, nullptr, Bench.Bosses).Cm < 1.0);
	BS_PASS;
}

BS_TEST(FBSAmplitudeStretchTest, "BestSlayer.Body.AmplitudeEtirement")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	int Seen = 0;
	for (const FStrikePlay& S : Bench.All)
	{
		if (AmplitudeHero(S.Id) || !Bench.Here(S)) { continue; }
		const FStrikeStretch M = StretchOf(S, Bench.Pose(S), std::string(BS_BODY_DIR) + S.Model + ".tri", Bench.Body, &Bench.Written, Bench.Bosses);
		const std::string Name = S.Id + " " + S.Name;
		// Le fer de faux du faucheur s'étire dans son clip d'origine : sa part de surface suffit
		const double Most = S.Id == "faucheur" ? 20.0 : 12.0;
		if (M.TornPct.Value > 5.0 || M.Most.Value > Most) { std::printf("  %s : %.1f %% de la peau déchirée à %.2f s, étirée jusqu'à x%.1f à %.2f s\n", Name.c_str(), M.TornPct.Value, M.TornPct.At, M.Most.Value, M.Most.At); }
		BS_TRUE((Name + " a ses triangles").c_str(), M.bOk);
		BS_TRUE((Name + " ne déchire pas la peau").c_str(), M.TornPct.Value <= 5.0);
		BS_TRUE((Name + " n'étire pas la peau en lambeaux").c_str(), M.Most.Value <= Most);
		++Seen;
	}
	BS_TRUE("ennemis et boss", Seen >= 40);
	BS_PASS;
}

BS_TEST(FBSAmplitudeCutTest, "BestSlayer.Body.AmplitudeGesteCoupe")
{
	// Une esquive ou un retour au repos coupe le geste n'importe où : les bras rattrapent, ils ne sautent pas
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	int Seen = 0;
	double Free = 0.0;
	for (const FStrikePlay& S : Bench.All)
	{
		if (!AmplitudeHero(S.Id) || (S.Name != "ultime" && S.Name != "coup_1" && S.Name != "choc_lourd")) { continue; }
		for (double Cut = 0.05; Cut < 0.8; Cut += 1.0 / 30.0)
		{
			FStrikePlay Broken = S;
			Broken.Segs.clear();
			double Left = Cut;
			for (const FStrikeSeg& Seg : S.Segs)
			{
				if (Seg.Kind == 'A') { Broken.Segs.push_back(Seg); continue; }
				if (Left <= 0.0) { break; }
				Broken.Segs.push_back(Seg);
				Broken.Segs.back().Dur = FMath::Min(Seg.Dur, Left);
				Left -= Seg.Dur;
			}
			if (Left > 0.0) { break; }
			FStrikeSeg Dash;
			Dash.Kind = 'C';
			Dash.Clip = "kit__dash";
			Dash.Gesture = Dash.Held = "-";
			Dash.Dur = 0.3;
			Broken.Segs.push_back(Dash);
			const auto Turn = [&](const FBSFlatJson* Written)
			{
				FStrikePeak Most;
				std::vector<FBSPoseQuat> Last;
				double Start = 0.0;
				for (const FStrikeSeg& Seg : Broken.Segs) { Start += Seg.Dur; }
				Start -= Dash.Dur;
				FStrikeRun Run;
				const bool bOk = Run.Play(Broken, Bench.Pose(S), Bench.Body, Written, Bench.Bosses, [&](const FBodyRig& Rig, char, double T)
				{
					std::vector<FBSPoseQuat> Now;
					for (const char* Name : {"LeftArm", "LeftForeArm", "LeftHand", "RightArm", "RightForeArm", "RightHand"})
					{
						Now.push_back(Rig.World().Child(Rig.Model.Skeleton.Global(Rig.Pose, Rig.Model.Skeleton.Find(FString(Name)))).Rot);
						if (T > Start && !Last.empty()) { Most.Take(FBSPoseQuat::Angle(Now.back(), Last[Now.size() - 1]) * 57.29577951, T - Start, Name); }
					}
					Last = Now;
				});
				BS_TRUE("l'esquive se joue", bOk);
				return Most;
			};
			const FStrikePeak Now = Turn(&Bench.Written);
			const double Was = Turn(nullptr).Value; // un clip d'origine coupé garde sa vivacité
			Free = FMath::Max(Free, Was);
			const double Most = FMath::Max(60.0, Was + 2.0);
			if (Now.Value > Most) { std::printf("  %s %s coupé à %.2f s : %s tourne de %.0f° en une image\n", S.Id.c_str(), S.Name.c_str(), Cut, Now.Where.c_str(), Now.Value); }
			BS_TRUE((S.Id + " " + S.Name + " coupé : aucun bras ne saute").c_str(), Now.Value <= Most);
			++Seen;
		}
	}
	std::printf("  gestes coupés par une esquive : %d essais, clips seuls jusqu'à %.0f° par image\n", Seen, Free);
	BS_TRUE("tous les héros", Seen >= 60);
	BS_PASS;
}

BS_TEST(FBSAmplitudeKeysTest, "BestSlayer.Body.AmplitudeClesEtOs")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	std::vector<std::string> Done;
	for (const FStrikePlay& S : Bench.All)
	{
		if (!Bench.Here(S) || std::find(Done.begin(), Done.end(), S.Id) != Done.end()) { continue; }
		Done.push_back(S.Id);
		FStrikeRun Run;
		FStrikePlay First = S;
		First.Segs.resize(1);
		BS_TRUE("le corps se charge", Run.Play(First, Bench.Pose(S), Bench.Body, &Bench.Written, Bench.Bosses, [](const FBodyRig&, char, double) {}));
		TArray<FString> Problems;
		const TArray<FBSGestureTrack> All = FBSGestureTrack::LoadAll(Bench.Written, FString(S.Id.c_str()), Run.Rig.Config.Legs.Num(), &Problems);
		for (const FString& Problem : Problems) { std::printf("  %s\n", *Problem); }
		BS_EQ((S.Id + " : aucune clé mal écrite").c_str(), Problems.Num(), 0);
		const TArray<FString> Lost = FBSGestureTrack::LostBones(All, Run.Rig.Model.Skeleton);
		for (const FString& Bone : Lost) { std::printf("  %s : os absent, %s\n", S.Id.c_str(), *Bone); }
		BS_EQ((S.Id + " : tous les os existent").c_str(), Lost.Num(), 0);
	}
	BS_TRUE("tous les corps", Done.size() >= 14);

	// Une clé inconnue et un os inventé se voient
	const std::string Path = std::string(BS_BODY_DIR) + "gestes_faux.flat";
	{
		std::ifstream In(std::string(BS_BODY_DIR) + "gestes_ecrits.flat");
		std::ofstream Out(Path);
		std::string Line;
		while (std::getline(In, Line))
		{
			for (const auto& Swap : {std::pair<std::string, std::string>{"fantassin.clips.quaternius__ultimate.turn.Hips", "fantassin.clips.quaternius__ultimate.turn.Hanches"},
				{"fantassin.clips.quaternius__ultimate.shift_m", "fantassin.clips.quaternius__ultimate.shift_cm"}})
			{
				const size_t At = Line.find(Swap.first);
				if (At != std::string::npos) { Line.replace(At, Swap.first.size(), Swap.second); }
			}
			Out << Line << "\n";
		}
	}
	const FBSFlatJson Wrong = BodyFlat(Path);
	FStrikeRun Run;
	FStrikePlay First = *Bench.Find("fantassin", "ultime");
	First.Segs.resize(1);
	Run.Play(First, Bench.Pose(First), Bench.Body, &Bench.Written, Bench.Bosses, [](const FBodyRig&, char, double) {});
	TArray<FString> Problems;
	const TArray<FBSGestureTrack> All = FBSGestureTrack::LoadAll(Wrong, TEXT("fantassin"), 2, &Problems);
	BS_TRUE("clé inconnue signalée", Problems.Num() >= 1);
	BS_TRUE("os inventé signalé", FBSGestureTrack::LostBones(All, Run.Rig.Model.Skeleton).Num() >= 1);
	BS_PASS;
}

BS_TEST(FBSAmplitudeFeetTest, "BestSlayer.Body.AmplitudeAppuis")
{
	const FAmplitudeBench& Bench = FAmplitudeBench::Get();
	for (const FStrikePlay& S : Bench.All)
	{
		if (!AmplitudeHero(S.Id) || S.Id == "severe") { continue; } // Sévère flotte : elle n'a pas d'appui
		for (const double Speed : {0.0, 4.0})
		{
			const auto Slide = [&](const FBSFlatJson* Written)
			{
				FStrikeRun Run;
				FBodySlip Slip;
				Slip.Low = 2.5;
				double Floor = 1e9;
				if (Speed > 0.0) { Run.Walk = [Speed](double) { return FVector(0.0, Speed, 0.0); }; }
				if (S.Name == "ultime" && S.Id == "fantassin")
				{
					Run.Rise = [](double T) { const double H = T - 0.5; return H < 0.0 ? 0.0 : FMath::Max(5.0 * H - 10.78 * H * H, 0.0); };
				}
				Run.Play(S, Bench.Pose(S), Bench.Body, Written, Bench.Bosses, [&](const FBodyRig& Rig, char Kind, double T)
				{
					for (int32 L = 0; T < 0.5 && L < Rig.Body.GetLegs().Num(); ++L) { Floor = FMath::Min(Floor, Rig.Tip(L).Z); }
					if (Kind != 'A') { Slip.Add(Rig, Floor); }
				});
				return Slip.Worst;
			};
			const double Was = Slide(nullptr), Now = Slide(&Bench.Written);
			if (Now > Was + 1.0) { std::printf("  %s %s à %.0f m/s : pied posé qui glisse, %.1f -> %.1f cm\n", S.Id.c_str(), S.Name.c_str(), Speed, Was, Now); }
			// 17 cm : le pivot du pied d'appui de Demain-9 au départ du talon retardé, le seul au-dessus de 13
			BS_TRUE((S.Id + " " + S.Name + " ne fait pas glisser un pied posé").c_str(), Now <= FMath::Max(Was + 6.0, 17.0));
		}
	}
	BS_PASS;
}

#endif
