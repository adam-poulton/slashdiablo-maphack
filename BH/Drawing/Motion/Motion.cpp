#include "Motion.h"

using namespace Drawing;

namespace {
	bool motionOn = true;
}

bool Motion::IsOn() {
	return motionOn;
}

void Motion::SetOn(bool on) {
	motionOn = on;
}

int Tween::Toward(int target) {
	const DWORD now = GetTickCount();
	if (!placed || !Motion::IsOn()) {
		Jump(target);
		return target;
	}
	// Sent somewhere new while still on its way: it sets off again from
	// wherever it has got to.
	if (target != to) {
		from = Motion::Eased(from, to, (int)(now - started));
		to = target;
		started = now;
	}
	return Motion::Eased(from, to, (int)(now - started));
}

int Tween::Follow(int target) {
	const int elapsed = (int)(GetTickCount() - started);
	if (!placed || !Motion::IsOn() || elapsed >= Motion::Duration) {
		Jump(target);
		return target;
	}
	to = target;
	return Motion::Eased(from, to, elapsed);
}

void Tween::Jump(int target) {
	from = to = target;
	started = GetTickCount() - Motion::Duration;
	placed = true;
}
