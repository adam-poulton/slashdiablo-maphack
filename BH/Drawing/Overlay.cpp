#include "Overlay.h"
#include <algorithm>

using namespace Drawing;

std::vector<Overlay*> Overlays::open;
std::vector<Overlay*> Overlays::drawn;

Overlay::~Overlay() {
	Overlays::Close(this);
}

void Overlays::Open(Overlay* overlay) {
	Close(overlay);
	open.push_back(overlay);
}

void Overlays::Close(Overlay* overlay) {
	open.erase(std::remove(open.begin(), open.end(), overlay), open.end());
	drawn.erase(std::remove(drawn.begin(), drawn.end(), overlay), drawn.end());
}

bool Overlays::IsOpen(Overlay* overlay) {
	return std::find(open.begin(), open.end(), overlay) != open.end();
}

// Up, and its hook being drawn: a list put away with SetActive() is still one of
// the open ones, and covers and answers nothing until it is brought back.
bool Overlays::IsUp(Overlay* overlay) {
	Hook* hook = overlay->OverlayHook();
	return hook && hook->IsActive();
}

Overlay* Overlays::Top(HookVisibility screen) {
	for (size_t i = open.size(); i-- > 0;) {
		Hook* hook = open[i]->OverlayHook();
		if (open[i]->OverlayIsTransient() && IsUp(open[i]) && hook->IsEnabled() &&
				hook->AnswersOn(screen))
			return open[i];
	}
	return NULL;
}

bool Overlays::AnyTransient() {
	for (Overlay* each : open)
		if (each->OverlayIsTransient())
			return true;
	return false;
}

void Overlays::DrawOver(HookGroup* window) {
	// A copy, since drawing one can close it.
	const std::vector<Overlay*> all(open);
	for (Overlay* each : all) {
		if (!IsOpen(each) || !IsUp(each) || each->OverlayIsModal())
			continue;
		HookGroup* group = each->OverlayHook()->GetGroup();
		if (!group || group->GetWindow() != window)
			continue;
		each->DrawOverlay();
		if (IsOpen(each))
			drawn.push_back(each);
	}
}

void Overlays::DrawFront(HookVisibility screen) {
	const std::vector<Overlay*> all(open);
	for (Overlay* each : all) {
		if (!IsOpen(each))
			continue;
		if (!IsUp(each)) {
			// Scrolled out of view, or its window closed, while it was up.
			if (each->OverlayIsTransient())
				each->DismissOverlay();
			continue;
		}
		if (!each->OverlayHook()->AnswersOn(screen) ||
				std::find(drawn.begin(), drawn.end(), each) != drawn.end())
			continue;
		each->DrawOverlay();
	}
	drawn.clear();
}

bool Overlays::At(HookVisibility screen, unsigned int x, unsigned int y) {
	for (Overlay* each : open)
		if (IsUp(each) && each->OverlayHook()->AnswersOn(screen) && each->OverlayContains(x, y))
			return true;
	return false;
}

bool Overlays::Covers(Hook* below, unsigned int x, unsigned int y) {
	for (Overlay* each : open) {
		Hook* hook = each->OverlayHook();
		if (hook == below || !IsUp(each))
			continue;
		if (hook->GetScreen() != below->GetScreen())
			continue;
		if (each->OverlayIsModal())
			return true;
		// The window is asked, and not the group the hook is in: a group inside
		// a hook asks that hook, which would come straight back here.
		HookGroup* window = hook->GetGroup() ? hook->GetGroup()->GetWindow() : NULL;
		if (window && window->IsCoveredAt(x, y))
			continue;
		if (each->OverlayContains(x, y))
			return true;
	}
	return false;
}
