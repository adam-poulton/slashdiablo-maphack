#include "CastHold.h"
#include <algorithm>

namespace CastHold {

namespace {
	const int kFirstSkillFunction = 14;		// Skill 1
	const int kNinthSkillFunction = 46;		// Skill 9
	const int kSkillsBeforeExpansion = 8;

	// The game's own numbers for the mouse in a key binding.
	const unsigned int kMiddleButton = 0x100;
	const unsigned int kFourthButton = 0x101;
	const unsigned int kFifthButton = 0x102;

	// VK_MBUTTON, VK_XBUTTON1 and VK_XBUTTON2.
	const int kVkMiddle = 0x04;
	const int kVkFourth = 0x05;
	const int kVkFifth = 0x06;

	const unsigned int kRightPanel = 1;
	const unsigned int kLeftPanel = 2;

	// The height of the control bar, which a side panel stops above.
	const int kControlBarHeight = 47;
}

int KeyFunction(int slot) {
	if (slot < 0 || slot >= SLOTS)
		return -1;
	if (slot < kSkillsBeforeExpansion)
		return kFirstSkillFunction + slot;
	return kNinthSkillFunction + (slot - kSkillsBeforeExpansion);
}

int VirtualKey(unsigned int boundKey) {
	if (boundKey == kMiddleButton)
		return kVkMiddle;
	if (boundKey == kFourthButton)
		return kVkFourth;
	if (boundKey == kFifthButton)
		return kVkFifth;
	if (boundKey == 0 || boundKey > 0xFF)
		return 0;
	return (int)boundKey;
}

bool OnPanel(unsigned int panels, int x, int y, int screenWidth, int screenHeight) {
	if ((panels & (kLeftPanel | kRightPanel)) == (kLeftPanel | kRightPanel))
		return true;
	if (y <= 0 || y >= screenHeight - kControlBarHeight)
		return false;

	const int middle = screenWidth / 2;
	if (panels & kLeftPanel)
		return x > 0 && x < middle;
	if (panels & kRightPanel)
		return x > middle && x < screenWidth;
	return false;
}

bool CanBegin(unsigned int mode) {
	return mode == 1 || mode == 2 || mode == 3 || mode == 5 || mode == 6;
}

Hold::Hold() : pressed(-1), waiting(-1), resuming(false), owed(false) {}

bool Hold::Held(int slot) const {
	return std::find(held.begin(), held.end(), slot) != held.end();
}

void Hold::LetGo(int slot) {
	held.erase(std::remove(held.begin(), held.end(), slot), held.end());
}

void Hold::Resume() {
	waiting = held.empty() ? -1 : held.back();
	resuming = waiting >= 0;
	owed = false;
}

void Hold::Begin(int slot) {
	if (slot < 0 || slot >= SLOTS)
		return;
	LetGo(slot);
	owed = !held.empty();
	held.push_back(slot);
	waiting = slot;
	resuming = false;
}

void Hold::Reset() {
	held.clear();
	pressed = -1;
	waiting = -1;
	resuming = false;
	owed = false;
}

void Hold::KeysDown(unsigned int slots) {
	held.erase(std::remove_if(held.begin(), held.end(),
		[slots](int slot) { return !(slots & (1u << slot)); }), held.end());
	if (resuming && !Held(waiting))
		Resume();
}

Click Hold::Step(bool canKeep, bool canPress, bool canBegin) {
	if (pressed >= 0) {
		if (waiting < 0) {
			if (!canKeep) {
				held.clear();
			} else if (owed || Held(pressed)) {
				owed = owed && !canBegin;
				return Keep;
			}
			Resume();
		}
		pressed = -1;
		return Release;
	}

	if (waiting < 0)
		return Nothing;

	if (!canPress) {
		LetGo(waiting);
		Resume();
		return Nothing;
	}
	pressed = waiting;
	waiting = -1;
	resuming = false;
	owed = owed && !canBegin;
	return Press;
}

LeftButton::LeftButton() : held(false), cast(false) {}

bool LeftButton::Step(bool down, bool onUnit, bool standStill) {
	if (!down) {
		held = false;
		cast = false;
		return false;
	}
	if (!held) {
		held = true;
		cast = onUnit;
	}
	return cast || standStill;
}

Nearest::Nearest(int x, int y, int range) :
	x(x), y(y), best((long long)range * range + 1) {}

bool Nearest::Offer(int px, int py) {
	const long long dx = (long long)px - x;
	const long long dy = (long long)py - y;
	const long long distance = dx * dx + dy * dy;
	if (distance >= best)
		return false;
	best = distance;
	return true;
}

namespace {
	// The player's modes that are a use of a skill: the two attacks, the cast,
	// the throw, the kick, the four of a skill's own, and a sequence.
	bool UsesSkill(unsigned int mode) {
		return mode == 7 || mode == 8 || (mode >= 10 && mode <= 16) || mode == 18;
	}
}

SkillUse::SkillUse() : was(false), lastMode(0), lastFrame(0) {}

bool SkillUse::Step(unsigned int mode, unsigned int frame) {
	const bool is = UsesSkill(mode);
	const bool began = is && (!was || mode != lastMode || frame < lastFrame);
	was = is;
	lastMode = mode;
	lastFrame = frame;
	return began;
}

void BuffRound::Reset() {
	seen.clear();
}

bool BuffRound::Seen(unsigned long long key) const {
	for (unsigned long long one : seen) {
		if (one == key)
			return true;
	}
	return false;
}

void BuffRound::Used(unsigned long long key) {
	if (!Seen(key))
		seen.push_back(key);
}

int BuffRound::Next(const std::vector<Ally>& allies, int x, int y, int range) {
	// Twice at most: the second time with everyone's turn come round again.
	for (int attempt = 0; attempt < 2; attempt++) {
		Nearest without(x, y, range);
		Nearest with(x, y, range);
		int bare = -1;
		int due = -1;
		bool any = false;
		for (size_t i = 0; i < allies.size(); i++) {
			const Ally& ally = allies[i];
			if (Seen(ally.key)) {
				any = any || Nearest(x, y, range).Offer(ally.x, ally.y);
				continue;
			}
			if (!ally.buffed) {
				if (without.Offer(ally.x, ally.y))
					bare = (int)i;
			} else if (with.Offer(ally.x, ally.y)) {
				due = (int)i;
			}
		}
		if (bare >= 0)
			return bare;
		if (due >= 0)
			return due;
		if (!any)
			return -1;
		seen.clear();
	}
	return -1;
}

}
