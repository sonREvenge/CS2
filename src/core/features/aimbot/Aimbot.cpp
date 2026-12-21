#include "Aimbot.hpp"

#include "core/engine/Engine.hpp"
#include "core/engine/cache/Cache.hpp"
#include "core/engine/types/Weapons.hpp"
#include "core/offsets/Offsets.hpp"
#include "core/vischeck/VisCheckManager.hpp"
#include "gui/renderer/Renderer.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <random>

namespace {
	constexpr float kPi = 3.14159265358979323846f;
	constexpr float kCs2Fov = 90.0f;
	constexpr float kMYaw = 0.022f;
	constexpr uint32_t kFlagOnGround = 1u << 0;

	constexpr WORD kScanLeft = 0x1E;
	constexpr WORD kScanRight = 0x20;
	constexpr WORD kScanSpace = 0x39;

	using NtUserSendInputFn = LONG(WINAPI*)(UINT, LPINPUT, int);
	NtUserSendInputFn g_nt_send_input = nullptr;
	std::atomic_bool g_phys_space_down{ false };
	std::atomic_bool g_kb_hook_ready{ false };
	std::atomic<DWORD> g_kb_hook_tid{ 0 };
	std::jthread g_kb_hook_thread;

	LRESULT CALLBACK BhopKeyboardHook(int code, WPARAM wParam, LPARAM lParam) {
		if (code == HC_ACTION) {
			const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
			if (kb->vkCode == VK_SPACE && (kb->flags & LLKHF_INJECTED) == 0) {
				if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)
					g_phys_space_down.store(true, std::memory_order_relaxed);
				else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP)
					g_phys_space_down.store(false, std::memory_order_relaxed);
			}
		}
		return CallNextHookEx(nullptr, code, wParam, lParam);
	}

	void StartBhopKeyboardHook() {
		if (g_kb_hook_thread.joinable())
			return;
		g_kb_hook_thread = std::jthread([]() {
			MSG msg{};
			PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
			g_kb_hook_tid.store(GetCurrentThreadId(), std::memory_order_relaxed);
			HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, BhopKeyboardHook, GetModuleHandleW(nullptr), 0);
			g_kb_hook_ready.store(hook != nullptr, std::memory_order_relaxed);
			if (hook) {
				while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
					TranslateMessage(&msg);
					DispatchMessageW(&msg);
				}
				UnhookWindowsHookEx(hook);
			}
			g_kb_hook_ready.store(false, std::memory_order_relaxed);
			g_kb_hook_tid.store(0, std::memory_order_relaxed);
		});
	}

	void StopBhopKeyboardHook() {
		const DWORD tid = g_kb_hook_tid.load(std::memory_order_relaxed);
		if (tid != 0)
			PostThreadMessageW(tid, WM_QUIT, 0, 0);
		if (g_kb_hook_thread.joinable())
			g_kb_hook_thread.join();
		g_phys_space_down.store(false, std::memory_order_relaxed);
	}

	bool IsSpaceHeld() {
		if (g_kb_hook_ready.load(std::memory_order_relaxed))
			return g_phys_space_down.load(std::memory_order_relaxed);
		return (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
	}

	void InitMouseInputApi() {
		if (g_nt_send_input)
			return;
		HMODULE hWin32u = GetModuleHandleA("win32u.dll");
		if (!hWin32u)
			hWin32u = LoadLibraryA("win32u.dll");
		if (hWin32u)
			g_nt_send_input = reinterpret_cast<NtUserSendInputFn>(GetProcAddress(hWin32u, "NtUserSendInput"));
	}

	void DispatchInput(INPUT& input) {
		if (g_nt_send_input)
			g_nt_send_input(1, &input, sizeof(INPUT));
		else
			SendInput(1, &input, sizeof(INPUT));
	}

	void SendScanKey(WORD scancode, bool down) {
		INPUT input{};
		input.type = INPUT_KEYBOARD;
		input.ki.wScan = scancode;
		input.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
		DispatchInput(input);
	}

	void SendSpaceKey(bool down) {
		SendScanKey(kScanSpace, down);
	}

	void SendScrollJump() {
		INPUT input{};
		input.type = INPUT_MOUSE;
		input.mi.mouseData = static_cast<DWORD>(-WHEEL_DELTA);
		input.mi.dwFlags = MOUSEEVENTF_WHEEL;
		DispatchInput(input);
	}

	float NormalizeYawDelta(float delta) {
		while (delta > 180.0f) delta -= 360.0f;
		while (delta < -180.0f) delta += 360.0f;
		return delta;
	}

	Vec2_t ComputeOrganicTremor(float t_sec, float amp) {
		if (amp < 0.01f)
			return { 0.0f, 0.0f };
		const float slow_x = std::sin(2.0f * kPi * 0.45f * t_sec);
		const float wobble_x = std::sin(2.0f * kPi * 3.7f * t_sec + 1.3f)
			+ std::sin(2.0f * kPi * 6.1f * t_sec + 0.7f);
		const float slow_y = std::sin(2.0f * kPi * 0.37f * t_sec + 2.1f);
		const float wobble_y = std::sin(2.0f * kPi * 4.3f * t_sec + 0.4f);
		return {
			amp * (0.55f * slow_x + 0.21f * wobble_x),
			amp * (0.50f * slow_y + 0.28f * wobble_y)
		};
	}

	Vec3_t ApplyVelocityComp(const Vec3_t& pos, const Player& target, const Player& local, float scale) {
		if (scale <= 0.0001f)
			return pos;
		return {
			pos.x + (target.vel.x - local.vel.x) * scale,
			pos.y + (target.vel.y - local.vel.y) * scale,
			pos.z + (target.vel.z - local.vel.z) * scale
		};
	}

	struct AimSettingsSnapshot {
		bool master_enabled = false;
		bool aim_enabled = false;
		int aim_key = 0x01;
		cfg::aimbot::WeaponCategoryConfig categories[cfg::aimbot::CAT_COUNT]{};

		float curve = 0.25f;
		float jitter = 0.15f;
		float aim_error_px = 1.5f;
		float overshoot = 0.20f;
		float velocity_comp = 0.03f;
		int reaction_delay = 35;
		int switch_delay = 200;

		bool rcs_enabled = true;
		bool rcs_standalone = true;
		float rcs_sensitivity = 2.0f;
		float rcs_smooth = 1.0f;
		int rcs_start_shot = 2;

		bool visible_only = true;
		bool exposed_bones_only = true;
		bool flash_check = true;
		bool sniper_scoped_only = true;
		bool jump_check = true;
		bool target_team = false;

		bool trig_enabled = false;
		int trig_key = 0x05;
		bool trig_always_on = false;
		int trig_delay_min = 45;
		int trig_delay_max = 95;
		int trig_hold_ms = 30;
		bool trig_flash_check = true;
		bool trig_scoped_only = false;
		bool trig_jump_check = true;
		bool trig_team = false;

		bool bhop_enabled = false;
		int bhop_mode = 0;
		int bhop_hit_chance = 75;
		bool bhop_auto_strafe = false;
	};

	AimSettingsSnapshot CopyAimSettings() {
		AimSettingsSnapshot s{};
		std::lock_guard lock(cfg::mutex);
		s.master_enabled = cfg::enabled;
		s.aim_enabled = cfg::aimbot::enabled;
		s.aim_key = cfg::aimbot::key;
		for (int i = 0; i < cfg::aimbot::CAT_COUNT; ++i)
			s.categories[i] = cfg::aimbot::categories[i];

		s.curve = cfg::aimbot::curve;
		s.jitter = cfg::aimbot::jitter;
		s.aim_error_px = cfg::aimbot::aim_error_px;
		s.overshoot = cfg::aimbot::overshoot;
		s.velocity_comp = cfg::aimbot::velocity_comp;
		s.reaction_delay = cfg::aimbot::reaction_delay;
		s.switch_delay = cfg::aimbot::switch_delay;

		s.rcs_enabled = cfg::aimbot::rcs_enabled;
		s.rcs_standalone = cfg::aimbot::rcs_standalone;
		s.rcs_sensitivity = cfg::aimbot::rcs_sensitivity;
		s.rcs_smooth = cfg::aimbot::rcs_smooth;
		s.rcs_start_shot = cfg::aimbot::rcs_start_shot;

		s.visible_only = cfg::aimbot::visible_only;
		s.exposed_bones_only = cfg::aimbot::exposed_bones_only;
		s.flash_check = cfg::aimbot::flash_check;
		s.sniper_scoped_only = cfg::aimbot::sniper_scoped_only;
		s.jump_check = cfg::aimbot::jump_check;
		s.target_team = cfg::aimbot::team;

		s.trig_enabled = cfg::aimbot::trigger::enabled;
		s.trig_key = cfg::aimbot::trigger::key;
		s.trig_always_on = cfg::aimbot::trigger::always_on;
		s.trig_delay_min = cfg::aimbot::trigger::delay_min;
		s.trig_delay_max = cfg::aimbot::trigger::delay_max;
		s.trig_hold_ms = cfg::aimbot::trigger::hold_ms;
		s.trig_flash_check = cfg::aimbot::trigger::flash_check;
		s.trig_scoped_only = cfg::aimbot::trigger::scoped_only;
		s.trig_jump_check = cfg::aimbot::trigger::jump_check;
		s.trig_team = cfg::aimbot::trigger::team;

		s.bhop_enabled = cfg::world::bhop::enabled;
		s.bhop_mode = cfg::world::bhop::mode;
		s.bhop_hit_chance = cfg::world::bhop::hit_chance;
		s.bhop_auto_strafe = cfg::world::bhop::auto_strafe;
		return s;
	}
}

void Aimbot::Init() {
	auto& inst = GetInstance();
	if (inst.worker.joinable())
		return;

	StartBhopKeyboardHook();
	inst.worker = std::jthread([&inst](std::stop_token stop) {
		inst.Thread(stop);
	});
	LOGF(INFO, "Aimbot thread initialized...");
}

void Aimbot::Stop() {
	auto& worker = GetInstance().worker;
	if (worker.joinable()) {
		worker.request_stop();
		worker.join();
	}
	StopBhopKeyboardHook();
}

float Aimbot::GetFovPixelRadius(const Vec2_t& screen_size, float fov_deg) {
	if (screen_size.x <= 0.0f || screen_size.y <= 0.0f || fov_deg <= 0.0f)
		return 0.0f;

	const float half_fov_rad = (fov_deg * 0.5f) * (kPi / 180.0f);
	const float game_half_fov_rad = (kCs2Fov * 0.5f) * (kPi / 180.0f);
	return std::tan(half_fov_rad) / std::tan(game_half_fov_rad) * (screen_size.x * 0.5f);
}

bool Aimbot::IsSniper(short item_index) {
	switch (item_index) {
	case weapon_awp:
	case weapon_ssg08:
	case weapon_scar20:
	case weapon_g3sg1:
		return true;
	default:
		return false;
	}
}

cfg::aimbot::WeaponCategory Aimbot::GetWeaponCategory(short item_index) {
	switch (item_index) {
	case weapon_deagle:
	case weapon_elite:
	case weapon_fiveseven:
	case weapon_glock:
	case weapon_hkp2000:
	case weapon_p250:
	case weapon_usp_silencer:
	case weapon_tec9:
	case weapon_cz75a:
	case weapon_revolver:
	case weapon_taser:
		return cfg::aimbot::CAT_PISTOL;

	case weapon_awp:
	case weapon_ssg08:
	case weapon_scar20:
	case weapon_g3sg1:
		return cfg::aimbot::CAT_SNIPER;

	case weapon_mac10:
	case weapon_mp9:
	case weapon_mp7:
	case weapon_mp5sd:
	case weapon_ump45:
	case weapon_p90:
	case weapon_bizon:
		return cfg::aimbot::CAT_SMG;

	case weapon_nova:
	case weapon_xm1014:
	case weapon_mag7:
	case weapon_sawedoff:
		return cfg::aimbot::CAT_SHOTGUN;

	default:
		return cfg::aimbot::CAT_RIFLE;
	}
}

bool Aimbot::IsValidWeapon(short item_index) {
	if (item_index <= 0)
		return false;

	switch (item_index) {
	case weapon_c4:
	case weapon_flashbang:
	case weapon_hegrenade:
	case weapon_smokegrenade:
	case weapon_molotov:
	case weapon_decoy:
	case weapon_incgrenade:
	case weapon_healthshot:
	case weapon_tagrenade:
	case weapon_fists:
	case weapon_breachcharge:
	case weapon_tablet:
	case weapon_melee:
	case weapon_axe:
	case weapon_hammer:
	case weapon_spanner:
	case weapon_firebomb:
	case weapon_diversion:
	case weapon_frag_grenade:
	case weapon_snowball:
	case weapon_bumpmine:
	case weapon_shield:
	case weapon_zone_repulsor:
	case weapon_knife:
	case weapon_knife_t:
	case weapon_knifegg:
	case weapon_knife_ghost:
	case weapon_knife_bayonet:
	case weapon_knife_css:
	case weapon_knife_flip:
	case weapon_knife_gut:
	case weapon_knife_karambit:
	case weapon_knife_m9_bayonet:
	case weapon_knife_tactical:
	case weapon_knife_falchion:
	case weapon_knife_survival_bowie:
	case weapon_knife_butterfly:
	case weapon_knife_push:
	case weapon_knife_cord:
	case weapon_knife_canis:
	case weapon_knife_ursus:
	case weapon_knife_gypsy_jackknife:
	case weapon_knife_outdoor:
	case weapon_knife_stiletto:
	case weapon_knife_widowmaker:
	case weapon_knife_skeleton:
	case weapon_knife_kukri:
		return false;
	default:
		return true;
	}
}

void Aimbot::SendRelativeMouse(int dx, int dy) {
	if (dx == 0 && dy == 0)
		return;

	INPUT input{};
	input.type = INPUT_MOUSE;
	input.mi.dx = static_cast<LONG>(dx);
	input.mi.dy = static_cast<LONG>(dy);
	input.mi.dwFlags = MOUSEEVENTF_MOVE;
	DispatchInput(input);
}

void Aimbot::SendLeftClick(bool down) {
	INPUT input{};
	input.type = INPUT_MOUSE;
	input.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
	DispatchInput(input);
}

void Aimbot::Thread(std::stop_token stop) {
	using clock = std::chrono::steady_clock;

	InitMouseInputApi();

	std::mt19937 rng(std::random_device{}());
	std::uniform_int_distribution<int> sleep_jitter_dist(0, 2);

	int locked_player_index = -1;
	clock::time_point target_acquired_at{};
	clock::time_point last_target_lost_at{};
	clock::time_point last_tick = clock::now();
	bool was_target_active = false;

	Vec2_t aim_vel{};
	Vec2_t filtered_target{};
	Vec2_t prev_filtered_target{};
	Vec2_t filtered_vel{};
	Vec2_t fixed_offset{};
	Vec2_t curve_bias{};
	bool filter_ready = false;

	float residual_x = 0.0f;
	float residual_y = 0.0f;

	Vec2_t rcs_applied{};
	bool rcs_active = false;

	bool trig_pending = false;
	bool trig_holding = false;
	clock::time_point trig_fire_at{};
	clock::time_point trig_release_at{};
	clock::time_point trig_cooldown_until{};

	bool bhop_holding = false;
	bool bhop_released_in_air = false;
	bool bhop_prev_on_ground = true;
	bool bhop_jump_pending = false;
	int bhop_perfect_streak = 0;
	int bhop_scroll_remaining = 0;
	int bhop_strafe_dir = 0;
	int bhop_strafe_pending_dir = 0;
	bool bhop_yaw_valid = false;
	float bhop_prev_yaw = 0.0f;
	float bhop_yaw_accum = 0.0f;
	clock::time_point bhop_jump_at{};
	clock::time_point bhop_release_at{};
	clock::time_point bhop_cooldown_until{};
	clock::time_point bhop_next_scroll_at{};
	clock::time_point bhop_strafe_switch_at{};
	clock::time_point bhop_strafe_next_change_at{};
	std::uniform_int_distribution<int> bhop_chance_dist(1, 100);
	std::uniform_int_distribution<int> bhop_hold_dist(22, 46);
	std::uniform_int_distribution<int> bhop_cd_dist(45, 80);
	std::uniform_int_distribution<int> bhop_land_delay_dist(2, 16);
	std::uniform_int_distribution<int> bhop_late_delay_dist(18, 38);
	std::uniform_int_distribution<int> bhop_scroll_gap_dist(14, 26);
	std::uniform_int_distribution<int> bhop_strafe_gap_dist(35, 75);
	std::uniform_int_distribution<int> bhop_strafe_hold_dist(150, 230);

	auto reset_aim = [&]() {
		locked_player_index = -1;
		was_target_active = false;
		aim_vel = {};
		filtered_vel = {};
		curve_bias = {};
		filter_ready = false;
		residual_x = 0.0f;
		residual_y = 0.0f;
	};

	auto reset_rcs = [&]() {
		rcs_applied = {};
		rcs_active = false;
	};

	auto reset_trigger = [&]() {
		if (trig_holding) {
			SendLeftClick(false);
			trig_holding = false;
		}
		trig_pending = false;
	};

	auto release_strafe = [&]() {
		if (bhop_strafe_dir == -1)
			SendScanKey(kScanLeft, false);
		else if (bhop_strafe_dir == 1)
			SendScanKey(kScanRight, false);
		bhop_strafe_dir = 0;
		bhop_strafe_pending_dir = 0;
		bhop_yaw_valid = false;
		bhop_yaw_accum = 0.0f;
	};

	auto reset_bhop = [&]() {
		if (bhop_holding) {
			SendSpaceKey(false);
			bhop_holding = false;
		}
		bhop_released_in_air = false;
		bhop_prev_on_ground = true;
		bhop_jump_pending = false;
		bhop_perfect_streak = 0;
		bhop_scroll_remaining = 0;
		release_strafe();
	};

	while (!stop.stop_requested()) {
		const auto tick_start = clock::now();
		const float dt = std::clamp(std::chrono::duration<float>(tick_start - last_tick).count(), 0.0005f, 0.03f);
		last_tick = tick_start;

		const auto s = CopyAimSettings();

		if (trig_holding && tick_start >= trig_release_at) {
			SendLeftClick(false);
			trig_holding = false;
			trig_cooldown_until = tick_start + std::chrono::milliseconds(40 + sleep_jitter_dist(rng) * 15);
		}

		if (bhop_holding && tick_start >= bhop_release_at) {
			SendSpaceKey(false);
			bhop_holding = false;
			bhop_released_in_air = true;
		}

		const bool any_feature_on = s.master_enabled && (s.aim_enabled || s.trig_enabled || s.bhop_enabled);
		if (!any_feature_on || Renderer::IsOpen()) {
			reset_aim();
			reset_rcs();
			reset_trigger();
			reset_bhop();
			std::this_thread::sleep_for(10ms);
			continue;
		}

		auto proc = Engine::GetProcess();
		HWND game_hwnd = proc ? proc->hwnd_ : nullptr;
		if (!game_hwnd || !IsWindow(game_hwnd) || GetForegroundWindow() != game_hwnd) {
			reset_aim();
			reset_rcs();
			reset_trigger();
			reset_bhop();
			std::this_thread::sleep_for(15ms);
			continue;
		}

		const bool aim_key_down = s.aim_enabled && s.aim_key > 0 && s.aim_key < 255
			&& (GetAsyncKeyState(s.aim_key) & 0x8000) != 0;
		const bool trig_key_down = s.trig_enabled && (
			s.trig_always_on || (s.trig_key > 0 && s.trig_key < 255 && (GetAsyncKeyState(s.trig_key) & 0x8000) != 0)
		);
		const bool rcs_maybe_needed = s.aim_enabled && s.rcs_enabled && s.rcs_standalone
			&& (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
		const bool bhop_key_down = s.bhop_enabled && IsSpaceHeld();

		if (!aim_key_down && !trig_key_down && !rcs_maybe_needed && !bhop_key_down) {
			reset_aim();
			reset_rcs();
			trig_pending = false;
			reset_bhop();
			std::this_thread::sleep_for(4ms);
			continue;
		}

		auto snapshot = Cache::CopySnapshot();
		const auto& local = snapshot.local;
		const auto& players = snapshot.players;
		const auto& matrix = snapshot.game.view_matrix;

		if (local.index == -1 || !local.alive) {
			reset_aim();
			reset_rcs();
			reset_trigger();
			reset_bhop();
			std::this_thread::sleep_for(5ms);
			continue;
		}

		const uintptr_t local_pawn = local.GetPawnAddress();
		uint32_t live_flags = local.flags;
		if (local_pawn)
			live_flags = proc->read<uint32_t>(local_pawn + offsets::pawn::m_fFlags);
		const bool on_ground = (live_flags & kFlagOnGround) != 0;

		if (bhop_key_down) {
			const bool just_landed = on_ground && !bhop_prev_on_ground;

			if (bhop_scroll_remaining > 0 && tick_start >= bhop_next_scroll_at) {
				SendScrollJump();
				--bhop_scroll_remaining;
				if (bhop_scroll_remaining > 0)
					bhop_next_scroll_at = tick_start + std::chrono::milliseconds(bhop_scroll_gap_dist(rng));
			}

			if (s.bhop_mode == 1) {
				if (just_landed && !bhop_jump_pending && tick_start >= bhop_cooldown_until) {
					const int chance = std::clamp(s.bhop_hit_chance, 10, 100);
					const bool hit = (chance >= 100) || (bhop_chance_dist(rng) <= chance);
					if (hit) {
						int delay_ms = bhop_land_delay_dist(rng);
						if (bhop_perfect_streak >= 2) {
							delay_ms = bhop_late_delay_dist(rng);
							bhop_perfect_streak = 0;
						}
						else {
							++bhop_perfect_streak;
						}
						bhop_jump_at = tick_start + std::chrono::milliseconds(delay_ms);
						bhop_jump_pending = true;
					}
					else {
						bhop_perfect_streak = 0;
						bhop_cooldown_until = tick_start + std::chrono::milliseconds(bhop_cd_dist(rng));
					}
				}
				if (bhop_jump_pending && tick_start >= bhop_jump_at) {
					bhop_jump_pending = false;
					if (on_ground) {
						SendScrollJump();
						bhop_scroll_remaining = (bhop_chance_dist(rng) <= 55) ? 1 : 0;
						if (bhop_scroll_remaining > 0)
							bhop_next_scroll_at = tick_start + std::chrono::milliseconds(bhop_scroll_gap_dist(rng));
					}
					bhop_cooldown_until = tick_start + std::chrono::milliseconds(bhop_cd_dist(rng));
				}
			}
			else {
				if (!on_ground) {
					bhop_jump_pending = false;
					if (!bhop_holding && !bhop_released_in_air) {
						SendSpaceKey(false);
						bhop_released_in_air = true;
					}
				}
				else {
					if (just_landed && !bhop_holding && bhop_released_in_air && !bhop_jump_pending && tick_start >= bhop_cooldown_until) {
						const int chance = std::clamp(s.bhop_hit_chance, 10, 100);
						const bool hit = (chance >= 100) || (bhop_chance_dist(rng) <= chance);
						if (hit) {
							int delay_ms = bhop_land_delay_dist(rng);
							if (bhop_perfect_streak >= 2) {
								delay_ms = bhop_late_delay_dist(rng);
								bhop_perfect_streak = 0;
							}
							else {
								++bhop_perfect_streak;
							}
							bhop_jump_at = tick_start + std::chrono::milliseconds(delay_ms);
							bhop_jump_pending = true;
						}
						else {
							bhop_perfect_streak = 0;
							bhop_cooldown_until = tick_start + std::chrono::milliseconds(bhop_cd_dist(rng));
						}
					}
					if (bhop_jump_pending && tick_start >= bhop_jump_at) {
						bhop_jump_pending = false;
						SendSpaceKey(true);
						bhop_holding = true;
						bhop_released_in_air = false;
						bhop_release_at = tick_start + std::chrono::milliseconds(bhop_hold_dist(rng));
						bhop_cooldown_until = tick_start + std::chrono::milliseconds(bhop_cd_dist(rng));
					}
				}
			}

			if (s.bhop_auto_strafe && !on_ground && local_pawn) {
				if (bhop_strafe_pending_dir != 0 && tick_start >= bhop_strafe_switch_at) {
					if (bhop_strafe_pending_dir == -1)
						SendScanKey(kScanLeft, true);
					else if (bhop_strafe_pending_dir == 1)
						SendScanKey(kScanRight, true);
					bhop_strafe_dir = bhop_strafe_pending_dir;
					bhop_strafe_pending_dir = 0;
					bhop_strafe_next_change_at = tick_start + std::chrono::milliseconds(bhop_strafe_hold_dist(rng));
				}

				const Vec3_t eye_angles = proc->read<Vec3_t>(local_pawn + offsets::pawn::m_angEyeAngles);
				const float cur_yaw = eye_angles.y;
				if (std::isfinite(cur_yaw)) {
					if (bhop_yaw_valid) {
						const float dyaw = NormalizeYawDelta(cur_yaw - bhop_prev_yaw);
						bhop_yaw_accum = std::clamp(bhop_yaw_accum * 0.85f + dyaw, -15.0f, 15.0f);

						if (bhop_strafe_pending_dir == 0 && tick_start >= bhop_strafe_next_change_at) {
							constexpr float kStrafeThreshold = 1.5f;
							int wanted_dir = 0;
							if (bhop_yaw_accum >= kStrafeThreshold)
								wanted_dir = -1;
							else if (bhop_yaw_accum <= -kStrafeThreshold)
								wanted_dir = 1;

							if (wanted_dir != 0 && wanted_dir != bhop_strafe_dir) {
								if (bhop_strafe_dir == 0) {
									if (wanted_dir == -1)
										SendScanKey(kScanLeft, true);
									else
										SendScanKey(kScanRight, true);
									bhop_strafe_dir = wanted_dir;
									bhop_strafe_next_change_at = tick_start + std::chrono::milliseconds(bhop_strafe_hold_dist(rng));
								}
								else {
									if (bhop_strafe_dir == -1)
										SendScanKey(kScanLeft, false);
									else
										SendScanKey(kScanRight, false);
									bhop_strafe_dir = 0;
									bhop_strafe_pending_dir = wanted_dir;
									bhop_strafe_switch_at = tick_start + std::chrono::milliseconds(bhop_strafe_gap_dist(rng));
								}
								bhop_yaw_accum = 0.0f;
							}
						}
					}
					bhop_prev_yaw = cur_yaw;
					bhop_yaw_valid = true;
				}
			}
			else {
				release_strafe();
			}

			bhop_prev_on_ground = on_ground;
		}
		else {
			reset_bhop();
		}

		if (!IsValidWeapon(local.weapon.item_index) || local.is_reloading || local.ammo == 0) {
			reset_aim();
			reset_rcs();
			reset_trigger();
			const int sleep_ms = bhop_key_down ? 1 : 5;
			std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
			continue;
		}

		const auto cat = GetWeaponCategory(local.weapon.item_index);
		const auto& wcfg = s.categories[cat];
		const bool is_sniper = IsSniper(local.weapon.item_index);

		if (trig_key_down && !trig_holding && tick_start >= trig_cooldown_until) {
			bool trig_allowed = true;
			if (s.trig_flash_check && local.flashed)
				trig_allowed = false;
			if (s.trig_scoped_only && is_sniper && !local.scoped)
				trig_allowed = false;
			if (s.trig_jump_check && !on_ground)
				trig_allowed = false;

			bool valid_crosshair_target = false;
			if (trig_allowed && local.crosshair_entity_id > 0 && snapshot.game.entity_list != 0) {
				const int ent_id = local.crosshair_entity_id;
				const uintptr_t entry = proc->read<uintptr_t>(
					snapshot.game.entity_list + 0x10 + 0x8 * ((ent_id & 0x7FFF) >> 9)
				);
				if (entry) {
					const uintptr_t ent_pawn = proc->read<uintptr_t>(entry + 0x70 * (ent_id & 0x1FF));
					if (ent_pawn && ent_pawn != local.GetPawnAddress()) {
						const int ent_hp = proc->read<int>(ent_pawn + offsets::pawn::m_iHealth);
						const uint8_t ent_team = proc->read<uint8_t>(ent_pawn + offsets::pawn::m_iTeamNum);
						if (ent_hp > 0 && (ent_team == 2 || ent_team == 3) && (s.trig_team || ent_team != local.team))
							valid_crosshair_target = true;
					}
				}
			}

			if (valid_crosshair_target) {
				if (!trig_pending) {
					const int dmin = std::max(0, s.trig_delay_min);
					const int dmax = std::max(dmin, s.trig_delay_max);
					std::uniform_int_distribution<int> delay_dist(dmin, dmax);
					trig_fire_at = tick_start + std::chrono::milliseconds(delay_dist(rng));
					trig_pending = true;
				}
				else if (tick_start >= trig_fire_at) {
					SendLeftClick(true);
					trig_holding = true;
					trig_pending = false;
					const int hold_jitter = std::max(10, s.trig_hold_ms + sleep_jitter_dist(rng) * 4);
					trig_release_at = tick_start + std::chrono::milliseconds(hold_jitter);
				}
			}
			else {
				trig_pending = false;
			}
		}
		else if (!trig_key_down) {
			trig_pending = false;
		}

		float rcs_step_x = 0.0f;
		float rcs_step_y = 0.0f;

		const bool want_rcs = s.aim_enabled && s.rcs_enabled
			&& (wcfg.rcs_x > 0.001f || wcfg.rcs_y > 0.001f)
			&& local.shots_fired >= s.rcs_start_shot
			&& (aim_key_down || (s.rcs_standalone && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0));

		if (want_rcs) {
			const Vec2_t target_punch{
				local.aim_punch.x * wcfg.rcs_y,
				local.aim_punch.y * wcfg.rcs_x
			};

			if (!rcs_active) {
				rcs_applied = target_punch;
				rcs_active = true;
			}
			else if (std::isfinite(target_punch.x) && std::isfinite(target_punch.y)) {
				const float tau = std::clamp(s.rcs_smooth, 0.0f, 5.0f) * 0.05f;
				const float alpha = (tau <= 0.0001f) ? 1.0f : std::clamp(1.0f - std::exp(-dt / tau), 0.0f, 1.0f);
				const float delta_pitch = (target_punch.x - rcs_applied.x) * alpha;
				const float delta_yaw = (target_punch.y - rcs_applied.y) * alpha;
				rcs_applied.x += delta_pitch;
				rcs_applied.y += delta_yaw;

				const float deg_per_count = std::max(0.001f, s.rcs_sensitivity * kMYaw);
				rcs_step_x = (delta_yaw * 2.0f) / deg_per_count;
				rcs_step_y = (-delta_pitch * 2.0f) / deg_per_count;
			}
		}
		else {
			reset_rcs();
		}

		float aim_step_x = 0.0f;
		float aim_step_y = 0.0f;
		bool aim_can_run = aim_key_down;

		if (aim_can_run && s.flash_check && local.flashed)
			aim_can_run = false;
		if (aim_can_run && s.sniper_scoped_only && is_sniper && !local.scoped)
			aim_can_run = false;
		if (aim_can_run && s.jump_check && !on_ground)
			aim_can_run = false;

		if (aim_can_run) {
			RECT client_rect{};
			if (GetClientRect(game_hwnd, &client_rect)) {
				const float screen_w = static_cast<float>(client_rect.right - client_rect.left);
				const float screen_h = static_cast<float>(client_rect.bottom - client_rect.top);
				const Vec2_t screen_size{ screen_w, screen_h };
				const Vec2_t screen_center{ screen_w * 0.5f, screen_h * 0.5f };
				const float fov_radius = GetFovPixelRadius(screen_size, wcfg.fov);

				const bool use_bvh_exposed = s.exposed_bones_only && VisCheckManager::IsReady();
				const Vec3_t eye_pos = local.has_bones
					? local.bone_list[bone_index::head].pos
					: local.pos + Vec3_t(0.0f, 0.0f, 64.0f);

				if (screen_w > 1.0f && screen_h > 1.0f && fov_radius > 0.5f) {
					auto get_player_aim_point = [&](const Player& p, Vec2_t& out_screen, float& out_dist) -> bool {
						if (!p.has_bones)
							return false;

						static constexpr int kNearestBones[] = {
							bone_index::head,
							bone_index::neck,
							bone_index::chest,
							bone_index::spine_2
						};

						if (wcfg.bone == 3) {
							float best_d = fov_radius;
							bool found = false;
							for (int b_idx : kNearestBones) {
								if (static_cast<size_t>(b_idx) >= p.bone_list.size())
									continue;
								const Vec3_t world_pos = ApplyVelocityComp(p.bone_list[b_idx].pos, p, local, s.velocity_comp);
								if (use_bvh_exposed && !VisCheckManager::IsVisible(eye_pos, world_pos))
									continue;
								Vec2_t projected{};
								if (!matrix.wts(world_pos, screen_size, projected))
									continue;
								const float d = std::hypot(projected.x - screen_center.x, projected.y - screen_center.y);
								if (d < best_d) {
									best_d = d;
									out_screen = projected;
									out_dist = d;
									found = true;
								}
							}
							return found;
						}

						int target_bone_id = bone_index::head;
						if (wcfg.bone == 1)
							target_bone_id = bone_index::neck;
						else if (wcfg.bone == 2)
							target_bone_id = bone_index::chest;

						if (static_cast<size_t>(target_bone_id) >= p.bone_list.size())
							return false;

						const Vec3_t world_pos = ApplyVelocityComp(p.bone_list[target_bone_id].pos, p, local, s.velocity_comp);
						if (use_bvh_exposed && !VisCheckManager::IsVisible(eye_pos, world_pos))
							return false;

						Vec2_t projected{};
						if (!matrix.wts(world_pos, screen_size, projected))
							return false;

						const float d = std::hypot(projected.x - screen_center.x, projected.y - screen_center.y);
						if (d >= fov_radius)
							return false;

						out_screen = projected;
						out_dist = d;
						return true;
					};

					int best_index = -1;
					float best_dist = fov_radius;
					Vec2_t best_screen{};

					for (const auto& player : players) {
						if (!player.alive || player.localplayer || player.health <= 0)
							continue;
						if (!s.target_team && player.team == local.team)
							continue;
						if (s.visible_only && !player.spotted)
							continue;

						Vec2_t cand_screen{};
						float cand_dist = 0.0f;
						if (!get_player_aim_point(player, cand_screen, cand_dist))
							continue;

						if (player.index == locked_player_index) {
							best_index = player.index;
							best_dist = cand_dist;
							best_screen = cand_screen;
							break;
						}

						if (cand_dist < best_dist) {
							best_dist = cand_dist;
							best_index = player.index;
							best_screen = cand_screen;
						}
					}

					if (best_index == -1) {
						if (was_target_active) {
							last_target_lost_at = tick_start;
							was_target_active = false;
						}
						locked_player_index = -1;
						aim_vel = {};
						filtered_vel = {};
						filter_ready = false;
					}
					else {
						bool switch_blocked = false;
						if (best_index != locked_player_index) {
							if (!was_target_active && last_target_lost_at.time_since_epoch().count() > 0) {
								const auto since_lost = std::chrono::duration_cast<std::chrono::milliseconds>(tick_start - last_target_lost_at).count();
								if (since_lost < s.switch_delay)
									switch_blocked = true;
							}
							if (!switch_blocked) {
								locked_player_index = best_index;
								target_acquired_at = tick_start;
								aim_vel = {};
								filtered_vel = {};
								filter_ready = false;

								if (s.aim_error_px > 0.01f) {
									std::uniform_real_distribution<float> err_dist(-s.aim_error_px, s.aim_error_px);
									fixed_offset = { err_dist(rng), err_dist(rng) };
								}
								else {
									fixed_offset = {};
								}

								curve_bias = {};
								if (s.curve > 0.001f) {
									const float ex = best_screen.x - screen_center.x;
									const float ey = best_screen.y - screen_center.y;
									const float el = std::hypot(ex, ey);
									if (el > 1.0f) {
										const float nx = -ey / el;
										const float ny = ex / el;
										std::uniform_real_distribution<float> cd(-1.0f, 1.0f);
										const float mag = std::min(el * 0.18f, 35.0f) * s.curve * (0.25f + 0.75f * std::fabs(cd(rng)));
										const float sign = (cd(rng) >= 0.0f) ? 1.0f : -1.0f;
										curve_bias = { nx * mag * sign, ny * mag * sign };
									}
								}
							}
						}

						if (!switch_blocked) {
							was_target_active = true;
							const auto since_acquired = std::chrono::duration_cast<std::chrono::milliseconds>(tick_start - target_acquired_at).count();
							if (since_acquired >= s.reaction_delay) {
								const float t_sec = std::chrono::duration<float>(tick_start.time_since_epoch()).count();
								const Vec2_t tremor = ComputeOrganicTremor(t_sec, s.jitter * 3.0f);
								const float bias_decay = std::exp(-3.0f * dt);
								curve_bias.x *= bias_decay;
								curve_bias.y *= bias_decay;

								const Vec2_t err_target{
									best_screen.x + fixed_offset.x + tremor.x + curve_bias.x,
									best_screen.y + fixed_offset.y + tremor.y + curve_bias.y
								};

								const bool was_ready = filter_ready;
								if (!filter_ready) {
									filtered_target = err_target;
									filter_ready = true;
								}
								else {
									const float a_f = std::clamp(25.0f * dt, 0.0f, 1.0f);
									filtered_target.x += (err_target.x - filtered_target.x) * a_f;
									filtered_target.y += (err_target.y - filtered_target.y) * a_f;
								}

								if (was_ready && dt > 0.0001f) {
									const Vec2_t inst{
										(filtered_target.x - prev_filtered_target.x) / dt,
										(filtered_target.y - prev_filtered_target.y) / dt
									};
									const float a_v = std::clamp(18.0f * dt, 0.0f, 1.0f);
									filtered_vel.x += (inst.x - filtered_vel.x) * a_v;
									filtered_vel.y += (inst.y - filtered_vel.y) * a_v;
								}
								else {
									filtered_vel = {};
								}
								prev_filtered_target = filtered_target;

								const float omega = 60.0f / std::max(wcfg.smooth, 1.0f);
								const float zeta = std::clamp(1.0f - s.overshoot * 0.30f, 0.70f, 1.0f);

								Vec2_t lead{
									filtered_vel.x * (1.0f / omega) * 0.4f,
									filtered_vel.y * (1.0f / omega) * 0.4f
								};
								const float lead_len = std::hypot(lead.x, lead.y);
								if (lead_len > 50.0f) {
									const float k = 50.0f / lead_len;
									lead.x *= k;
									lead.y *= k;
								}

								const float dx = (filtered_target.x + lead.x) - screen_center.x;
								const float dy = (filtered_target.y + lead.y) - screen_center.y;
								const float dist = std::hypot(dx, dy);
								const bool static_aim = (std::fabs(filtered_vel.x) + std::fabs(filtered_vel.y)) < 3.0f;

								if (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dist)) {
									if (wcfg.deadzone > 0.0f && dist <= wcfg.deadzone && static_aim) {
										const float decay = std::exp(-12.0f * dt);
										aim_vel.x *= decay;
										aim_vel.y *= decay;
									}
									else {
										const float w2 = omega * omega;
										const float damp = 2.0f * zeta * omega;
										aim_vel.x += (w2 * dx - damp * aim_vel.x) * dt;
										aim_vel.y += (w2 * dy - damp * aim_vel.y) * dt;

										aim_step_x = aim_vel.x * dt;
										aim_step_y = aim_vel.y * dt;

										const float mv_len = std::hypot(aim_step_x, aim_step_y);
										if (mv_len > 80.0f) {
											const float k = 80.0f / mv_len;
											aim_step_x *= k;
											aim_step_y *= k;
										}
									}
								}
							}
						}
					}
				}
			}
		}
		else {
			locked_player_index = -1;
			was_target_active = false;
			aim_vel = {};
			filtered_vel = {};
			filter_ready = false;
		}

		const float total_x = aim_step_x + rcs_step_x;
		const float total_y = aim_step_y + rcs_step_y;

		if (std::isfinite(total_x) && std::isfinite(total_y) && (total_x != 0.0f || total_y != 0.0f)) {
			residual_x += total_x;
			residual_y += total_y;

			const int move_x = std::clamp(static_cast<int>(std::lroundf(residual_x)), -127, 127);
			const int move_y = std::clamp(static_cast<int>(std::lroundf(residual_y)), -127, 127);

			residual_x -= static_cast<float>(move_x);
			residual_y -= static_cast<float>(move_y);

			SendRelativeMouse(move_x, move_y);
		}
		else if (!aim_can_run && !want_rcs) {
			residual_x = 0.0f;
			residual_y = 0.0f;
		}

		const int sleep_ms = bhop_key_down ? 1 : (2 + sleep_jitter_dist(rng));
		std::this_thread::sleep_until(tick_start + std::chrono::milliseconds(sleep_ms));
	}

	reset_trigger();
}
