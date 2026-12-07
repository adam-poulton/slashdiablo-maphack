#include "ChatLink.h"
#include <algorithm>
#include "LinkDescribe.h"
#include "LinkLive.h"
#include "../../BH.h"
#include "../../Constants.h"
#include "../../D2Helpers.h"
#include "../../D2Ptrs.h"
#include "../../D2Structs.h"
#include "../../Patch.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/Molecules/Tooltiphook/Tooltiphook.h"
#include "../Settings/SettingsRegistry.h"
#ifdef BH_AGENT
#include <fstream>
#include "LinkFuzz.h"
#include "../../StringUtil.h"
#include "../../TableReader.h"
#endif

using namespace ItemLink;

ChatLink* ChatLink::self = NULL;

namespace {

// The longest message the game sends: it narrows the input to at most 255
// bytes and a terminator.
const size_t MaxMessage = 255;

// The chat lines' font, which the game sets before it draws or wraps them.
const DWORD ChatFont = 13;

// D2Client 0x70CC1 to 0x70D26: the input wraps to the screen's width less
// 265, takes at most three lines, and a third line no wider than the
// screen's width less 275.
const int InputWrapMargin = 0x109;
const int InputLastLineMargin = 0x113;
const DWORD InputLines = 3;

// D2Client 0x7B730: chat lines are 15 pixels apart and drawn on their
// baseline.
const int LineAscent = 13;
const int LineDescent = 2;

// A chat message (D2Client 0x7D850): up to six wrapped lines at +0, how many
// at +0x18, the tick it expires at at +0x1E.
const int MessageLineCount = 0x18;
const int MessageExpiry = 0x1E;
const DWORD MessageLines = 6;

// How long past now a hovered message is kept from expiring.
const DWORD HoverKeep = 1500;

// A message log entry (D2Client 0x68121 to 0x682F2) holds its six lines
// inline, 0x400 characters apart; the game finds the entry by the address
// 0x300A past its first line.
const int LogEntryToFirstLine = 0x300A;
const int LogLineStride = 0x400;

// The message log keeps the last 128 messages printed (D2Client 0x7B9C9), and
// the chat lines on screen are among them; a printed message that held links
// is kept as long as it can still be in either.
const size_t PrintedKept = 0x80;

const char* const ModifierNames[] = { "Shift", "Ctrl", "Alt" };
const int ModifierKeys[] = { VK_SHIFT, VK_CONTROL, VK_MENU };

std::wstring Widen(const std::string& text) {
	if (text.empty())
		return L"";
	int length = MultiByteToWideChar(CODE_PAGE, 0, text.c_str(), (int)text.length(), NULL, 0);
	std::wstring out(length, L'\0');
	MultiByteToWideChar(CODE_PAGE, 0, text.c_str(), (int)text.length(), &out[0], length);
	return out;
}

std::string Narrow(const std::wstring& text) {
	std::string out;
	for (size_t i = 0; i < text.length(); i++)
		out += (text[i] < 0x80) ? (char)text[i] : '?';
	return out;
}

bool HasPlaceholder(const std::wstring& text) {
	for (size_t i = 0; i < text.length(); i++) {
		if (LinkText::IsPlaceholder(text[i]))
			return true;
	}
	return false;
}

wchar_t* ChatBuffer() {
	return (wchar_t*)p_D2CLIENT_ChatMsg;
}

void WriteChat(const std::wstring& text) {
	size_t length = (std::min)(text.length(), MaxMessage);
	memcpy(ChatBuffer(), text.c_str(), length * sizeof(wchar_t));
	ChatBuffer()[length] = 0;
	*p_D2CLIENT_ChatMsgLength = (DWORD)length;
}

// A chat message's lines as the game keeps them, and whether it kept all six
// it has room for, so that the text may have run on past them.
std::vector<std::wstring> MessageText(const BYTE* message, bool& truncated) {
	std::vector<std::wstring> lines;
	DWORD count = *(const WORD*)(message + MessageLineCount);
	if (count > MessageLines)
		count = MessageLines;
	for (DWORD i = 0; i < count; i++) {
		const wchar_t* line = ((const wchar_t* const*)message)[i];
		lines.push_back(line ? line : L"");
	}
	truncated = count == MessageLines;
	return lines;
}

// Where PrintGameString carries on after the seven bytes the patch over its
// entry takes: sub esp,0x14; push ebx; push ebp; push esi; push edi.
DWORD printResume = 0;

__declspec(naked) void __stdcall PrintGameString_Original(wchar_t* message, int color) {
	__asm {
		sub esp, 0x14
		push ebx
		push ebp
		push esi
		push edi
		jmp printResume
	}
}

void __stdcall PrintGameString_Interception(wchar_t* message, int color) {
	ChatLink::Print(message, color);
}

const wchar_t* ChatInputText() {
	return ChatLink::InputText();
}

// Stands in for `lea edx, [esp+0x4c]; lea ecx, [esp+0x50]` ahead of the input
// line's wrap (fastcall: text, DWORD* lines; then width), so what wraps is the
// display text rather than the game's copy of the message. That copy holds 256
// characters, and names and colour codes make the display text longer.
__declspec(naked) void ChatInputText_Interception() {
	__asm {
		call ChatInputText
		mov ecx, eax
		lea edx, [esp + 0x50]
		ret
	}
}

// D2Client 0x6EEC0 copies a message from the input's history into the input
// buffer. Its first instruction, `mov eax, [history index]`, is the five
// bytes the patch takes.
DWORD recallIndex = 0;
DWORD recallResume = 0;

__declspec(naked) void ChatRecall_Original() {
	__asm {
		mov eax, recallIndex
		mov eax, [eax]
		jmp recallResume
	}
}

void ChatRecalled() {
	ChatLink::Recalled();
}

__declspec(naked) void ChatRecall_Interception() {
	__asm {
		call ChatRecall_Original
		call ChatRecalled
		ret
	}
}

void __fastcall ChatLineDraw(const wchar_t* text, int x, int y, DWORD color, DWORD unk,
		BYTE* message, DWORD index) {
	ChatLink::DrawLine(text, x, y, color, unk, message, index);
}

// Stand in for the call to D2Win's DrawText (fastcall: text, x; then y,
// colour, 0 on the stack) in the chat line loop, where ebx is the message.
// The index of the message's line is in edi at 0x7B8FE, and at [esp+0x18] of
// the loop's frame at 0x7B872, where each line is wrapped again and edi holds
// the y.
__declspec(naked) void ChatLineDraw_Interception() {
	__asm {
		push edi
		push ebx
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		call ChatLineDraw
		ret 0xC
	}
}

__declspec(naked) void PanelChatLineDraw_Interception() {
	__asm {
		push dword ptr [esp + 0x28]
		push ebx
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		call ChatLineDraw
		ret 0xC
	}
}

// D2Client 0x67AF0 draws one line of the message log: stdcall(text, x, y,
// colour), with the log in ebx. It cuts the text to the log's width, which
// is the width at +0x180710 less 0x32.
DWORD logLineDraw = 0;
const int LogWidth = 0x180710;
const int LogWidthMargin = 0x32;

void LogLineDraw_Original(const BYTE* log, const wchar_t* text, int x, int y,
		DWORD color) {
	DWORD function = logLineDraw;
	__asm {
		push ebx
		mov eax, log
		push color
		push y
		push x
		push text
		mov ebx, eax
		call function
		pop ebx
	}
}

void __stdcall LogLineDraw(const BYTE* log, const wchar_t* text, int x, int y,
		DWORD color, const BYTE* entry) {
	int right = x + *(const int*)(log + LogWidth) - LogWidthMargin;
	LogLineDraw_Original(log, ChatLink::LogLine(text, x, y, right, entry), x, y, color);
}

// Stands in for the call to 0x67AF0 at each of the six lines of a log entry,
// where [esp+0x10] of the caller's frame is the address that finds the entry.
__declspec(naked) void LogLineDraw_Interception() {
	__asm {
		push dword ptr [esp + 0x24]
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		push dword ptr [esp + 0x14]
		push ebx
		call LogLineDraw
		ret 0x10
	}
}

const wchar_t* __stdcall OverheadText(const wchar_t* text) {
	return ChatLink::OverheadText(text);
}

// Stands in for `mov ecx, [esp+0x24]; mov edi, eax` in D2Client 0x7CA40,
// which draws the text over a unit's head: ecx is the text it is about to
// wrap, its stack argument.
__declspec(naked) void OverheadText_Interception() {
	__asm {
		mov edi, eax
		push dword ptr [esp + 0x28]
		call OverheadText
		mov ecx, eax
		ret
	}
}

// D2Multi's PrintChannelText widens a line into a buffer of 0x240 characters
// and adds that to the chat box, so a rewritten line keeps to the same.
const size_t ChannelLimit = 0x23F;

// How many of the chat box's lines that hold links are remembered: more than
// the box shows, so a line scrolled back to is still found.
const size_t ChannelKept = 0x100;

// A D2Win textbox's first and last line at +0x48 and +0x4C, the first it
// shows at +0x50, which its draw starts from, and its font at +0x94; a line's
// text is its first word, the next line at +0x1C.
const int BoxFirst = 0x48;
const int BoxLast = 0x4C;
const int BoxTopShown = 0x50;
const int BoxFont = 0x94;
const int NodeNext = 0x1C;

// How far below a textbox line's baseline its descenders reach.
const int ChannelDescent = 2;

const BYTE* NodeAfter(const BYTE* node) {
	return *(const BYTE* const*)(node + NodeNext);
}

const wchar_t* NodeText(const BYTE* node) {
	return *(const wchar_t* const*)node;
}

// Whether a control is among those D2Win draws, which it stops being when its
// screen is left.
bool Drawn(const Control* control) {
	for (const Control* at = *p_D2WIN_FirstControl; at; at = at->pNext) {
		if (at == control)
			return true;
	}
	return false;
}

// The call at D2Multi 0xFCEB pushes the colour, 0 and 1 for D2Win #10000 and
// passes the box and text in ecx and edx, which is this function's own
// convention, so the call goes straight here.
void __fastcall ChannelText_Interception(void* box, const wchar_t* text, DWORD color,
		DWORD flag, DWORD mode) {
	ChatLink::ChannelText(box, text, color, flag, mode);
}

void __stdcall ChannelLineDraw(const BYTE* box, const BYTE* node, DWORD column,
		const wchar_t* text, int x, int y) {
	ChatLink::ChannelLineDraw(box, node, column, text, x, y);
}

// Stands in for the call to D2Win's DrawTextBuffer at 0x915C (x in eax, then
// the text, y, 0, colour and 0 on the stack, ret 0x14), where esi is the box,
// ebp the line and ebx the column, and draws the line as the game would once
// the line is hit tested.
__declspec(naked) void ChannelLineDraw_Interception() {
	__asm {
		pushad
		push dword ptr [esp + 0x28]
		push eax
		push dword ptr [esp + 0x2C]
		push ebx
		push ebp
		push esi
		call ChannelLineDraw
		popad
		jmp D2WIN_DrawTextBuffer
	}
}

Patch* channelTextPatch = new Patch(Call, D2MULTI, { 0xFCEB, 0 },
	(int)ChannelText_Interception, 5);
Patch* channelLinePatch = new Patch(Call, D2WIN, { 0x915C, 0 },
	(int)ChannelLineDraw_Interception, 5);

Patch* inputTextPatch = new Patch(Call, D2CLIENT, { 0x703CD, 0 },
	(int)ChatInputText_Interception, 8);
Patch* recallPatch = new Patch(Jump, D2CLIENT, { 0x6EEC0, 0 },
	(int)ChatRecall_Interception, 5);
Patch* printPatch = new Patch(Jump, D2CLIENT, { 0x7D850, 0 },
	(int)PrintGameString_Interception, 7);
Patch* lineDrawPatch = new Patch(Call, D2CLIENT, { 0x7B8FE, 0 },
	(int)ChatLineDraw_Interception, 5);
Patch* panelLineDrawPatch = new Patch(Call, D2CLIENT, { 0x7B872, 0 },
	(int)PanelChatLineDraw_Interception, 5);
Patch* overheadPatch = new Patch(Call, D2CLIENT, { 0x7CA93, 0 },
	(int)OverheadText_Interception, 6);
Patch* logLinePatches[] = {
	new Patch(Call, D2CLIENT, { 0x681B2, 0 }, (int)LogLineDraw_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x681F2, 0 }, (int)LogLineDraw_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x68232, 0 }, (int)LogLineDraw_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x68272, 0 }, (int)LogLineDraw_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x682B2, 0 }, (int)LogLineDraw_Interception, 5),
	new Patch(Call, D2CLIENT, { 0x682F2, 0 }, (int)LogLineDraw_Interception, 5),
};

std::vector<Patch*> AllPatches() {
	std::vector<Patch*> patches = { inputTextPatch, recallPatch, printPatch,
		lineDrawPatch, panelLineDrawPatch, overheadPatch, channelTextPatch,
		channelLinePatch };
	patches.insert(patches.end(), logLinePatches,
		logLinePatches + sizeof(logLinePatches) / sizeof(logLinePatches[0]));
	return patches;
}

}	// namespace

ChatLink::ChatLink() : Module("Chat Link"), enabled(true), modifier(0),
		slots(LinkText::Slots), pendingItem(0), hovering(false), tooltip(NULL),
		tooltipSet(false), channelHovering(false), channelTooltip(NULL),
		channelTooltipSet(false), pieceMessage(NULL), pieceIndex(0), pieceEnd(0) {
	hoveredRect = RECT();
	channelRect = RECT();
	self = this;
}

void ChatLink::OnLoad() {
	printResume = Patch::GetDllOffset(D2CLIENT, 0x7D857);
	recallIndex = Patch::GetDllOffset(D2CLIENT, 0x113F5C);
	recallResume = Patch::GetDllOffset(D2CLIENT, 0x6EEC5);
	logLineDraw = Patch::GetDllOffset(D2CLIENT, 0x67AF0);
	LoadConfig();
	ApplyPatches();

	Settings::AddHeading(GetName(), Settings::Category::Input, "Item links");
	Settings::AddBool(GetName(), Settings::Category::Input, "Item Links",
		"Link items in chat", &enabled,
		"With the chat box open, hold the modifier and left click an item to put a "
		"link to it in your message. Links others send read as the item's name, with "
		"its tooltip under the cursor.");
	Settings::AddEnum(GetName(), Settings::Category::Input, "Item Link Modifier",
		"Link modifier", &modifier,
		std::vector<std::string>(ModifierNames, ModifierNames + 3),
		"The key held while clicking an item to link it.", "Item Links");
}

void ChatLink::OnUnload() {
	std::vector<Patch*> patches = AllPatches();
	for (size_t i = 0; i < patches.size(); i++)
		patches[i]->Remove();
}

void ChatLink::LoadConfig() {
	enabled = true;
	BH::config->ReadBoolean("Item Links", enabled);
	BH::config->ReadInt("Item Link Modifier", modifier, 0);
	if (modifier >= 3)
		modifier = 0;
}

void ChatLink::OnSettingsChanged(const vector<string>& keys) {
	ApplyPatches();
}

// At load, before the lobby is reached, and after that as settings change,
// which they do on the game's main thread, the only thread that runs the code
// these patch. Settings are only noticed changing in a game.
void ChatLink::ApplyPatches() {
	std::vector<Patch*> patches = AllPatches();
	for (size_t i = 0; i < patches.size(); i++) {
		if (enabled)
			patches[i]->Install();
		else
			patches[i]->Remove();
	}
}

void ChatLink::OnGameExit() {
	std::lock_guard<std::mutex> lock(printedLock);
	printed.clear();
	hovering = false;
	if (tooltip)
		tooltip->SetActive(false);
}

bool ChatLink::ModifierHeld() {
	return (GetKeyState(ModifierKeys[modifier]) & 0x8000) != 0;
}

// The item a click would link: the one under the cursor in a panel, or else
// the unit under it in the world, when that is an item.
UnitAny* ChatLink::Target() {
	UnitAny* item = *p_D2CLIENT_SelectedInvItem;
	if (item)
		return item;
	UnitAny* unit = D2CLIENT_GetSelectedUnit();
	return (unit && unit->dwType == UNIT_ITEM) ? unit : NULL;
}

bool ChatLink::WantsClick() {
	return self && self->enabled && D2CLIENT_GetPlayerUnit() &&
		D2CLIENT_GetUIState(UI_CHAT_CONSOLE) && self->ModifierHeld() &&
		!D2CLIENT_GetCursorItem() && Target();
}

void ChatLink::OnLeftClick(bool up, unsigned int x, unsigned int y, bool* block) {
	if (up || !WantsClick())
		return;
	pendingItem = Target()->dwUnitId;
	*block = true;
}

void ChatLink::OnLoop() {
	DWORD id = pendingItem.exchange(0);
	if (id == 0 || !D2CLIENT_GetUIState(UI_CHAT_CONSOLE))
		return;
	UnitAny* item = D2CLIENT_FindServerSideUnit(id, UNIT_ITEM);
	if (!item)
		return;
	switch (Insert(item)) {
	case NoSlot:
		::Print("\377c4BH:\377c0 A message holds at most %u item links.", LinkText::Slots);
		break;
	case NoRoom:
		::Print("\377c4BH:\377c0 There is no room left in the message for that item's link.");
		break;
	default:
		break;
	}
}

// Whether a message would still fit the input box once its links read as
// names, worked out the way the game works out whether a character fits.
bool ChatLink::Fits(const std::wstring& message) {
	std::wstring shown = LinkText::Display(message, slots);
	int width = (int)*p_D2CLIENT_ScreenSizeX - InputWrapMargin;
	DWORD oldFont = D2WIN_SetTextSize(ChatFont);
	DWORD lines = 0;
	void* wrapped = D2WIN_WrapText(shown.c_str(), &lines, width);
	int lastWidth = 0;
	for (DWORD* node = (DWORD*)wrapped; node; node = (DWORD*)node[1])
		lastWidth = D2WIN_GetTextWidth((const wchar_t*)node[0]);
	if (wrapped)
		D2WIN_FreeWrappedText(wrapped);
	D2WIN_SetTextSize(oldFont);
	if (lines > InputLines)
		return false;
	return lines < InputLines ||
		lastWidth <= (int)*p_D2CLIENT_ScreenSizeX - InputLastLineMargin;
}

ChatLink::Refusal ChatLink::Insert(UnitAny* item) {
	if (!tables.Ready())
		return NoItem;
	Link link;
	if (!LinkLive::Read(item, tables, link))
		return NoItem;

	std::wstring message = ChatBuffer();
	unsigned int slot = 0;
	while (slot < LinkText::Slots &&
			message.find(LinkText::Placeholder(slot)) != std::wstring::npos)
		slot++;
	if (slot == LinkText::Slots)
		return NoSlot;

	LinkText::Slot previous = slots[slot];
	slots[slot].text = Encode(link, tables);
	slots[slot].name = Widen(LinkDescribe::Name(link, tables));
	slots[slot].color = LinkText::ColorChar(LinkDescribe::Color(link));
	slots[slot].used = true;

	std::wstring candidate = message + LinkText::Placeholder(slot);
	if (LinkText::Expand(candidate, slots).length() > MaxMessage || !Fits(candidate)) {
		slots[slot] = previous;
		return NoRoom;
	}
	WriteChat(candidate);
	return Inserted;
}

// A message recalled into the box holds its links as text. Each becomes a
// placeholder again, so it reads and deletes as one.
void ChatLink::CollapseRecalled() {
	std::wstring message = ChatBuffer();
	std::vector<LinkText::Found> found = LinkText::FindLinks(message);
	if (found.empty() || !tables.Ready())
		return;
	std::wstring out;
	size_t at = 0;
	bool changed = false;
	for (size_t i = 0; i < found.size(); i++) {
		Link link;
		std::string text = Narrow(message.substr(found[i].start, found[i].length));
		unsigned int slot = 0;
		while (slot < LinkText::Slots &&
				(message.find(LinkText::Placeholder(slot)) != std::wstring::npos ||
				 out.find(LinkText::Placeholder(slot)) != std::wstring::npos))
			slot++;
		if (slot == LinkText::Slots || !Decode(text, tables, link))
			continue;
		slots[slot].text = text;
		slots[slot].name = Widen(LinkDescribe::Name(link, tables));
		slots[slot].color = LinkText::ColorChar(LinkDescribe::Color(link));
		slots[slot].used = true;
		out += message.substr(at, found[i].start - at);
		out += LinkText::Placeholder(slot);
		at = found[i].start + found[i].length;
		changed = true;
	}
	if (!changed)
		return;
	out += message.substr(at);
	WriteChat(out);
}

void ChatLink::Recalled() {
	if (self && self->enabled)
		self->CollapseRecalled();
}

const wchar_t* ChatLink::InputText() {
	if (!self)
		return ChatBuffer();
	self->display = LinkText::Display(ChatBuffer(), self->slots);
	return self->display.c_str();
}

/*
 * Runs in the window procedure ahead of the game's own handler for the same
 * character, which edits the same buffer on the same thread; that is why the
 * message is rewritten here rather than handed to the game loop.
 */
bool ChatLink::OnChatChar(WPARAM c) {
	if (!self || !self->enabled)
		return false;
	if (LinkText::IsPlaceholder((wchar_t)c))
		return true;

	std::wstring message = ChatBuffer();
	if (!HasPlaceholder(message))
		return false;

	if (c == L'\r') {
		WriteChat(LinkText::Expand(message, self->slots));
		return false;
	}
	if (c < 0x20)
		return false;
	std::wstring candidate = message + (wchar_t)c;
	return LinkText::Expand(candidate, self->slots).length() > MaxMessage ||
		!self->Fits(candidate);
}

std::wstring ChatLink::Rewrite(const std::wstring& message, wchar_t base, Printed& entry,
		bool restate, size_t limit) {
	std::vector<LinkText::Found> found = LinkText::FindLinks(message);
	std::vector<LinkText::Named> named;
	std::vector<Link> links;
	for (size_t i = 0; i < found.size(); i++) {
		Link link;
		if (!Decode(Narrow(message.substr(found[i].start, found[i].length)), tables, link))
			continue;
		LinkText::Named name;
		name.start = found[i].start;
		name.length = found[i].length;
		name.name = Widen(LinkDescribe::Name(link, tables));
		name.color = LinkText::ColorChar(LinkDescribe::Color(link));
		named.push_back(name);
		links.push_back(link);
	}
	LinkText::Renamed renamed = LinkText::Rename(message, named, base, restate, limit);
	entry.spans = renamed.spans;
	for (size_t i = 0; i < renamed.links.size(); i++)
		entry.links.push_back(links[renamed.links[i]]);
	return renamed.text;
}

void ChatLink::Print(wchar_t* message, int color) {
	if (!self || !message || !wcschr(message, (wchar_t)Opener) || !self->tables.Ready()) {
		PrintGameString_Original(message, color);
		return;
	}
	Printed entry;
	entry.base = LinkText::ColorChar((unsigned int)color);
	entry.text = self->Rewrite(message, entry.base, entry);
	if (entry.spans.empty()) {
		PrintGameString_Original(message, color);
		return;
	}
	std::vector<wchar_t> buffer(entry.text.begin(), entry.text.end());
	buffer.push_back(0);
	PrintGameString_Original(&buffer[0], color);

	std::lock_guard<std::mutex> lock(self->printedLock);
	self->printed.push_back(entry);
	if (self->printed.size() > PrintedKept)
		self->printed.erase(self->printed.begin());
}

/*
 * A drawn piece of a printed message: the message is found by its lines, all
 * of them, so a line that only reads like part of a link message is never
 * taken for it. Returns the piece as it should be drawn, with the colour the
 * text before it left off in, and notes the link under the cursor.
 */
std::wstring ChatLink::Place(const std::vector<std::wstring>& lines, bool truncated,
		size_t index, const std::wstring& piece, size_t pieceAt, int x, int y, int right,
		bool* hit) {
	*hit = false;
	if (index >= lines.size() || piece.empty())
		return piece;

	std::lock_guard<std::mutex> lock(printedLock);
	const Printed* entry = NULL;
	std::vector<size_t> starts;
	for (size_t i = printed.size(); i-- > 0 && !entry; ) {
		if (LinkText::LayLines(printed[i].text, lines, truncated, starts))
			entry = &printed[i];
	}
	if (!entry)
		return piece;

	size_t offset = starts[index] + pieceAt;
	std::wstring drawn = piece;
	wchar_t carry = LinkText::ColorAt(entry->text, offset, entry->base);
	if (carry != entry->base &&
			!(piece.length() >= 2 && piece[0] == LinkText::ColorMark && piece[1] == L'c'))
		drawn = LinkText::ColorCode(carry) + piece;

	int mouseX = (int)*p_D2CLIENT_MouseX;
	int mouseY = (int)*p_D2CLIENT_MouseY;
	if (mouseY < y - LineAscent || mouseY > y + LineDescent)
		return drawn;
	std::vector<LinkText::Part> parts = LinkText::PartsInLine(entry->spans, offset,
		piece.length());
	for (size_t i = 0; i < parts.size(); i++) {
		int left = x + D2WIN_GetTextWidth(piece.substr(0, parts[i].start).c_str());
		int width = D2WIN_GetTextWidth(piece.substr(parts[i].start, parts[i].length).c_str());
		if (left + width > right)
			width = right - left;
		if (width <= 0 || mouseX < left || mouseX >= left + width)
			continue;
		*hit = true;
		hovering = true;
		hovered = entry->links[parts[i].span];
		hoveredRect.left = left;
		hoveredRect.top = y - LineAscent;
		hoveredRect.right = left + width;
		hoveredRect.bottom = y + LineDescent;
	}
	return drawn;
}

void ChatLink::DrawLine(const wchar_t* text, int x, int y, DWORD color, DWORD unk,
		BYTE* message, DWORD index) {
	if (!self || !text || !message) {
		D2WIN_DrawText(text, x, y, color, unk);
		return;
	}
	bool truncated = false;
	std::vector<std::wstring> lines = MessageText(message, truncated);
	if (index >= lines.size()) {
		D2WIN_DrawText(text, x, y, color, unk);
		return;
	}

	// The line itself, or with a side panel open one of the pieces the game
	// wraps it into again, which come in order.
	std::wstring piece = text;
	size_t pieceAt = 0;
	if (text != ((const wchar_t* const*)message)[index]) {
		if (self->pieceMessage != message || self->pieceIndex != index) {
			self->pieceMessage = message;
			self->pieceIndex = index;
			self->pieceEnd = 0;
		}
		pieceAt = lines[index].find(piece, self->pieceEnd);
		if (pieceAt == std::wstring::npos) {
			D2WIN_DrawText(text, x, y, color, unk);
			return;
		}
		self->pieceEnd = pieceAt + piece.length();
	}

	bool hit = false;
	std::wstring drawn = self->Place(lines, truncated, index, piece, pieceAt, x, y,
		INT_MAX, &hit);
	if (hit) {
		DWORD* expiry = (DWORD*)(message + MessageExpiry);
		DWORD keep = GetTickCount() + HoverKeep;
		if ((int)(*expiry - keep) < 0)
			*expiry = keep;
	}
	D2WIN_DrawText(drawn.c_str(), x, y, color, unk);
}

const wchar_t* ChatLink::LogLine(const wchar_t* text, int x, int y, int right,
		const BYTE* entry) {
	if (!self || !text || !entry)
		return text;
	const wchar_t* first = (const wchar_t*)(entry - LogEntryToFirstLine);
	std::vector<std::wstring> lines;
	for (DWORD i = 0; i < MessageLines && first[i * LogLineStride]; i++)
		lines.push_back(first + i * LogLineStride);
	ptrdiff_t distance = text - first;
	if (distance < 0 || distance % LogLineStride != 0 ||
			(size_t)(distance / LogLineStride) >= lines.size())
		return text;
	bool hit = false;
	self->logLine = self->Place(lines, lines.size() == MessageLines,
		(size_t)(distance / LogLineStride), text, 0, x, y, right, &hit);
	return self->logLine.c_str();
}

const wchar_t* ChatLink::OverheadText(const wchar_t* text) {
	if (!self || !self->enabled || !text || !wcschr(text, (wchar_t)Opener) ||
			!self->tables.Ready())
		return text;
	Printed entry;
	self->overhead = LinkText::RecolorAfterSpaces(self->Rewrite(text, L'0', entry), L'0');
	return self->overhead.c_str();
}

/*
 * A line for the lobby's chat box, colour codes already stripped. Its links
 * are written as names, with their colour restated after each space so the
 * box's wrap keeps it, and each line the box makes of it that holds part of a
 * name is remembered.
 */
void ChatLink::ChannelText(void* box, const wchar_t* text, DWORD color, DWORD flag,
		DWORD mode) {
	Control* control = (Control*)box;
	if (!self || !self->enabled || !box || !text || !wcschr(text, (wchar_t)Opener) ||
			!self->tables.Ready()) {
		D2WIN_AddBoxText(control, text, color, flag, mode);
		return;
	}
	Printed entry;
	entry.base = LinkText::ColorChar((unsigned int)color);
	entry.text = self->Rewrite(text, entry.base, entry, true, ChannelLimit);
	if (entry.spans.empty()) {
		D2WIN_AddBoxText(control, text, color, flag, mode);
		return;
	}

	const BYTE* before = *(const BYTE* const*)((const BYTE*)box + BoxLast);
	D2WIN_AddBoxText(control, entry.text.c_str(), color, flag, mode);

	// The lines added follow the box's last line before, unless the box let go
	// of that line to make room, when every line it holds is looked at.
	std::vector<const BYTE*> nodes;
	bool afterBefore = before == NULL;
	for (const BYTE* node = *(const BYTE* const*)((const BYTE*)box + BoxFirst); node;
			node = NodeAfter(node)) {
		if (afterBefore)
			nodes.push_back(node);
		else if (node == before)
			afterBefore = true;
	}
	if (!afterBefore) {
		for (const BYTE* node = *(const BYTE* const*)((const BYTE*)box + BoxFirst); node;
				node = NodeAfter(node))
			nodes.push_back(node);
	}

	// The added lines are the fewest last ones whose texts lay end to end over
	// the whole line; a wrap only drops characters, so no more than its length.
	std::vector<std::wstring> lines;
	std::vector<size_t> starts;
	size_t first = nodes.size();
	size_t covered = 0;
	for (size_t from = nodes.size(); from-- > 0 && first == nodes.size(); ) {
		const wchar_t* nodeText = NodeText(nodes[from]);
		lines.insert(lines.begin(), nodeText ? nodeText : L"");
		covered += lines.front().length();
		if (covered > entry.text.length())
			return;
		if (LinkText::LayLines(entry.text, lines, false, starts))
			first = from;
	}
	if (first == nodes.size())
		return;

	std::lock_guard<std::mutex> lock(self->channelLock);
	for (size_t i = 0; i < lines.size(); i++) {
		ChannelLine line;
		line.node = nodes[first + i];
		line.text = lines[i];
		line.parts = LinkText::PartsInLine(entry.spans, starts[i], lines[i].length());
		if (line.parts.empty())
			continue;
		for (size_t p = 0; p < line.parts.size(); p++) {
			line.links.push_back(entry.links[line.parts[p].span]);
			line.parts[p].span = p;
		}
		self->channelLines.push_back(line);
	}
	if (self->channelLines.size() > ChannelKept)
		self->channelLines.erase(self->channelLines.begin(),
			self->channelLines.end() - ChannelKept);
}

void ChatLink::ChannelLineDraw(const BYTE* box, const BYTE* node, DWORD column,
		const wchar_t* text, int x, int y) {
	if (!self || !self->enabled || column != 0 || !box || !node || !text ||
			box != (const BYTE*)*p_D2MULTI_ChannelBox)
		return;
	if (node == *(const BYTE* const*)(box + BoxTopShown))
		self->channelHovering = false;
	DWORD font = *(const DWORD*)(box + BoxFont);
	int mouseX = Drawing::Hook::GetMouseX();
	int mouseY = Drawing::Hook::GetMouseY();
	int top = y - (int)Drawing::BaselineOffset(font);
	if (mouseY < top || mouseY > y + ChannelDescent)
		return;
	const wchar_t* current = NodeText(node);
	if (!current)
		return;

	std::lock_guard<std::mutex> lock(self->channelLock);
	const ChannelLine* line = NULL;
	for (size_t i = self->channelLines.size(); i-- > 0 && !line; ) {
		if (self->channelLines[i].node == node && self->channelLines[i].text == current)
			line = &self->channelLines[i];
	}
	if (!line)
		return;

	std::wstring drawn = text;
	DWORD oldFont = D2WIN_SetTextSize(font);
	for (size_t i = 0; i < line->parts.size(); i++) {
		const LinkText::Part& part = line->parts[i];
		if (part.start >= drawn.length())
			continue;
		size_t length = (std::min)(part.length, drawn.length() - part.start);
		int left = x + D2WIN_GetTextWidth(drawn.substr(0, part.start).c_str());
		int width = D2WIN_GetTextWidth(drawn.substr(part.start, length).c_str());
		if (width <= 0 || mouseX < left || mouseX >= left + width)
			continue;
		self->channelHovering = true;
		self->channelHovered = line->links[part.span];
		self->channelRect.left = left;
		self->channelRect.top = top;
		self->channelRect.right = left + width;
		self->channelRect.bottom = y + ChannelDescent;
	}
	D2WIN_SetTextSize(oldFont);
}

// D2Win calls this after drawing each of the menu's controls, the hooks' pass
// first, so the tooltip is painted after every control drawn after the chat
// box, and the last paint is over them all. What was found under the cursor
// holds until the box draws its lines again.
void ChatLink::OnOOGDraw() {
	if (!channelHovering || !Drawn(*p_D2MULTI_ChannelBox))
		return;
	int mouseX = Drawing::Hook::GetMouseX();
	int mouseY = Drawing::Hook::GetMouseY();
	if (mouseX < channelRect.left || mouseX >= channelRect.right ||
			mouseY < channelRect.top || mouseY > channelRect.bottom)
		return;
	if (!channelTooltip) {
		channelTooltip = new Drawing::Tooltiphook(Drawing::OutOfGame, 0, 0);
		channelTooltip->SetFill(Drawing::Tokens::Fill::Base);
		channelTooltip->SetActive(false);
	}
	if (!channelTooltipSet || !(channelTooltipLink == channelHovered)) {
		channelTooltip->SetLines(LinkDescribe::Tooltip(channelHovered, tables));
		channelTooltipLink = channelHovered;
		channelTooltipSet = true;
	}
	channelTooltip->PlaceAbove(channelRect.left, channelRect.top,
		channelRect.right - channelRect.left, channelRect.bottom - channelRect.top);
	channelTooltip->Paint();
}

void ChatLink::OnDraw() {
	pieceMessage = NULL;
	if (!hovering) {
		if (tooltip)
			tooltip->SetActive(false);
		return;
	}
	hovering = false;
	if (!tooltip) {
		tooltip = new Drawing::Tooltiphook(Drawing::InGame, 0, 0);
		tooltip->SetFill(Drawing::Tokens::Fill::Base);
	}
	if (!tooltipSet || !(tooltipLink == hovered)) {
		tooltip->SetLines(LinkDescribe::Tooltip(hovered, tables));
		tooltipLink = hovered;
		tooltipSet = true;
	}
	tooltip->PlaceAbove(hoveredRect.left, hoveredRect.top,
		hoveredRect.right - hoveredRect.left, hoveredRect.bottom - hoveredRect.top);
	tooltip->SetActive(true);
}

#ifdef BH_AGENT

vector<ChatCommand> ChatLink::GetCommands() {
	return {
		{ "linkdump", {}, "", "Writes every carried item's link to linkdump.txt" },
		{ "link", {}, "<n>", "Prints the nth carried item's link as chat" },
		{ "linkfuzz", {}, "", "Describes random links against the game's tables" },
		{ "linkwrap", {}, "", "Writes how D2Win wraps coloured text to linkwrap.txt" },
		{ "linkover", {}, "<n>", "Puts the nth carried item's link over the player's head" },
	};
}

void ChatLink::OnUserInput(const wchar_t* msg, bool fromGame, bool* block) {
	*block = true;
	const std::string& command = GetInvokedCommand();
	if (command == "linkdump") {
		Dump();
	} else if (command == "linkfuzz") {
		std::vector<unsigned int> stats;
		for (int i = 0; i < ::Tables::ItemStatCost.size(); i++) {
			JSONObject* entry = ::Tables::ItemStatCost.entryAt(i);
			if (entry)
				stats.push_back((unsigned int)atoi(entry->getString("ID").c_str()));
		}
		LinkFuzz::Report report = LinkFuzz::Run(tables, stats, GetTickCount(), 20);
		std::ofstream out(BH::path + "linkfuzz.txt", std::ios::binary);
		out << "stats " << stats.size() << " links " << report.links << " lines " <<
			report.lines << " longest name " << report.longestName << " longest line " <<
			report.longestLine << " failures " << report.failures.size() << "\n";
		for (size_t i = 0; i < report.failures.size(); i++)
			out << report.failures[i] << "\n";
	} else if (command == "linkwrap") {
		std::ofstream out(BH::path + "linkwrap.txt", std::ios::binary);
		const wchar_t* sample = L"look \xFF" L"c3[Lizard's Small Charm of Good Luck]\xFF" L"c0 here";
		DWORD oldFont = D2WIN_SetTextSize(ChatFont);
		for (int width = 60; width <= 300; width += 60) {
			DWORD count = 0;
			void* wrapped = D2WIN_WrapText(sample, &count, width);
			out << "width " << width << " lines " << count << "\n";
			for (DWORD* node = (DWORD*)wrapped; node; node = (DWORD*)node[1]) {
				std::wstring line = (const wchar_t*)node[0];
				std::string shown;
				for (size_t i = 0; i < line.length(); i++)
					shown += line[i] == 0xFF ? std::string("<FF>") : std::string(1, (char)line[i]);
				out << "  |" << shown << "|\n";
			}
			if (wrapped)
				D2WIN_FreeWrappedText(wrapped);
		}
		D2WIN_SetTextSize(oldFont);
	} else if (command == "linkover") {
		Overhead((unsigned int)_wtoi(msg));
	} else {
		Echo((unsigned int)_wtoi(msg));
	}
}

namespace {

// D2Client 0x560B0, which appends an item's blue property lines to the buffer
// in edi: stdcall(item, 1, 0).
void GameProperties(UnitAny* item, wchar_t* buffer) {
	DWORD function = Patch::GetDllOffset(D2CLIENT, 0x560B0);
	__asm {
		push edi
		mov edi, buffer
		push 0
		push 1
		push item
		call function
		pop edi
	}
}

std::vector<UnitAny*> CarriedItems() {
	std::vector<UnitAny*> items;
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!player || !player->pInventory)
		return items;
	for (UnitAny* item = D2COMMON_GetItemFromInventory(player->pInventory); item;
			item = D2COMMON_GetNextItemFromInventory(item))
		items.push_back(item);
	return items;
}

// The order D2Common sorted the described stats into at load, which D2Client
// 0x55D10 walks: a WORD per stat at +0xBD8 of the data tables, and how many
// at +0xBDC.
std::vector<unsigned int> GameWalk() {
	std::vector<unsigned int> walk;
	BYTE* tables = (BYTE*)*p_D2COMMON_sgptDataTable;
	if (!tables)
		return walk;
	const short* order = *(const short**)(tables + 0xBD8);
	DWORD count = *(const DWORD*)(tables + 0xBDC);
	for (DWORD i = 0; order && i < count; i++)
		walk.push_back((unsigned int)order[i]);
	return walk;
}

}	// namespace

void ChatLink::Dump() {
	std::ofstream out(BH::path + "linkdump.txt", std::ios::binary);

	std::vector<unsigned int> game = GameWalk();
	std::vector<unsigned int> ours = LinkDescribe::StatWalk();
	size_t same = 0;
	for (size_t i = 0; i < game.size() && i < ours.size(); i++) {
		if (game[i] == ours[i])
			same++;
	}
	out << "walk game " << game.size() << " ours " << ours.size() << " same place " <<
		same << "\n\n";

	std::vector<UnitAny*> items = CarriedItems();
	unsigned int read = 0, roundTrips = 0;
	for (size_t i = 0; i < items.size(); i++) {
		UnitAny* item = items[i];
		wchar_t name[256] = { 0 };
		D2CLIENT_GetItemName(item, name, 255);
		out << "#" << i << " " << ToUtf8(name) << "\n";

		Link link;
		if (!LinkLive::Read(item, tables, link)) {
			out << "  not read\n\n";
			continue;
		}
		read++;
		std::string text = Encode(link, tables);
		Link back;
		bool roundTrip = Decode(text, tables, back) && back == link;
		if (roundTrip)
			roundTrips++;
		out << "  link " << text.length() << " " << text << (roundTrip ? " round trip" : " FAILED") << "\n";
		out << "  quality " << link.quality << " ilvl " << link.level << " req " << link.requiredLevel
			<< " prefix " << link.prefix << " suffix " << link.suffix << " row " << link.row
			<< " raw " << item->pItemData->wPrefix[0] << "/" << item->pItemData->wSuffix[0]
			<< " rare " << item->pItemData->wRarePrefix << "/" << item->pItemData->wRareSuffix
			<< " file " << item->pItemData->dwFileIndex << "\n";
		out << "  stats";
		for (size_t s = 0; s < link.stats.size(); s++)
			out << " " << link.stats[s].stat << ":" << link.stats[s].param << "=" << link.stats[s].value;
		out << "\n  bh name: " << LinkDescribe::Name(link, tables) << "\n";
		std::vector<Drawing::TooltipLine> lines = LinkDescribe::Tooltip(link, tables);
		for (size_t n = 0; n < lines.size(); n++)
			out << "  bh | " << lines[n].text << "\n";
		std::vector<wchar_t> properties(0x800, 0);
		GameProperties(item, &properties[0]);
		std::string gameText = ToUtf8(&properties[0]);
		size_t start = 0;
		while (start < gameText.length()) {
			size_t end = gameText.find('\n', start);
			if (end == std::string::npos)
				end = gameText.length();
			out << "  game | " << gameText.substr(start, end - start) << "\n";
			start = end + 1;
		}
		out << "\n";
	}
	out << "items " << items.size() << " read " << read << " round trips " << roundTrips << "\n";
}

void ChatLink::Echo(unsigned int index) {
	std::vector<UnitAny*> items = CarriedItems();
	Link link;
	if (index >= items.size() || !LinkLive::Read(items[index], tables, link))
		return;
	std::wstring message = L"Tester: look " + Widen(Encode(link, tables)) + L" here";
	std::vector<wchar_t> buffer(message.begin(), message.end());
	buffer.push_back(0);
	D2CLIENT_PrintGameString(&buffer[0], 0);
}

// A single player game puts nothing over the speaker's head, so the message
// is made as the client makes one from a received chat packet: D2Common's
// stdcall(memory pool, text, tick it starts at).
void ChatLink::Overhead(unsigned int index) {
	std::vector<UnitAny*> items = CarriedItems();
	UnitAny* player = D2CLIENT_GetPlayerUnit();
	Link link;
	if (!player || index >= items.size() || !LinkLive::Read(items[index], tables, link))
		return;
	std::string message = "look " + Encode(link, tables) + " here";
	player->pOMsg = D2COMMON_GenerateOverheadMsg(0, &message[0], GetTickCount());
}

#endif
