// Boss debout, étourdi puis frappé par l'exécution, avec le vrai corps vivant (FBSBodyPose) : poses à rendre et mesures.
// Usage : etourdi <dossier des poses> <animation.json aplati> <sortie.json> ; lancé par etourdi.sh, rendu par etourdi.py.

#include "amplitude.h"

#include <cstdio>

int main(int Argc, char** Argv)
{
	if (Argc < 4) { return 2; }
	const std::string Dir = std::string(Argv[1]) + "/";
	const FBSFlatJson Json = BodyFlat(Argv[2]);
	FILE* Out = std::fopen(Argv[3], "w");
	std::fprintf(Out, "{\"shots\":[");
	bool bFirst = true;
	const struct { const char* Id; const char* File; double Scale; } Bosses[] = {{"contremaitre", "bos_contremaitre_robot", 3.15}, {"mere_crachat", "bos_mere_crachat_tripo", 1.75},
		{"grand_recycleur", "bos_grand_recycleur_tripo", 2.1}, {"astrarique", "bos_astrarique_tripo", 2.4}};
	for (const auto& B : Bosses)
	{
		FBodyRig Rig;
		if (!Rig.Start(Dir + B.File + ".txt", Json, B.Id, B.Scale)) { std::fprintf(stderr, "%s : corps refusé\n", B.Id); return 1; }
		FBodySkin Skin;
		Skin.Read(Dir + B.File + ".peau", Rig.Model.Skeleton);
		const auto Shot = [&](const char* Name)
		{
			double Low = 1e9, High = -1e9;
			const FBSPoseBone W = Rig.World();
			std::map<std::string, double> Under; // os dont la peau passe sous le sol, et de combien
			const std::vector<FVector> Spots = Skin.Spots(Rig);
			for (size_t I = 0; I < Spots.size(); ++I)
			{
				Low = FMath::Min(Low, Spots[I].Z);
				High = FMath::Max(High, Spots[I].Z);
				if (Spots[I].Z < -4.0) { double& Z = Under[*Rig.Model.Skeleton.Names[Skin.Points[I][0].Bone]]; Z = FMath::Min(Z, Spots[I].Z); }
			}
			std::printf("%-16s %-9s plus bas %6.1f cm, plus haut %6.1f cm", B.Id, Name, Low, High);
			for (const auto& U : Under) { std::printf("  %s %.0f", U.first.c_str(), U.second); }
			for (const FBSBodyLeg& L : Rig.Body.GetLegs())
			{
				const auto Z = [&](int32 Bone) { return W.Child(Rig.Model.Skeleton.Global(Rig.Pose, Bone)).Pos.Z; };
				std::printf(" | %.0f %.0f %.0f", Z(L.Thigh), Z(L.Shin), Z(L.ContactBone()));
			}
			std::printf("\n");
			std::fprintf(Out, "%s\n{\"boss\":\"%s\",\"model\":\"%s\",\"name\":\"%s\",\"high\":%.1f,\"bones\":{", bFirst ? "" : ",", B.Id, B.File, Name, High);
			bFirst = false;
			for (int32 I = 0; I < Rig.Model.Skeleton.Num(); ++I)
			{
				const FBSPoseBone G = W.Child(Rig.Model.Skeleton.Global(Rig.Pose, I));
				std::fprintf(Out, "%s\"%s\":[%.3f,%.3f,%.3f,%.6f,%.6f,%.6f,%.6f,%.5f]", I ? "," : "", *Rig.Model.Skeleton.Names[I], G.Pos.X - Rig.Pos.X, G.Pos.Y - Rig.Pos.Y, G.Pos.Z, G.Rot.X, G.Rot.Y, G.Rot.Z, G.Rot.W, G.Scale);
			}
			std::fprintf(Out, "}}");
		};
		constexpr double Dt = 1.0 / 120.0;
		Rig.Play("idle", true);
		Rig.In.LookAt = FVector(0.0, 450.0, 130.0);
		for (int K = 0; K < 120; ++K) { Rig.In.bLook = true; Rig.Step(Dt, FVector::ZeroVector); }
		Shot("debout");
		Rig.Play("stunned", true, 1.0, 0.15);
		const auto Run = [&](double Seconds, bool bStruck, bool bStunned)
		{
			for (int K = 0; K < FMath::RoundToInt(Seconds / Dt); ++K)
			{
				const FBSFoeMood Mood = FBSFoeMood::OfBoss(bStunned, bStruck, FVector(0.0, -1.0, 0.0));
				Mood.Shares(Rig.In.Postures);
				Rig.In.FlinchPush = FVector(0.0, -1.0, 0.0);
				Rig.In.bLook = Mood.bLooks;
				Rig.Step(Dt, FVector::ZeroVector);
			}
		};
		Run(0.15, false, true); Shot("chute");
		Run(1.2, false, true); Shot("etourdi");
		// Coup : recul de 1,8 m en 0,3 s, comme ABSBossBase::StrikeExecution
		for (int K = 0; K < 66; ++K)
		{
			if (K < 36) { Rig.Pos.Y -= 180.0 / 36.0; }
			Run(Dt, true, true);
			if (K == 13) { Shot("coup"); }
		}
		Run(0.35, false, true); Shot("retombe");
		Rig.Play("idle", true, 1.0, 0.15);
		Run(1.0, false, false); Shot("releve");
	}
	std::fprintf(Out, "\n]}\n");
	std::fclose(Out);
	return 0;
}
