#include "Aimbot.hpp"

#include "core/engine/Engine.hpp"
#include "core/engine/cache/Cache.hpp"
#include "core/engine/types/Weapons.hpp"
#include "core/offsets/Offsets.hpp"
#include "gui/renderer/Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace {
	constexpr float kPi = 3.14159265358979323846f;
	constexpr float kCs2Fov = 90.0f;
	constexpr float kMYaw = 0.022f;
	constexpr uint32_t kFlagOnGround = 1u << 0;

	struct AimSettingsSnapshot {
		bool master_enabled = false;
		bool aim_enabled = false;
		int aim_key = 0x01;
		cfg::aimbot::WeaponCategoryConfig categories[cfg::aimbot::CAT_COUNT]{};

		float curve = 0.25f;
		float jitter = 0.15f;
		int reaction_delay = 35;
		int switch_delay = 200;

		bool rcs_enabled = true;
		bool rcs_standalone = true;
		float rcs_sensitivity = 2.0f;
		int rcs_start_shot = 2;

		bool visible_only = true;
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
		s.reaction_delay = cfg::aimbot::reaction_delay;
		s.switch_delay = cfg::aimbot::switch_delay;

		s.rcs_enabled = cfg::aimbot::rcs_enabled;
		s.rcs_standalone = cfg::aimbot::rcs_standalone;
		s.rcs_sensitivity = cfg::aimbot::rcs_sensitivity;
		s.rcs_start_shot = cfg::aimbot::rcs_start_shot;

		s.visible_only = cfg::aimbot::visible_only;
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
		return s;
	}
}

void Aimbot::Init() {
	auto& inst = GetInstance();
	if (inst.worker.joinable())
		return;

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
	SendInput(1, &input, sizeof(INPUT));
}

void Aimbot::SendLeftClick(bool down) {
	INPUT input{};
	input.type = INPUT_MOUSE;
	input.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
	SendInput(1, &input, sizeof(INPUT));
}

void Aimbot::Thread(std::stop_token stop) {
	using clock = std::chrono::steady_clock;

	std::mt19937 rng(std::random_device{}());
	std::normal_distribution<float> jitter_dist(0.0f, 1.0f);
	std::uniform_int_distribution<int> sleep_jitter_dist(0, 2);

	int locked_player_index = -1;
	clock::time_point target_acquired_at{};
	clock::time_point last_target_lost_at{};
	bool was_target_active = false;

	float residual_x = 0.0f;
	float residual_y = 0.0f;

	Vec3_t prev_punch{};
	bool rcs_active = false;

	bool trig_pending = false;
	bool trig_holding = false;
	clock::time_point trig_fire_at{};
	clock::time_point trig_release_at{};
	clock::time_point trig_cooldown_until{};

	auto reset_aim = [&]() {
		locked_player_index = -1;
		was_target_active = false;
		residual_x = 0.0f;
		residual_y = 0.0f;
	};

	auto reset_rcs = [&]() {
		prev_punch = {};
		rcs_active = false;
	};

	auto reset_trigger = [&]() {
		if (trig_holding) {
			SendLeftClick(false);
			trig_holding = false;
		}
		trig_pending = false;
	};

	while (!stop.stop_requested()) {
		const auto tick_start = clock::now();
		const auto s = CopyAimSettings();

		if (trig_holding && tick_start >= trig_release_at) {
			SendLeftClick(false);
			trig_holding = false;
			trig_cooldown_until = tick_start + std::chrono::milliseconds(40 + sleep_jitter_dist(rng) * 15);
		}

		const bool any_feature_on = s.master_enabled && (s.aim_enabled || s.trig_enabled);
		if (!any_feature_on || Renderer::IsOpen()) {
			reset_aim();
			reset_rcs();
			reset_trigger();
			std::this_thread::sleep_for(10ms);
			continue;
		}

		auto proc = Engine::GetProcess();
		HWND game_hwnd = proc ? proc->hwnd_ : nullptr;
		if (!game_hwnd || !IsWindow(game_hwnd) || GetForegroundWindow() != game_hwnd) {
			reset_aim();
			reset_rcs();
			reset_trigger();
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

		if (!aim_key_down && !trig_key_down && !rcs_maybe_needed) {
			reset_aim();
			reset_rcs();
			trig_pending = false;
			std::this_thread::sleep_for(4ms);
			continue;
		}

		auto snapshot = Cache::CopySnapshot();
		const auto& local = snapshot.local;
		const auto& players = snapshot.players;
		auto matrix = snapshot.game.view_matrix;

		if (local.index == -1 || !local.alive || !IsValidWeapon(local.weapon.item_index) || local.is_reloading || local.ammo == 0) {
			reset_aim();
			reset_rcs();
			reset_trigger();
			std::this_thread::sleep_for(5ms);
			continue;
		}

		const auto cat = GetWeaponCategory(local.weapon.item_index);
		const auto& wcfg = s.categories[cat];
		const bool is_sniper = IsSniper(local.weapon.item_index);
		const bool on_ground = (local.flags & kFlagOnGround) != 0;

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
			const Vec3_t cur_punch = local.aim_punch;
			if (!rcs_active) {
				prev_punch = cur_punch;
				rcs_active = true;
			}
			else {
				const float delta_pitch = cur_punch.x - prev_punch.x;
				const float delta_yaw = cur_punch.y - prev_punch.y;
				prev_punch = cur_punch;

				const float deg_per_count = std::max(0.001f, s.rcs_sensitivity * kMYaw);

				if (std::isfinite(delta_pitch) && std::isfinite(delta_yaw)) {
					rcs_step_x = (delta_yaw * 2.0f * wcfg.rcs_x) / deg_per_count;
					rcs_step_y = (-delta_pitch * 2.0f * wcfg.rcs_y) / deg_per_count;
				}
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
								Vec2_t projected{};
								if (!matrix.wts(p.bone_list[b_idx].pos, screen_size, projected))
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

						Vec2_t projected{};
						if (!matrix.wts(p.bone_list[target_bone_id].pos, screen_size, projected))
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
							}
						}

						if (!switch_blocked) {
							was_target_active = true;
							const auto since_acquired = std::chrono::duration_cast<std::chrono::milliseconds>(tick_start - target_acquired_at).count();
							if (since_acquired >= s.reaction_delay) {
								const float dx = best_screen.x - screen_center.x;
								const float dy = best_screen.y - screen_center.y;
								const float dist = std::hypot(dx, dy);

								if (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dist) && dist > wcfg.deadzone) {
									const float base_smooth = std::max(1.0f, wcfg.smooth);
									const float t = std::clamp(dist / fov_radius, 0.0f, 1.0f);
									const float adaptive_smooth = base_smooth * (1.0f + (1.0f - t) * 0.45f);

									aim_step_x = dx / adaptive_smooth;
									aim_step_y = dy / adaptive_smooth;

									if (s.curve > 0.001f && dist > 1.0f) {
										const float step_len = std::hypot(aim_step_x, aim_step_y);
										const float nx = -dy / dist;
										const float ny = dx / dist;
										const float arc_strength = s.curve * 0.35f * t * step_len;
										aim_step_x += nx * arc_strength;
										aim_step_y += ny * arc_strength;
									}

									if (s.jitter > 0.001f) {
										const float step_len = std::hypot(aim_step_x, aim_step_y);
										const float sigma = s.jitter * std::clamp(step_len * 0.18f, 0.05f, 0.75f);
										aim_step_x += jitter_dist(rng) * sigma;
										aim_step_y += jitter_dist(rng) * sigma;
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
		}

		const float total_x = aim_step_x + rcs_step_x;
		const float total_y = aim_step_y + rcs_step_y;

		if (std::isfinite(total_x) && std::isfinite(total_y) && (total_x != 0.0f || total_y != 0.0f)) {
			residual_x += total_x;
			residual_y += total_y;

			const int move_x = std::clamp(static_cast<int>(std::trunc(residual_x)), -127, 127);
			const int move_y = std::clamp(static_cast<int>(std::trunc(residual_y)), -127, 127);

			residual_x -= static_cast<float>(move_x);
			residual_y -= static_cast<float>(move_y);

			SendRelativeMouse(move_x, move_y);
		}
		else if (!aim_can_run && !want_rcs) {
			residual_x = 0.0f;
			residual_y = 0.0f;
		}

		const int sleep_ms = 5 + sleep_jitter_dist(rng);
		std::this_thread::sleep_until(tick_start + std::chrono::milliseconds(sleep_ms));
	}

	reset_trigger();
}
