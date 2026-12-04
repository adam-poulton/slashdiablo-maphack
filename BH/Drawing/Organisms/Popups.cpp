#include "Popups.h"
#include <algorithm>
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Atoms/Framehook/Framehook.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Texthook/TextMetrics.h"

using namespace Drawing;

#define POPUP_FONT		Tokens::Type::Body

// How far below where it comes to rest a toast first appears.
#define TOAST_RISE		8

Menuhook::Menuhook(HookVisibility screen) : Hook(screen, 0, 0), open(false), pressed(-1),
		keyed(-1) {
	SetActive(false);
}

void Menuhook::Open(unsigned int x, unsigned int y, const std::vector<MenuItem>& choices,
		std::function<void(unsigned int)> picked) {
	Lock();
	items = choices;
	onPick = picked;
	pressed = -1;
	keyed = -1;
	anchor = MenuPlace::Rect();
	open = true;
	Unlock();
	SetActive(true);

	const unsigned int width = GetXSize(), height = GetYSize();
	const unsigned int screenWidth = Hook::GetScreenWidth(), screenHeight = Hook::GetScreenHeight();
	if (screenWidth > width && x + width > screenWidth)
		x = screenWidth - width;
	if (screenHeight > height && y + height > screenHeight)
		y = screenHeight - height;
	SetBaseX(x);
	SetBaseY(y);
	Overlays::Open(this);
}

void Menuhook::OpenBy(Hook* anchor, unsigned int gap, const std::vector<MenuItem>& choices,
		std::function<void(unsigned int)> picked) {
	OpenBy(MenuPlace::Rect(anchor->GetX(), anchor->GetY(), anchor->GetXSize(), anchor->GetYSize()),
		gap, MenuPlace::Under, choices, picked);
}

void Menuhook::OpenBy(const MenuPlace::Rect& by, unsigned int gap, MenuPlace::Side side,
		const std::vector<MenuItem>& choices, std::function<void(unsigned int)> picked) {
	Lock();
	items = choices;
	Unlock();
	const MenuPlace::Point at = MenuPlace::By(by, GetYSize(), gap, Hook::GetScreenHeight(), side);
	Open(at.x, at.y, choices, picked);
	Lock();
	anchor = by;
	Unlock();
}

void Menuhook::Close() {
	Lock();
	open = false;
	pressed = -1;
	Unlock();
	SetActive(false);
	Overlays::Close(this);
}

unsigned int Menuhook::GetXSize() {
	unsigned int widest = 0, widestHotkey = 0;
	for (const MenuItem& item : items) {
		widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(item.label, POPUP_FONT).x);
		if (!item.hotkey.empty())
			widestHotkey = (std::max)(widestHotkey, (unsigned int)MENU_HOTKEY_GAP +
				(unsigned int)Texthook::GetTextSize(item.hotkey, POPUP_FONT).x);
	}
	return (std::max)((unsigned int)MENU_MIN_WIDTH,
		widest + widestHotkey + 2 * Tokens::Size::PadButton + 2 * MENU_PADDING);
}

unsigned int Menuhook::GetYSize() {
	return (unsigned int)items.size() * MENU_ROW_HEIGHT + 2 * MENU_PADDING;
}

bool Menuhook::OverlayContains(unsigned int x, unsigned int y) {
	return open && x >= GetX() && y >= GetY() && x < GetX() + GetXSize() && y < GetY() + GetYSize();
}

int Menuhook::RowAt(unsigned int x, unsigned int y) {
	if (!OverlayContains(x, y) || y < GetY() + MENU_PADDING)
		return -1;
	const unsigned int row = (y - GetY() - MENU_PADDING) / MENU_ROW_HEIGHT;
	return row < items.size() ? (int)row : -1;
}

// Claimed on the press and picked at the release, on the row the press was on.
// A press off the menu is not the menu's, and is what sends it away. One on what
// it was opened by is taken, release and all, or it would be opened again.
bool Menuhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!OverlayContains(x, y)) {
		if (up)
			pressed = -1;
		else if (open && anchor.Contains(x, y)) {
			Close();
			return true;
		}
		return false;
	}
	const int row = RowAt(x, y);
	if (!up) {
		pressed = row;
		return true;
	}
	const bool acted = row >= 0 && row == pressed;
	pressed = -1;
	if (acted)
		Pick(row);
	return true;
}

// Closes on a row that can be picked, and says which once the menu is gone.
void Menuhook::Pick(int row) {
	if (row < 0 || row >= (int)items.size() || !items[row].enabled)
		return;
	std::function<void(unsigned int)> picked = onPick;
	Close();
	if (picked)
		Post([picked, row]() { picked((unsigned int)row); });
}

// Every key of the three is the menu's while it is up. An arrow steps over a
// row that cannot be picked, and round from one end to the other.
bool Menuhook::OnKey(bool up, BYTE key, LPARAM lParam) {
	if (!open)
		return false;
	if (key == VK_RETURN || key == VK_SPACE) {
		if (up)
			Pick(keyed);
		return true;
	}
	if (key != VK_UP && key != VK_DOWN)
		return false;
	if (up)
		return true;
	const int count = (int)items.size();
	const int step = key == VK_DOWN ? 1 : -1;
	int row = keyed < 0 ? (step > 0 ? -1 : count) : keyed;
	for (int tried = 0; tried < count; tried++) {
		row = ((row + step) % count + count) % count;
		if (items[row].enabled) {
			keyed = row;
			break;
		}
	}
	return true;
}

void Menuhook::DrawOverlay() {
	if (!open)
		return;
	Lock();
	const unsigned int x = GetX(), y = GetY(), width = GetXSize();
	Framehook::Draw(x, y, width, GetYSize(), Tokens::Fill::Raised, BTNormal);
	// The row under the mouse is the one lit, and the row the arrows are on
	// while the mouse is on none.
	const int mouse = RowAt((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY());
	const int over = mouse >= 0 ? mouse : keyed;
	for (size_t i = 0; i < items.size(); i++) {
		const unsigned int rowY = y + MENU_PADDING + (unsigned int)i * MENU_ROW_HEIGHT;
		const bool lit = (int)i == over && items[i].enabled;
		if (lit)
			Boxhook::Draw(x + 1, rowY, width - 2, MENU_ROW_HEIGHT,
				pressed == (int)i ? Tokens::Fill::Band : Tokens::Fill::Hover, BTNormal);
		if (items[i].divided)
			Boxhook::Draw(x + 1, rowY, width - 2, 1, Tokens::Fill::Rule, BTNormal);
		const TextColor tone = !items[i].enabled ? Tokens::Text::Disabled :
			(items[i].danger ? Tokens::Text::Danger : (lit ? Tokens::Text::Body : Tokens::Text::Value));
		const unsigned int textY = rowY + (MENU_ROW_HEIGHT - BodyTextHeight) / 2;
		Texthook::Draw(x + MENU_PADDING + Tokens::Size::PadButton, textY, None, POPUP_FONT, tone,
			"%s", items[i].label.c_str());
		if (!items[i].hotkey.empty())
			Texthook::Draw(x + width - MENU_PADDING - Tokens::Size::PadButton -
				(unsigned int)Texthook::GetTextSize(items[i].hotkey, POPUP_FONT).x, textY, None,
				POPUP_FONT, Tokens::Text::Muted, "%s", items[i].hotkey.c_str());
	}
	Unlock();
}

Dialoghook::Dialoghook(HookVisibility screen) : Hook(screen, 0, 0), cancelLabel("Cancel"),
		danger(false), open(false), pressed(-1) {
	SetActive(false);
}

void Dialoghook::Ask(std::string heading, std::string question, std::string confirm, bool destroys,
		std::function<void()> confirmed) {
	Lock();
	title = heading;
	message = question;
	confirmLabel = confirm;
	danger = destroys;
	onConfirm = confirmed;
	pressed = -1;
	lines = Texthook::Wrap(message, DIALOG_WIDTH - 2 * DIALOG_PADDING, POPUP_FONT);
	open = true;
	Unlock();
	SetActive(true);
	Overlays::Open(this);
}

void Dialoghook::Close() {
	Lock();
	open = false;
	pressed = -1;
	Unlock();
	SetActive(false);
	Overlays::Close(this);
}

void Dialoghook::Confirm() {
	std::function<void()> confirmed = onConfirm;
	Close();
	if (confirmed)
		Post(confirmed);
}

unsigned int Dialoghook::GetYSize() {
	return DIALOG_PADDING + BodyTextHeight + Tokens::Space::M +
		(unsigned int)lines.size() * DIALOG_LINE_HEIGHT + Tokens::Space::L +
		Tokens::Size::ControlTall + DIALOG_PADDING;
}

unsigned int Dialoghook::ButtonWidth(const std::string& label) {
	return (unsigned int)Texthook::GetTextSize(label, POPUP_FONT).x + 2 * Tokens::Size::PadButton;
}

// The button that goes ahead is at the end of the row, and the one that backs
// out before it.
unsigned int Dialoghook::ButtonX(int button) {
	const unsigned int ahead = GetX() + DIALOG_WIDTH - DIALOG_PADDING - ButtonWidth(confirmLabel);
	return button == 1 ? ahead : ahead - DIALOG_BUTTON_GAP - ButtonWidth(cancelLabel);
}

unsigned int Dialoghook::ButtonY() {
	return GetY() + GetYSize() - DIALOG_PADDING - Tokens::Size::ControlTall;
}

int Dialoghook::ButtonAt(unsigned int x, unsigned int y) {
	if (y < ButtonY() || y >= ButtonY() + Tokens::Size::ControlTall)
		return -1;
	for (int button = 0; button < 2; button++) {
		const unsigned int left = ButtonX(button);
		if (x >= left && x < left + ButtonWidth(button == 1 ? confirmLabel : cancelLabel))
			return button;
	}
	return -1;
}

// Every click is the dialog's while it is up, wherever it lands, so a click
// that is on neither button does nothing at all.
bool Dialoghook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!open)
		return false;
	const int button = ButtonAt(x, y);
	if (!up) {
		pressed = button;
		return true;
	}
	const bool acted = button >= 0 && button == pressed;
	pressed = -1;
	if (acted && button == 1)
		Confirm();
	else if (acted)
		Close();
	return true;
}

bool Dialoghook::OnKey(bool up, BYTE key, LPARAM lParam) {
	if (!open || key != VK_RETURN)
		return false;
	if (up)
		Confirm();
	return true;
}

void Dialoghook::DrawOverlay() {
	if (!open)
		return;
	Lock();
	const unsigned int screenWidth = Hook::GetScreenWidth(), screenHeight = Hook::GetScreenHeight();
	const unsigned int height = GetYSize();
	SetBaseX(screenWidth > DIALOG_WIDTH ? (screenWidth - DIALOG_WIDTH) / 2 : 0);
	SetBaseY(screenHeight > height ? (screenHeight - height) / 2 : 0);
	const unsigned int x = GetX(), y = GetY();

	// Everything behind is dimmed, which is what says it cannot be reached.
	Boxhook::Draw(0, 0, screenWidth, screenHeight, Tokens::Fill::Base, BTOneHalf);
	Framehook::Draw(x, y, DIALOG_WIDTH, height, Tokens::Fill::Raised, BTNormal);

	unsigned int lineY = y + DIALOG_PADDING;
	Texthook::Draw(x + DIALOG_PADDING, lineY, None, POPUP_FONT, Tokens::Text::Title, "%s", title.c_str());
	lineY += BodyTextHeight + Tokens::Space::M;
	for (const std::string& line : lines) {
		Texthook::Draw(x + DIALOG_PADDING, lineY, None, POPUP_FONT, Tokens::Text::Value, "%s", line.c_str());
		lineY += DIALOG_LINE_HEIGHT;
	}

	const int over = ButtonAt((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY());
	Buttonhook::Paint(ButtonX(0), ButtonY(), ButtonWidth(cancelLabel), Tokens::Size::ControlTall,
		cancelLabel, Buttonhook::Secondary, over == 0, pressed == 0 && over == 0);
	Buttonhook::Paint(ButtonX(1), ButtonY(), ButtonWidth(confirmLabel), Tokens::Size::ControlTall,
		confirmLabel, danger ? Buttonhook::Danger : Buttonhook::Primary, over == 1,
		pressed == 1 && over == 1);
	Unlock();
}

Toasthook* Toasthook::shared = NULL;

Toasthook::Toasthook() : Hook(Perm, 0, 0), shownAt(0) {
	SetActive(false);
}

void Toasthook::Show(const std::string& said) {
	if (!shared)
		shared = new Toasthook();
	shared->Lock();
	shared->text = said;
	shared->shownAt = GetTickCount();
	shared->rise.Jump(TOAST_RISE);
	shared->Unlock();
	shared->SetActive(true);
}

unsigned int Toasthook::GetXSize() {
	return (unsigned int)Texthook::GetTextSize(text, POPUP_FONT).x + 2 * TOAST_PADDING;
}

unsigned int Toasthook::GetYSize() {
	return BodyTextHeight + 2 * Tokens::Space::S;
}

void Toasthook::OnDraw() {
	if (!IsActive())
		return;
	if (GetTickCount() - shownAt >= TOAST_MS) {
		SetActive(false);
		return;
	}
	Lock();
	const unsigned int width = GetXSize(), height = GetYSize();
	const unsigned int screenWidth = Hook::GetScreenWidth(), screenHeight = Hook::GetScreenHeight();
	const unsigned int x = screenWidth > width ? (screenWidth - width) / 2 : 0;
	const unsigned int rest = screenHeight > TOAST_FROM_FOOT + height ?
		screenHeight - TOAST_FROM_FOOT - height : 0;
	const unsigned int y = rest + (unsigned int)rise.Toward(0);
	Framehook::Draw(x, y, width, height, Tokens::Fill::Raised, BTNormal);
	Boxhook::Draw(x, y, 2, height, Tokens::Fill::Accent, BTNormal);
	Texthook::Draw(x + TOAST_PADDING, y + Tokens::Space::S, None, POPUP_FONT, Tokens::Text::Body, "%s",
		text.c_str());
	Unlock();
}
