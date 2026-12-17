#pragma once

struct view_matrix_t {
    float* operator[ ](int index) {
        return matrix[index];
    }
    const float* operator[ ](int index) const {
        return matrix[index];
    }

    float matrix[4][4];

	bool wts(const Vec3_t& pos, const Vec2_t& screen, Vec2_t& out, bool check_bounds = true) const {
		const float sight_x = screen.x * 0.5f;
		const float sight_y = screen.y * 0.5f;

		const float view = matrix[3][0] * pos.x + matrix[3][1] * pos.y + matrix[3][2] * pos.z + matrix[3][3];
		if (view <= 0.01f)
			return false;

		const float inv_view = 1.0f / view;
		out.x = sight_x + (matrix[0][0] * pos.x + matrix[0][1] * pos.y + matrix[0][2] * pos.z + matrix[0][3]) * inv_view * sight_x;
		out.y = sight_y - (matrix[1][0] * pos.x + matrix[1][1] * pos.y + matrix[1][2] * pos.z + matrix[1][3]) * inv_view * sight_y;

		if (check_bounds && (out.x < 0.0f || out.x > screen.x || out.y < 0.0f || out.y > screen.y))
			return false;

		return true;
	}
};
