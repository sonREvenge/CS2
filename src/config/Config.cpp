#include "Config.hpp"

bool Config::Read() {
	return GetInstance().ReadImpl();
}

bool Config::Write() {
	std::lock_guard lock(cfg::mutex);
	return GetInstance().WriteImpl();
}

bool Config::ReadImpl() {
	std::ifstream f("config.json");

	if (!f.good()) {
		LOGF(FATAL, "Configuration file does not exist, creating a new one");
		WriteImpl();
		return false;
	}

	json data;
	try {
		data = json::parse(f);
	}
	catch (const std::exception& e) {
		LOGF(WARNING, "Failed to parse configuration file: {}", e.what());
		return false;
	}

	if (data.empty())
		return false;

	try {

		cfg::enabled = data.value("enabled", true);

		cfg::esp::box = data["esp"].value("box", true);
		cfg::esp::box_style = std::clamp(data["esp"].value("box_style", 0), 0, 2);
		cfg::esp::box_filled = data["esp"].value("box_filled", false);
		cfg::esp::team = data["esp"].value("team", true);
		cfg::esp::armor = data["esp"].value("armor", true);
		cfg::esp::health = data["esp"].value("health", true);
		cfg::esp::spotted = data["esp"].value("spotted", false);
		cfg::esp::bomb = data["esp"].value("bomb", true);
		cfg::esp::bomb_color = JsonToColor(data["esp"], "bomb_color", { 1.f, 0.84f, 0.f, 1.f });
		cfg::esp::skeleton = data["esp"].value("skeleton", true);
		cfg::esp::head_tracker = data["esp"].value("head_tracker", true);
		cfg::esp::health_number = data["esp"].value("health_number", false);
		cfg::esp::offscreen_arrows = data["esp"].value("offscreen_arrows", false);
		cfg::esp::offscreen_radius = std::clamp(data["esp"].value("offscreen_radius", 180.0f), 60.0f, 450.0f);
		cfg::esp::tracers = data["esp"].value("tracers", false);
		cfg::esp::sound = data["esp"].value("sound", false);
		cfg::esp::sound_footsteps = data["esp"].value("sound_footsteps", true);
		cfg::esp::sound_gunfire = data["esp"].value("sound_gunfire", true);
		cfg::esp::sound_fade = std::clamp(data["esp"].value("sound_fade", 1.5f), 0.3f, 4.0f);
		cfg::esp::hit_markers = data["esp"].value("hit_markers", false);
		cfg::esp::hit_marker_fade = std::clamp(data["esp"].value("hit_marker_fade", 1.2f), 0.3f, 3.0f);

		cfg::esp::flags::name = data["esp"]["flags"].value("name", true);
		cfg::esp::flags::ping = data["esp"]["flags"].value("ping", false);
		cfg::esp::flags::money = data["esp"]["flags"].value("money", false);
		cfg::esp::flags::weapon = data["esp"]["flags"].value("weapon", false);
		cfg::esp::flags::ammo = data["esp"]["flags"].value("ammo", false);
		cfg::esp::flags::distance = data["esp"]["flags"].value("distance", false);
		cfg::esp::flags::reloading = data["esp"]["flags"].value("reloading", false);
		cfg::esp::flags::scoped = data["esp"]["flags"].value("scoped", false);
		cfg::esp::flags::defusing = data["esp"]["flags"].value("defusing", false);
		cfg::esp::flags::flashed = data["esp"]["flags"].value("flashed", false);
		cfg::esp::flags::has_c4 = data["esp"]["flags"].value("has_c4", false);

		const auto& col = data["esp"]["colors"];
		cfg::esp::colors::box_team = JsonToColor(col, "box_team", { 0.f, 1.f, 0.29f, 0.5f });
		cfg::esp::colors::box_enemy = JsonToColor(col, "box_enemy", { 1.f, 0.f, 0.f, 0.5f });
		cfg::esp::colors::box_enemy_visible = JsonToColor(col, "box_enemy_visible", { 0.2f, 1.f, 0.2f, 0.8f });

		cfg::esp::colors::skeleton_team = JsonToColor(col, "skeleton_team", { 0.f, 1.f, 0.f, 0.5f });
		cfg::esp::colors::skeleton_enemy = JsonToColor(col, "skeleton_enemy", { 1.f, 0.f, 0.f, 0.5f });
		cfg::esp::colors::skeleton_enemy_visible = JsonToColor(col, "skeleton_enemy_visible", { 0.2f, 1.f, 0.2f, 0.8f });
		cfg::esp::colors::offscreen_enemy = JsonToColor(col, "offscreen_enemy", { 1.f, 0.2f, 0.2f, 0.8f });

		cfg::esp::colors::tracker_team = JsonToColor(col, "tracker_team", { 1.f, 1.f, 1.f, 0.3f });
		cfg::esp::colors::tracker_enemy = JsonToColor(col, "tracker_enemy", { 1.f, 1.f, 1.f, 0.3f });

		cfg::esp::colors::tracer_team = JsonToColor(col, "tracer_team", { 0.f, 1.f, 0.f, 0.5f });
		cfg::esp::colors::tracer_enemy = JsonToColor(col, "tracer_enemy", { 1.f, 0.f, 0.f, 0.5f });
		cfg::esp::colors::hit_marker = JsonToColor(col, "hit_marker", { 1.f, 0.25f, 0.25f, 1.f });

		if (col.contains("sound") && col["sound"].is_object()) {
			const auto& scol = col["sound"];
			cfg::esp::colors::sound::footstep_enemy = JsonToColor(scol, "footstep_enemy", { 1.f, 0.65f, 0.1f, 0.85f });
			cfg::esp::colors::sound::gunfire_enemy = JsonToColor(scol, "gunfire_enemy", { 1.f, 0.25f, 0.15f, 0.9f });
			cfg::esp::colors::sound::reload_enemy = JsonToColor(scol, "reload_enemy", { 0.55f, 0.4f, 1.f, 0.85f });
		}

		const auto& fcol = data["esp"]["colors"]["flags"];

		cfg::esp::colors::flags::flashed_team = JsonToColor(fcol, "flashed_team", { 1.f, 1.f, 1.f, 0.5f });
		cfg::esp::colors::flags::flashed_enemy = JsonToColor(fcol, "flashed_enemy", { 1.f, 1.f, 1.f, 0.8f });

		cfg::esp::colors::flags::reloading_team = JsonToColor(fcol, "reloading_team", { 1.f, 1.f, 1.f, 0.5f });
		cfg::esp::colors::flags::reloading_enemy = JsonToColor(fcol, "reloading_enemy", { 1.f, 1.f, 1.f, 0.8f });

		cfg::esp::colors::flags::defusing_team = JsonToColor(fcol, "defusing_team", { 1.f, 1.f, 1.f, 0.5f });
		cfg::esp::colors::flags::defusing_enemy = JsonToColor(fcol, "defusing_enemy", { 1.f, 1.f, 1.f, 0.8f });

		cfg::esp::colors::flags::scoped_team = JsonToColor(fcol, "scoped_team", { 1.f, 1.f, 1.f, 0.5f });
		cfg::esp::colors::flags::scoped_enemy = JsonToColor(fcol, "scoped_enemy", { 1.f, 1.f, 1.f, 0.8f });

		cfg::esp::colors::flags::c4_team = JsonToColor(fcol, "c4_team", { 1.f, 0.84f, 0.f, 1.f });
		cfg::esp::colors::flags::c4_enemy = JsonToColor(fcol, "c4_enemy", { 1.f, 0.84f, 0.f, 1.f });

		cfg::world::spectators::enabled = data["world"]["spectators"].value("enabled", true);
		cfg::world::spectators::detailed = data["world"]["spectators"].value("detailed", false);
		cfg::world::spectators::self_only = data["world"]["spectators"].value("self_only", true);
		cfg::world::spectators::pos = JsonToVec2(data["world"]["spectators"], "pos", {10.f, 100.f});

		cfg::world::bomb::location = data["world"]["bomb"].value("location", true);
		cfg::world::bomb::timer = data["world"]["bomb"].value("timer", true);
		cfg::world::bomb::hud = data["world"]["bomb"].value("hud", false);
		cfg::world::bomb::pos = JsonToVec2(data["world"]["bomb"], "pos", { 10.f, 300.f });

		cfg::world::crosshair::enabled = data["world"]["crosshair"].value("enabled", false);
		cfg::world::crosshair::recoil = data["world"]["crosshair"].value("recoil", false);
		cfg::world::crosshair::recoil_color = JsonToColor(data["world"]["crosshair"], "recoil_color", { 1.f, 0.3f, 0.3f, 0.9f });

		if (data["world"].contains("bhop") && data["world"]["bhop"].is_object()) {
			const auto& bh = data["world"]["bhop"];
			cfg::world::bhop::enabled = bh.value("enabled", false);
			cfg::world::bhop::mode = std::clamp(bh.value("mode", 0), 0, 1);
			cfg::world::bhop::hit_chance = std::clamp(bh.value("hit_chance", 75), 10, 100);
			cfg::world::bhop::auto_strafe = bh.value("auto_strafe", false);
		}

		cfg::world::radar::enabled = data["world"]["radar"].value("enabled", true);
		cfg::world::radar::no_rotate = data["world"]["radar"].value("no_rotate", false);
		cfg::world::radar::range = data["world"]["radar"].value("range", 2000.f);
		cfg::world::radar::pos = JsonToVec2(data["world"]["radar"], "pos", { 10.f, 10.f });
		cfg::world::radar::size = JsonToVec2(data["world"]["radar"], "size", { 200.f, 200.f });

		cfg::world::velocity::enabled = data["world"]["velocity"].value("enabled", false);
		cfg::world::velocity::sample_rate = std::clamp(data["world"]["velocity"].value("sample_rate", 10), 1, 100);
		cfg::world::velocity::sample_length = std::clamp(data["world"]["velocity"].value("sample_length", 5.f), 1.f, 20.f);
		cfg::world::velocity::pos = JsonToVec2(data["world"]["velocity"], "pos", { 10.f, 400.f });
		cfg::world::velocity::size = JsonToVec2(data["world"]["velocity"], "size", { 400.f, 100.f });

		cfg::settings::watermark = data["utils"].value("watermark", true);
		cfg::settings::streamproof = data["utils"].value("streamproof", false);
		cfg::settings::vsync = data["utils"].value("vsync", true);
		cfg::settings::free_cpu = data["utils"].value("free_cpu", true);

		if (data.contains("aimbot") && data["aimbot"].is_object()) {
			const auto& aim = data["aimbot"];
			cfg::aimbot::enabled = aim.value("enabled", true);
			cfg::aimbot::key = aim.value("key", 0x01);
			cfg::aimbot::curve = std::clamp(aim.value("curve", 0.25f), 0.0f, 1.0f);
			cfg::aimbot::jitter = std::clamp(aim.value("jitter", 0.15f), 0.0f, 1.0f);
			cfg::aimbot::aim_error_px = std::clamp(aim.value("aim_error_px", 1.5f), 0.0f, 8.0f);
			cfg::aimbot::overshoot = std::clamp(aim.value("overshoot", 0.20f), 0.0f, 1.0f);
			cfg::aimbot::velocity_comp = std::clamp(aim.value("velocity_comp", 0.03f), 0.0f, 0.15f);
			cfg::aimbot::reaction_delay = std::clamp(aim.value("reaction_delay", 35), 0, 250);
			cfg::aimbot::switch_delay = std::clamp(aim.value("switch_delay", 200), 0, 600);

			cfg::aimbot::rcs_enabled = aim.value("rcs_enabled", true);
			cfg::aimbot::rcs_standalone = aim.value("rcs_standalone", true);
			cfg::aimbot::rcs_sensitivity = std::clamp(aim.value("rcs_sensitivity", 2.0f), 0.1f, 15.0f);
			cfg::aimbot::rcs_smooth = std::clamp(aim.value("rcs_smooth", 1.0f), 0.0f, 5.0f);
			cfg::aimbot::rcs_start_shot = std::clamp(aim.value("rcs_start_shot", 2), 1, 5);

			cfg::aimbot::visible_only = aim.value("visible_only", true);
			cfg::aimbot::exposed_bones_only = aim.value("exposed_bones_only", true);
			cfg::aimbot::flash_check = aim.value("flash_check", true);
			cfg::aimbot::sniper_scoped_only = aim.value("sniper_scoped_only", true);
			cfg::aimbot::jump_check = aim.value("jump_check", true);
			cfg::aimbot::team = aim.value("team", false);
			cfg::aimbot::draw_fov = aim.value("draw_fov", false);
			cfg::aimbot::fov_color = JsonToColor(aim, "fov_color", { 1.f, 1.f, 1.f, 0.25f });

			static constexpr const char* kCatKeys[cfg::aimbot::CAT_COUNT] = {
				"rifle", "pistol", "sniper", "smg", "shotgun"
			};
			if (aim.contains("categories") && aim["categories"].is_object()) {
				const auto& cats = aim["categories"];
				for (int i = 0; i < cfg::aimbot::CAT_COUNT; ++i) {
					if (!cats.contains(kCatKeys[i]) || !cats[kCatKeys[i]].is_object())
						continue;
					const auto& c = cats[kCatKeys[i]];
					auto& dst = cfg::aimbot::categories[i];
					dst.fov = std::clamp(c.value("fov", dst.fov), 0.5f, 20.0f);
					dst.smooth = std::clamp(c.value("smooth", dst.smooth), 1.0f, 35.0f);
					dst.deadzone = std::clamp(c.value("deadzone", dst.deadzone), 0.0f, 10.0f);
					dst.bone = std::clamp(c.value("bone", dst.bone), 0, 3);
					dst.rcs_x = std::clamp(c.value("rcs_x", dst.rcs_x), 0.0f, 1.0f);
					dst.rcs_y = std::clamp(c.value("rcs_y", dst.rcs_y), 0.0f, 1.0f);
				}
			}

			if (aim.contains("trigger") && aim["trigger"].is_object()) {
				const auto& trig = aim["trigger"];
				cfg::aimbot::trigger::enabled = trig.value("enabled", false);
				cfg::aimbot::trigger::key = trig.value("key", 0x05);
				cfg::aimbot::trigger::always_on = trig.value("always_on", false);
				cfg::aimbot::trigger::delay_min = std::clamp(trig.value("delay_min", 45), 0, 400);
				cfg::aimbot::trigger::delay_max = std::clamp(trig.value("delay_max", 95), cfg::aimbot::trigger::delay_min, 500);
				cfg::aimbot::trigger::hold_ms = std::clamp(trig.value("hold_ms", 30), 10, 120);
				cfg::aimbot::trigger::flash_check = trig.value("flash_check", true);
				cfg::aimbot::trigger::scoped_only = trig.value("scoped_only", false);
				cfg::aimbot::trigger::jump_check = trig.value("jump_check", true);
				cfg::aimbot::trigger::team = trig.value("team", false);
			}
		}
	}
	catch (const std::exception& e) {
		LOGF(WARNING, "Invalid configuration value: {}", e.what());
		return false;
	}

	LOGF(INFO, "Successfully parsed configuration");
	return true;
}

bool Config::WriteImpl() {
	std::ofstream f("config.json");

	json data;

	data["enabled"] = cfg::enabled;

	data["esp"]["box"] = cfg::esp::box;
	data["esp"]["box_style"] = cfg::esp::box_style;
	data["esp"]["box_filled"] = cfg::esp::box_filled;
	data["esp"]["team"] = cfg::esp::team;
	data["esp"]["armor"] = cfg::esp::armor;
	data["esp"]["health"] = cfg::esp::health;
	data["esp"]["health_number"] = cfg::esp::health_number;
	data["esp"]["skeleton"] = cfg::esp::skeleton;
	data["esp"]["head_tracker"] = cfg::esp::head_tracker;
	data["esp"]["offscreen_arrows"] = cfg::esp::offscreen_arrows;
	data["esp"]["offscreen_radius"] = cfg::esp::offscreen_radius;
	data["esp"]["spotted"] = cfg::esp::spotted;
	data["esp"]["bomb"] = cfg::esp::bomb;
	ColorToJson(data["esp"], "bomb_color", cfg::esp::bomb_color);
	data["esp"]["tracers"] = cfg::esp::tracers;
	data["esp"]["sound"] = cfg::esp::sound;
	data["esp"]["sound_footsteps"] = cfg::esp::sound_footsteps;
	data["esp"]["sound_gunfire"] = cfg::esp::sound_gunfire;
	data["esp"]["sound_fade"] = cfg::esp::sound_fade;
	data["esp"]["hit_markers"] = cfg::esp::hit_markers;
	data["esp"]["hit_marker_fade"] = cfg::esp::hit_marker_fade;

	data["esp"]["flags"]["name"] = cfg::esp::flags::name;
	data["esp"]["flags"]["ping"] = cfg::esp::flags::ping;
	data["esp"]["flags"]["money"] = cfg::esp::flags::money;
	data["esp"]["flags"]["scoped"] = cfg::esp::flags::scoped;
	data["esp"]["flags"]["weapon"] = cfg::esp::flags::weapon;
	data["esp"]["flags"]["ammo"] = cfg::esp::flags::ammo;
	data["esp"]["flags"]["distance"] = cfg::esp::flags::distance;
	data["esp"]["flags"]["reloading"] = cfg::esp::flags::reloading;
	data["esp"]["flags"]["flashed"] = cfg::esp::flags::flashed;
	data["esp"]["flags"]["defusing"] = cfg::esp::flags::defusing;
	data["esp"]["flags"]["has_c4"] = cfg::esp::flags::has_c4;

	data["world"]["spectators"]["enabled"] = cfg::world::spectators::enabled;
	data["world"]["spectators"]["detailed"] = cfg::world::spectators::detailed;
	data["world"]["spectators"]["self_only"] = cfg::world::spectators::self_only;
	Vec2ToJson(data["world"]["spectators"], "pos", cfg::world::spectators::pos);

	data["world"]["bomb"]["location"] = cfg::world::bomb::location;
	data["world"]["bomb"]["timer"] = cfg::world::bomb::timer;
	data["world"]["bomb"]["hud"] = cfg::world::bomb::hud;
	Vec2ToJson(data["world"]["bomb"], "pos", cfg::world::bomb::pos);

	data["world"]["crosshair"]["enabled"] = cfg::world::crosshair::enabled;
	data["world"]["crosshair"]["recoil"] = cfg::world::crosshair::recoil;
	ColorToJson(data["world"]["crosshair"], "recoil_color", cfg::world::crosshair::recoil_color);

	data["world"]["bhop"]["enabled"] = cfg::world::bhop::enabled;
	data["world"]["bhop"]["mode"] = cfg::world::bhop::mode;
	data["world"]["bhop"]["hit_chance"] = cfg::world::bhop::hit_chance;
	data["world"]["bhop"]["auto_strafe"] = cfg::world::bhop::auto_strafe;

	data["world"]["radar"]["enabled"] = cfg::world::radar::enabled;
	data["world"]["radar"]["no_rotate"] = cfg::world::radar::no_rotate;
	data["world"]["radar"]["range"] = cfg::world::radar::range;
	Vec2ToJson(data["world"]["radar"], "pos", cfg::world::radar::pos);
	Vec2ToJson(data["world"]["radar"], "size", cfg::world::radar::size);

	data["world"]["velocity"]["enabled"] = cfg::world::velocity::enabled;
	data["world"]["velocity"]["sample_rate"] = cfg::world::velocity::sample_rate;
	data["world"]["velocity"]["sample_length"] = cfg::world::velocity::sample_length;
	Vec2ToJson(data["world"]["velocity"], "pos", cfg::world::velocity::pos);
	Vec2ToJson(data["world"]["velocity"], "size", cfg::world::velocity::size);

	auto& col = data["esp"]["colors"];
	ColorToJson(col, "box_team", cfg::esp::colors::box_team);
	ColorToJson(col, "box_enemy", cfg::esp::colors::box_enemy);
	ColorToJson(col, "box_enemy_visible", cfg::esp::colors::box_enemy_visible);

	ColorToJson(col, "skeleton_team", cfg::esp::colors::skeleton_team);
	ColorToJson(col, "skeleton_enemy", cfg::esp::colors::skeleton_enemy);
	ColorToJson(col, "skeleton_enemy_visible", cfg::esp::colors::skeleton_enemy_visible);
	ColorToJson(col, "offscreen_enemy", cfg::esp::colors::offscreen_enemy);

	ColorToJson(col, "tracker_team", cfg::esp::colors::tracker_team);
	ColorToJson(col, "tracker_enemy", cfg::esp::colors::tracker_enemy);

	ColorToJson(col, "tracer_team", cfg::esp::colors::tracer_team);
	ColorToJson(col, "tracer_enemy", cfg::esp::colors::tracer_enemy);
	ColorToJson(col, "hit_marker", cfg::esp::colors::hit_marker);

	auto& scol = col["sound"];
	ColorToJson(scol, "footstep_enemy", cfg::esp::colors::sound::footstep_enemy);
	ColorToJson(scol, "gunfire_enemy", cfg::esp::colors::sound::gunfire_enemy);
	ColorToJson(scol, "reload_enemy", cfg::esp::colors::sound::reload_enemy);

	auto& fcol = col["flags"];

	ColorToJson(fcol, "flashed_team", cfg::esp::colors::flags::flashed_team);
	ColorToJson(fcol, "flashed_enemy", cfg::esp::colors::flags::flashed_enemy);

	ColorToJson(fcol, "reloading_team", cfg::esp::colors::flags::reloading_team);
	ColorToJson(fcol, "reloading_enemy", cfg::esp::colors::flags::reloading_enemy);

	ColorToJson(fcol, "defusing_team", cfg::esp::colors::flags::defusing_team);
	ColorToJson(fcol, "defusing_enemy", cfg::esp::colors::flags::defusing_enemy);

	ColorToJson(fcol, "scoped_team", cfg::esp::colors::flags::scoped_team);
	ColorToJson(fcol, "scoped_enemy", cfg::esp::colors::flags::scoped_enemy);

	ColorToJson(fcol, "c4_team", cfg::esp::colors::flags::c4_team);
	ColorToJson(fcol, "c4_enemy", cfg::esp::colors::flags::c4_enemy);

	data["utils"]["watermark"] = cfg::settings::watermark;
	data["utils"]["streamproof"] = cfg::settings::streamproof;
	data["utils"]["vsync"] = cfg::settings::vsync;
	data["utils"]["free_cpu"] = cfg::settings::free_cpu;

	data["aimbot"]["enabled"] = cfg::aimbot::enabled;
	data["aimbot"]["key"] = cfg::aimbot::key;
	data["aimbot"]["curve"] = cfg::aimbot::curve;
	data["aimbot"]["jitter"] = cfg::aimbot::jitter;
	data["aimbot"]["aim_error_px"] = cfg::aimbot::aim_error_px;
	data["aimbot"]["overshoot"] = cfg::aimbot::overshoot;
	data["aimbot"]["velocity_comp"] = cfg::aimbot::velocity_comp;
	data["aimbot"]["reaction_delay"] = cfg::aimbot::reaction_delay;
	data["aimbot"]["switch_delay"] = cfg::aimbot::switch_delay;
	data["aimbot"]["rcs_enabled"] = cfg::aimbot::rcs_enabled;
	data["aimbot"]["rcs_standalone"] = cfg::aimbot::rcs_standalone;
	data["aimbot"]["rcs_sensitivity"] = cfg::aimbot::rcs_sensitivity;
	data["aimbot"]["rcs_smooth"] = cfg::aimbot::rcs_smooth;
	data["aimbot"]["rcs_start_shot"] = cfg::aimbot::rcs_start_shot;
	data["aimbot"]["visible_only"] = cfg::aimbot::visible_only;
	data["aimbot"]["exposed_bones_only"] = cfg::aimbot::exposed_bones_only;
	data["aimbot"]["flash_check"] = cfg::aimbot::flash_check;
	data["aimbot"]["sniper_scoped_only"] = cfg::aimbot::sniper_scoped_only;
	data["aimbot"]["jump_check"] = cfg::aimbot::jump_check;
	data["aimbot"]["team"] = cfg::aimbot::team;
	data["aimbot"]["draw_fov"] = cfg::aimbot::draw_fov;
	ColorToJson(data["aimbot"], "fov_color", cfg::aimbot::fov_color);

	static constexpr const char* kCatKeys[cfg::aimbot::CAT_COUNT] = {
		"rifle", "pistol", "sniper", "smg", "shotgun"
	};
	for (int i = 0; i < cfg::aimbot::CAT_COUNT; ++i) {
		const auto& c = cfg::aimbot::categories[i];
		auto& j = data["aimbot"]["categories"][kCatKeys[i]];
		j["fov"] = c.fov;
		j["smooth"] = c.smooth;
		j["deadzone"] = c.deadzone;
		j["bone"] = c.bone;
		j["rcs_x"] = c.rcs_x;
		j["rcs_y"] = c.rcs_y;
	}

	data["aimbot"]["trigger"]["enabled"] = cfg::aimbot::trigger::enabled;
	data["aimbot"]["trigger"]["key"] = cfg::aimbot::trigger::key;
	data["aimbot"]["trigger"]["always_on"] = cfg::aimbot::trigger::always_on;
	data["aimbot"]["trigger"]["delay_min"] = cfg::aimbot::trigger::delay_min;
	data["aimbot"]["trigger"]["delay_max"] = cfg::aimbot::trigger::delay_max;
	data["aimbot"]["trigger"]["hold_ms"] = cfg::aimbot::trigger::hold_ms;
	data["aimbot"]["trigger"]["flash_check"] = cfg::aimbot::trigger::flash_check;
	data["aimbot"]["trigger"]["scoped_only"] = cfg::aimbot::trigger::scoped_only;
	data["aimbot"]["trigger"]["jump_check"] = cfg::aimbot::trigger::jump_check;
	data["aimbot"]["trigger"]["team"] = cfg::aimbot::trigger::team;

	f << std::setw(4) << data << std::endl;
	f.close();

	if (!f) {
		LOGF(WARNING, "Could not save config.json");
		return false;
	}
	LOGF(VERBOSE, "Saved config.json");

	return true;
}

color_t Config::JsonToColor(const json& parent, const std::string& key, const color_t& def) {
	if (!parent.contains(key) || !parent[key].is_array() || parent[key].size() != 4)
		return def;
	return color_t(
		parent[key][0].get<float>(),
		parent[key][1].get<float>(),
		parent[key][2].get<float>(),
		parent[key][3].get<float>()
	);
}

void Config::ColorToJson(json& parent, const std::string& key, const color_t& color) {
	parent[key] = { color.r, color.g, color.b, color.a };
}

Vec2_t Config::JsonToVec2(const json& parent, const std::string& key, const Vec2_t& def)
{
	if (!parent.contains(key) || !parent[key].is_array() || parent[key].size() != 2)
		return def;

	return Vec2_t{
		parent[key][0].get<float>(),
		parent[key][1].get<float>()
	};
}

void Config::Vec2ToJson(json& parent, const std::string& key, const Vec2_t& vec)
{
	parent[key] = { vec.x, vec.y };
}
