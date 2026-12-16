#pragma once

#include "keycodes.hpp"

#include <array>
#include <cstdint>

namespace aworld {

struct InputState {
	bool left{ false };
	bool right{ false };
	bool up{ false };
	bool down{ false };
	bool jump{ false };
	bool sprint{ false };
	bool action{ false };
	bool kick{ false };
	bool interact{ false };

	bool prevJump{ false };
	bool prevAction{ false };
	bool prevKick{ false };
	bool prevInteract{ false };

	bool jumpPressed{ false };
	bool actionJustPressed{ false };
	bool actionJustReleased{ false };
	bool kickPressed{ false };
	bool interactPressed{ false };

	float actionHoldTime{ 0.0f };
	float lastReleasedHoldTime{ 0.0f };

	void updateFromKeyTable(const std::array<bool, 512>& keys, float dt) {
		auto downKey = [&](uint32_t code) -> bool {
			return code < keys.size() && keys[code];
		};

		left     = downKey(KEY_A) || downKey(KEY_LEFT);
		right    = downKey(KEY_D) || downKey(KEY_RIGHT);
		up       = downKey(KEY_W) || downKey(KEY_UP);
		down     = downKey(KEY_S) || downKey(KEY_DOWN);
		jump     = downKey(KEY_SPACE) || downKey(KEY_W) || downKey(KEY_UP);
		sprint   = downKey(KEY_SHIFT);
		action   = downKey(KEY_J) || downKey(KEY_Z) || downKey(KEY_CTRL);
		kick     = downKey(KEY_K) || downKey(KEY_X);
		interact = downKey(KEY_E) || downKey(KEY_ENTER);

		jumpPressed       = jump && !prevJump;
		actionJustPressed = action && !prevAction;
		actionJustReleased = !action && prevAction;
		kickPressed       = kick && !prevKick;
		interactPressed   = interact && !prevInteract;

		if (actionJustPressed) {
			actionHoldTime = 0.0f;
		}
		if (action) {
			actionHoldTime += dt;
		}
		if (actionJustReleased) {
			lastReleasedHoldTime = actionHoldTime;
			actionHoldTime = 0.0f;
		}

		prevJump = jump;
		prevAction = action;
		prevKick = kick;
		prevInteract = interact;
	}
};

} // namespace aworld
