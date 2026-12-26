// Tableau d'amplitude de tous les coups, ou poses d'un coup image par image (planches.py).
//   amplitude <dossier des poses> <animation> <gestes> <gestes de boss> <frappes> tableau|avant|defauts|ombres|remparts [<id> <coup>]
//   amplitude … poses <id> <coup> <avant 0|1> <marche m/s vers l'avant> <saut 0|1>
#include "amplitude.h"

#include <cstdio>

namespace
{
	int Table(const std::vector<FStrikePlay>& All, const std::string& Dir, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses)
	{
		std::printf("| Personnage | Coup | Bassin ° | Buste ° | Main cm | Corps %% taille | Préparation %% taille |\n|---|---|---|---|---|---|---|\n");
		for (const FStrikePlay& S : All)
		{
			const FStrikeSize M = MeasureStrike(S, Dir + S.Model + ".txt", Body, Written, Bosses);
			if (!M.bOk) { std::printf("| %s | %s | ÉCHEC |\n", S.Id.c_str(), S.Name.c_str()); continue; }
			std::printf("| %s | %s | %.0f | %.0f | %s | %.0f | %s |\n", S.Id.c_str(), S.Name.c_str(), M.PelvisDeg, M.ChestDeg,
				M.HandCm > 0.0 ? std::to_string(static_cast<int>(M.HandCm + 0.5)).c_str() : "—", M.Whole * 100.0,
				M.bHasReady ? std::to_string(static_cast<int>(M.Ready * 100.0 + 0.5)).c_str() : "—");
		}
		return 0;
	}

	/** Défauts de chaque coup de héros, geste écrit puis clip seul. */
	int Flaws(const std::vector<FStrikePlay>& All, const std::string& Dir, const FBSFlatJson& Body, const FBSFlatJson& Written, const FBSFlatJson& Bosses)
	{
		for (const FStrikePlay& S : All)
		{
			if (S.Id != "fantassin" && S.Id != "severe" && S.Id != "demain_9" && S.Id != "breche") { continue; }
			std::printf("%-9s %-13s", S.Id.c_str(), S.Name.c_str());
			for (const FBSFlatJson* W : {&Written, static_cast<const FBSFlatJson*>(nullptr)})
			{
				const FStrikeFlaws F = FlawsOf(S, Dir + S.Model + ".txt", Body, W, Bosses, Written);
				std::printf(" |");
				for (const FStrikePeak* P : {&F.Turn, &F.Neck, &F.Ankle, &F.Wrist, &F.Hand, &F.Blade}) { std::printf(" %4.0f %-5.5s@%4.2f", P->Value, P->Where.c_str(), P->At); }
			}
			std::printf("\n");
		}
		return 0;
	}

	/** Silhouettes noires de chaque annonce : surface changée (% du repos), vue du jeu, de face, de profil ; plus grande rotation d'un os en une image ; peau étirée. */
	int Shades(const std::vector<FStrikePlay>& All, const std::string& Dir, const FBSFlatJson& Body, const FBSFlatJson& Written, const FBSFlatJson& Bosses)
	{
		for (const FStrikePlay& S : All)
		{
			const FStrikeShade M = ShadeOf(S, Dir + S.Model + ".txt", Dir + S.Model + ".peau", Body, &Written, Bosses);
			if (!M.bOk) { continue; }
			const FStrikeStretch Skin = StretchOf(S, Dir + S.Model + ".txt", Dir + S.Model + ".tri", Body, &Written, Bosses);
			const FStrikePeak Jump = JumpOf(S, Dir + S.Model + ".txt", Body, &Written, Bosses);
			std::printf("%-16s %-12s %4.0f %4.0f %4.0f   os %3.0f %s@%.2f   peau %4.1f %% x%.1f@%.2f\n", S.Id.c_str(), S.Name.c_str(), M.Views[0] * 100.0, M.Views[1] * 100.0, M.Views[2] * 100.0, Jump.Value, Jump.Where.c_str(), Jump.At,
				Skin.TornPct.Value, Skin.Most.Value, Skin.Most.At);
		}
		return 0;
	}

	/** Marge entre les bras de Brèche et ses remparts, à l'arrêt et en marche ; geste écrit puis clip seul. */
	int Margins(const std::vector<FStrikePlay>& All, const std::string& Dir, const FBSFlatJson& Body, const FBSFlatJson& Written, const FBSFlatJson& Bosses)
	{
		FBrecheWalls Walls;
		if (!Walls.Read(Dir + "remparts.txt")) { return 1; }
		for (const FStrikePlay& S : All)
		{
			if (S.Id != "breche") { continue; }
			std::printf("%-13s", S.Name.c_str());
			for (const auto& Case : {std::pair<const FBSFlatJson*, double>{&Written, 0.0}, {&Written, 4.0}, {nullptr, 0.0}})
			{
				const FWallMargin M = WallMarginOf(S, Dir + S.Model + ".txt", Dir + "breche_bras.peau", Walls, Body, Case.first, Bosses, Case.second);
				std::printf(" | %4.1f cm %5.3f %-38s %5d", M.Cm, M.At, M.Where.c_str(), M.Near);
			}
			std::printf("\n");
		}
		return 0;
	}

	/** Une ligne par image : genre, temps depuis le début du geste mesuré, puis chaque os (monde, cm). */
	int Poses(const FStrikePlay& S, const std::string& Dir, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses, double Speed, bool bHop)
	{
		FStrikeRun Run;
		double Begin = -1.0, Before = 0.0;
		for (const FStrikeSeg& Seg : S.Segs)
		{
			if (Seg.Kind != 'A') { break; }
			Before += Seg.Dur;
		}
		if (Speed > 0.0) { Run.Walk = [Speed](double) { return FVector(0.0, Speed, 0.0); }; }
		// Petit saut de l'ultime du Fantassin : 5 m/s vers le haut (FBSFantassinKit::UltHopSpeed), gravité 9,8 × 2,2 (hero_controller.json)
		if (bHop) { Run.Rise = [Before](double T) { const double H = T - Before; return H < 0.0 ? 0.0 : FMath::Max(5.0 * H - 10.78 * H * H, 0.0); }; }
		bool bNames = false;
		const bool bOk = Run.Play(S, Dir + S.Model + ".txt", Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
		{
			const FBSPoseSkeleton& K = Rig.Model.Skeleton;
			if (!bNames)
			{
				bNames = true;
				std::printf("OS");
				for (int32 I = 0; I < K.Num(); ++I) { std::printf(" %s", *K.Names[I]); }
				std::printf("\n");
			}
			if (Kind != 'A' && Begin < 0.0) { Begin = T - 1.0 / 60.0; }
			std::printf("%c %.4f", Kind, Begin < 0.0 ? T - Before : T - Begin);
			for (int32 I = 0; I < K.Num(); ++I)
			{
				const FBSPoseBone B = Rig.World().Child(K.Global(Rig.Pose, I));
				std::printf(" %.3f %.3f %.3f %.5f %.5f %.5f %.5f %.6f", B.Pos.X, B.Pos.Y, B.Pos.Z, B.Rot.X, B.Rot.Y, B.Rot.Z, B.Rot.W, B.Scale);
			}
			std::printf("\n");
		});
		return bOk ? 0 : 1;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 7) { return 2; }
	const std::string Dir = std::string(Argv[1]) + "/", Way = Argv[6];
	const FBSFlatJson Body = BodyFlat(Argv[2]), Written = BodyFlat(Argv[3]), Bosses = BodyFlat(Argv[4]);
	std::vector<FStrikePlay> All = FStrikePlay::Read(Argv[5]);
	if (Way != "poses" && Argc > 8) { std::erase_if(All, [&](const FStrikePlay& S) { return S.Id != Argv[7] || S.Name != Argv[8]; }); }
	if (Way == "ombres") { return Shades(All, Dir, Body, Written, Bosses); }
	if (Way == "remparts") { return Margins(All, Dir, Body, Written, Bosses); }
	if (Way == "defauts") { return Flaws(All, Dir, Body, Written, Bosses); }
	if (Way != "poses") { return Table(All, Dir, Body, Way == "avant" ? nullptr : &Written, Bosses); }
	if (Argc < 12) { return 2; }
	for (const FStrikePlay& S : All)
	{
		if (S.Id == Argv[7] && S.Name == Argv[8]) { return Poses(S, Dir, Body, std::string(Argv[9]) == "1" ? nullptr : &Written, Bosses, std::stod(Argv[10]), std::string(Argv[11]) == "1"); }
	}
	return 1;
}
