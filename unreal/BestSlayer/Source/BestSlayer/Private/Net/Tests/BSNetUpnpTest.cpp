#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
#include "Net/BSNetCode.h"
#include "Net/BSNetUpnp.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetUpnpTestImpl
{
	const char* const Xml = "<?xml version=\"1.0\"?><root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType>"
		"<controlURL>/l3f</controlURL></service></serviceList><deviceList><device><serviceList>"
		"<service><serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType><controlURL>/ppp</controlURL></service>"
		"<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>/ctl/IPConn</controlURL></service>"
		"</serviceList></device></deviceList></device></root>";

	std::string Reply(const std::string& Body, int32 Code = 200)
	{
		return "HTTP/1.1 " + std::to_string(Code) + " X\r\nContent-Length: " + std::to_string(Body.size()) + "\r\n\r\n" + Body;
	}

	/** Fausse box : garde la redirection demandée. */
	class FFakeGateway : public IBSNetUpnpWire
	{
	public:
		std::string External = "82.64.10.7";
		std::string Location = "http://192.168.1.1:5000/desc/root.xml";
		std::string Answered = "192.168.1.1";
		bool bPresent = true;
		bool bRefuse = false;
		/** Ne connaît que les ouvertures sans fin (erreur 725). */
		bool bForever = false;
		std::string Mapped;
		/** Ports déjà menés à un autre PC de la maison ; bSilent : la box remplacerait sans rien dire. */
		std::vector<int32> Held;
		bool bSilent = false;
		bool IsHeld(const std::string& Request) const
		{
			for (const int32 P : Held) { if (Request.find("<NewExternalPort>" + std::to_string(P) + "<") != std::string::npos) { return true; } }
			return false;
		}
		int32 Talks = 0;

		virtual std::vector<FBSNetUpnpAnswer> Discover(const std::vector<std::string>& Messages, int32 TimeoutMs) override
		{
			std::vector<FBSNetUpnpAnswer> Out;
			if (bPresent && TimeoutMs > 0)
			{
				for (size_t I = 0; I < Messages.size(); ++I)
				{
					FBSNetUpnpAnswer A;
					A.Text = "HTTP/1.1 200 OK\r\nCache-Control: max-age=120\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\nLoCaTiOn: " + Location + "\r\n\r\n";
					A.From = Answered;
					A.LocalAddress = "192.168.1.20";
					Out.push_back(A);
				}
			}
			return Out;
		}
		virtual std::string Exchange(const std::string& Host, int32 Port, const std::string& Request) override
		{
			++Talks;
			if (Host != "192.168.1.1" || Port != 5000) { return std::string(); }
			if (Request.compare(0, 4, "GET ") == 0) { return Reply(Xml); }
			if (Request.find("POST /ctl/IPConn ") != 0) { return Reply("", 404); }
			if (Request.find("#GetExternalIPAddress\"") != std::string::npos)
			{
				return Reply("<s:Envelope><s:Body><u:R><NewExternalIPAddress>" + External + "</NewExternalIPAddress></u:R></s:Body></s:Envelope>");
			}
			if (Request.find("#GetSpecificPortMappingEntry\"") != std::string::npos)
			{
				return bSilent && IsHeld(Request) ? Reply("<s:Body><NewInternalPort>24680</NewInternalPort><NewInternalClient>192.168.1.31</NewInternalClient></s:Body>")
					: Reply("<UPnPError><errorCode>714</errorCode></UPnPError>", 500);
			}
			if (Request.find("#AddPortMapping\"") != std::string::npos && !bRefuse && (bSilent || !IsHeld(Request)))
			{
				if (bForever && Request.find("<NewLeaseDuration>0<") == std::string::npos)
				{
					return Reply("<UPnPError><errorCode>725</errorCode></UPnPError>", 500);
				}
				Mapped = Request;
				return Reply("<ok/>");
			}
			if (Request.find("#DeletePortMapping\"") != std::string::npos)
			{
				Mapped.clear();
				return Reply("<ok/>");
			}
			return Reply("<UPnPError><errorCode>718</errorCode></UPnPError>", 500);
		}
	};
}

BS_TEST(FBSNetUpnpOpenTest, "BestSlayer.Net.Upnp.Ouverture")
{
	using namespace BSNetUpnpTestImpl;
	const FBSNetConfig& C = BSNetTestKit::Config();
	BS_TRUE("réglage lu", C.bUpnp && C.UpnpLeaseS > 0 && C.UpnpDiscoverMs > 0);
	FFakeGateway Box;
	const FBSNetUpnpResult R = BSNetUpnp::Open(Box, 24680, C);
	BS_TRUE("port ouvert", R.IsMapped());
	BS_TRUE("adresse publique", R.PublicAddress == FString(TEXT("82.64.10.7")));
	BS_TRUE("fibre avant PPP", R.Gateway.Path == "/ctl/IPConn");
	BS_TRUE("vers ce PC", Box.Mapped.find("<NewInternalClient>192.168.1.20</NewInternalClient>") != std::string::npos);
	BS_TRUE("UDP", Box.Mapped.find("<NewProtocol>UDP</NewProtocol>") != std::string::npos);
	BS_TRUE("durée finie", Box.Mapped.find("<NewLeaseDuration>" + std::to_string(C.UpnpLeaseS) + "<") != std::string::npos);
	Box.Mapped.clear();
	BS_TRUE("renouvelée", BSNetUpnp::Renew(Box, R.Gateway, 24680, C) && !Box.Mapped.empty());
	BS_TRUE("supprimée en quittant", BSNetUpnp::Close(Box, R.Gateway, 24680) && Box.Mapped.empty());
	FFakeGateway Old;
	Old.bForever = true;
	BS_TRUE("box qui n'ouvre que sans fin", BSNetUpnp::Open(Old, 24680, C).IsMapped());
	// Deux PC derrière la même box : le second prend le port d'à côté, et son code le dit
	for (const bool bSilent : {false, true})
	{
		FFakeGateway Shared;
		Shared.Held = {24680, 24681};
		Shared.bSilent = bSilent;
		const FBSNetUpnpResult Second = BSNetUpnp::Open(Shared, 24680, C);
		BS_TRUE("port d'à côté", Second.IsMapped() && Second.Gateway.OuterPort == 24682);
		BS_TRUE("mené au port du jeu", Shared.Mapped.find("<NewExternalPort>24682<") != std::string::npos && Shared.Mapped.find("<NewInternalPort>24680<") != std::string::npos);
		BS_TRUE("le code le dit", BSNetCode::Read(BSNetCode::Make(Second.PublicAddress, Second.Gateway.OuterPort - C.Port)).PortStep == 24682 - C.Port);
		Shared.Mapped.clear();
		BS_TRUE("renouvelé au même endroit", BSNetUpnp::Renew(Shared, Second.Gateway, 24680, C) && Shared.Mapped.find("<NewExternalPort>24682<") != std::string::npos);
		BS_TRUE("refermé", BSNetUpnp::Close(Shared, Second.Gateway, 24680) && Shared.Mapped.empty());
		Shared.Held = {24680, 24681, 24682, 24683, 24684, 24685};
		BS_TRUE("tous pris : dit", BSNetUpnp::Open(Shared, 24680, C).Nat == EBSNetNat::Failed);
	}
	BS_TRUE("durée zéro acceptée", Old.Mapped.find("<NewLeaseDuration>0<") != std::string::npos);
	BS_PASS;
}

BS_TEST(FBSNetUpnpRefusalTest, "BestSlayer.Net.Upnp.Refus")
{
	using namespace BSNetUpnpTestImpl;
	const FBSNetConfig& C = BSNetTestKit::Config();
	const auto With = [&C](const char* External) { FFakeGateway Box; Box.External = External; const EBSNetNat Nat = BSNetUpnp::Open(Box, 24680, C).Nat; return Box.Mapped.empty() ? Nat : EBSNetNat::Open; };
	BS_TRUE("opérateur qui partage", With("100.70.1.2") == EBSNetNat::Cgnat);
	BS_TRUE("box derrière une box", With("192.168.0.4") == EBSNetNat::DoubleNat);
	BS_TRUE("sans adresse", With("") == EBSNetNat::Failed);
	BS_TRUE("pas connectée", With("0.0.0.0") == EBSNetNat::Failed);
	FFakeGateway Absent;
	Absent.bPresent = false;
	BS_TRUE("pas de box", BSNetUpnp::Open(Absent, 24680, C).Nat == EBSNetNat::NoUpnp);
	FFakeGateway No;
	No.bRefuse = true;
	BS_TRUE("box qui refuse", BSNetUpnp::Open(No, 24680, C).Nat == EBSNetNat::Failed);
	// Une machine du réseau désigne une autre machine, ou Internet : le jeu ne lui parle pas
	for (const char* Trap : {"http://192.168.1.99:80/x", "http://8.8.8.8/x", "https://192.168.1.1/x", "http://192.168.1.1:99999/x", "file:///etc"})
	{
		FFakeGateway Trick;
		Trick.Location = Trap;
		BS_TRUE("adresse piégée", BSNetUpnp::Open(Trick, 24680, C).Nat == EBSNetNat::NoUpnp && Trick.Talks == 0);
	}
	FBSNetGateway G;
	BS_FALSE("service ailleurs", BSNetUpnp::FindService("<service><serviceType>urn:x:service:WANIPConnection:1</serviceType><controlURL>http://10.0.0.9/a</controlURL></service>",
		"http://192.168.1.1/d.xml", G));
	BS_PASS;
}

BS_TEST(FBSNetUpnpHttpTest, "BestSlayer.Net.Upnp.Http")
{
	int32 Code = 0;
	std::string Body;
	const std::string Chunked = "HTTP/1.1 200 OK\r\nTransfer-Encoding: Chunked\r\n\r\n4\r\nabcd\r\n3;x=1\r\nefg\r\n0\r\n\r\n";
	BS_TRUE("morceaux", BSNetUpnp::IsHttpComplete(Chunked) && BSNetUpnp::ParseHttp(Chunked, Code, Body) && Body == "abcdefg" && Code == 200);
	BS_FALSE("morceau trop long", BSNetUpnp::ParseHttp("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nFFFFFFFFFF\r\nab", Code, Body));
	BS_FALSE("pas finie", BSNetUpnp::IsHttpComplete("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nabc"));
	BS_FALSE("pas du HTTP", BSNetUpnp::ParseHttp("bonjour", Code, Body));
	FBSNetGateway G;
	BS_FALSE("XML coupé", BSNetUpnp::FindService("<service><serviceType>urn:x:WANIPConnection:1", "http://192.168.1.1/d.xml", G));
	BS_TRUE("chemin relatif", BSNetUpnp::FindService("<service><serviceType>urn:x:service:WANIPConnection:2</serviceType><controlURL>ctl</controlURL></service>",
		"http://192.168.1.1:49000/igd/d.xml", G) && G.Path == "/igd/ctl" && G.Port == 49000);
	BS_PASS;
}

#endif
