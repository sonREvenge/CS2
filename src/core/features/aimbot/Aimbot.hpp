#pragma once

class Aimbot {
public:
	~Aimbot() = default;
	Aimbot(const Aimbot&) = delete;
	Aimbot(Aimbot&&) = delete;
	Aimbot& operator=(const Aimbot&) = delete;
	Aimbot& operator=(Aimbot&&) = delete;

	static void Init();
	static void Stop();
	static float GetFovPixelRadius(const Vec2_t& screen_size, float fov_deg);
	static cfg::aimbot::WeaponCategory GetWeaponCategory(short item_index);
	static bool IsValidWeapon(short item_index);
	static bool IsSniper(short item_index);

private:
	Aimbot() = default;

	static Aimbot& GetInstance() {
		static Aimbot instance{};
		return instance;
	}

	void Thread(std::stop_token stop);
	static void SendRelativeMouse(int dx, int dy);
	static void SendLeftClick(bool down);

	std::jthread worker;
};
