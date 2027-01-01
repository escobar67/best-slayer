#include "Arena/BSFonderieKit.h"

using namespace BSArenaDecor;

namespace BSFonderieKitImpl
{
	/** Axe des machines, derrière le muret et les feux de forge (m depuis la face du muret). */
	constexpr float MachineZ = 3.95f;
	constexpr float FurnaceZ = 4.35f;
	/** Lampes des alcôves : devant la machine, sous la naissance de l'arc. */
	constexpr float LampY = 6.6f;
	constexpr float LampZ = 2.75f;

	/** Demi-côté (m) de la cour pour laquelle « sol » et « cendres » sont modélisés ; au-delà, le sol de la grande cour. */
	constexpr float YardHalf = 24.f;

	/** Îlot modélisé, cotes (m) de la collision pour laquelle il l'est, et ce qui dépasse au-dessus (m) : posé à la taille de celle du jeu. */
	struct FIslandModel
	{
		const TCHAR* Module;
		FVector Size;
		double Over;
	};
	FIslandModel IslandOf(const FString& Kind)
	{
		if (Kind == TEXT("lingots")) { return {TEXT("ilot_lingots"), FVector(3.0, 0.8, 2.0), 0.0}; }
		if (Kind == TEXT("creuset")) { return {TEXT("ilot_creuset"), FVector(2.6, 0.9, 2.2), 0.12}; }
		if (Kind == TEXT("poutrelles")) { return {TEXT("ilot_poutrelles"), FVector(4.0, 0.5, 1.6), 0.07}; }
		return {TEXT("ilot_caisses"), FVector(2.4, 1.0, 2.4), 0.12};
	}

	/** Un élément de la forteresse, dans le repère d'un côté (m). */
	struct FFarPiece
	{
		const TCHAR* Module;
		int32 Side;
		float X;
		float Z;
		float YawDeg;
		float Scale;
	};

	// Forteresse derrière les murs. Depuis la caméra de jeu, seul ce qui dépasse ≈ 25 m à 50 m se voit : silhouettes hautes,
	// inégales, avec de larges trouées de ciel. Le nord (porte du boss, haut-fourneau) porte le donjon et la nef en ruine.
	// Les cinq premiers collent au mur, avant la brume : un repère sombre par côté, pour s'orienter sans lire le sol.
	const FFarPiece FarPieces[] = {
		{TEXT("cheminee"), 2, 4.f, 11.5f, 0.f, 0.66f},        {TEXT("chateau_tours"), 0, -5.f, 13.f, 0.f, 0.6f},   // nord : cheminée du four ; sud : tours habitées
		{TEXT("cheminee"), 1, 5.f, 11.5f, 0.f, 0.72f},        {TEXT("cheminee"), 1, 11.f, 11.f, 25.f, 0.56f},   // est : deux cheminées
		{TEXT("chateau_ruine"), 3, 4.f, 12.f, -4.f, 0.74f},   // ouest : nef effondrée
		{TEXT("chateau_donjon"), 2, -13.f, 27.f, 6.f, 1.05f}, {TEXT("chateau_ruine"), 2, 21.f, 25.f, -7.f, 1.05f},
		{TEXT("cheminee"), 2, 4.5f, 31.f, 0.f, 0.95f},        {TEXT("chateau_tours"), 2, -44.f, 34.f, 14.f, 1.15f},
		{TEXT("chateau_tours"), 1, -10.f, 27.f, -5.f, 1.1f},  {TEXT("cheminee"), 1, 11.f, 24.f, 20.f, 0.85f},
		{TEXT("chateau_donjon"), 1, 27.f, 33.f, -12.f, 1.1f}, {TEXT("chateau_ruine"), 0, -9.f, 25.f, 4.f, 1.05f},
		{TEXT("chateau_tours"), 0, 20.f, 30.f, -8.f, 1.1f},   {TEXT("cheminee"), 3, -13.f, 24.f, 0.f, 0.9f},
		{TEXT("cheminee"), 3, -7.f, 30.f, 0.f, 1.05f},        {TEXT("chateau_donjon"), 3, 13.f, 28.f, 9.f, 1.05f},
	};

	/** Lacet (degrés) qui amène le X du maillage sur la direction D. */
	float YawAlong(const FVector& D)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(D.Y), static_cast<float>(D.X)));
	}
}

const TArray<const TCHAR*>& FBSFonderieKit::Modules()
{
	static const TArray<const TCHAR*> Names = {
		TEXT("travee_a"), TEXT("travee_b"), TEXT("garde_corps"), TEXT("pilier"), TEXT("tour_angle"), TEXT("fond_a"), TEXT("fond_b"),
		TEXT("lampe_droite"), TEXT("lampe_pendante"), TEXT("presse"), TEXT("chaudiere"), TEXT("cuves"), TEXT("machine_volant"),
		TEXT("haut_fourneau"), TEXT("gueule"), TEXT("coulee"), TEXT("forge"), TEXT("flamme"), TEXT("vapeur"), TEXT("conduite"),
		TEXT("eboulis"), TEXT("socle"), TEXT("ilot_lingots"), TEXT("ilot_creuset"), TEXT("ilot_caisses"), TEXT("ilot_poutrelles"),
		TEXT("sol"), TEXT("sol_debordement"), TEXT("cendres"), TEXT("escarbilles"), TEXT("chateau_donjon"), TEXT("chateau_ruine"), TEXT("chateau_tours"),
		TEXT("cheminee"), TEXT("ciel"), TEXT("banniere"), TEXT("engrenages"),
		TEXT("effondrement"), TEXT("herse"), TEXT("lampe_eteinte"), TEXT("seuil"),
		TEXT("vantail_g"), TEXT("vantail_d"), TEXT("portail"), TEXT("breche_g"), TEXT("breche_d"), TEXT("pilier_brise"), TEXT("fond_brise"), TEXT("grue"), TEXT("verriere"),
		TEXT("poche"), TEXT("dalle_porte"), TEXT("grande_roue"), TEXT("eclats_a"), TEXT("eclats_b")};
	return Names;
}

const TCHAR* FBSFonderieKit::FloorOf(const FBSArenaLayout& Layout)
{
	return Layout.Half > BSFonderieKitImpl::YardHalf + 0.5f ? TEXT("sol_debordement") : TEXT("sol");
}

const TCHAR* FBSFonderieKit::MachineOf(int32 Side, int32 Bay)
{
	// travées 1 et 4 : un feu brûle devant (forges.x) → cuves ou presse, jamais une chaudière dont il masquerait les foyers
	static const TCHAR* const Kinds[4][6] = {
		{TEXT("chaudiere"), TEXT("cuves"), TEXT("machine_volant"), TEXT("verriere"), TEXT("presse"), TEXT("verriere")},   // sud : deux verrières, repère à hauteur d'arche
		{TEXT("machine_volant"), TEXT("presse"), TEXT("engrenages"), TEXT("effondrement"), TEXT("cuves"), TEXT("machine_volant")},
		{TEXT("presse"), TEXT("cuves"), TEXT("chaudiere"), TEXT("machine_volant"), TEXT("presse"), TEXT("machine_volant")},
		{TEXT("engrenages"), TEXT("cuves"), TEXT("effondrement"), TEXT("chaudiere"), TEXT("cuves"), TEXT("machine_volant")}};   // ouest : travées 2 et 3 = brèche
	return Kinds[Side % 4][Bay % 6];
}

bool FBSFonderieKit::IsBreach(const FBSArenaLayout& Layout, int32 Side, int32 Bay)
{
	const int32 First = Layout.BayCount() / 2 - 1;   // les deux travées du milieu, face au héros qui regarde l'ouest
	return Side == 3 && Layout.BossDoorSide != 3 && Layout.FurnaceSide != 3 && Layout.BayCount() >= 4 && (Bay == First || Bay == First + 1);
}

FString FBSFonderieKit::DoorLeafOf(const FString& Module)
{
	// x du module et x de la porte s'opposent (la porte regarde la cour) : vantail_g est modélisé du côté +x
	return Module == TEXT("vantail_g") ? TEXT("PorteBattantG") : (Module == TEXT("vantail_d") ? TEXT("PorteBattantD") : TEXT(""));
}

bool FBSFonderieKit::IsEffect(const FString& Module)
{
	return Module == TEXT("flamme") || Module == TEXT("vapeur") || Module == TEXT("cendres") || Module == TEXT("escarbilles") || Module == TEXT("ciel");
}

bool FBSFonderieKit::DimsAtNight(const FString& Module)
{
	return Module == TEXT("ciel") || Module.StartsWith(TEXT("chateau")) || Module == TEXT("cheminee");
}

bool FBSFonderieKit::CastsShadow(const FString& Module)
{
	return !IsEffect(Module) && Module != TEXT("gueule") && Module != TEXT("coulee") && !Module.StartsWith(TEXT("chateau")) && Module != TEXT("cheminee");
}

void FBSFonderieKit::FallbackLights(const FBSArenaLayout& Layout, TArray<FBSFonderieLight>& Out)
{
	Out.Reset();
	const float Bay = Layout.BayWidth();
	for (int32 Side = 0; Side < 4; ++Side)
	{
		auto Put = [&Out, &Layout, Side](EBSFonderieLight Kind, double X, double Y, double Z)
		{
			FBSFonderieLight L;
			L.Kind = Kind;
			L.Location = BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(Side, Layout.Half, FVector(X, Y, Z)));
			L.Side = Side;
			Out.Add(L);
		};
		for (const float Fx : Layout.ForgeX)
		{
			Put(EBSFonderieLight::Brazier, Fx, Layout.ForgeLightHeight, Layout.ForgeZ - Layout.ForgeLightForward);
		}
		for (int32 i = 0; i < Layout.BayCount(); ++i)
		{
			const float X = -Layout.Half + Bay * (i + 0.5f);
			const bool bDoor = Layout.BossDoorSide == Side && Layout.BossDoorBay == i;
			const bool bFurnace = Layout.FurnaceSide == Side && Layout.FurnaceBay == i;
			Put(bDoor ? EBSFonderieLight::Door : EBSFonderieLight::Alcove, X, Spring + 0.4 - Layout.AlcoveLightDrop, Layout.AlcoveLightZ);
			if (bDoor)
			{
				Put(EBSFonderieLight::DoorSill, X, 0.35, Layout.BossDoorDepth - 0.7);
			}
			else if (bFurnace)
			{
				Put(EBSFonderieLight::Focal, X, Layout.FurnaceLightHeight, Layout.FurnaceLightZ);
			}
			else
			{
				Put(EBSFonderieLight::BayFill, X, 2.4, Alcove - 1.2);
			}
		}
	}
}

void FBSFonderieKit::Build(const FBSArenaLayout& Layout, bool bBackdrop, FBSFonderieKit& Out)
{
	using namespace BSFonderieKitImpl;
	Out = FBSFonderieKit();
	const float Half = Layout.Half;
	const int32 Bays = Layout.BayCount();
	const float Bay = Layout.BayWidth();

	auto Put = [&Out](const TCHAR* Module, const FVector& Location, float Yaw, const FVector& Scale)
	{
		FBSFonderiePlacement P;
		P.Module = Module;
		P.Location = Location;
		P.YawDeg = FMath::UnwindDegrees(Yaw);
		P.Scale = Scale;
		Out.Placements.Add(P);
	};
	const FVector One(1, 1, 1);
	// repère de la cour : x de Godot → Y d'Unreal
	const float CourtYaw = YawAlong(BSArenaSpace::ToUnreal(FVector(1, 0, 0)));

	const bool bWide = Half > YardHalf + 0.5f;
	Put(FloorOf(Layout), FVector(0, 0, 0), CourtYaw, One);
	Put(TEXT("ciel"), FVector(0, 0, 0), CourtYaw, FVector(1, 1, 1) * 900.0);
	// la nappe de cendres couvre 52 m : quatre, tournées, pour la grande cour
	for (int32 k = 0; k < (bWide ? 4 : 1); ++k)
	{
		const double Away = bWide ? Half * 50.0 : 0.0;
		Put(TEXT("cendres"), FVector(k < 2 ? Away : -Away, k % 2 == 0 ? Away : -Away, 0), CourtYaw + 90.f * k, One);
	}

	for (const FBSArenaPlinth& P : Layout.Plinths)
	{
		const double S = P.Radius / 2.6;   // rayon modélisé
		Put(TEXT("socle"), BSArenaSpace::GroundToUnreal(P.Pos), CourtYaw, FVector(S, S, P.Height / 0.6));
	}
	for (const FBSArenaIsland& I : Layout.Islands)
	{
		const float Yaw = CourtYaw + BSArenaSpace::YawToUnreal(I.RotDeg);
		const FIslandModel Model = IslandOf(I.Kind);
		Put(Model.Module, BSArenaSpace::GroundToUnreal(I.Pos), Yaw, FVector(I.Size.X / Model.Size.X, I.Size.Z / Model.Size.Z, (I.Size.Y + Model.Over) / (Model.Size.Y + Model.Over)));
	}

	if (Layout.bGateSlabs)
	{
		for (const FVector2D& G : Layout.GatePoints)
		{
			if (G.Size() < Layout.SlabMinRadius)
			{
				continue;   // porte de l'intérieur : sol nu, comme dans Godot
			}
			// z du module vers l'extérieur : son liseré regarde le centre, sens de sortie des ennemis
			Put(TEXT("dalle_porte"), BSArenaSpace::GroundToUnreal(G), YawAlong(BSArenaSpace::ToUnreal(FVector(G.Y, 0, -G.X))), One);
		}
	}

	for (int32 Side = 0; Side < 4; ++Side)
	{
		auto W = [Side, Half](double X, double Y, double Z) { return BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(Side, Half, FVector(X, Y, Z))); };
		const float Yaw = YawAlong(W(1, 0, 0) - W(0, 0, 0));
		auto Light = [&Out, Side](EBSFonderieLight Kind, const FVector& Location)
		{
			FBSFonderieLight L;
			L.Kind = Kind;
			L.Location = Location;
			L.Side = Side;
			Out.Lights.Add(L);
		};
		for (int32 i = 0; i <= Bays; ++i)
		{
			const float X = -Half + i * Bay;
			if (i > 0 && i < Bays)
			{
				if (IsBreach(Layout, Side, i - 1) && IsBreach(Layout, Side, i))
				{
					Put(TEXT("pilier_brise"), W(X, 0, 0), Yaw, One);
					continue;
				}
				Put(TEXT("pilier"), W(X, 0, 0), Yaw, One);
				if (Side == 1 && i * 2 == Bays)
				{
					// est : poche de coulée géante pendue devant le pilier du milieu, à hauteur d'arche ; visible même caméra baissée
					Put(TEXT("poche"), W(X, 0, 0), Yaw, One);
					Light(EBSFonderieLight::BayFill, W(X + 1.6, 6.0, -5.2));   // mur à contre-lune : sans appoint, l'étrier et la cuve s'y fondent
					continue;
				}
				if (Side == 0 && i * 2 == Bays)
				{
					// sud : grande roue arrêtée, à demi au-dessus de la crête ; ce mur est sombre, elle se lit en silhouette sur le ciel
					Put(TEXT("grande_roue"), W(X, 0, 0), Yaw, One);
					Light(EBSFonderieLight::BayFill, W(X - 2.4, 7.4, -3.6));   // jambes et bas de la couronne
					Light(EBSFonderieLight::BayFill, W(X + 2.4, 12.6, -3.6));   // haut de la couronne : un liseré froid sur le ciel
					continue;
				}
				// une grosse conduite sur un pilier sur trois, jamais contre la porte du boss ni le haut-fourneau
				const bool bNearDoor = Layout.BossDoorSide == Side && (i == Layout.BossDoorBay || i == Layout.BossDoorBay + 1);
				const bool bNearFurnace = Layout.FurnaceSide == Side && (i == Layout.FurnaceBay || i == Layout.FurnaceBay + 1);
				if ((i + Side) % 3 == 0 && !bNearDoor && !bNearFurnace)
				{
					Put(TEXT("conduite"), W(X, 0, 0), Yaw, One);
				}
				else if (bNearDoor || (i + Side) % 3 == 1)
				{
					// bannières : les deux piliers de la porte du boss, puis une travée sur trois
					Put(TEXT("banniere"), W(X, 0, 0), Yaw, One);
				}
			}
		}
		Put(TEXT("tour_angle"), W(Half + PierZ, 0, PierZ), Yaw, One);
		if (Side == 1)
		{
			Put(TEXT("grue"), W(-Bay, 0, 0), Yaw, One);   // est : grue de coulée sur la crête, seule silhouette mécanique au-dessus des murs
		}

		for (int32 i = 0; i < Bays; ++i)
		{
			const float X = -Half + Bay * (i + 0.5f);
			const double Wide = Bay / 8.0;   // travée modélisée : 8 m
			const FVector Fit(Wide, 1, 1);
			const bool bDoor = Layout.BossDoorSide == Side && i == Layout.BossDoorBay;
			const bool bFurnace = Layout.FurnaceSide == Side && i == Layout.FurnaceBay;
			if (!bDoor && !bFurnace)   // éclats de pierre au pied du muret ; porte et coulée restent nettes
			{
				Put((i * 5 + Side * 3) % 4 < 2 ? TEXT("eclats_a") : TEXT("eclats_b"), W(X, 0, 0), Yaw, Fit);
			}
			if (IsBreach(Layout, Side, i))
			{
				// brèche : arc arraché, ciel derrière ; la lune entre et découpe les gravats
				const bool bFirst = !IsBreach(Layout, Side, i - 1);
				Put(bFirst ? TEXT("breche_g") : TEXT("breche_d"), W(X, 0, 0), Yaw, Fit);
				Put(TEXT("fond_brise"), W(X, 0, 0), Yaw, Fit);
				Put(TEXT("garde_corps"), W(X, 0, 0), Yaw, Fit);
				continue;   // pas d'appoint : éclairés, les gravats avaient la valeur des ennemis
			}
			Put((i * 3 + Side) % 4 == 1 ? TEXT("travee_b") : TEXT("travee_a"), W(X, 0, 0), Yaw, Fit);
			Put((i + Side) % 2 == 0 ? TEXT("fond_a") : TEXT("fond_b"), W(X, 0, 0), Yaw, Fit);
			if (bDoor)
			{
				Light(EBSFonderieLight::Door, W(X, Spring + 0.4 - Layout.AlcoveLightDrop, Layout.AlcoveLightZ));
				Put(TEXT("seuil"), W(X, 0, Layout.BossDoorDepth - 0.35), Yaw, One);
				Put(TEXT("portail"), W(X, 0, 0), Yaw, Fit);
				Put(TEXT("vantail_g"), W(X, 0, Layout.BossDoorDepth), Yaw, One);   // attachés aux battants par l'acteur
				Put(TEXT("vantail_d"), W(X, 0, Layout.BossDoorDepth), Yaw, One);
				Light(EBSFonderieLight::BayFill, W(X, 3.4, -1.6));   // la porte du boss se lit, et les ennemis se détachent devant elle
				Light(EBSFonderieLight::DoorSill, W(X, 0.35, Layout.BossDoorDepth - 0.7));
				continue;
			}
			Put(TEXT("garde_corps"), W(X, 0, 0), Yaw, Fit);
			if (bFurnace)
			{
				const float MouthZ = FurnaceZ - Layout.FurnaceWidth * 0.5f * FMath::Cos(PI / 8.f);
				Put(TEXT("haut_fourneau"), W(X, 0, FurnaceZ), Yaw, One);
				Put(TEXT("gueule"), W(X, 0.45, MouthZ + 0.02), Yaw, One);
				Put(TEXT("coulee"), W(X, 0.4, MouthZ - 0.35), Yaw, FVector(1, FMath::Max(MouthZ - 0.35f - Layout.FurnaceRunTo, 0.1f), 1));
				Light(EBSFonderieLight::BayFill, W(X - 1.9, 5.2, 0.9));   // cuve et cerclages au-dessus de la gueule
				Light(EBSFonderieLight::Focal, W(X, Layout.FurnaceLightHeight, Layout.FurnaceLightZ));
				continue;
			}
			if (i == (Side == 2 ? Bays - 1 : (Side == 1 ? 0 : (Side == 0 ? 2 : -1))))
			{
				Put(TEXT("herse"), W(X, 0, 0), Yaw, Fit);   // une herse à demi levée par côté, sauf à l'ouest (voûte effondrée)
			}
			if (FString(MachineOf(Side, i)) == TEXT("verriere"))
			{
				Put(TEXT("verriere"), W(X, 0, 0), Yaw, Fit);   // arcade fermée : ni machine, ni lampe, ni vapeur
				Light(EBSFonderieLight::BayFill, W(X, 3.4, -1.6));
				continue;
			}
			// machines décalées et tournées de quelques degrés : pas de vitrine alignée
			const float Wobble = static_cast<float>((i * 7 + Side * 5) % 5 - 2);
			Put(MachineOf(Side, i), W(X + 0.08 * Wobble, 0, MachineZ), Yaw + 1.5f * Wobble, One);
			// une lampe visible par alcôve éclairée ; une sur trois a lâché d'un côté
			const bool bHanging = (i + Side * 2) % 3 == 2;
			// travées mortes : tube éteint sur les voûtes effondrées et une machine par côté ; le rythme des arcades se casse
			const bool bDead = FString(MachineOf(Side, i)) == TEXT("effondrement") || (i + Side * 3) % 7 == 4;
			const float LampX = X + (bHanging && !bDead ? 1.7f : -0.3f);
			Put(bDead ? TEXT("lampe_eteinte") : (bHanging ? TEXT("lampe_pendante") : TEXT("lampe_droite")), W(LampX, LampY, LampZ), Yaw, One);
			if (!bDead)
			{
				Light(EBSFonderieLight::Alcove, W(LampX, LampY - 0.5, LampZ - 0.25));
			}
			Light(EBSFonderieLight::BayFill, W(X, 2.6, 1.1));
			if (bDead)
			{
				Light(EBSFonderieLight::BayFill, W(X - 1.2, 7.4, 1.6));   // clair de lune par la voûte : le fond d'une travée morte se lit encore
			}
			if ((i + Side) % 2 == 0)
			{
				Put(TEXT("vapeur"), W(X + (i % 4 < 2 ? 2.1 : -2.2), 0.35, 1.25), Yaw, FVector(1.25, 1, 0.95 + 0.12 * ((i + Side * 2) % 4)));
			}
		}
		// bande de cour à l'ombre du mur (côté d'où vient la lune) : appoint froid, sinon les jambes du héros s'y perdent
		const FVector MoonWay = BSArenaSpace::GodotLightDirectionToUnreal(Layout.Lighting.MoonRotationDeg);
		const FVector Outward = W(0, 0, 1) - W(0, 0, 0);
		if (MoonWay.X * Outward.X + MoonWay.Y * Outward.Y < -20.0)
		{
			const int32 Each = bWide ? 2 : 1;   // même pas entre deux appoints, quelle que soit la cour
			for (int32 k = -Each; k <= Each; ++k)
			{
				Light(EBSFonderieLight::CourtFill, W(k * Half * 0.62f / Each + 2.5, 6.0, -4.0));
			}
		}
		for (const float Fx : Layout.ForgeX)
		{
			const float Bh = Layout.ForgeBaseHeight;
			Put(TEXT("forge"), W(Fx, 0, Layout.ForgeZ), Yaw, One);
			// un feu sur deux couve sous ses braises, sauf au nord (haut-fourneau et porte) : pas de brasero devant chaque machine
			const bool bNorth = Layout.FurnaceSide == Side;
			if (!bNorth && (Fx > 0.f) == (Side % 2 == 0))
			{
				continue;
			}
			// feux inégaux : hauteur et largeur propres à chacun
			const double Tall = 0.72 + 0.17 * ((Side * 2 + (Fx > 0.f ? 1 : 0) * 3) % 4);
			Put(TEXT("flamme"), W(Fx, Bh + 0.5, Layout.ForgeZ), Yaw + 25.f * Side, FVector(0.8 + 0.2 * Tall, 0.8 + 0.2 * Tall, Tall));
			Put(TEXT("escarbilles"), W(Fx, Bh + 0.6, Layout.ForgeZ), Yaw, One);
			Light(EBSFonderieLight::Brazier, W(Fx, Layout.ForgeLightHeight, Layout.ForgeZ - Layout.ForgeLightForward));
		}
		// éboulis au pied du muret, côté cour : bas (≤ 25 cm) et collés au mur, hors des trajets
		for (int32 k = 0; k < 4; ++k)
		{
			const float X = -Half + Half * 2.f * (k + 0.5f + 0.22f * static_cast<float>((k * 5 + Side * 3) % 3 - 1)) / 4.f;
			const float DoorX = -Half + Bay * (Layout.BossDoorBay + 0.5f);
			if (Layout.BossDoorSide == Side && FMath::Abs(X - DoorX) < Bay * 0.6f)
			{
				continue;
			}
			Put(TEXT("eboulis"), W(X, 0, 0), Yaw + (k % 2 == 0 ? 0.f : 4.f), One);
		}
	}

	if (bBackdrop)
	{
		for (const FFarPiece& F : FarPieces)
		{
			auto W = [&F, Half](double X, double Z) { return BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(F.Side, Half, FVector(X, 0, Z))); };
			// posée assez bas pour ne jamais flotter derrière les murs
			Put(F.Module, W(F.X, F.Z) - FVector(0, 0, 50), YawAlong(W(1, 0) - W(0, 0)) + F.YawDeg, FVector(1, 1, 1) * F.Scale);
		}
	}
}
