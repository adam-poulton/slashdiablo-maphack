#pragma once
#include <Windows.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include "../Module.h"
#include "ItemLink.h"
#include "LinkTables.h"
#include "LinkText.h"

namespace Drawing { class Tooltiphook; }
struct UnitAny;

/*
 * Links to items in chat.
 *
 * With the chat box open, the modifier held and a left click on an item, in
 * a panel or on the ground, a link to it goes into the message being typed.
 * Sent, it is the text ItemLink writes; received, BH draws it as the item's
 * name in brackets, in the item's colour, with the item's tooltip while the
 * cursor is on it.
 *
 * The game is reached in these places, each in D2Client:
 * - the input line's draw wraps a display copy of the message rather than
 *   the message, which is how a placeholder reads as a name (0x703CD);
 * - a recalled message is handed back here once the game has put it in the
 *   input buffer, to turn its links back into placeholders (0x6EEC0);
 * - PrintGameString, every line chat prints, is entered here first, which
 *   rewrites each link into its name; the message log keeps the rewritten
 *   text (0x7D850);
 * - the chat lines' two draws, and the six of a message log entry's lines,
 *   are drawn here, which puts the colour of a wrapped line back where the
 *   game drops it and finds the link under the cursor (0x7B8FE, 0x7B872
 *   with a side panel open, and 0x681B2 to 0x682F2);
 * - the text over a speaker's head is rewritten as it is wrapped (0x7CA93).
 * Sending needs no patch: the game's window procedure is handed the expanded
 * message as it reads Enter.
 *
 * In the Battle.net lobby, every line of the chat box, whispers included, is
 * added through D2Multi's PrintChannelText once the game has stripped its
 * colour codes; the line is rewritten there (D2Multi 0xFCEB). Each line of a
 * D2Win textbox is drawn at one place, where the chat box's lines are hit
 * tested (D2Win 0x915C).
 */
class ChatLink : public Module {
public:
	ChatLink();

	void OnLoad();
	void OnUnload();
	void LoadConfig();
	void OnSettingsChanged(const vector<string>& keys);
	void OnLoop();
	void OnDraw();
	void OnOOGDraw();
	void OnGameExit();
	void OnLeftClick(bool up, unsigned int x, unsigned int y, bool* block);

#ifdef BH_AGENT
	vector<ChatCommand> GetCommands();
	void OnUserInput(const wchar_t* msg, bool fromGame, bool* block);
#endif

	// Whether a left click now would make a link, so that nothing else takes it.
	static bool WantsClick();

	// Called by the window procedure with each character typed into the open
	// chat box, before the game reads it. True to keep it from the game.
	static bool OnChatChar(WPARAM c);

	// What the patched game code calls.
	static const wchar_t* InputText();
	static void Recalled();
	static void Print(wchar_t* message, int color);
	static void DrawLine(const wchar_t* text, int x, int y, DWORD color, DWORD unk,
		BYTE* message, DWORD index);
	static const wchar_t* LogLine(const wchar_t* text, int x, int y, int right,
		const BYTE* entry);
	static const wchar_t* OverheadText(const wchar_t* text);
	static void ChannelText(void* box, const wchar_t* text, DWORD color, DWORD flag,
		DWORD mode);
	static void ChannelLineDraw(const BYTE* box, const BYTE* node, DWORD column,
		const wchar_t* text, int x, int y);

private:
	static ChatLink* self;

	// A printed message that held links: its text as printed, and where each
	// link's name sits in it.
	struct Printed {
		std::wstring text;
		wchar_t base;
		std::vector<LinkText::Found> spans;
		std::vector<ItemLink::Link> links;
	};

	// A line of the lobby's chat box that holds part of a link: the textbox
	// node it is, the text the node held when it was added, which is how a node
	// freed and made again for another line is told apart, and the links' names
	// in that text.
	struct ChannelLine {
		const void* node;
		std::wstring text;
		std::vector<LinkText::Part> parts;
		std::vector<ItemLink::Link> links;
	};

	// Why a click made no link.
	enum Refusal { Inserted, NoItem, NoSlot, NoRoom };

	bool enabled;
	unsigned int modifier;

	LinkTables tables;
	std::vector<LinkText::Slot> slots;
	std::wstring display;
	std::wstring overhead;
	std::wstring logLine;

	std::atomic<DWORD> pendingItem;

	// Print runs on whichever thread prints; everything else here runs on the
	// game loop, the draws included.
	std::mutex printedLock;
	std::vector<Printed> printed;

	// The link under the cursor this frame, found while the chat lines drew.
	// Written by the line draws and read by OnDraw, both on the game loop.
	bool hovering;
	ItemLink::Link hovered;
	RECT hoveredRect;
	Drawing::Tooltiphook* tooltip;
	bool tooltipSet;
	ItemLink::Link tooltipLink;

	// The lobby's chat box lines that hold links, and the link under the cursor
	// there this frame. Lines are added from Battle.net's handling, guarded by
	// the lock; the draw and OnOOGDraw are on the menus' draw.
	std::mutex channelLock;
	std::vector<ChannelLine> channelLines;
	bool channelHovering;
	ItemLink::Link channelHovered;
	RECT channelRect;
	Drawing::Tooltiphook* channelTooltip;
	bool channelTooltipSet;
	ItemLink::Link channelTooltipLink;

	// With a side panel open the game wraps each chat line again and draws the
	// pieces in order; how far into the line the pieces drawn so far reach.
	// Forgotten each frame.
	const BYTE* pieceMessage;
	DWORD pieceIndex;
	size_t pieceEnd;

	void ApplyPatches();
	bool ModifierHeld();
	static UnitAny* Target();
	Refusal Insert(UnitAny* item);
	void CollapseRecalled();
	bool Fits(const std::wstring& message);
	std::wstring Rewrite(const std::wstring& message, wchar_t base, Printed& entry,
		bool restate = false, size_t limit = std::wstring::npos);
	std::wstring Place(const std::vector<std::wstring>& lines, bool truncated,
		size_t index, const std::wstring& piece, size_t pieceAt, int x, int y, int right,
		bool* hit);

#ifdef BH_AGENT
	void Dump();
	void Echo(unsigned int index);
	void Overhead(unsigned int index);
#endif
};
