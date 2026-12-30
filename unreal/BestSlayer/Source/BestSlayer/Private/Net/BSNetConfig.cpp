#include "Net/BSNetConfig.h"
#include "Hero/Common/BSFlatJson.h"

int32 FBSNetConfig::Ticks(float Seconds)
{
	return FMath::RoundToInt(Seconds * static_cast<float>(TickHz));
}

bool FBSNetConfig::Load(const FBSFlatJson& Json, TArray<FString>& Errors)
{
	const int32 Before = Errors.Num();
	const FBSFlatReader R(Json, TEXT("net.json"), Errors);
	Port = R.Int(TEXT("port"));
	MaxPlayers = R.Int(TEXT("max_players"));
	AuthTimeoutS = R.Num(TEXT("auth_timeout_s"));
	AuthMessagesMax = R.Int(TEXT("auth_messages_max"));
	SpareConnections = R.Int(TEXT("spare_connections"));
	RefusalLingerMs = R.Int(TEXT("refusal_linger_ms"));
	ConnectTimeoutS = R.Num(TEXT("connect_timeout_s"));
	ReadyTimeoutS = R.Num(TEXT("ready_timeout_s"));
	LoadingTimeoutMs = R.Int(TEXT("loading_timeout_ms"));
	TimeoutMaxMs = R.Int(TEXT("timeout_max_ms"));
	bUpnp = Json.BoolOr(TEXT("upnp_enabled"), true);
	UpnpDiscoverMs = R.Int(TEXT("upnp_discover_ms"));
	UpnpLeaseS = R.Int(TEXT("upnp_lease_s"));
	UpnpStopWaitMs = R.Int(TEXT("upnp_stop_wait_ms"));
	const FString Label = Json.TextOr(TEXT("upnp_description"), FString(TEXT("Best Slayer")));
	for (int32 I = 0; I < Label.Len(); ++I) { UpnpDescription += static_cast<char>((*Label)[I]); }
	ReconnectGraceS = R.Num(TEXT("reconnect_grace_s"));
	RejoinTicketPeriodS = R.Num(TEXT("rejoin_ticket_period_s"));
	ReconnectRetryS = R.Num(TEXT("reconnect_retry_s"));
	SnapshotHz = R.Int(TEXT("snapshot_hz"));
	SnapshotHzFallback = R.Int(TEXT("snapshot_hz_fallback"));
	FallbackLoss = R.Num(TEXT("snapshot_fallback_loss"));
	FallbackRttMs = R.Int(TEXT("snapshot_fallback_rtt_ms"));
	FallbackAfterS = R.Num(TEXT("snapshot_fallback_after_s"));
	FallbackHoldS = R.Num(TEXT("snapshot_fallback_hold_s"));
	HitsPerBatchMax = R.Int(TEXT("hits_per_batch_max"));
	HashResyncAfter = R.Int(TEXT("hash_resync_after"));
	ImageRequestCooldownS = R.Num(TEXT("image_request_cooldown_s"));
	InterpDelayMs = R.Int(TEXT("interp_delay_ms"));
	ReplicaSnapM = R.Num(TEXT("replica_snap_m"));
	RewindMaxMs = R.Int(TEXT("rewind_max_ms"));
	const TArray<float> Lo = Json.Numbers(TEXT("snapshot_bounds_min"));
	const TArray<float> Hi = Json.Numbers(TEXT("snapshot_bounds_max"));
	if (Lo.Num() == 3 && Hi.Num() == 3)   // facultatives : sinon les bornes par défaut du codec, comme Godot
	{
		BoundsMin = FVector(Lo[0], Lo[1], Lo[2]);
		BoundsMax = FVector(Hi[0], Hi[1], Hi[2]);
	}
	InputFramesPerPacket = R.Int(TEXT("input_frames_per_packet"));
	InputPacketsPerSMax = R.Int(TEXT("input_packets_per_s_max"));
	ReliablePerSMax = R.Int(TEXT("reliable_rpcs_per_s_max"));
	InputStepBudgetMargin = R.Int(TEXT("input_step_budget_margin"));
	InputMaxLeadTicks = R.Int(TEXT("input_max_lead_ticks"));
	JitterBufferTicks = R.Int(TEXT("jitter_buffer_ticks"));
	PvpInterpDelayMs = R.Int(TEXT("pvp_interp_delay_ms"));
	PvpRewindMaxMs = R.Int(TEXT("pvp_rewind_max_ms"));
	PvpStateHz = R.Int(TEXT("pvp_state_hz"));
	PvpPingMs = R.Int(TEXT("pvp_ping_ms"));
	PvpBotHeroes = Json.Texts(TEXT("pvp_bot_heroes"));
	PredictionHeroes = Json.Texts(TEXT("prediction_heroes"));
	DeadzoneM = R.Num(TEXT("prediction_deadzone_m"));
	SmoothMaxM = R.Num(TEXT("prediction_smooth_max_m"));
	KnockbackSmoothMaxM = R.Num(TEXT("prediction_knockback_smooth_max_m"));
	SmoothKeep = R.Num(TEXT("prediction_smooth_keep"));
	BufferTarget = R.Num(TEXT("prediction_buffer_target"));
	PredictionJitterTicks = R.Int(TEXT("prediction_jitter_buffer_ticks"));
	HoldMaxTicks = R.Int(TEXT("prediction_hold_max_ticks"));
	CatchupAbove = R.Int(TEXT("prediction_catchup_above"));
	UltGraceTicks = R.Int(TEXT("prediction_ult_grace_ticks"));
	ContactMarginM = R.Num(TEXT("prediction_contact_margin_m"));
	ContactLookaheadS = R.Num(TEXT("prediction_contact_lookahead_s"));
	DilationGain = R.Num(TEXT("prediction_dilation_gain"));
	DilationMax = R.Num(TEXT("time_dilation_max"));
	const auto Check = [&Errors](bool bOk, const TCHAR* What)
	{
		if (!bOk)
		{
			Errors.Add(FString(TEXT("net.json > ")) + FString(What));
		}
	};
	Check(Port >= 1024 && Port <= 65535, TEXT("port : 1024 à 65535 attendu"));
	Check(MaxPlayers >= 2 && MaxPlayers <= 4, TEXT("max_players : 2 à 4 attendu"));
	Check(SnapshotHz > 0 && SnapshotHz <= TickHz, TEXT("snapshot_hz : 1 à 60 attendu"));
	Check(SnapshotHzFallback > 0 && SnapshotHzFallback <= SnapshotHz, TEXT("snapshot_hz_fallback : au plus snapshot_hz"));
	Check(BoundsMin.X < BoundsMax.X && BoundsMin.Y < BoundsMax.Y && BoundsMin.Z < BoundsMax.Z, TEXT("snapshot_bounds : min < max attendu"));
	Check(InputFramesPerPacket >= 1 && InputFramesPerPacket <= 16, TEXT("input_frames_per_packet : 1 à 16 attendu"));
	Check(InputPacketsPerSMax >= TickHz, TEXT("input_packets_per_s_max : au moins 60 attendu"));
	Check(SmoothKeep >= 0.f && SmoothKeep < 1.f, TEXT("prediction_smooth_keep : 0 à 1 attendu"));
	return Errors.Num() == Before;
}

bool FBSNetConfig::LoadCoop(const FBSFlatJson& Json, TArray<FString>& Errors)
{
	const int32 Before = Errors.Num();
	GuardHoldMaxMs = Json.NumberOr(TEXT("guard_hold_max_ms"), GuardHoldMaxMs);
	LateDodgeMs = Json.NumberOr(TEXT("late_dodge_ms"), LateDodgeMs);
	ReturnShelterEveryS = Json.NumberOr(TEXT("return_shelter_every_s"), ReturnShelterEveryS);
	JumpOverM = Json.NumberOr(TEXT("jump_over_m"), JumpOverM);
	AllyFxShare = Json.NumberOr(TEXT("ally_fx_share"), AllyFxShare);
	AllySoundDb = Json.NumberOr(TEXT("ally_sound_db"), AllySoundDb);
	EnemySnapM = Json.NumberOr(TEXT("enemy_snap_m"), EnemySnapM);
	SessionService = Json.TextOr(TEXT("session_service"), SessionService);
	if (EnemySnapM <= 0.f) { Errors.Add(FString(TEXT("coop.json > enemy_snap_m positif attendu"))); }
	if (GuardHoldMaxMs < static_cast<float>(RewindMaxMs)) { Errors.Add(FString(TEXT("coop.json > guard_hold_max_ms : au moins net.json > rewind_max_ms"))); }
	if (LateDodgeMs < 0.f || ReturnShelterEveryS < 0.f || JumpOverM <= 0.f) { Errors.Add(FString(TEXT("coop.json > valeurs positives attendues"))); }
	if (AllyFxShare < 0.f || AllyFxShare > 1.f) { Errors.Add(FString(TEXT("coop.json > ally_fx_share entre 0 et 1"))); }
	if (AllySoundDb >= 0.f) { Errors.Add(FString(TEXT("coop.json > ally_sound_db négatif attendu"))); }
	return Errors.Num() == Before;
}
