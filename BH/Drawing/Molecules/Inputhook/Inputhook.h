#pragma once

#include <string>
#include "../../Hook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "WrappedLines.h"

namespace Drawing {
	// Space between the border and the text inside it. A little more above than
	// below, since the glyphs sit on their baseline and reach nearer the top.
	#define INPUT_PADDING_X			::Drawing::Tokens::Size::PadBox
	#define INPUT_PADDING_TOP		5
	#define INPUT_PADDING_BOTTOM	3

	// What a compact box uses instead. A box that stands on its own, as the search
	// box does, is worth the room; a box on a row beside other controls is not, and
	// the extra height only makes it the odd one out on its row.
	//
	// The same split a combo box uses, so a box and a combo side by side put their
	// text on one line rather than a pixel apart.
	#define INPUT_COMPACT_PADDING_TOP		4
	#define INPUT_COMPACT_PADDING_BOTTOM	0

	// How long the caret stays on or off, in milliseconds.
	#define INPUT_BLINK_MS			500

	// The caret glyph is drawn a little in from the left of its cell, so it is
	// pulled back to sit where a character would actually start.
	#define INPUT_CARET_NUDGE		2

	// The block behind selected text: its palette colour, and how far it reaches
	// above the top of the line of text and below the bottom of it, where the
	// descenders end. It stops short of the border wherever that is nearer, as it
	// is all round a compact box.
	#define INPUT_SELECTION_COLOR	::Drawing::Tokens::Fill::Selection
	#define INPUT_SELECTION_ABOVE	3
	#define INPUT_SELECTION_BELOW	1
	#define INPUT_BORDER			1

	// From one line to the next in a box that wraps: what the selection behind a
	// line takes, so that one over several lines is a single block.
	#define INPUT_LINE_HEIGHT		(::Drawing::BodyTextHeight + INPUT_SELECTION_ABOVE + INPUT_SELECTION_BELOW)

	// Space under the last of several lines, on top of what is under one: what is
	// over the first, so that the letters stand evenly between the edges.
	#define INPUT_LINES_BELOW		3

	// How long a drag held past the end of the box waits between bringing one
	// more character into view and the next, in milliseconds.
	#define INPUT_DRAG_SCROLL_MS	40

	class Inputhook : public Hook {
		private:
			std::string text; //Text that is actually in the input box
			std::string placeholder; //Hint drawn while the box is empty
			std::function<void()> onSubmit;
			bool clearOnFocus; //Empty the box when it is clicked into
			bool selectOnFocus; //Select the whole text when the box is clicked into
			bool focused, showCursor; //Booleans set if the box has focus / currently showing cursor.
			bool engaged; //The caret is here because somebody put it here
			unsigned int xSize; //Length of the input box
			unsigned int cursorPos; //Position the next character is typed at
			unsigned int cursorTick; //When the caret last changed, in ticks
			unsigned int textPos;//Used to determine which part of the current text I should show
			unsigned int selectPos, selectLength; // Selection position and length
			unsigned int font; //What type of font to use in the input hook.
			unsigned int paddingTop, paddingBottom; //Space above/below the text.
			TextColor color, focusedColor; //Text color when idle / when focused.

			//The run of the text on screen: the first character drawn, and how
			//many are drawn from there.
			void GetShownRun(unsigned int& from, unsigned int& length);

			//A box that wraps is as tall as its text, from so many lines up to so
			//many, and scrolls by whole lines past that. 0 for a box of one line,
			//whose text runs off its edges.
			unsigned int maxLines;
			unsigned int minLines;
			bool keepsLines; //The text is lines of its own, broken where it says
			unsigned int firstLine; //The line at the top
			int goalX; //Where along a line the up and down arrows aim for, or -1
			std::vector<TextLine> lines; //As last broken, and what they were broken from
			std::string linesText;
			unsigned int linesRoom;

			const std::vector<TextLine>& WrappedLines(unsigned int room);
			unsigned int VisibleLines(unsigned int lineCount);
			unsigned int HeightOf(unsigned int lineCount);
			unsigned int MaxFirstLine();

			//The runs on screen from the top down, whichever kind of box it is, and
			//which of them the cursor is on: -1 for a line scrolled out of view.
			std::vector<TextLine> ShownLines();
			int ShownCursorLine();

			//Moves the cursor with a key, taking the selection's end with it or
			//letting the selection go.
			void StepCursorTo(unsigned int stop, bool select);
			bool OnLineKey(bool up, BYTE key, bool select);

			//How wide a run of the text is drawn, in pixels. A line break ends the
			//run it is in and is drawn as nothing.
			unsigned int ShownWidth(unsigned int from, unsigned int length);

			//The character boundary on screen nearest a point, as a position in the
			//whole text.
			unsigned int CursorStopAt(int x, int y);

			//And nearest an x along a run of the text.
			unsigned int StopOnLine(const TextLine& line, unsigned int last, int x);

			//Moves the cursor, and shows it if that moved it.
			void MoveCursorTo(unsigned int stop);

			//Scrolls the text to have the cursor in view, with nothing out of sight
			//to the left that there is room for after the rest.
			void ShowCursorRun();

			//Drops the selection and leaves the cursor at a position in the
			//text, scrolled into view.
			void CollapseSelection(unsigned int stop);

			//A press puts the cursor under the mouse and anchors a selection
			//there. While the button is held, the selection runs from the
			//anchor to wherever the mouse is.
			bool dragging;
			unsigned int dragAnchor; //Position in the text the drag started at
			unsigned int dragScrollTick; //When a drag last scrolled the text, in ticks
			void BeginDrag(int x, int y);
			void DragTo(int x, int y);
		public:
			Inputhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize, std::string formatString, ...);
			Inputhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, std::string formatString, ...);
			~Inputhook();

			//Getters and Setters

			//Text in the input box
			std::string GetText() { return text; };
			void SetText(std::string newText, ...);

			//The box holding the caret, if any. Only one box can be typed into at
			//a time, and a click reaches every hook under the cursor rather than
			//only the one in front, so a box taking focus has to take it from
			//whoever had it.
			static Inputhook* current;

			//If the box has focus (can be typed in). Separate from Hook::IsActive(),
			//which controls whether the box is shown at all.
			bool IsFocused() { return focused; };

			//Whether the caret is in the box because somebody put it there, which
			//it is unless whoever gave the box focus says otherwise. A search box
			//given the caret as its window opens is disengaged until it is
			//clicked into or typed in.
			bool IsEngaged() { return focused && engaged; };
			void Disengage() { Lock(); engaged = false; Unlock(); };
			void SetFocused(bool isFocused);

			//Font Size
			unsigned int GetFont() { return font; };
			void SetFont(unsigned int newFont);

			//Text color while the box does not have focus
			TextColor GetColor() { return color; };
			void SetColor(TextColor newColor) { Lock(); color = newColor; Unlock(); };

			//Text color while the box has focus
			TextColor GetFocusedColor() { return focusedColor; };
			void SetFocusedColor(TextColor newColor) { Lock(); focusedColor = newColor; Unlock(); };

			//X Size
			unsigned int GetXSize() { return xSize; };
			void SetXSize(unsigned int newXSize);

			//A box is as wide as it is made, and has no width of its own to ask for.
			unsigned int GetNaturalXSize() { return 0; };
			void Resize(unsigned int width, unsigned int height) { if (width != xSize) SetXSize(width); };

			unsigned int GetTextInset() { return paddingTop; };

			//Whether the box is drawn tight around its text, for a box that has to
			//match the height of the controls on the row beside it.
			void SetCompact(bool compact);

			//Y Size. This is the height of the box as drawn, not just of the
			//text, so that the clickable area matches what the user sees.
			unsigned int GetYSize();
			unsigned int GetHeightFor(unsigned int width);

			//Whether text too long for the box is broken into lines and the box grows
			//to hold them, up to so many; past that the wheel and the cursor scroll
			//it. For text worth seeing whole. 0 for a box of one line. A box that is
			//to be filled with many lines is never less than leastLines tall, so
			//it is seen to have room for them before it has any.
			void SetWraps(unsigned int mostLines, unsigned int leastLines = 1);

			//Whether the text is lines of its own, as several lines of a file are:
			//what is pasted keeps its line breaks, Enter starts a new line, and
			//Ctrl+Enter is what submits. For a box that wraps.
			void SetKeepsLines(bool keeps);

			//Hint shown in place of the text while the box is empty
			std::string GetPlaceholder() { return placeholder; };
			void SetPlaceholder(std::string newPlaceholder) { Lock(); placeholder = newPlaceholder; Unlock(); };

			//What to do when enter is pressed in the box, run with the other
			//queued events. Enter is consumed rather than typed into the box so
			//the owner can act on it.
			void SetOnSubmit(std::function<void()> handler) { Lock(); onSubmit = handler; Unlock(); };

			//Whether clicking into the box empties it, for a box that is normally
			//retyped from scratch rather than edited.
			bool GetClearOnFocus() { return clearOnFocus; };
			void SetClearOnFocus(bool clear) { Lock(); clearOnFocus = clear; Unlock(); };

			//Whether clicking into the box selects what is already there, so that
			//typing replaces it while backspace or an arrow key still edits it.
			//Preferred over clearing for a box worth coming back to, such as a
			//search: the previous query stays readable until it is typed over.
			bool GetSelectOnFocus() { return selectOnFocus; };
			void SetSelectOnFocus(bool select) { Lock(); selectOnFocus = select; Unlock(); };

			//Selects the whole text, leaving the cursor at the end of it.
			void SelectAll();

			//Empties the box and puts the cursor back at the start.
			void Clear();

			//If we are current showing the cursor, for blinking purposes!
			bool ShowCursor() { return showCursor; };
			void SetCursorState(bool state) { Lock(); showCursor = state; Unlock(); };
			void ToggleCursor() { SetCursorState(!ShowCursor()); };

			void CursorTick();
			void ResetCursorTick() { cursorTick = GetTickCount(); };

			unsigned int GetCursorPosition() { return cursorPos; };
			void SetCursorPosition(unsigned int newPosition);
			void IncreaseCursorPosition(unsigned int len);
			void DecreaseCursorPosition(unsigned int len);

			unsigned int GetSelectionPosition() { return selectPos; };
			void SetSelectionPosition(unsigned int pos);

			unsigned int GetSelectionLength() { return selectLength; };
			void SetSelectionLength(unsigned int length);

			bool IsSelected() { return selectLength > 0; };
			void ResetSelection() { Lock(); selectPos = 0; selectLength = 0; Unlock(); };
		
			bool OnKey(bool up, BYTE key, LPARAM lParam);
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			bool OnMouseWheel(int notches, unsigned int x, unsigned int y);

			//The keyboard being on a box and the box having the caret are one
			//thing: Tab arriving gives it the caret, and taking the caret any other
			//way moves the keyboard to it. The caret is the mark, and every key is
			//the box's to type with, so none is taken as a click.
			bool IsFocusable() { return true; };
			bool MarksOwnFocus() { return true; };
			void OnFocusChanged(bool nowFocused) { if (nowFocused != focused) SetFocused(nowFocused); };
			bool OnFocusKey(bool up, BYTE key) { return false; };
			bool OnRightClick(bool up, unsigned int x, unsigned int y);

			//The pixels across the box its text is drawn in, and whether a text
			//is drawn whole in them.
			unsigned int GetTextRoom();
			bool Fits(const std::string& shown);

			unsigned int GetTextPos() { return textPos; };
			void SetTextPos(unsigned int pos) { Lock(); textPos = pos; Unlock(); };

			void OnDraw();

			//Where a position in the text is drawn, on screen: at the left or the
			//right edge of the run shown for one out of sight on that side.
			unsigned int XOfPosition(unsigned int pos);

			//Puts str in place of len characters from pos, as typing it over them
			//would, and leaves the caret at caret in the text that results,
			//scrolled into view.
			void Splice(unsigned int pos, unsigned int len, const std::string& str, unsigned int caret);

			void InputText(std::string newText);
			void Backspace();
			void Replace(unsigned int pos, unsigned int len, std::string str);
			void Erase(unsigned int pos, unsigned int len);
	};
};