// Aperçu hors moteur du corps vivant : fait tourner FBSBodyPose (le code du jeu) sur les vrais squelettes et écrit les poses à
// rendre, avant et après. Usage : preview <dossier des poses> <réglages aplatis> <cycle aplati> <sortie.json> <gestes aplatis> <boss aplatis>
// Lancé par preview.sh ; rendu par render.py.

#include "body_rig.h"

#include "Animation/BSStrikeGlow.h"

#include <cstdio>
#include <functional>

namespace
{
	std::string Dir, GaitPath;
	FBSFlatJson Json;
	FILE* Out = nullptr;
	bool bFirstShot = true;

	/** Une pose à l'écran : globales de chaque os (monde, cm, échelle comprise). */
	void Write(const FBodyRig& Rig, const char* Sheet, const char* Model, int Row, int Col, const FVector& Shift, const std::vector<std::vector<FVector>>& Marks, const char* Extra = "")
	{
		std::fprintf(Out, "%s\n{\"sheet\":\"%s\",\"model\":\"%s\",\"row\":%d,\"col\":%d%s,\"bones\":{", bFirstShot ? "" : ",", Sheet, Model, Row, Col, Extra);
		bFirstShot = false;
		const FBSPoseBone W = Rig.World();
		for (int32 I = 0; I < Rig.Model.Skeleton.Num(); ++I)
		{
			const FBSPoseBone B = W.Child(Rig.Model.Skeleton.Global(Rig.Pose, I));
			const FVector P = B.Pos - Shift;
			std::fprintf(Out, "%s\"%s\":[%.3f,%.3f,%.3f,%.6f,%.6f,%.6f,%.6f,%.5f]", I ? "," : "", *Rig.Model.Skeleton.Names[I], P.X, P.Y, P.Z, B.Rot.X, B.Rot.Y, B.Rot.Z, B.Rot.W, B.Scale);
		}
		std::fprintf(Out, "},\"marks\":[");
		for (size_t M = 0; M < Marks.size(); ++M)
		{
			std::fprintf(Out, "%s[", M ? "," : "");
			for (size_t K = 0; K < Marks[M].size(); ++K) { std::fprintf(Out, "%s[%.2f,%.2f]", K ? "," : "", Marks[M][K].X - Shift.X, Marks[M][K].Y - Shift.Y); }
			std::fprintf(Out, "]");
		}
		std::fprintf(Out, "]}");
	}

	/** Membres allumés pour une attaque : [ax,ay,az,bx,by,bz,rayon] (monde, cm). */
	std::string LimbsOf(const FBodyRig& Rig, const FBSStrikeGlow& Glow, const char* Attack)
	{
		std::string Limbs;
		const TArray<FBSStrikeLimb>* Found = Glow.Find(FString(Attack));
		for (int32 I = 0; Found && I < Found->Num(); ++I)
		{
			const FBSStrikeLimb& L = (*Found)[I];
			const FBSPoseBone A = Rig.World().Child(Rig.Model.Skeleton.Global(Rig.Pose, Rig.Model.Skeleton.Find(L.From)));
			const FBSPoseBone B = Rig.World().Child(Rig.Model.Skeleton.Global(Rig.Pose, Rig.Model.Skeleton.Find(L.To)));
			const FVector P = A.Pos + A.Rot.Rotate(L.A * Rig.Scale);
			const FVector Q = B.Pos + B.Rot.Rotate(L.B * Rig.Scale);
			char Text[200];
			std::snprintf(Text, sizeof Text, "%s[%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f]", I ? "," : "", P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, L.RadiusCm * Rig.Scale);
			Limbs += Text;
		}
		return Limbs;
	}

	struct FScene
	{
		const char* Sheet;
		const char* Model;
		const char* Id;
		double Scale;
		const char* Gait;
		double Warm;                                                  // s avant la première image
		std::function<void(FBodyRig&, double)> Drive;                 // choix du clip selon le temps
		std::function<FVector(double)> Velocity;                      // m/s, monde
		std::vector<double> Shots;                                    // s, après Warm
	};

	/** Joue la scène deux fois (ancien lecteur, corps vivant) et note le glissement des pieds. */
	void Run(const FScene& S)
	{
		for (int Mode = 0; Mode < 2; ++Mode)
		{
			FBodyRig Rig;
			if (!Rig.Start(Dir + "/" + S.Model + ".txt", Json, S.Id, S.Scale, *S.Gait ? GaitPath : "")) { std::printf("ÉCHEC %s\n", S.Id); return; }
			Rig.bBody = Mode == 1;
			const double Dt = 1.0 / 60.0;
			const double End = S.Warm + S.Shots.back() + Dt;
			FBodySlip Slip;
			Slip.Low = 3.0 * S.Scale;
			// Sol du corps : le plus bas qu'atteint un pied (l'ancien lecteur ne pose pas toujours à zéro)
			double Floor = 1e9;
			{
				FBodyRig Probe = Rig;
				for (double T = 0.0; T < End; T += Dt)
				{
					S.Drive(Probe, T);
					Probe.Step(Dt, S.Velocity(T) * 100.0);
					for (int32 L = 0; L < Probe.Body.GetLegs().Num(); ++L) { Floor = T > S.Warm * 0.5 ? FMath::Min(Floor, Probe.Tip(L).Z) : Floor; }
				}
			}
			std::vector<std::vector<FVector>> Marks;
			size_t Next = 0;
			std::vector<bool> Down(static_cast<size_t>(Rig.Body.GetLegs().Num()), false);
			std::vector<int> Open(Down.size(), -1);
			for (double T = 0.0; T < End; T += Dt)
			{
				S.Drive(Rig, T);
				Rig.Step(Dt, S.Velocity(T) * 100.0);
				if (T >= S.Warm * 0.8) { Slip.Add(Rig, Floor); }
				for (size_t L = 0; L < Down.size(); ++L)
				{
					const FVector P = Rig.Tip(static_cast<int32>(L));
					const bool bLow = P.Z < Floor + Slip.Low;
					if (bLow && !Down[L]) { Marks.push_back({}); Open[L] = static_cast<int>(Marks.size()) - 1; }
					if (bLow) { Marks[static_cast<size_t>(Open[L])].push_back(P); }
					Down[L] = bLow;
				}
				if (Next < S.Shots.size() && T >= S.Warm + S.Shots[Next] - 1e-6)
				{
					// Les traces des 0,7 dernières secondes suffisent
					std::vector<std::vector<FVector>> Recent;
					for (const auto& M : Marks) { if (!M.empty() && (M.back() - Rig.Pos).Size() < 420.0 * S.Scale) { Recent.push_back(M); } }
					Write(Rig, S.Sheet, S.Model, Mode, static_cast<int>(Next), Rig.Pos, Recent);
					++Next;
				}
			}
			std::printf("%-26s %-12s %s  glissement par appui %6.1f cm, pire %6.1f cm\n", S.Sheet, S.Id, Mode ? "après" : "avant", Slip.PerStep(), Slip.Worst);
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 7) { return 2; }
	Dir = Argv[1];
	Json = BodyFlat(Argv[2]);
	GaitPath = Argv[3];
	Out = std::fopen(Argv[4], "w");
	std::fprintf(Out, "{\"shots\":[");
	const auto Forward = [](double V) { return [V](double) { return FVector(0.0, V, 0.0); }; };
	const auto Loop = [](const char* Clip, double Rate) { return [Clip, Rate](FBodyRig& R, double) { R.Play(Clip, true, Rate); }; };

	Run({"1-breche-course", "breche", "breche", 1.075, "course", 1.2, Loop("Walk_Loop", 1.65), Forward(5.9), {0.0, 0.08, 0.16, 0.24, 0.32}});
	// Combo du Fantassin en avançant (35 % de sa course), lancé en pleine course
	Run({"2-fantassin-combo", "fantassin", "fantassin", 1.088, "", 1.0,
		[](FBodyRig& R, double T) { if (T < 1.0) { R.Play("run", true); } else if (T < 1.4) { R.Play("kit__combo_1", false, 1.0, 0.06); } else { R.Play("kit__combo_2", false, 1.0, 0.06); } },
		[](double T) { return FVector(0.0, T < 1.0 ? 7.0 : 2.45, 0.0); }, {0.05, 0.16, 0.28, 0.46, 0.6}});
	// Le Faucheur recule : l'ancien lecteur jouait sa marche avant
	Run({"3-faucheur-recul", "enm_faucheur_tripo_rig", "faucheur", 1.0, "", 1.0, Loop("move", 1.0), Forward(-2.6), {0.0, 0.1, 0.2, 0.3, 0.4}});
	// Mêmes images que la planche 1, vues d'au-dessus de l'épaule comme en jeu (render.py place la caméra)
	Run({"1b-breche-camera", "breche", "breche", 1.075, "course", 1.2, Loop("Walk_Loop", 1.65), Forward(5.9), {0.0, 0.16, 0.32}});
	Run({"7-mere-crachat", "bos_mere_crachat_tripo", "mere_crachat", 1.75, "", 2.0, Loop("move", 1.0), Forward(2.4), {0.05, 0.3, 0.55}});
	Run({"8-recycleur-lent", "bos_grand_recycleur_tripo", "grand_recycleur", 2.1, "", 2.0, Loop("move", 0.5), Forward(0.8), {0.0, 0.4, 0.8, 1.2, 1.6}});
	Run({"9-contremaitre-marche", "bos_contremaitre_robot", "contremaitre", 3.15, "", 2.0, Loop("move", 1.0), Forward(2.8), {0.0, 0.2, 0.4, 0.6, 0.8}});

	// Annonce : tout le contour (avant), puis le membre qui frappe ; la lumière monte vers la pointe
	const struct { const char* Model; const char* Id; double Amount; } Calls[] = {{"enm_faucheur_tripo_rig", "faucheur", 0.35}, {"enm_faucheur_tripo_rig", "faucheur", 0.95},
		{"enm_tank_tripo_rig", "tank", 0.95}, {"enm_fissureur_tripo_rig", "fissureur", 0.95}, {"enm_petard_tripo_rig", "petard", 0.95}};
	for (int C = 0; C < 5; ++C)
	{
		FBodyRig Rig;
		if (!Rig.Start(Dir + "/" + Calls[C].Model + ".txt", Json, Calls[C].Id, 1.0)) { std::printf("ÉCHEC %s\n", Calls[C].Id); continue; }
		FBSStrikeGlow Glow;
		FBSStrikeGlow::Load(Json, TEXT("strike_glow"), FString(Calls[C].Id), Glow);
		const double Wind = Rig.Model.Clips["attack_windup"].Length;
		Rig.Play("attack_windup", false);
		for (int K = 0; K < 60; ++K) { Rig.Step(Wind * Calls[C].Amount / 60.0, FVector::ZeroVector); }
		const std::string Limbs = LimbsOf(Rig, Glow, "");
		for (int Row = 0; Row < 2; ++Row)
		{
			const std::string Extra = ",\"glow\":" + std::to_string(Calls[C].Amount) + ",\"limbs\":[" + (Row ? Limbs : "") + "]";
			Write(Rig, "4-annonce", Calls[C].Model, Row, C, Rig.Pos, {}, Extra.c_str());
		}
	}

	// Socle de 24 cm sous le pied droit, pente de 14° sous le gauche ; corps à l'arrêt
	for (int Mode = 0; Mode < 2; ++Mode)
	{
		FBodyRig Rig;
		Rig.Start(Dir + "/fantassin.txt", Json, "fantassin", 1.088);
		Rig.bBody = Mode == 1;
		Rig.In.Ground.AddDefaulted();
		Rig.In.Ground.AddDefaulted();
		Rig.In.Ground[0].bValid = Rig.In.Ground[1].bValid = true;
		Rig.In.Ground[0].HeightCm = -24.0;
		for (int K = 0; K < 90; ++K) { Rig.Play("ual__Sword_Idle", true); Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
		Write(Rig, "5-socle", "fantassin", 0, Mode, Rig.Pos, {}, ",\"step\":24");
	}
	// Coups au plus fort de leur effet : de face léger, de face fort, de côté fort ; rangée du haut avant le coup
	const struct { FVector Push; double Power; } Hits[] = {{FVector(0, -1, 0), 1.0}, {FVector(0, -1, 0), 2.4}, {FVector(1, 0, 0), 2.4}};
	for (int H = 0; H < 3; ++H)
	{
		FBodyRig Rig;
		Rig.Start(Dir + "/enm_faucheur_tripo_rig.txt", Json, "faucheur", 1.0);
		for (int K = 0; K < 60; ++K) { Rig.Play("idle", true); Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
		Write(Rig, "6-coups", "enm_faucheur_tripo_rig", 0, H, Rig.Pos, {});
		Rig.In.HitPush = Hits[H].Push;
		Rig.In.HitPower = Hits[H].Power;
		++Rig.In.HitSerial;
		FBodyRig Peak = Rig;
		const FVector Was = Rig.Bone("Neck");
		for (int K = 0; K < 20; ++K)
		{
			Rig.Step(1.0 / 60.0, FVector::ZeroVector);
			if ((Rig.Bone("Neck") - Was).Size() > (Peak.Bone("Neck") - Was).Size()) { Peak = Rig; }
		}
		Write(Peak, "6-coups", "enm_faucheur_tripo_rig", 1, H, Peak.Pos, {});
	}
	// Deuxième attaque : en haut la préparation ordinaire, en bas celle de la deuxième, à 60 % de l'annonce ; puis le coup
	const char* const Kinds[] = {"faucheur", "tank", "fissureur", "tireur", "petard", "soigneur", "volant"};
	for (int C = 0; C < 7; ++C)
	{
		const std::string File = std::string("enm_") + Kinds[C] + (C < 5 ? "_tripo_rig" : "_jeu");
		for (int Row = 0; Row < 3; ++Row)
		{
			FBodyRig Rig;
			if (!Rig.Start(Dir + "/" + File + ".txt", Json, Kinds[C], 1.0)) { std::printf("ÉCHEC %s\n", Kinds[C]); continue; }
			Rig.Play("idle", true);
			for (int K = 0; K < 30; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
			FBSFoeMood Mood;
			Mood.bLate = Row > 0;
			Mood.bWindup = true;
			if (Row == 0) { Rig.Play("attack_windup", false, Rig.Model.Clips["attack_windup"].Length / 0.85); }
			for (int K = 0; K < 31; ++K) { Mood.Telegraph = static_cast<float>(K / 51.0); Mood.Shares(Rig.In.Postures); Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
			if (Row == 2)
			{
				Mood.bWindup = false;
				Mood.bActive = true;
				Mood.Shares(Rig.In.Postures);
				if (Rig.Config.LateStrikeClip == TEXT("attack")) { Rig.Play("attack", false); }
				for (int K = 0; K < 9; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
			}
			Write(Rig, "10-secondes", File.c_str(), Row, C, Rig.Pos, {});
		}
	}
	// États : Tireur immobile, qui recule, de côté ; Tank entier, deux plaques perdues, rompu ; Faucheur qui sursaute
	const struct { const char* File; const char* Id; FVector Way; int Plates; bool bBroken, bFlinch; } States[] = {
		{"enm_tireur_tripo_rig", "tireur", FVector(0, 0, 0), 0, false, false}, {"enm_tireur_tripo_rig", "tireur", FVector(0, -1.9, 0), 0, false, false}, {"enm_tireur_tripo_rig", "tireur", FVector(1.9, 0, 0), 0, false, false},
		{"enm_tank_tripo_rig", "tank", FVector(0, 0, 0), 0, false, false}, {"enm_tank_tripo_rig", "tank", FVector(0, 0, 0), 3, false, false}, {"enm_tank_tripo_rig", "tank", FVector(0, 0, 0), 4, true, false},
		{"enm_faucheur_tripo_rig", "faucheur", FVector(0, 0, 0), 0, false, true}};
	for (int C = 0; C < 7; ++C)
	{
		FBodyRig Rig;
		if (!Rig.Start(Dir + "/" + States[C].File + ".txt", Json, States[C].Id, 1.0)) { continue; }
		Rig.Play(States[C].Way.Size() > 0.0 ? "move" : "idle", true);
		FBSFoeMood Mood;
		Mood.LostPlates = States[C].Plates;
		Mood.bBroken = States[C].bBroken;
		for (int K = 0; K < 70; ++K)
		{
			Mood.bFlinch = States[C].bFlinch && K > 60;
			Mood.Shares(Rig.In.Postures);
			Rig.Step(1.0 / 60.0, States[C].Way * 100.0);
		}
		Write(Rig, "11-etats", States[C].File, 0, C, Rig.Pos, {});
	}
	// Ripostes des boss, toutes à la même taille : fin de préparation, membre allumé ; puis le coup, 0,3 s après
	const FBSFlatJson Gestures = BodyFlat(Argv[5]), Bosses = BodyFlat(Argv[6]);
	const struct { const char* Model; const char* Id; double Scale; const char* Attacks[2]; } Ripostes[] = {
		{"bos_contremaitre_robot", "contremaitre", 3.15, {"purge", "exhaust"}}, {"bos_mere_crachat_tripo", "mere_crachat", 1.75, {"pustules", "glands"}},
		{"bos_grand_recycleur_tripo", "grand_recycleur", 2.1, {"scrap", "rebuild"}}, {"bos_astrarique_tripo", "astrarique", 2.4, {"perigee", "dark_side"}}};
	for (int B = 0; B < 4; ++B)
	{
		for (int K = 0; K < 2; ++K)
		{
			const char* const Attack = Ripostes[B].Attacks[K];
			const double Windup = Bosses.NumberOr(FString((std::string(Ripostes[B].Id) + ".attacks." + Attack + ".windup").c_str()), 0.6f);
			FBodyRiposte R;
			if (!R.Start(Dir + "/" + Ripostes[B].Model + ".txt", Json, Gestures, Ripostes[B].Id, Attack, Ripostes[B].Scale, Windup)) { std::printf("ÉCHEC %s\n", Attack); continue; }
			FBSStrikeGlow Glow;
			FBSStrikeGlow::Load(Json, TEXT("strike_glow"), FString(Ripostes[B].Id), Glow);
			double T = 0.0;
			for (int Row = 0; Row < 2; ++Row)
			{
				for (const double Until = R.RestS + Windup + (Row ? 0.3 : -0.04); T < Until; T += 1.0 / 60.0) { R.Step(T, 1.0 / 60.0); }
				const std::string Extra = ",\"zoom\":" + std::to_string(1.0 / Ripostes[B].Scale) + ",\"glow\":" + (Row ? "0" : "1") + ",\"climb\":0.95,\"limbs\":[" + LimbsOf(R.Rig, Glow, Attack) + "]";
				Write(R.Rig, "12-ripostes", Ripostes[B].Model, B / 2 * 2 + Row, B % 2 * 2 + K, FVector::ZeroVector, {}, Extra.c_str());
			}
		}
	}
	std::fprintf(Out, "\n]}\n");
	std::fclose(Out);
	return 0;
}
