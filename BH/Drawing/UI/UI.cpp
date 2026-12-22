#include "../Hook.h"
#include "../Overlay.h"
#include "../../D2Ptrs.h"
#include "UITab.h"
#include "../../BH.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Framehook/Framehook.h"
#include "../Atoms/Icons/Icons.h"
#include "../Atoms/Iconhook.h"
#include "../Layout/Flexhook.h"
#include "../Molecules/Tooltiphook/Tooltiphook.h"
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Molecules/Inputhook/Inputhook.h"
#include "../Molecules/Buttonhook/Buttonhook.h"
#ifdef BH_AGENT
#include "../../Modules/AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

std::list<UI*> UI::UIs;
bool UI::fadeWithoutFocus = false;
Tooltiphook* UI::chipTip = NULL;
UI* UI::chipTipFor = NULL;

namespace {

// Where a window of the given size can start along a screen of the given size
// and be all on it. One too big for that starts at the near side.
int WithinScreen(int position, int size, int screen) {
	int farthest = screen - size;
	if (position > farthest)
		position = farthest;
	if (position < 0)
		position = 0;
	return position;
}

}  // namespace

// UIChrome sits on the window's content box: the full width less the margin down
// either side, measured from the top of the window so that a band can be placed
// by its distance from there.
unsigned int UIChrome::GetX() { return ui->GetX() + UI_CONTENT_MARGIN; }
unsigned int UIChrome::GetY() { return ui->GetY(); }

unsigned int UIChrome::GetXSize() {
	unsigned int width = ui->GetXSize();
	return (width > 2 * UI_CONTENT_MARGIN) ? (width - (2 * UI_CONTENT_MARGIN)) : 0;
}

unsigned int UIChrome::GetYSize() { return ui->GetYSize(); }

// Deliberately not the window's own IsActive(), which means "has focus". The
// chrome has to keep taking input while the window is merely unfocused, and to
// stop taking it while the window is collapsed or hidden.
bool UIChrome::IsActive() { return ui->IsVisible() && !ui->IsMinimized(); }

bool UIChrome::IsCoveredAt(unsigned int x, unsigned int y) { return ui->IsCoveredAt(x, y); }
HookGroup* UIChrome::GetWindow() { return ui; }

// The chrome is on whichever screen its window is.
HookVisibility UIChrome::GetVisibility() { return ui->GetVisibility(); }

UI::UI(std::string name, unsigned int xSize, unsigned int ySize) :
		UI(name, name, xSize, ySize) {
}

UI::UI(std::string name, std::string configKey, unsigned int xSize, unsigned int ySize,
		bool hasBar) : hasBar(hasBar) {
	InitializeCriticalSection(&crit);
	// Start from a known state; the setters below read these back and windows
	// are constructed before the game has told us the screen size.
	x = y = 0;
	this->xSize = this->ySize = 0;
	active = minimized = dragged = visible = false;
	visibility = InGame;
	dragX = dragY = startX = startY = 0;
	resizable = resizing = false;
	closePressed = false;
	titleRightPressed = false;
	loneTabShown = false;
	resizeGrabX = resizeGrabY = 0;
	minXOverride = minYOverride = 0;
	askedXSize = xSize;
	askedYSize = ySize;
	sizeResolved = false;
	searchBox = NULL;
	searchButton = NULL;
	searchExtraHeight = 0;
	currentTab = markedTab = NULL;
	footer = footerUpdated = NULL;
	footerNote = footerStatus = footerUpdatedText = NULL;
	footerMark = NULL;
	footerRevert = footerSave = NULL;
	footerInHand = NULL;
	footerInHandText = NULL;
	footerInHandBack = footerInHandKeep = NULL;
	footerUpdatedSaid = footerInHandSaid = false;
	chromeWidth = chromeHeight = 0;
	chrome = new UIChrome(this);
	SetName(name);
	this->configKey = configKey;
	string path = BH::path + "UI.ini";
	// A remembered size overrides the one asked for. Read with a default of zero
	// so that no remembered size can be told apart from one that happens to
	// equal the default: with none, ResolveDefaultSize() works one out from the
	// canvas once there is a canvas to work from.
	unsigned int savedXSize = GetPrivateProfileInt(configKey.c_str(), "XSize", 0, path.c_str());
	unsigned int savedYSize = GetPrivateProfileInt(configKey.c_str(), "YSize", 0, path.c_str());
	sizeRemembered = (savedXSize > 0 && savedYSize > 0);
	SetXSize(sizeRemembered ? savedXSize : xSize);
	SetYSize(sizeRemembered ? savedYSize : ySize);
	int x = GetPrivateProfileInt(configKey.c_str(), "X", 0, path.c_str());
	SetX(x);
	int y = GetPrivateProfileInt(configKey.c_str(), "Y", 0, path.c_str());
	SetY(y);
	int minX = GetPrivateProfileInt(configKey.c_str(), "minimizedX",
		MINIMIZED_X_POS, path.c_str());
	SetMinimizedX(minX);
	// Stack the default positions by creation order so bars that have never been
	// moved don't sit on top of each other. Once saved to UI.ini the position is
	// used as-is, so a bar never moves on its own.
	int above = 0;
	for (UI* each : UIs) {
		if (each->hasBar)
			above++;
	}
	int minY = GetPrivateProfileInt(configKey.c_str(), "minimizedY",
		MINIMIZED_Y_POS - above * (TITLE_BAR_HEIGHT + 4), path.c_str());
	SetMinimizedY(minY);
	char activeStr[20];
	GetPrivateProfileString(configKey.c_str(), "Minimized", "true", activeStr, 20, path.c_str());
	// Set the initial state directly rather than through SetMinimized(), which
	// would write the config back out before the modules have finished loading.
	minimized = StringToBool(activeStr);
	SetActive(false);
	zOrder = UIs.size();
	UIs.push_back(this);
}
UI::~UI() {
	Lock();
	ShowChipTip(false, 0, 0, 0);
	WritePrivateProfileString(configKey.c_str(), "X", to_string<unsigned int>(GetX()).c_str(), string(BH::path + "UI.ini").c_str());
	WritePrivateProfileString(configKey.c_str(), "Y", to_string<unsigned int>(GetY()).c_str(), string(BH::path + "UI.ini").c_str());
	WritePrivateProfileString(configKey.c_str(), "XSize", to_string<unsigned int>(GetXSize()).c_str(), string(BH::path + "UI.ini").c_str());
	WritePrivateProfileString(configKey.c_str(), "YSize", to_string<unsigned int>(GetYSize()).c_str(), string(BH::path + "UI.ini").c_str());
	WritePrivateProfileString(configKey.c_str(), "Minimized", to_string<bool>(IsMinimized()).c_str(), string(BH::path + "UI.ini").c_str());
	if (hasBar) {
		WritePrivateProfileString(configKey.c_str(), "minimizedX", to_string<unsigned int>(GetMinimizedX()).c_str(), string(BH::path + "UI.ini").c_str());
		WritePrivateProfileString(configKey.c_str(), "minimizedY", to_string<unsigned int>(GetMinimizedY()).c_str(), string(BH::path + "UI.ini").c_str());
	}

	while(Tabs.size() > 0) {
		delete (*Tabs.begin());
	}

	// The bands the window drew for itself. Each hook takes itself back out of
	// chrome->Hooks as it goes, so the list is walked from the front each time
	// rather than iterated.
	while (chrome->Hooks.size() > 0)
		delete (*chrome->Hooks.begin());
	searchBox = NULL;
	searchButton = NULL;
	footer = footerUpdated = NULL;
	footerNote = footerStatus = footerUpdatedText = NULL;
	footerMark = NULL;
	footerRevert = footerSave = NULL;
	footerInHand = NULL;
	footerInHandText = NULL;
	footerInHandBack = footerInHandKeep = NULL;
	footerUpdatedSaid = footerInHandSaid = false;
	delete chrome;
	chrome = NULL;
		
	UIs.remove(this);

	Unlock();
	DeleteCriticalSection(&crit);
}

// Positions and sizes are stored as given. Windows are constructed while BH is
// injecting, before the game has reported its resolution, so validating against
// the screen here threw away the position read back from UI.ini and left every
// window at the origin. EnsureInBounds() keeps them on screen instead, once
// there is a screen size to go by.
void UI::SetX(unsigned int newX) {
	Lock();
	x = newX;
	Unlock();
}

void UI::SetY(unsigned int newY) {
	Lock();
	y = newY;
	Unlock();
}

void UI::SetXSize(unsigned int newXSize) {
	Lock();
	xSize = newXSize;
	Unlock();
}

void UI::SetYSize(unsigned int newYSize) {
	Lock();
	ySize = newYSize;
	Unlock();
}

void UI::SetMinimizedX(unsigned int newX) {
	// If we limit by width injecting on load won't work
	// Just don't give invalid params :)
	// if (newX >= 0 && newX <= Hook::GetScreenWidth()) {
	if (newX >= 0) {
		Lock();
		minimizedX = newX;
		Unlock();
	}
}

void UI::SetMinimizedY(unsigned int newY) {
	// If we limit by height injecting on load won't work
	// Just don't give invalid params :)
	// if (newY >= 0 && newY <= Hook::GetScreenHeight()) {
	if (newY >= 0) {
		Lock();
		minimizedY = newY;
		Unlock();
	}
}

void UI::SetMinSize(unsigned int minX, unsigned int minY) {
	Lock();
	minXOverride = minX;
	minYOverride = minY;
	Unlock();
}

void UI::SetFixedSize(unsigned int width, unsigned int height) {
	SetResizable(false);
	Lock();
	xSize = width;
	ySize = height;
	// Nothing left to resolve: the size is the one asked for, whatever the canvas
	// turns out to be and whatever UI.ini remembers.
	askedXSize = width;
	askedYSize = height;
	sizeResolved = true;
	sizeRemembered = false;
	Unlock();
}

// Never larger than the screen, so a window saved on a big monitor can still be
// resized back on a small one.
unsigned int UI::GetMinXSize() {
	unsigned int wanted = minXOverride ? minXOverride : UI_MIN_WIDTH;
	unsigned int screenWidth = Hook::GetScreenWidth();
	if (screenWidth > 0 && wanted > screenWidth)
		return screenWidth;
	return wanted;
}

// Enough for the chrome the window actually draws plus a usable amount of panel
// below it, rather than a fixed number: a window with a search band and a footer
// needs more room before its panel has any height at all.
unsigned int UI::GetMinYSize() {
	unsigned int wanted = minYOverride ? minYOverride :
		(GetChromeAboveHeight() + GetChromeBelowHeight() + UI_MIN_CONTENT_HEIGHT);
	unsigned int screenHeight = Hook::GetScreenHeight();
	if (screenHeight > 0 && wanted > screenHeight)
		return screenHeight;
	return wanted;
}

// A window UI.ini had no size for takes a share of the canvas, the first time
// there is a canvas to take a share of. Never smaller than the size it asked for
// unless the canvas is, and only for a window that can be resized at all: a fixed
// window is the size its contents were laid out for.
void UI::ResolveDefaultSize() {
	if (sizeResolved)
		return;
	unsigned int screenWidth = Hook::GetScreenWidth();
	unsigned int screenHeight = Hook::GetScreenHeight();
	if (screenWidth == 0 || screenHeight == 0)
		return;

	sizeResolved = true;
	if (sizeRemembered || !IsResizable())
		return;

	unsigned int wide = (screenWidth * UI_DEFAULT_WIDTH_PCT) / 100;
	unsigned int high = (screenHeight * UI_DEFAULT_HEIGHT_PCT) / 100;
	if (wide < askedXSize)
		wide = askedXSize;
	if (high < askedYSize)
		high = askedYSize;
	SetXSize((std::min)(wide, screenWidth));
	SetYSize((std::min)(high, screenHeight));
}

unsigned int UI::GetSearchBandHeight() {
	if (!searchBox)
		return 0;
	return SEARCH_BAND_TOP + searchBox->GetYSize() + searchExtraHeight +
		SEARCH_BAND_GAP;
}

// Straight under the search box. Absolute rather than an offset, since what is
// laid out here is laid out by someone who is not the window.
unsigned int UI::GetSearchExtraY() {
	if (!searchBox)
		return GetY();
	return searchBox->GetY() + searchBox->GetYSize();
}

// Taking room from the panel below rather than from the window, so the search
// row itself does not move and a panel resizes to what is left.
void UI::SetSearchExtraHeight(unsigned int height) {
	if (searchExtraHeight == height)
		return;
	Lock();
	searchExtraHeight = height;
	chromeWidth = 0;	// so the next draw places the bands against it
	Unlock();
}

unsigned int UI::GetFooterBandHeight() {
	if (!footer)
		return 0;
	return 1 + FOOTER_PADDING + FOOTER_ROW_HEIGHT + FOOTER_PADDING;
}

void UI::EnableSearch(std::string placeholder) {
	Lock();
	if (!searchBox) {
		searchBox = new Inputhook(chrome, 0,
			TITLE_BAR_HEIGHT + TAB_HEIGHT + SEARCH_BAND_TOP, 0, "");
		// Selecting rather than clearing, so coming back to the box leaves the
		// previous query readable until it is typed over.
		searchBox->SetSelectOnFocus(true);
	}
	searchBox->SetPlaceholder(placeholder);
	chromeWidth = 0;	// so the next draw places it against the current size
	Unlock();
}

void UI::SetSearchPlaceholder(std::string placeholder) {
	if (searchBox)
		searchBox->SetPlaceholder(placeholder);
}

void UI::EnableSearchButton(Icons::Kind icon, std::function<void()> onClick) {
	// Nothing to put it on the end of until there is a search row.
	if (!searchBox)
		return;

	Lock();
	onSearchButton = onClick;
	if (!searchButton) {
		// Square on the search box's own height, so the two read as one row
		// however the font sizes them.
		searchButton = new Buttonhook(chrome, 0, searchBox->GetBaseY(),
			searchBox->GetYSize(), icon);
		searchButton->SetOnClick([this]() { InvokeSearchButton(); });
		chromeWidth = 0;	// so the next draw places it and narrows the box
	}
	searchButton->SetIcon(icon);
	Unlock();
}

// Switched off rather than merely undrawn, so it stops taking clicks too, and
// the search box is laid out again to take back the width.
void UI::SetSearchButtonShown(bool shown) {
	if (!searchButton || searchButton->IsActive() == shown)
		return;
	Lock();
	searchButton->SetActive(shown);
	chromeWidth = 0;
	Unlock();
}

void UI::InvokeSearchButton() {
	if (onSearchButton)
		onSearchButton();
}

void UI::EnableFooter(std::function<void()> onRevert) {
	if (footer)
		return;
	Lock();
	footer = new Flexhook(chrome, Flexhook::Row);
	footer->SetGap(FOOTER_GAP);
	footer->SetAlign(Flex::AlignCenter);

	// Both are cut short before what is at the far end is.
	footerNote = new Texthook(footer->GetContent(), 0, 0, "");
	footerNote->SetColor(Tokens::Text::Muted);
	footerNote->SetFitted(true);
	footerNote->SetActive(false);
	Flexhook::Rule note;
	note.shrink = 1;
	note.least = 0;
	footer->Add(footerNote, note);
	footerStatus = footer->Add(new Texthook(footer->GetContent(), 0, 0, ""), Flexhook::Rule::Grow());
	footerStatus->SetColor(Tokens::Text::Muted);
	footerStatus->SetFitted(true);

	footerUpdated = footer->Add(new Flexhook(footer->GetContent(), Flexhook::Row));
	footerUpdated->SetAlign(Flex::AlignCenter);
	footerUpdated->SetActive(false);
	HookGroup* updated = footerUpdated->GetContent();
	footerMark = footerUpdated->Add(new Iconhook(updated, Icons::Check, FOOTER_TICK_SIZE,
		Tokens::Fill::Success));
	footerUpdated->AddSpace(Tokens::Space::S);
	footerUpdatedText = footerUpdated->Add(new Texthook(updated, 0, 0, ""));
	footerUpdatedText->SetColor(Tokens::Text::Body);
	footerUpdated->AddSpace(FOOTER_GAP);
	footerRevert = footerUpdated->Add(new Buttonhook(updated, 0, 0, FOOTER_ROW_HEIGHT,
		std::string("Revert changes")));
	footerRevert->SetOnClick(onRevert);

	chromeWidth = 0;	// so the next draw places it
	Unlock();
}

void UI::EnableFooterSave(std::function<void()> onSave) {
	if (!footer || footerSave)
		return;
	Lock();
	footerMark->SetIcon(Icons::Warning);
	footerMark->SetColor(Tokens::Fill::Warning);
	footerRevert->SetLabel("Discard");
	footerUpdated->AddSpace(Tokens::Space::S);
	footerSave = footerUpdated->Add(new Buttonhook(footerUpdated->GetContent(), 0, 0,
		FOOTER_ROW_HEIGHT, std::string("Save changes")));
	footerSave->SetOnClick(onSave);
	chromeWidth = 0;
	Unlock();
}

// The text is passed as an argument rather than as the format string: a footer
// carries whatever a panel has to say, which may well contain a percent sign.
void UI::SetFooterNote(std::string text) {
	if (!footer)
		return;
	footerNote->SetText("%s", text.c_str());
	footerNote->SetActive(!text.empty());
}

void UI::SetFooterStatus(std::string text) {
	if (footer)
		footerStatus->SetText("%s", text.c_str());
}

void UI::EnableFooterInHand(std::string back, std::string keep,
		std::function<void()> onBack, std::function<void()> onKeep) {
	if (!footer || footerInHand)
		return;
	Lock();
	footerInHand = footer->Add(new Flexhook(footer->GetContent(), Flexhook::Row));
	footerInHand->SetAlign(Flex::AlignCenter);
	footerInHand->SetActive(false);
	HookGroup* inHand = footerInHand->GetContent();
	footerInHandText = footerInHand->Add(new Texthook(inHand, 0, 0, ""));
	footerInHandText->SetColor(Tokens::Text::Body);
	footerInHand->AddSpace(FOOTER_GAP);
	footerInHandBack = footerInHand->Add(new Buttonhook(inHand, 0, 0, FOOTER_ROW_HEIGHT, back));
	footerInHandBack->SetOnClick(onBack);
	footerInHand->AddSpace(Tokens::Space::S);
	footerInHandKeep = footerInHand->Add(new Buttonhook(inHand, 0, 0, FOOTER_ROW_HEIGHT, keep));
	footerInHandKeep->SetVariant(Buttonhook::Primary);
	footerInHandKeep->SetOnClick(onKeep);
	chromeWidth = 0;
	Unlock();
}

void UI::SetFooterUpdated(std::string text) {
	if (!footer)
		return;
	footerUpdatedText->SetText("%s", text.c_str());
	footerUpdatedSaid = !text.empty();
	ShowFooterEnd();
}

void UI::SetFooterInHand(std::string text, bool canKeep, bool canBack) {
	if (!footerInHand)
		return;
	footerInHandText->SetText("%s", text.c_str());
	footerInHandKeep->SetEnabled(canKeep);
	footerInHandBack->SetEnabled(canBack);
	footerInHandSaid = !text.empty();
	ShowFooterEnd();
}

// One or the other, so there is one row of buttons to answer.
void UI::ShowFooterEnd() {
	if (footerInHand)
		footerInHand->SetActive(footerInHandSaid);
	footerUpdated->SetActive(footerUpdatedSaid && !footerInHandSaid);
}

// Only when the window has changed size, since placing the bands measures text.
void UI::LayoutChrome() {
	if (!chrome)
		return;
	// Under the tab row, which a window with one panel does not have.
	if (searchBox) {
		const unsigned int searchY = TITLE_BAR_HEIGHT + GetTabBandHeight() + SEARCH_BAND_TOP;
		searchBox->SetBaseY(searchY);
		if (searchButton)
			searchButton->SetBaseY(searchY);
	}
	if (chromeWidth == GetXSize() && chromeHeight == GetYSize())
		return;
	chromeWidth = GetXSize();
	chromeHeight = GetYSize();

	if (searchBox) {
		unsigned int searchWidth = chrome->GetXSize();
		if (searchButton && searchButton->IsActive()) {
			unsigned int taken = searchButton->GetXSize() + SEARCH_BUTTON_GAP;
			searchWidth = (searchWidth > taken) ? (searchWidth - taken) : 0;
			// Laid out from the box rather than from the far end of the content
			// box, so the gap between the two is the same at every width.
			searchButton->SetBaseX(searchWidth + SEARCH_BUTTON_GAP);
		}
		searchBox->SetXSize(searchWidth);
	}

	if (footer) {
		const unsigned int under = FOOTER_ROW_HEIGHT + FOOTER_PADDING;
		footer->SetBaseY(chromeHeight > under ? chromeHeight - under : 0);
		// Held clear of the corner where there is a grip drawn in it. A fixed
		// window has none, and the inset would read as a ragged right edge.
		footer->SetPadding(0, 0, IsResizable() ? RESIZE_GRIP_SIZE : 0, 0);
		footer->Resize(chrome->GetXSize(), FOOTER_ROW_HEIGHT);
	}
}

// Each hook checks for itself whether it should be drawn, as the hooks of a tab
// do, so a band that is switched off costs nothing here.
void UI::DrawChrome() {
	if (!chrome)
		return;
	DrawFooterRule();
	for (list<Hook*>::iterator it = chrome->Hooks.begin(); it != chrome->Hooks.end(); it++)
		(*it)->OnDraw();
}

// A line between the panel and the footer, so that what the window says about
// itself does not read as one more row of whatever the panel is listing.
void UI::DrawFooterRule() {
	if (!footer)
		return;
	unsigned int ruleY = GetY() + GetYSize() - GetFooterBandHeight();
	Boxhook::Draw(chrome->GetX(), ruleY, chrome->GetXSize(), 1, Tokens::Fill::Rule, BTNormal);
}

void UI::SetResizing(bool state, bool write_file) {
	Lock();
	resizing = state;
	if (!state && write_file) {
		WritePrivateProfileString(configKey.c_str(), "XSize", to_string<unsigned int>(GetXSize()).c_str(), string(BH::path + "UI.ini").c_str());
		WritePrivateProfileString(configKey.c_str(), "YSize", to_string<unsigned int>(GetYSize()).c_str(), string(BH::path + "UI.ini").c_str());
	}
	Unlock();
}

void UI::SetResizing(bool state) {
	SetResizing(state, false);
}

// The corner follows the cursor, keeping hold of it wherever it was grabbed, and
// stops at the minimum size and at the edges of the screen.
void UI::DragResizeTo(unsigned int mouseX, unsigned int mouseY) {
	unsigned int screenWidth = Hook::GetScreenWidth();
	unsigned int screenHeight = Hook::GetScreenHeight();

	int left = (int)GetX(), top = (int)GetY();
	int newXSize = (int)mouseX + (int)resizeGrabX - left;
	int newYSize = (int)mouseY + (int)resizeGrabY - top;

	// Not past the edge of the screen, and never smaller than the minimum, in
	// that order so the minimum wins on a screen too small to hold it.
	if (screenWidth > 0 && left + newXSize > (int)screenWidth)
		newXSize = (int)screenWidth - left;
	if (screenHeight > 0 && top + newYSize > (int)screenHeight)
		newYSize = (int)screenHeight - top;
	if (newXSize < (int)GetMinXSize())
		newXSize = (int)GetMinXSize();
	if (newYSize < (int)GetMinYSize())
		newYSize = (int)GetMinYSize();

	SetXSize((unsigned int)newXSize);
	SetYSize((unsigned int)newYSize);
}

// Dots stacked into the corner, the usual sign that a corner can be dragged.
void UI::DrawResizeGrip() {
	if (!IsResizable())
		return;

	unsigned int right = GetX() + GetXSize(), bottom = GetY() + GetYSize();
	bool lit = resizing ||
		InResizeGrip(Hook::GetMouseX(), Hook::GetMouseY());

	Icons::Draw(Icons::Grip, right - RESIZE_GRIP_SIZE, bottom - RESIZE_GRIP_SIZE, RESIZE_GRIP_SIZE,
		lit ? Tokens::Fill::Lit : Tokens::Fill::Mark);
}

// A cross at the end of the title bar, lit and on a fill of its own under the
// mouse, so that the way to put a window away can be seen and not only known.
void UI::DrawCloseButton() {
	const unsigned int mouseX = (unsigned int)Hook::GetMouseX(), mouseY = (unsigned int)Hook::GetMouseY();
	const unsigned int left = GetX() + GetXSize() - 1 - TITLE_BUTTON_INSET - TITLE_BUTTON_SIZE;
	const unsigned int top = GetY() + (TITLE_BAR_HEIGHT - TITLE_BUTTON_SIZE) / 2;
	const bool over = InCloseButton(mouseX, mouseY) && !IsCoveredAt(mouseX, mouseY);
	if (over)
		Boxhook::Draw(left, top, TITLE_BUTTON_SIZE, TITLE_BUTTON_SIZE,
			closePressed ? Tokens::Fill::Band : Tokens::Fill::Hover, BTNormal);
	const unsigned int inset = (TITLE_BUTTON_SIZE - TITLE_BUTTON_MARK) / 2;
	Icons::Draw(Icons::Close, left + inset, top + inset, TITLE_BUTTON_MARK,
		over ? Tokens::Fill::Lit : Tokens::Fill::Mark);
}

void UI::ShowChipTip(bool show, unsigned int x, unsigned int y, unsigned int width) {
	if (!show) {
		if (chipTipFor == this) {
			chipTipFor = NULL;
			if (chipTip)
				chipTip->SetActive(false);
		}
		return;
	}
	if (!chipTip)
		chipTip = new Tooltiphook(InGame, 0, 0);
	if (chipTipFor != this) {
		chipTipFor = this;
		std::vector<TooltipLine> lines;
		lines.push_back(TooltipLine("Ctrl+click to open", Tokens::Text::Body));
		lines.push_back(TooltipLine("Shift+drag to move", Tokens::Text::Muted));
		chipTip->SetLines(lines);
	}
	chipTip->PlaceAbove(x, y, width, TITLE_BAR_HEIGHT);
	chipTip->SetActive(true);
}

// What the collapsed title bar reads: the name, and the subtitle after it when
// there is one.
unsigned int UI::TitleTextWidth() {
	unsigned int width = Texthook::GetTextSize(GetName(), Tokens::Type::Body).x;
	if (subtitle.length() > 0)
		width += TITLE_SUBTITLE_GAP + Texthook::GetTextSize(subtitle, Tokens::Type::Body).x;
	return width;
}

// The subtitle stays grey while the name lights up under the cursor: it says
// something about the window rather than being part of what the bar offers.
// Only the collapsed bar draws it - an open window has a footer to say the same
// thing in more detail, and saying it twice on one window reads as clutter.
void UI::DrawTitleText(unsigned int x, unsigned int y, bool hovered) {
	Texthook::Draw(x, y, false, Tokens::Type::Body,
		hovered ? Tokens::Text::TitleHover : Tokens::Text::Title, "%s", GetName().c_str());
	if (subtitle.length() > 0) {
		// The text is passed as an argument rather than as the format string,
		// since a subtitle carries whatever the window has to say about itself.
		Texthook::Draw(x + Texthook::GetTextSize(GetName(), Tokens::Type::Body).x + TITLE_SUBTITLE_GAP,
			y, false, Tokens::Type::Body, Tokens::Text::Muted, "%s", subtitle.c_str());
	}
}

void UI::OnDraw() {
	if (!IsVisible() || (IsMinimized() && !hasBar)) {
		ShowChipTip(false, 0, 0, 0);
		return;
	}
	EnsureInBounds();
	if (IsMinimized()) {
		int xSize = GetBarWidth();

		if (IsDragged()) {
			int newX = Hook::GetMouseX() - dragX;
			int newY = Hook::GetMouseY() - dragY;
			int screenWidth = (int)Hook::GetScreenWidth();
			int screenHeight = (int)Hook::GetScreenHeight();
			if (screenWidth > 0)
				newX = WithinScreen(newX, xSize, screenWidth);
			if (screenHeight > 0)
				newY = WithinScreen(newY, TITLE_BAR_HEIGHT, screenHeight);

			Hook::SetMousePosition(newX + dragX, newY + dragY);
			SetMinimizedX(newX);
			SetMinimizedY(newY);
		}
		int yPos = GetMinimizedY();
		int inPos = InPos(Hook::GetMouseX(), Hook::GetMouseY(), GetMinimizedX(), yPos, xSize, TITLE_BAR_HEIGHT);
		Framehook::Draw(GetMinimizedX(), yPos, xSize, TITLE_BAR_HEIGHT, Tokens::Fill::Base, BTOneHalf);
		DrawTitleText(GetMinimizedX() + 4, yPos + 3, inPos != 0);
		// Not while a menu is up, which would be over the bar where the tip goes.
		ShowChipTip(inPos != 0 && !IsDragged() && !Overlays::AnyTransient(), GetMinimizedX(), (unsigned int)yPos, (unsigned int)xSize);
	} else {
		ShowChipTip(false, 0, 0, 0);
		if (IsDragged()) {
			int newX = Hook::GetMouseX() - dragX;
			int newY = Hook::GetMouseY() - dragY;
			int screenWidth = (int)Hook::GetScreenWidth();
			int screenHeight = (int)Hook::GetScreenHeight();
			if (screenWidth > 0)
				newX = WithinScreen(newX, (int)GetXSize(), screenWidth);
			if (screenHeight > 0)
				newY = WithinScreen(newY, (int)GetYSize(), screenHeight);

			Hook::SetMousePosition(newX + dragX, newY + dragY);
			SetX(newX);
			SetY(newY);
		}
		// There is no mouse move event to hang a resize off, so the corner
		// catches up with the cursor here, once per frame.
		if (IsResizing())
			DragResizeTo(Hook::GetMouseX(), Hook::GetMouseY());

		LayoutChrome();
		Framehook::Draw(GetX(), GetY(), GetXSize(), GetYSize(), Tokens::Fill::Base,
			(IsActive() || !fadeWithoutFocus) ? BTNormal : BTOneHalf);
#ifdef BH_AGENT
		Agent::DrawLog::Window((int)GetX(), (int)GetY(), (int)GetXSize(), (int)GetYSize(), GetName());
#endif
		// The title is a band of its own tone inside the window's edge.
		Boxhook::Draw(GetX() + 1, GetY() + 1, GetXSize() - 2, TITLE_BAR_HEIGHT - 1,
			Tokens::Fill::Raised, BTNormal);
		// The panel is solid whether or not the window has focus unless it is
		// set to fade, so the title is what says which window the keyboard is
		// in: white on the one that has it.
		TextColor titleColor = InTitle(Hook::GetMouseX(), Hook::GetMouseY()) ? Tokens::Text::TitleHover :
			(IsActive() ? Tokens::Text::Title : Tokens::Text::Muted);
		Texthook::Draw(GetX() + 4, GetY() + 3, false, Tokens::Type::Body, titleColor, "%s", GetName().c_str());
		DrawCloseButton();
		// A line under the row of tabs, which the tab in front stands on.
		if (GetTabBandHeight() > 0)
			Boxhook::Draw(GetX() + 1, GetY() + TITLE_BAR_HEIGHT + TAB_HEIGHT - 1, GetXSize() - 2, 1,
				Tokens::Fill::Rule, BTNormal);
		for (list<UITab*>::iterator it = Tabs.begin(); it != Tabs.end(); it++)
			(*it)->OnDraw();
		if (GetTabBandHeight() > 0 && GetActiveTab()) {
			// Measured from the window's own left, so the mark keeps to its tab
			// while the window is dragged, and kept inside the window's edge.
			UITab* front = GetActiveTab();
			const unsigned int width = front->GetTabSize() > 2 ? front->GetTabSize() - 2 : 0;
			const int place = (int)(front->GetTabX() - GetX()) + 1;
			const int at = front != markedTab ? tabMark.Toward(place) : tabMark.Follow(place);
			markedTab = front;
			Boxhook::Draw(GetX() + (unsigned int)at, front->GetTabY() + TAB_HEIGHT - UI_TAB_MARK, width,
				UI_TAB_MARK, Tokens::Fill::Accent, BTNormal);
		}
		DrawChrome();
		// Last, so it sits over whatever the tab drew into the corner.
		DrawResizeGrip();
	}
}

void UI::EnsureInBounds() {
	unsigned int screenWidth = Hook::GetScreenWidth();
	unsigned int screenHeight = Hook::GetScreenHeight();

	// With no resolution to go by there is nothing meaningful to clamp against,
	// and guessing would move the window off its saved position.
	if (screenWidth == 0 || screenHeight == 0)
		return;

	// There is a canvas to measure against now, so a window that had no
	// remembered size can be given one.
	ResolveDefaultSize();

	if (IsMinimized()) {
		// A collapsed window is only as wide as its title bar, so clamping it
		// against the full window width would drag wide windows back off their
		// saved position every frame.
		SetMinimizedX(WithinScreen((int)GetMinimizedX(), (int)GetBarWidth(), (int)screenWidth));
		SetMinimizedY(WithinScreen((int)GetMinimizedY(), TITLE_BAR_HEIGHT, (int)screenHeight));
	}
	else {
		// A window resized on a bigger screen, or saved before a resolution
		// change, is brought back to something that fits before its position is
		// considered, since the position depends on the size. Only for windows
		// that can be resized at all: a fixed one is the size its contents were
		// laid out for and must be left alone.
		if (IsResizable()) {
			if (GetXSize() > screenWidth)
				SetXSize(screenWidth);
			if (GetYSize() > screenHeight)
				SetYSize(screenHeight);
			if (GetXSize() < GetMinXSize())
				SetXSize(GetMinXSize());
			if (GetYSize() < GetMinYSize())
				SetYSize(GetMinYSize());
		}

		SetX(WithinScreen((int)GetX(), (int)GetXSize(), (int)screenWidth));
		SetY(WithinScreen((int)GetY(), (int)GetYSize(), (int)screenHeight));
	}
}

void UI::SetDragged(bool state, bool write_file) {
	Lock(); 
	dragged = state; 
	if (!state && write_file) {
		WritePrivateProfileString(configKey.c_str(), "X", to_string<unsigned int>(GetX()).c_str(), string(BH::path + "UI.ini").c_str());
		WritePrivateProfileString(configKey.c_str(), "Y", to_string<unsigned int>(GetY()).c_str(), string(BH::path + "UI.ini").c_str());
		if (hasBar) {
			WritePrivateProfileString(configKey.c_str(), "minimizedX", to_string<unsigned int>(GetMinimizedX()).c_str(), string(BH::path + "UI.ini").c_str());
			WritePrivateProfileString(configKey.c_str(), "minimizedY", to_string<unsigned int>(GetMinimizedY()).c_str(), string(BH::path + "UI.ini").c_str());
		}
	}
	Unlock(); 
}

void UI::SetDragged(bool state) {
    SetDragged(state, false);
}

void UI::SetVisible(bool newState) {
	visible = newState;
}

void UI::SetMinimized(bool newState) {
	if (newState == minimized)
		return;
	Lock();
	minimized = newState;
	WritePrivateProfileString(configKey.c_str(), "Minimized", to_string<bool>(newState).c_str(), string(BH::path + "UI.ini").c_str());
	Unlock(); 
};

bool UI::OnLeftClick(bool up, unsigned int mouseX, unsigned int mouseY) {
	// A window that isn't being drawn must not swallow the click.
	if (!IsVisible())
		return false;

	// Let go of the grip wherever the button comes up, since a resize usually
	// ends with the cursor away from the corner it started at.
	if (up && IsResizing()) {
		SetResizing(false, true);
		return true;
	}
	if (IsMinimized() && hasBar) {
		int yPos = GetMinimizedY();
		int xSize = GetBarWidth();
		int inPos = InPos(Hook::GetMouseX(), Hook::GetMouseY(), GetMinimizedX(), yPos, xSize, TITLE_BAR_HEIGHT);
		if (inPos /*&& GetAsyncKeyState(VK_CONTROL)*/) 
		{
			if(GetAsyncKeyState(VK_CONTROL))
			{
				if (up && onBarOpened) {
					onBarOpened();
				} else if (up) {
					SetMinimized(false);
					SetActive(true);
					Sort(this);
				}
				return true;
			}
			else if (GetAsyncKeyState(VK_SHIFT) && !up) {
				SetDragged(true);
				dragX = mouseX - GetMinimizedX();
				dragY = mouseY - GetMinimizedY();
				startX = mouseX;
				startY = mouseY;
			}
			else
			{
				SetDragged(false, true);
			}
			return true;
		}
	}
	// The grip sits inside the window, so it has to be offered the click before
	// the window itself takes it and starts a drag or a tab switch.
	if (InResizeGrip(mouseX, mouseY)) {
		SetActive(true);
		Sort(this);
		if (!up) {
			SetResizing(true);
			// Hold the corner wherever it was taken hold of, so the window
			// doesn't jump to put its corner under the cursor.
			resizeGrabX = (GetX() + GetXSize()) - mouseX;
			resizeGrabY = (GetY() + GetYSize()) - mouseY;
		}
		return true;
	}

	// The button that puts the window away is on the title bar, so it is offered
	// the click before the bar takes it for a drag. Pressed and let go of on the
	// button, it does what a right click on the bar does.
	if (InCloseButton(mouseX, mouseY) || (up && closePressed)) {
		const bool close = up && closePressed && InCloseButton(mouseX, mouseY);
		closePressed = !up;
		SetActive(true);
		Sort(this);
		if (close)
			CloseAsked();
		return true;
	}

	if (InTitle(mouseX, mouseY) && !IsMinimized()) {
		if (!up)
		{
			SetDragged(true);
			dragX = mouseX - GetX();
			dragY = mouseY - GetY();
			startX = mouseX;
			startY = mouseY;
		} 
		else
		{
			SetDragged(false, true);
		}
		SetActive(true);
		Sort(this);
		return true;
	} else if (InWindow(mouseX, mouseY) && !IsMinimized()) {
		SetActive(true);
		Sort(this);
		if (up) {
			for (list<UITab*>::iterator it = Tabs.begin(); it != Tabs.end(); it++) {
				if ((*it)->IsHovering(mouseX, mouseY)) {
					SetCurrentTab(*it);
					return true;
				}
			}
		}
		return true;
	}
	SetActive(false);
	SetDragged(false, false);
	SetResizing(false);
	return false;
}

bool UI::OnRightClick(bool up, unsigned int mouseX, unsigned int mouseY) {
	const bool pressed = titleRightPressed;
	titleRightPressed = false;
	if (!IsOpenAt(GetVisibility(), mouseX, mouseY))
		return false;
	if (InTitle(mouseX, mouseY)) {
		if (!up)
			titleRightPressed = true;
		else if (pressed)
			CloseAsked();
	}
	return true;
}

void UI::CloseAsked() {
	if (!mayClose || mayClose())
		SetMinimized(true);
}

bool UI::IsCoveredAt(unsigned int x, unsigned int y) {
	for (list<UI*>::iterator it = UIs.begin(); it != UIs.end(); it++) {
		UI* other = *it;
		if (other == this || other->GetZOrder() >= GetZOrder())
			continue;
		if (other->IsOpenAt(GetVisibility(), x, y))
			return true;
	}
	return false;
}

bool UI::At(HookVisibility screen, unsigned int x, unsigned int y) {
	for (UI* each : UIs)
		if (each->IsOpenAt(screen, x, y))
			return true;
	return false;
}

bool UI::HasMouse(HookVisibility screen, unsigned int x, unsigned int y) {
	return Overlays::At(screen, x, y) || At(screen, x, y);
}

bool UI::IsCoveredIn(unsigned int x, unsigned int y, unsigned int width, unsigned int height) {
	for (UI* other : UIs) {
		if (other == this || other->GetZOrder() >= GetZOrder())
			continue;
		if (!other->IsVisible() || other->IsMinimized() ||
				other->GetVisibility() != GetVisibility())
			continue;
		if (x < other->GetX() + other->GetXSize() && other->GetX() < x + width &&
				y < other->GetY() + other->GetYSize() && other->GetY() < y + height)
			return true;
	}
	return false;
}

// Brings a window to the front. One window has focus at a time and it is the
// one in front, so every other window gives focus up here: a click on one
// window is never offered to the others, which would otherwise go on believing
// they had it.
void UI::Sort(UI* zero) {
	int zOrder = 1;
	for (list<UI*>::iterator it = UIs.begin(); it != UIs.end(); it++, zOrder++) {
		if ((*it) == zero) {
			(*it)->SetZOrder(0);
			zOrder--;
		} else {
			(*it)->SetZOrder(zOrder);
			(*it)->SetActive(false);
		}
	}
}

/* UI Helper functions 
 *	Static functions to aid in sending events to UIs.
 */
 
bool ZSortClick (UI* one, UI* two) {
	return one->GetZOrder() < two->GetZOrder();
}
bool ZSortDraw (UI* one, UI* two) {
	return one->GetZOrder() > two->GetZOrder();
}

// Drawn once per screen, and only the windows that belong to the screen being
// drawn. Called from the in game draw and from the out of game one both, which
// is what lets a window be laid out on the login screen.
void UI::Draw(HookVisibility screen) {
	UIs.sort(ZSortDraw);
	for (list<UI*>::iterator it = UIs.begin(); it!=UIs.end(); ++it) {
			(*it)->Lock();
			if ((*it)->GetVisibility() == screen) {
				(*it)->OnDraw();
				Hook::DrawFocusMark(*it);
				// Before the next window, so one in front of this one is drawn
				// over what hangs over this one too.
				Overlays::DrawOver(*it);
			}
			(*it)->Unlock();
	}
}	

bool UI::LeftClick(HookVisibility screen, bool up, unsigned int mouseX, unsigned int mouseY) {
	UIs.sort(ZSortClick);
	for (list<UI*>::iterator it = UIs.begin(); it!=UIs.end(); ++it) {
		(*it)->Lock();
		if ((*it)->GetVisibility() != screen) {
			(*it)->Unlock();
			continue;
		}
		if ((*it)->OnLeftClick(up, mouseX, mouseY)) {
			(*it)->Unlock();
			return true;
		}
		(*it)->Unlock();
	}
	return false;
}

bool UI::RightClick(HookVisibility screen, bool up, unsigned int mouseX, unsigned int mouseY) {
	UIs.sort(ZSortClick);
	for (list<UI*>::iterator it = UIs.begin(); it!=UIs.end(); ++it) {
		(*it)->Lock();
		if ((*it)->GetVisibility() != screen) {
			(*it)->Unlock();
			continue;
		}
		if ((*it)->OnRightClick(up, mouseX, mouseY)) {
			(*it)->Unlock();
			return true;
		}
		(*it)->Unlock();
	}
	return false;
}
