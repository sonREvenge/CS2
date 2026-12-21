#pragma once

#include <mutex>

namespace cfg {
	inline std::mutex mutex;
	inline bool enabled = true;

	namespace esp {
		inline bool team = true;

		inline bool box = true;
		inline int box_style = 0;
		inline bool box_filled = false;
		inline bool armor = true;
		inline bool health = true;
		inline bool skeleton = true;
		inline bool head_tracker = true;
		inline bool health_number = false;
		inline bool offscreen_arrows = false;
		inline float offscreen_radius = 180.0f;

		inline bool spotted = false;
		inline bool bomb = true;
		inline color_t bomb_color{ 1.f, 0.84f, 0.f, 1.f };

		inline bool tracers = false;

		inline bool sound = false;
		inline bool sound_footsteps = true;
		inline bool sound_gunfire = true;
		inline float sound_fade = 1.5f;

		inline bool hit_markers = false;
		inline float hit_marker_fade = 1.2f;

		namespace flags {
			inline bool name = true;
			inline bool ping = true;
			inline bool weapon = false;
			inline bool ammo = false;
			inline bool distance = false;
			inline bool reloading = false;
			inline bool defusing = false;
			inline bool money = false;
			inline bool flashed = false;
			inline bool scoped = false;
			inline bool has_c4 = false;
		}

		namespace colors {
			inline color_t box_team{ 0.f, 1.f, 0.29f, 0.5f };
			inline color_t box_enemy{ 1.f, 0.f, 0.f, 0.5f };
			inline color_t box_enemy_visible{ 0.2f, 1.f, 0.2f, 0.8f };

			inline color_t skeleton_team{ 0.f, 1.f, 0.f, 0.5f };
			inline color_t skeleton_enemy{ 1.f, 0.f, 0.f, 0.5f };
			inline color_t skeleton_enemy_visible{ 0.2f, 1.f, 0.2f, 0.8f };

			inline color_t offscreen_enemy{ 1.f, 0.2f, 0.2f, 0.8f };

			inline color_t tracker_team{ 1.f, 1.f, 1.f, 0.3f };
			inline color_t tracker_enemy{ 1.f, 1.f, 1.f, 0.3f };

			inline color_t tracer_team{ 0.f, 1.f, 0.f, 0.5f };
			inline color_t tracer_enemy{ 1.f, 0.f, 0.f, 0.5f };

			inline color_t hit_marker{ 1.f, 0.25f, 0.25f, 1.f };

			namespace sound {
				inline color_t footstep_enemy{ 1.f, 0.65f, 0.1f, 0.85f };
				inline color_t gunfire_enemy{ 1.f, 0.25f, 0.15f, 0.9f };
				inline color_t reload_enemy{ 0.55f, 0.4f, 1.f, 0.85f };
			}

			namespace flags {
				inline color_t flashed_team{ 1.f, 1.f, 1.f, 0.5f };
				inline color_t flashed_enemy{ 1.f, 1.f, 1.f, 0.8f };

				inline color_t reloading_team{ 1.f, 1.f, 1.f, 0.5f };
				inline color_t reloading_enemy{ 1.f, 1.f, 1.f, 0.8f };

				inline color_t defusing_team{ 1.f, 1.f, 1.f, 0.5f };
				inline color_t defusing_enemy{ 1.f, 1.f, 1.f, 0.8f };

				inline color_t scoped_team{ 1.f, 1.f, 1.f, 0.5f };
				inline color_t scoped_enemy{ 1.f, 1.f, 1.f, 0.8f };

				inline color_t c4_team{ 1.f, 0.84f, 0.f, 1.f };
				inline color_t c4_enemy{ 1.f, 0.84f, 0.f, 1.f };
			}

		}

	}

	namespace world {
		namespace spectators {
			inline bool enabled = false;

			inline bool detailed = false;
			inline bool self_only = true;

			inline Vec2_t pos{ 10.f, 100.f };
		}

		namespace bomb {
			inline bool location = true;
			inline bool timer = true;
			inline bool hud = false;
			inline Vec2_t pos{ 10.f, 300.f };
		}

		namespace crosshair {
			inline bool enabled = false;
			inline bool recoil = false;
			inline color_t recoil_color{ 1.f, 0.3f, 0.3f, 0.9f };
		}

		namespace bhop {
			inline bool enabled = false;
			inline int mode = 0;
			inline int hit_chance = 75;
			inline bool auto_strafe = false;
		}

		namespace radar {
			inline bool enabled = true;
			inline bool no_rotate = false;
			inline float range = 2000.f;
			inline Vec2_t pos{ 10.f, 10.f };
			inline Vec2_t size{ 200.f, 200.f };
		}

		namespace velocity {
			inline bool enabled = false;
			inline int sample_rate = 35;
			inline float sample_length = 5.f;

			inline Vec2_t size{ 400.f, 100.f };
			inline Vec2_t pos{ 10.f, 400.f };
		}
	}

	namespace settings {
		inline bool watermark = true;
		inline bool streamproof = false;
		inline bool vsync = false;
		inline bool free_cpu = true;
	}

	namespace aimbot {
		struct WeaponCategoryConfig {
			float fov = 3.5f;
			float smooth = 8.0f;
			float deadzone = 2.0f;
			int bone = 3;
			float rcs_x = 0.85f;
			float rcs_y = 0.85f;
		};

		enum WeaponCategory : int {
			CAT_RIFLE = 0,
			CAT_PISTOL = 1,
			CAT_SNIPER = 2,
			CAT_SMG = 3,
			CAT_SHOTGUN = 4,
			CAT_COUNT = 5
		};

		inline bool enabled = true;
		inline int key = 0x01;

		inline WeaponCategoryConfig categories[CAT_COUNT] = {

			{ 3.5f,  8.5f, 2.0f, 3, 0.85f, 0.85f },

			{ 3.0f,  7.0f, 1.5f, 0, 0.30f, 0.35f },

			{ 2.5f,  5.0f, 1.0f, 2, 0.00f, 0.00f },

			{ 4.5f,  9.5f, 2.5f, 3, 0.70f, 0.75f },

			{ 5.5f, 10.0f, 3.0f, 2, 0.00f, 0.00f },
		};

		inline float curve = 0.25f;
		inline float jitter = 0.15f;
		inline float aim_error_px = 1.5f;
		inline float overshoot = 0.20f;
		inline float velocity_comp = 0.03f;
		inline int reaction_delay = 35;
		inline int switch_delay = 200;

		inline bool rcs_enabled = true;
		inline bool rcs_standalone = true;
		inline float rcs_sensitivity = 2.0f;
		inline float rcs_smooth = 1.0f;
		inline int rcs_start_shot = 2;

		inline bool visible_only = true;
		inline bool exposed_bones_only = true;
		inline bool flash_check = true;
		inline bool sniper_scoped_only = true;
		inline bool jump_check = true;
		inline bool team = false;

		inline bool draw_fov = false;
		inline color_t fov_color{ 1.f, 1.f, 1.f, 0.25f };

		namespace trigger {
			inline bool enabled = false;
			inline int key = 0x05;
			inline bool always_on = false;
			inline int delay_min = 45;
			inline int delay_max = 95;
			inline int hold_ms = 30;
			inline bool flash_check = true;
			inline bool scoped_only = false;
			inline bool jump_check = true;
			inline bool team = false;
		}
	}

	namespace dev {
		inline bool console = true;
		inline int open_menu_key = false;
		inline int cache_refresh_rate = 5;
		inline bool force_show_flags = false;
	}
}
