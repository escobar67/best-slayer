// Généré par unreal/tools/cloud-tests/modules/core.golden.gd (vrai Godot 4.7.2) : ne pas modifier.
#pragma once
#include "CoreMinimal.h"
namespace BSCoreGodotGolden
{
struct FNumber { double Value; const char* Text; };
inline const FNumber Numbers[] = {
	{0.0, "0.0"},
	{1.0, "1.0"},
	{-1.0, "-1.0"},
	{3.0, "3.0"},
	{0.1, "0.1"},
	{0.30000000000000004, "0.3"},
	{0.3333333333333333, "0.333333333333333"},
	{0.6666666666666666, "0.666666666666667"},
	{612.94, "612.94"},
	{598.349999, "598.349999"},
	{1450.3, "1450.3"},
	{123456.789, "123456.789"},
	{0.001, "0.001"},
	{0.00012345, "0.00012345"},
	{1.5e-07, "0.00000015"},
	{10.0, "10.0"},
	{100000.0, "100000.0"},
	{10000000000.0, "10000000000.0"},
	{100000000000000.0, "100000000000000.0"},
	{123456789012345.0, "123456789012345.0"},
	{1000000000000000.0, "1000000000000000.0"},
	{9007199254740992.0, "9007199254740992.0"},
	{100000000000000000.0, "100000000000000000.0"},
	{1000000000000000000000.0, "1000000000000000000000.0"},
	{-0.05, "-0.05"},
	{0.7, "0.7"},
	{47.3, "47.3"},
	{580.1500000000001, "580.15"},
	{1766396400.25, "1766396400.25"},
	{100.0, "100.0"},
	{1234567.0, "1234567.0"},
	{0.30000000000000004, "0.3"},
	{5e-10, "0.0000000005"},
	{2.5e-15, "0.0000000000000025"},
};
inline const char* const SampleCompact = "{\"Beta\":{\"a\":0.1,\"b\":-3},\"alpha\":[1,2.5,true,null,\"\303\251\\\"\\\\\\n\\t/\"],\"graine\":\"#i64:8593334250505234209\",\"liste\":[],\"vide\":{},\"zeta\":1}";
inline const char* const SampleIndented = "{\n\t\"Beta\": {\n\t\t\"a\": 0.1,\n\t\t\"b\": -3\n\t},\n\t\"alpha\": [\n\t\t1,\n\t\t2.5,\n\t\ttrue,\n\t\tnull,\n\t\t\"\303\251\\\"\\\\\\n\\t/\"\n\t],\n\t\"graine\": \"#i64:8593334250505234209\",\n\t\"liste\": [],\n\t\"vide\": {},\n\t\"zeta\": 1\n}";
inline const char* const SampleSha = "6bb24ebde99c53bcaa0515ca8940bc1c05a6ab828b0b9c24a92acabaa0eb6ea4";
inline const int32 RankThresholds[] = {0, 100, 283, 520, 800, 1118, 1470, 1852, 2263, 2700, 3162, 3648, 4157, 4687, 5238, 5809, 6400, 7009, 7637, 8282, 8944, 9623, 10319, 11030, 11758, 12500, 13257, 14030, 14816, 15617, 16432, 17260, 18102, 18957, 19825, 20706, 21600, 22506, 23425, 24355, 25298, 26253, 27219, 28197, 29186, 30187, 31199, 32222, 33255, 34300, 35355, 36421};
inline const char* const ProfileId = "3f2b6c1e-9a4d-4e7b-8c21-0d5e6f7a8b9c";
struct FMatch { const char* Result; const char* Hero; int64 Seed; double Duration; int32 Kills; int32 Level; int64 Damage; int64 Gold;
	int32 Wave; int32 MaxStreak; int32 Bosses; double BestBoss; int32 Respawns; const char* After; };
/** After : meta, stats, hero_stats, unlocks et titles du profil après la partie, clés triées. */
inline const FMatch Matches[] = {
	{"lost", "fantassin", 42LL, 131.26, 48, 6, 15320, 85, 4, 12, 0, 0.0, 2,
		"{\"hero_stats\":{\"fantassin\":{\"best_level\":6.0,\"best_time\":0.0,\"kills\":48.0,\"played\":1.0,\"won\":0.0}},\"meta\":{\"active\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\"],\"completed\":[],\"cursor\":11.0,\"pm\":0.0,\"recent\":[{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":1.0,\"title\":\"\"},\"stats\":{\"abandoned\":0.0,\"best_level\":6.0,\"best_time\":0.0,\"damage_dealt\":15320.0,\"gold_earned\":85.0,\"kills\":48.0,\"lost\":1.0,\"played\":1.0,\"time_played\":131.26,\"won\":0.0},\"titles\":[],\"unlocks\":[\"fantassin\",\"breche\"]}"},
	{"won", "severe", 8593334250505234209LL, 612.94, 187, 14, 98211, 640, 20, 44, 3, 47.3, 0,
		"{\"hero_stats\":{\"fantassin\":{\"best_level\":6.0,\"best_time\":0.0,\"kills\":48.0,\"played\":1.0,\"won\":0.0},\"severe\":{\"best_level\":14.0,\"best_time\":612.94,\"kills\":187.0,\"played\":1.0,\"won\":1.0}},\"meta\":{\"active\":[\"streak_60\",\"win_demain_9\",\"level_15\"],\"completed\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\"],\"cursor\":0.0,\"pm\":120.0,\"recent\":[{\"id\":\"title_sans_filet\",\"kind\":\"title\",\"name\":\"Sans filet\"},{\"id\":\"title_recrue\",\"kind\":\"title\",\"name\":\"Recrue de la Cour\"},{\"id\":\"demain_9\",\"kind\":\"hero\",\"name\":\"Demain-9\"},{\"id\":\"severe\",\"kind\":\"hero\",\"name\":\"S\303\251v\303\250re\"},{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":0.0,\"title\":\"\"},\"stats\":{\"abandoned\":0.0,\"best_level\":14.0,\"best_time\":612.94,\"damage_dealt\":113531.0,\"gold_earned\":725.0,\"kills\":235.0,\"lost\":1.0,\"played\":2.0,\"time_played\":744.2,\"won\":1.0},\"titles\":[\"title_recrue\",\"title_sans_filet\"],\"unlocks\":[\"fantassin\",\"breche\",\"severe\",\"demain_9\"]}"},
	{"abandoned", "breche", -4611686018427387904LL, 55.05, 9, 2, 1200, 10, 1, 5, 0, 0.0, 0,
		"{\"hero_stats\":{\"breche\":{\"best_level\":2.0,\"best_time\":0.0,\"kills\":9.0,\"played\":1.0,\"won\":0.0},\"fantassin\":{\"best_level\":6.0,\"best_time\":0.0,\"kills\":48.0,\"played\":1.0,\"won\":0.0},\"severe\":{\"best_level\":14.0,\"best_time\":612.94,\"kills\":187.0,\"played\":1.0,\"won\":1.0}},\"meta\":{\"active\":[\"streak_60\",\"win_demain_9\",\"level_15\"],\"completed\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\"],\"cursor\":0.0,\"pm\":120.0,\"recent\":[{\"id\":\"title_sans_filet\",\"kind\":\"title\",\"name\":\"Sans filet\"},{\"id\":\"title_recrue\",\"kind\":\"title\",\"name\":\"Recrue de la Cour\"},{\"id\":\"demain_9\",\"kind\":\"hero\",\"name\":\"Demain-9\"},{\"id\":\"severe\",\"kind\":\"hero\",\"name\":\"S\303\251v\303\250re\"},{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":0.0,\"title\":\"\"},\"stats\":{\"abandoned\":1.0,\"best_level\":14.0,\"best_time\":612.94,\"damage_dealt\":114731.0,\"gold_earned\":735.0,\"kills\":244.0,\"lost\":2.0,\"played\":3.0,\"time_played\":799.25,\"won\":1.0},\"titles\":[\"title_recrue\",\"title_sans_filet\"],\"unlocks\":[\"fantassin\",\"breche\",\"severe\",\"demain_9\"]}"},
	{"won", "breche", 7LL, 598.349999, 201, 16, 120400, 702, 20, 61, 3, 71.2, 1,
		"{\"hero_stats\":{\"breche\":{\"best_level\":16.0,\"best_time\":598.349999,\"kills\":210.0,\"played\":2.0,\"won\":1.0},\"fantassin\":{\"best_level\":6.0,\"best_time\":0.0,\"kills\":48.0,\"played\":1.0,\"won\":0.0},\"severe\":{\"best_level\":14.0,\"best_time\":612.94,\"kills\":187.0,\"played\":1.0,\"won\":1.0}},\"meta\":{\"active\":[\"win_demain_9\",\"win_any\",\"wave_10\"],\"completed\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\",\"streak_60\",\"level_15\"],\"cursor\":2.0,\"pm\":220.0,\"recent\":[{\"id\":\"title_sans_filet\",\"kind\":\"title\",\"name\":\"Sans filet\"},{\"id\":\"title_recrue\",\"kind\":\"title\",\"name\":\"Recrue de la Cour\"},{\"id\":\"demain_9\",\"kind\":\"hero\",\"name\":\"Demain-9\"},{\"id\":\"severe\",\"kind\":\"hero\",\"name\":\"S\303\251v\303\250re\"},{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":0.0,\"title\":\"\"},\"stats\":{\"abandoned\":1.0,\"best_level\":16.0,\"best_time\":598.349999,\"damage_dealt\":235131.0,\"gold_earned\":1437.0,\"kills\":445.0,\"lost\":2.0,\"played\":4.0,\"time_played\":1397.599999,\"won\":2.0},\"titles\":[\"title_recrue\",\"title_sans_filet\"],\"unlocks\":[\"fantassin\",\"breche\",\"severe\",\"demain_9\"]}"},
	{"lost", "demain_9", 1LL, 300.0, 75, 9, 40000, 210, 9, 20, 1, 58.0, 3,
		"{\"hero_stats\":{\"breche\":{\"best_level\":16.0,\"best_time\":598.349999,\"kills\":210.0,\"played\":2.0,\"won\":1.0},\"demain_9\":{\"best_level\":9.0,\"best_time\":0.0,\"kills\":75.0,\"played\":1.0,\"won\":0.0},\"fantassin\":{\"best_level\":6.0,\"best_time\":0.0,\"kills\":48.0,\"played\":1.0,\"won\":0.0},\"severe\":{\"best_level\":14.0,\"best_time\":612.94,\"kills\":187.0,\"played\":1.0,\"won\":1.0}},\"meta\":{\"active\":[\"win_demain_9\",\"win_any\",\"wave_10\"],\"completed\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\",\"streak_60\",\"level_15\"],\"cursor\":2.0,\"pm\":220.0,\"recent\":[{\"id\":\"title_sans_filet\",\"kind\":\"title\",\"name\":\"Sans filet\"},{\"id\":\"title_recrue\",\"kind\":\"title\",\"name\":\"Recrue de la Cour\"},{\"id\":\"demain_9\",\"kind\":\"hero\",\"name\":\"Demain-9\"},{\"id\":\"severe\",\"kind\":\"hero\",\"name\":\"S\303\251v\303\250re\"},{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":1.0,\"title\":\"\"},\"stats\":{\"abandoned\":1.0,\"best_level\":16.0,\"best_time\":598.349999,\"damage_dealt\":275131.0,\"gold_earned\":1647.0,\"kills\":520.0,\"lost\":3.0,\"played\":5.0,\"time_played\":1697.599999,\"won\":2.0},\"titles\":[\"title_recrue\",\"title_sans_filet\"],\"unlocks\":[\"fantassin\",\"breche\",\"severe\",\"demain_9\"]}"},
	{"won", "demain_9", 99LL, 640.5, 160, 15, 88000, 500, 20, 30, 3, 40.0, 0,
		"{\"hero_stats\":{\"breche\":{\"best_level\":16.0,\"best_time\":598.349999,\"kills\":210.0,\"played\":2.0,\"won\":1.0},\"demain_9\":{\"best_level\":15.0,\"best_time\":640.5,\"kills\":235.0,\"played\":2.0,\"won\":1.0},\"fantassin\":{\"best_level\":6.0,\"best_time\":0.0,\"kills\":48.0,\"played\":1.0,\"won\":0.0},\"severe\":{\"best_level\":14.0,\"best_time\":612.94,\"kills\":187.0,\"played\":1.0,\"won\":1.0}},\"meta\":{\"active\":[\"streak_30\",\"win_fantassin\",\"level_10\"],\"completed\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\",\"streak_60\",\"level_15\",\"win_demain_9\",\"win_any\",\"wave_10\"],\"cursor\":5.0,\"pm\":340.0,\"recent\":[{\"id\":\"title_sans_filet\",\"kind\":\"title\",\"name\":\"Sans filet\"},{\"id\":\"title_recrue\",\"kind\":\"title\",\"name\":\"Recrue de la Cour\"},{\"id\":\"demain_9\",\"kind\":\"hero\",\"name\":\"Demain-9\"},{\"id\":\"severe\",\"kind\":\"hero\",\"name\":\"S\303\251v\303\250re\"},{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":0.0,\"title\":\"\"},\"stats\":{\"abandoned\":1.0,\"best_level\":16.0,\"best_time\":598.349999,\"damage_dealt\":363131.0,\"gold_earned\":2147.0,\"kills\":680.0,\"lost\":3.0,\"played\":6.0,\"time_played\":2338.099999,\"won\":3.0},\"titles\":[\"title_recrue\",\"title_sans_filet\"],\"unlocks\":[\"fantassin\",\"breche\",\"severe\",\"demain_9\"]}"},
	{"won", "fantassin", 123456789LL, 580.15, 220, 17, 130000, 800, 20, 66, 3, 39.9, 0,
		"{\"hero_stats\":{\"breche\":{\"best_level\":16.0,\"best_time\":598.349999,\"kills\":210.0,\"played\":2.0,\"won\":1.0},\"demain_9\":{\"best_level\":15.0,\"best_time\":640.5,\"kills\":235.0,\"played\":2.0,\"won\":1.0},\"fantassin\":{\"best_level\":17.0,\"best_time\":580.15,\"kills\":268.0,\"played\":2.0,\"won\":1.0},\"severe\":{\"best_level\":14.0,\"best_time\":612.94,\"kills\":187.0,\"played\":1.0,\"won\":1.0}},\"meta\":{\"active\":[\"boss_fast\",\"win_breche\",\"kills_150\"],\"completed\":[\"no_respawn_win\",\"win_severe\",\"bosses_2\",\"streak_60\",\"level_15\",\"win_demain_9\",\"win_any\",\"wave_10\",\"streak_30\",\"win_fantassin\",\"level_10\"],\"cursor\":8.0,\"pm\":455.0,\"recent\":[{\"id\":\"title_sans_filet\",\"kind\":\"title\",\"name\":\"Sans filet\"},{\"id\":\"title_recrue\",\"kind\":\"title\",\"name\":\"Recrue de la Cour\"},{\"id\":\"demain_9\",\"kind\":\"hero\",\"name\":\"Demain-9\"},{\"id\":\"severe\",\"kind\":\"hero\",\"name\":\"S\303\251v\303\250re\"},{\"id\":\"breche\",\"kind\":\"hero\",\"name\":\"Br\303\250che\"}],\"since_rotation\":0.0,\"title\":\"\"},\"stats\":{\"abandoned\":1.0,\"best_level\":17.0,\"best_time\":580.15,\"damage_dealt\":493131.0,\"gold_earned\":2947.0,\"kills\":900.0,\"lost\":3.0,\"played\":7.0,\"time_played\":2918.249999,\"won\":4.0},\"titles\":[\"title_recrue\",\"title_sans_filet\"],\"unlocks\":[\"fantassin\",\"breche\",\"severe\",\"demain_9\"]}"},
};
/** Fichier profile.json tel que Godot l'écrit, avec sa somme de contrôle. */
inline const char* const ProfileFile = "{\n\t\"checksum\": \"7cfdd1147b987f9521312294f6d0e79253c8f1d6dd0f097d961b7949da647831\",\n\t\"cosmetics\": [],\n\t\"created_at\": \"2026-12-22T09:39:58\",\n\t\"hero_stats\": {\n\t\t\"breche\": {\n\t\t\t\"best_level\": 16.0,\n\t\t\t\"best_time\": 598.349999,\n\t\t\t\"kills\": 210.0,\n\t\t\t\"played\": 2.0,\n\t\t\t\"won\": 1.0\n\t\t},\n\t\t\"demain_9\": {\n\t\t\t\"best_level\": 15.0,\n\t\t\t\"best_time\": 640.5,\n\t\t\t\"kills\": 235.0,\n\t\t\t\"played\": 2.0,\n\t\t\t\"won\": 1.0\n\t\t},\n\t\t\"fantassin\": {\n\t\t\t\"best_level\": 17.0,\n\t\t\t\"best_time\": 580.15,\n\t\t\t\"kills\": 268.0,\n\t\t\t\"played\": 2.0,\n\t\t\t\"won\": 1.0\n\t\t},\n\t\t\"severe\": {\n\t\t\t\"best_level\": 14.0,\n\t\t\t\"best_time\": 612.94,\n\t\t\t\"kills\": 187.0,\n\t\t\t\"played\": 1.0,\n\t\t\t\"won\": 1.0\n\t\t}\n\t},\n\t\"history\": [\n\t\t{\n\t\t\t\"damage_dealt\": 130000.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"date\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 580.1,\n\t\t\t\"hero\": \"fantassin\",\n\t\t\t\"kills\": 220.0,\n\t\t\t\"level\": 17.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 115.0,\n\t\t\t\"result\": \"won\",\n\t\t\t\"seed\": 123456789.0\n\t\t},\n\t\t{\n\t\t\t\"damage_dealt\": 88000.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"date\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 640.5,\n\t\t\t\"hero\": \"demain_9\",\n\t\t\t\"kills\": 160.0,\n\t\t\t\"level\": 15.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 120.0,\n\t\t\t\"result\": \"won\",\n\t\t\t\"seed\": 99.0\n\t\t},\n\t\t{\n\t\t\t\"damage_dealt\": 40000.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"date\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 300.0,\n\t\t\t\"hero\": \"demain_9\",\n\t\t\t\"kills\": 75.0,\n\t\t\t\"level\": 9.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 0.0,\n\t\t\t\"result\": \"lost\",\n\t\t\t\"seed\": 1.0\n\t\t},\n\t\t{\n\t\t\t\"damage_dealt\": 120400.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"dat"
		"e\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 598.3,\n\t\t\t\"hero\": \"breche\",\n\t\t\t\"kills\": 201.0,\n\t\t\t\"level\": 16.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 100.0,\n\t\t\t\"result\": \"won\",\n\t\t\t\"seed\": 7.0\n\t\t},\n\t\t{\n\t\t\t\"damage_dealt\": 1200.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"date\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 55.0,\n\t\t\t\"hero\": \"breche\",\n\t\t\t\"kills\": 9.0,\n\t\t\t\"level\": 2.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 0.0,\n\t\t\t\"result\": \"abandoned\",\n\t\t\t\"seed\": \"#i64:-4611686018427387904\"\n\t\t},\n\t\t{\n\t\t\t\"damage_dealt\": 98211.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"date\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 612.9,\n\t\t\t\"hero\": \"severe\",\n\t\t\t\"kills\": 187.0,\n\t\t\t\"level\": 14.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 120.0,\n\t\t\t\"result\": \"won\",\n\t\t\t\"seed\": \"#i64:8593334250505234209\"\n\t\t},\n\t\t{\n\t\t\t\"damage_dealt\": 15320.0,\n\t\t\t\"data_version\": 287.0,\n\t\t\t\"date\": \"2026-12-22T09:39:58\",\n\t\t\t\"duration\": 131.3,\n\t\t\t\"hero\": \"fantassin\",\n\t\t\t\"kills\": 48.0,\n\t\t\t\"level\": 6.0,\n\t\t\t\"mode\": \"arena_solo\",\n\t\t\t\"mutators\": [],\n\t\t\t\"pm\": 0.0,\n\t\t\t\"result\": \"lost\",\n\t\t\t\"seed\": 42.0\n\t\t}\n\t],\n\t\"last_match_id\": \"123456789@golden\",\n\t\"meta\": {\n\t\t\"active\": [\n\t\t\t\"boss_fast\",\n\t\t\t\"win_breche\",\n\t\t\t\"kills_150\"\n\t\t],\n\t\t\"completed\": [\n\t\t\t\"no_respawn_win\",\n\t\t\t\"win_severe\",\n\t\t\t\"bosses_2\",\n\t\t\t\"streak_60\",\n\t\t\t\"level_15\",\n\t\t\t\"win_demain_9\",\n\t\t\t\"win_any\",\n\t\t\t\"wave_10\",\n\t\t\t\"streak_30\",\n\t\t\t\"win_fantassin\",\n\t\t\t\"level_10\"\n\t\t],\n\t\t\"cursor\": 8.0,\n\t\t\"pm\": 455.0,\n\t\t\"recent\": [\n\t\t\t{\n\t\t\t\t\"id\": \"title_sans_filet\",\n\t\t\t\t\"kind\": \"title\",\n\t\t\t\t\"name\": \"Sans file"
		"t\"\n\t\t\t},\n\t\t\t{\n\t\t\t\t\"id\": \"title_recrue\",\n\t\t\t\t\"kind\": \"title\",\n\t\t\t\t\"name\": \"Recrue de la Cour\"\n\t\t\t},\n\t\t\t{\n\t\t\t\t\"id\": \"demain_9\",\n\t\t\t\t\"kind\": \"hero\",\n\t\t\t\t\"name\": \"Demain-9\"\n\t\t\t},\n\t\t\t{\n\t\t\t\t\"id\": \"severe\",\n\t\t\t\t\"kind\": \"hero\",\n\t\t\t\t\"name\": \"S\303\251v\303\250re\"\n\t\t\t},\n\t\t\t{\n\t\t\t\t\"id\": \"breche\",\n\t\t\t\t\"kind\": \"hero\",\n\t\t\t\t\"name\": \"Br\303\250che\"\n\t\t\t}\n\t\t],\n\t\t\"since_rotation\": 0.0,\n\t\t\"title\": \"\"\n\t},\n\t\"profile_id\": \"3f2b6c1e-9a4d-4e7b-8c21-0d5e6f7a8b9c\",\n\t\"save_count\": 8.0,\n\t\"saved_at\": \"2026-12-22T09:39:58\",\n\t\"schema_version\": 3.0,\n\t\"stats\": {\n\t\t\"abandoned\": 1.0,\n\t\t\"best_level\": 17.0,\n\t\t\"best_time\": 580.15,\n\t\t\"damage_dealt\": 493131.0,\n\t\t\"gold_earned\": 2947.0,\n\t\t\"kills\": 900.0,\n\t\t\"lost\": 3.0,\n\t\t\"played\": 7.0,\n\t\t\"time_played\": 2918.249999,\n\t\t\"won\": 4.0\n\t},\n\t\"titles\": [\n\t\t\"title_recrue\",\n\t\t\"title_sans_filet\"\n\t],\n\t\"unlocks\": [\n\t\t\"fantassin\",\n\t\t\"breche\",\n\t\t\"severe\",\n\t\t\"demain_9\"\n\t]\n}";
inline const char* const RunLimits = "{\"best_boss_time\":3600.0,\"bosses_killed\":3,\"damage_dealt\":10000000.0,\"duration\":3600.0,\"kills\":10000.0,\"level\":30,\"max_streak\":10000.0,\"respawns_used\":100.0,\"wave\":20}";
struct FScale { int32 Height; double Wanted; double Applied; };
inline const FScale Scales[] = {
	{720, 0.5, 0.5},
	{720, 0.8, 0.8},
	{720, 1.0, 1.0},
	{1080, 0.5, 0.5},
	{1080, 0.8, 0.8},
	{1080, 1.0, 1.0},
	{1440, 0.5, 0.375},
	{1440, 0.8, 0.6},
	{1440, 1.0, 0.75},
	{2160, 0.5, 0.25},
	{2160, 0.8, 0.4},
	{2160, 1.0, 0.5},
	{4320, 0.5, 0.25},
	{4320, 0.8, 0.25},
	{4320, 1.0, 0.25},
};
inline const char* const DataHash = "ff8046bc7e31428e31c840413d7040eec2c44ffacbb6a9647767beef73d7619a";
}
