#include "Inputhook.h"
#include "CaretStops.h"
#include "PastedText.h"
#include "ShownRun.h"
#include "../../../D2Ptrs.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Scrollbar/Scrollbar.h"
#include "../../../Common.h"

using namespace std;
using namespace Drawing;

// Trim text to fit the given pixel width, so a long hint can't spill out of
// the box.
static std::string FitToWidth(const std::string& text, unsigned int font, unsigned int width) {
	if ((unsigned int)Texthook::GetTextSize(text, font).x <= width)
		return text;
	for (size_t length = text.length(); length > 0; length--) {
		std::string candidate = text.substr(0, length - 1);
		if ((unsigned int)Texthook::GetTextSize(candidate, font).x <= width)
			return candidate;
	}
	return "";
}

Inputhook* Inputhook::current;

Inputhook::Inputhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize, std::string formatString, ...) :
 Hook(visibility, x, y) {
	SetXSize(xSize);
	SetCompact(false);
	SetFont(Tokens::Type::Body);
	SetColor(Tokens::Text::Value);
	SetFocusedColor(Tokens::Text::Selected);
	SetFocused(false);
	clearOnFocus = false;
	selectOnFocus = false;
	dragging = false;
	dragAnchor = 0;
	dragScrollTick = 0;
	SetCursorState(true);
	ResetCursorTick();
	ResetSelection();
	textPos = 0;
	maxLines = 0;
	minLines = 1;
	keepsLines = false;
	firstLine = 0;
	goalX = -1;
	linesRoom = 0;
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	text = buffer;
	SetCursorPosition(text.length());
}

Inputhook::Inputhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, std::string formatString, ...) :
 Hook(group, x, y) {
	SetXSize(xSize);
	SetCompact(false);
	SetFont(Tokens::Type::Body);
	SetColor(Tokens::Text::Value);
	SetFocusedColor(Tokens::Text::Selected);
	SetFocused(false);
	clearOnFocus = false;
	selectOnFocus = false;
	dragging = false;
	dragAnchor = 0;
	dragScrollTick = 0;
	SetCursorState(true);
	ResetCursorTick();
	ResetSelection();
	textPos = 0;
	maxLines = 0;
	minLines = 1;
	keepsLines = false;
	firstLine = 0;
	goalX = -1;
	linesRoom = 0;
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	text = buffer;
	SetCursorPosition(text.length());
 }

 void Inputhook::SelectAll() {
	 Lock();
	 if (text.length() > 0) {
		 SetSelectionPosition(0);
		 SetSelectionLength(text.length());
		 //At the end rather than the start: Backspace() treats a cursor at
		 //position zero as nothing to erase.
		 SetCursorPosition(text.length());
	 } else {
		 ResetSelection();
	 }
	 Unlock();
 }

 void Inputhook::Clear() {
	Lock();
	text = "";
	SetTextPos(0);
	ResetSelection();
	SetCursorPosition(0);
	Unlock();
 }

 void Inputhook::SetText(string newText, ...) {
	char buffer[4096];
	va_list arg;
	va_start(arg, newText);
	vsprintf_s(buffer, 4096, newText.c_str(), arg);
	va_end(arg);
	text = buffer;
	ResetSelection();
	if (GetCursorPosition() > text.length())
		SetCursorPosition(text.length());
	if (GetTextPos() > text.length())
		SetTextPos(0);
 }

 void Inputhook::SetFont(unsigned int newFont) {
	if (newFont >=  0 && newFont < 16) {
		Lock();
		font = newFont;
		Unlock();
	}
 }

 void Inputhook::SetXSize(unsigned int newXSize) {
	// if (newXSize > 0 && (Hook::GetScreenWidth() - GetX()) < newXSize) {
		 Lock();
		 xSize = newXSize;
		 Unlock();
	// }
 }

 void Inputhook::CursorTick() {
	 //Blink against the clock, not the frame counter it used to count, which
	 //ran the caret faster the better the frame rate was.
	 if ((GetTickCount() - cursorTick) < INPUT_BLINK_MS)
		 return;
	 ResetCursorTick();
	 ToggleCursor();
 }

 void Inputhook::SetCursorPosition(unsigned int newPosition) {
	 if (newPosition >= 0 && newPosition <= text.length()) {
		Lock();
		cursorPos = newPosition;
		Unlock();
	 }
 }

 void Inputhook::SetSelectionPosition(unsigned int pos) {
	 if (pos < text.length()) {
		 Lock();
		 selectPos = pos;
		 Unlock();
	 }
 }

 void Inputhook::SetSelectionLength(unsigned int length) {
	 if (length <= text.length()) {
		 Lock();
		 selectLength = length;
		 Unlock();
	 }
 }

void Inputhook::IncreaseCursorPosition(unsigned int len) { 
	Lock();
	SetCursorPosition(cursorPos + len);
	ShowCursorRun();
	Unlock();
};

void Inputhook::DecreaseCursorPosition(unsigned int len) { 
	Lock();
	SetCursorPosition(cursorPos - len);
	ShowCursorRun();
	Unlock();
}; 

unsigned int Inputhook::GetTextRoom() {
	return GetXSize() > 2 * INPUT_PADDING_X ? GetXSize() - 2 * INPUT_PADDING_X : 0;
}

bool Inputhook::Fits(const std::string& shown) {
	return (unsigned int)Texthook::GetTextSize(shown, GetFont()).x <= GetTextRoom();
}

const std::vector<TextLine>& Inputhook::WrappedLines(unsigned int room) {
	if (lines.empty() || linesRoom != room || linesText != text) {
		lines = WrapLines(text, room,
			[this](unsigned int at, unsigned int count) { return ShownWidth(at, count); });
		linesText = text;
		linesRoom = room;
	}
	return lines;
}

unsigned int Inputhook::VisibleLines(unsigned int lineCount) {
	return (std::min)(lineCount, maxLines);
}

unsigned int Inputhook::HeightOf(unsigned int lineCount) {
	return BaselineOffset(GetFont()) + paddingTop + paddingBottom +
		(lineCount > 1 ? (lineCount - 1) * INPUT_LINE_HEIGHT + INPUT_LINES_BELOW : 0);
}

unsigned int Inputhook::MaxFirstLine() {
	const unsigned int count = (unsigned int)WrappedLines(GetTextRoom()).size();
	return count - VisibleLines(count);
}

unsigned int Inputhook::GetYSize() {
	return GetHeightFor(GetXSize());
}

unsigned int Inputhook::GetHeightFor(unsigned int width) {
	if (maxLines == 0)
		return HeightOf(1);
	Lock();
	const unsigned int room = width > 2 * INPUT_PADDING_X ? width - 2 * INPUT_PADDING_X : 0;
	const unsigned int count = room > 0 ? (unsigned int)WrappedLines(room).size() : 1;
	Unlock();
	return HeightOf((std::max)(VisibleLines(count), minLines));
}

void Inputhook::SetWraps(unsigned int mostLines, unsigned int leastLines) {
	Lock();
	maxLines = mostLines;
	minLines = (std::max)(1u, (std::min)(leastLines, mostLines));
	firstLine = 0;
	textPos = 0;
	Unlock();
}

void Inputhook::SetKeepsLines(bool keeps) {
	Lock();
	keepsLines = keeps;
	Unlock();
}

std::vector<TextLine> Inputhook::ShownLines() {
	if (maxLines == 0) {
		TextLine run;
		GetShownRun(run.from, run.length);
		return { run };
	}
	const std::vector<TextLine>& all = WrappedLines(GetTextRoom());
	firstLine = (std::min)(firstLine, MaxFirstLine());
	return std::vector<TextLine>(all.begin() + firstLine,
		all.begin() + firstLine + VisibleLines((unsigned int)all.size()));
}

int Inputhook::ShownCursorLine() {
	if (maxLines == 0)
		return 0;
	const std::vector<TextLine>& all = WrappedLines(GetTextRoom());
	const unsigned int line = LineOf(all, cursorPos);
	return line >= firstLine && line < firstLine + VisibleLines((unsigned int)all.size()) ?
		(int)(line - firstLine) : -1;
}

void Inputhook::GetShownRun(unsigned int& from, unsigned int& length) {
	from = (textPos < text.length()) ? textPos : (unsigned int)text.length();
	length = ShownLength((unsigned int)text.length(), from, GetTextRoom(),
		[this](unsigned int at, unsigned int count) { return ShownWidth(at, count); });
}

void Inputhook::ShowCursorRun() {
	goalX = -1;
	if (maxLines > 0) {
		const std::vector<TextLine>& all = WrappedLines(GetTextRoom());
		const unsigned int line = LineOf(all, cursorPos);
		const unsigned int visible = VisibleLines((unsigned int)all.size());
		if (line < firstLine)
			firstLine = line;
		else if (line >= firstLine + visible)
			firstLine = line - visible + 1;
		firstLine = (std::min)(firstLine, MaxFirstLine());
		return;
	}
	textPos = FirstShown((unsigned int)text.length(), textPos, cursorPos, GetTextRoom(),
		[this](unsigned int at, unsigned int count) { return ShownWidth(at, count); });
}

unsigned int Inputhook::ShownWidth(unsigned int from, unsigned int length) {
	if (length > 0 && text[from + length - 1] == '\n')
		length--;
	return (unsigned int)Texthook::GetTextSize(text.substr(from, length), GetFont()).x;
}

unsigned int Inputhook::CursorStopAt(int x, int y) {
	const std::vector<TextLine> shown = ShownLines();
	if (maxLines == 0)
		return StopOnLine(shown[0], shown[0].End(), x);
	const int top = (int)(GetY() + paddingTop) - INPUT_SELECTION_ABOVE;
	const int row = y < top ? 0 : (y - top) / INPUT_LINE_HEIGHT;
	const unsigned int line = (std::min)((unsigned int)row, (unsigned int)shown.size() - 1);
	return StopOnLine(shown[line], LastStop(WrappedLines(GetTextRoom()), firstLine + line), x);
}

unsigned int Inputhook::StopOnLine(const TextLine& line, unsigned int last, int x) {
	//Each stop is measured as the caret's is when it is drawn, as the width of
	//the text before it, so the caret lands where the click saw it would.
	std::vector<int> stops(last - line.from + 1, 0);
	for (unsigned int i = 1; i < stops.size(); i++)
		stops[i] = (int)ShownWidth(line.from, i);

	return line.from + NearestCaretStop(stops, x - (int)(GetX() + INPUT_PADDING_X));
}

void Inputhook::StepCursorTo(unsigned int stop, bool select) {
	//The end of the selection the cursor is not at stays where it is.
	unsigned int anchor = cursorPos;
	if (IsSelected())
		anchor = cursorPos == selectPos ? selectPos + selectLength : selectPos;
	CollapseSelection(stop);
	if (select && stop != anchor) {
		selectPos = (std::min)(stop, anchor);
		selectLength = (std::max)(stop, anchor) - selectPos;
	}
}

//Up and down go to the nearest place on the next line to where they set out
//from, however short the lines between are, and off the first and the last line
//to the end of the text. Home and End go to the ends of the line.
bool Inputhook::OnLineKey(bool up, BYTE key, bool select) {
	if (key != VK_UP && key != VK_DOWN && key != VK_HOME && key != VK_END)
		return false;
	if (up)
		return true;
	const std::vector<TextLine> all = WrappedLines(GetTextRoom());
	const unsigned int line = LineOf(all, cursorPos);
	if (key == VK_HOME || key == VK_END) {
		StepCursorTo(key == VK_HOME ? all[line].from : LastStop(all, line), select);
		return true;
	}
	const int aim = goalX >= 0 ? goalX :
		(int)(GetX() + INPUT_PADDING_X + ShownWidth(all[line].from, cursorPos - all[line].from));
	unsigned int stop = key == VK_UP ? 0 : (unsigned int)text.length();
	if (key == VK_UP ? line > 0 : line + 1 < all.size()) {
		const unsigned int to = key == VK_UP ? line - 1 : line + 1;
		stop = StopOnLine(all[to], LastStop(all, to), aim);
	}
	StepCursorTo(stop, select);
	goalX = aim;
	return true;
}

void Inputhook::MoveCursorTo(unsigned int stop) {
	if (stop == cursorPos)
		return;
	cursorPos = stop;
	//Shown at once, rather than whenever the blink next comes round to it.
	SetCursorState(true);
	ResetCursorTick();
}

void Inputhook::CollapseSelection(unsigned int stop) {
	Lock();
	ResetSelection();
	MoveCursorTo(stop);
	//Either end of a selection can be out of sight, and the caret is not left
	//there.
	ShowCursorRun();
	Unlock();
}

void Inputhook::BeginDrag(int x, int y) {
	Lock();
	ResetSelection();
	goalX = -1;
	MoveCursorTo(CursorStopAt(x, y));
	dragging = true;
	dragAnchor = cursorPos;
	dragScrollTick = GetTickCount();
	Unlock();
}

void Inputhook::DragTo(int x, int y) {
	Lock();
	//The owner can put other text in the box while the button is held.
	if (dragAnchor > text.length())
		dragAnchor = (unsigned int)text.length();

	//A drag held past either end of the box brings the text beyond it into
	//view, a character at a time, or a line at a time past its top or bottom.
	if (maxLines > 0) {
		const bool above = y < (int)GetY(), below = y >= (int)(GetY() + GetYSize());
		if ((above || below) && (GetTickCount() - dragScrollTick) >= INPUT_DRAG_SCROLL_MS) {
			if (above && firstLine > 0)
				firstLine--;
			else if (below && firstLine < MaxFirstLine())
				firstLine++;
			dragScrollTick = GetTickCount();
		}
	} else if ((GetTickCount() - dragScrollTick) >= INPUT_DRAG_SCROLL_MS) {
		unsigned int shownFrom, shownLength;
		GetShownRun(shownFrom, shownLength);
		if (x < (int)GetX() && shownFrom > 0) {
			textPos = shownFrom - 1;
			dragScrollTick = GetTickCount();
		} else if (x >= (int)(GetX() + GetXSize()) &&
				shownFrom + shownLength < text.length()) {
			textPos = shownFrom + 1;
			dragScrollTick = GetTickCount();
		}
	}

	unsigned int stop = CursorStopAt(x, y);
	MoveCursorTo(stop);
	selectPos = (stop < dragAnchor) ? stop : dragAnchor;
	selectLength = (stop < dragAnchor) ? (dragAnchor - stop) : (stop - dragAnchor);
	Unlock();
}

 void Inputhook::OnDraw() {
	 //A box that has stopped being drawn, or has given up the caret, cannot be
	 //being dragged in either.
	 if (!Hook::IsActive() || !IsFocused())
		 dragging = false;
	 if (!Hook::IsActive())
		 return;
	 Lock();
	 //There is no mouse move event to hang a drag off, so the selection catches
	 //up with the cursor here, once per frame.
	 if (dragging)
		 DragTo(Hook::GetMouseX(), Hook::GetMouseY());
	 unsigned int baseline = BaselineOffset(GetFont());

	 //The box is solid whether or not it has the caret. Its edge is what says
	 //which: the accent while typing goes into it, and a step brighter than
	 //at rest under the mouse.
	 bool focused = IsFocused();
	 unsigned int boxHeight = GetYSize();
	 TextColor textColor = !IsEnabled() ? Tokens::Text::Disabled :
		 (focused ? GetFocusedColor() : GetColor());

	 //Every offset below is measured against a run on screen and clamped into
	 //it - substr throws past the end, and the offsets being unsigned, a
	 //subtraction that overshoots wraps rather than going negative.
	 const std::vector<TextLine> shown = ShownLines();
	 const int caretLine = ShownCursorLine();

	 //A cursor outside the shown run belongs at whichever edge it is past, or
	 //the caret draws outside its own box.
	 unsigned int caretX = 0;
	 if (caretLine >= 0) {
		 const TextLine& run = shown[caretLine];
		 unsigned int caretAt = GetCursorPosition();
		 caretAt = (caretAt < run.from) ? 0 : (caretAt - run.from);
		 caretX = ShownWidth(run.from, (std::min)(caretAt, run.length));
	 }

	 D2GFX_DrawRectangle(GetX(), GetY(), GetX() + GetXSize(), GetY() + boxHeight,
		 Tokens::Fill::Base, BTNormal);
	 Framehook::DrawEdge(GetX(), GetY(), GetXSize(), boxHeight,
		 !IsEnabled() ? Tokens::Fill::Rule : (focused ? Tokens::Fill::Accent :
		 (IsHovered() ? Tokens::Fill::Mark : Tokens::Fill::Edge)));
	 //An empty box shows its hint instead, always dimmed so it doesn't read as
	 //text that is really in the box.
	 if (text.length() == 0 && placeholder.length() > 0) {
		 DWORD placeholderFont = D2WIN_SetTextSize(GetFont());
		 wchar_t* wHint = AnsiToUnicode(FitToWidth(placeholder, GetFont(),
			 GetXSize() - (2 * INPUT_PADDING_X)).c_str());
		 D2WIN_DrawText(wHint, GetX() + INPUT_PADDING_X,
			 GetY() + paddingTop + baseline, Tokens::Text::Muted, 0);
		 delete[] wHint;
		 D2WIN_SetTextSize(placeholderFont);
	 }

	 for (size_t i = 0; i < shown.size(); i++) {
		 const TextLine& run = shown[i];
		 const unsigned int lineTop = paddingTop + (unsigned int)i * INPUT_LINE_HEIGHT;

		 //The selection is a block behind the text, drawn before it.
		 if (IsSelected()) {
			 //Selection offsets are kept against the whole text, so both ends come
			 //into the shown run before they are measured.
			 unsigned int from = GetSelectionPosition();
			 unsigned int to = from + GetSelectionLength();
			 from = (from < run.from) ? 0 : (std::min)(from - run.from, run.length);
			 to = (to < run.from) ? 0 : (std::min)(to - run.from, run.length);
			 //None of the selection is in this run, so there is no block to draw.
			 if (to > from) {
				 unsigned int textLeft = GetX() + INPUT_PADDING_X;
				 unsigned int above = (lineTop > INPUT_SELECTION_ABOVE + INPUT_BORDER) ?
					 (lineTop - INPUT_SELECTION_ABOVE) : INPUT_BORDER;
				 unsigned int below = (std::min)(lineTop + baseline + INPUT_SELECTION_BELOW,
					 boxHeight - INPUT_BORDER);
				 //The spaces a line breaks at can hang past the edge. A line break
				 //selected is shown as a space would be, so a selection over a
				 //blank line still joins the lines either side of it.
				 unsigned int reach = ShownWidth(run.from, to);
				 if (to == run.length && text[run.End() - 1] == '\n')
					 reach += (unsigned int)Texthook::GetTextSize(" ", GetFont()).x;
				 unsigned int right = (std::min)(textLeft + reach,
					 GetX() + GetXSize() - INPUT_BORDER);
				 D2GFX_DrawRectangle(textLeft + ShownWidth(run.from, from), GetY() + above,
					 right, GetY() + below, INPUT_SELECTION_COLOR, BTNormal);
			 }
		 }

		 //Draw the text in!
		 string drawnText = text.substr(run.from, run.length);
		 if (!drawnText.empty() && drawnText.back() == '\n')
			 drawnText.pop_back();

		 DWORD oldFont = D2WIN_SetTextSize(GetFont());
		 wchar_t* wText = AnsiToUnicode(drawnText.c_str());
		 D2WIN_DrawText(wText, GetX() + INPUT_PADDING_X,
			 GetY() + lineTop + baseline, textColor, 0);
		 delete[] wText;
		 D2WIN_SetTextSize(oldFont);
	 }

	 //In the space kept clear of text down the right, for how much there is above
	 //and below what is shown.
	 if (maxLines > 0 && MaxFirstLine() > 0) {
		 const unsigned int track = boxHeight - 2 * INPUT_BORDER;
		 const unsigned int thumb = Scrollbar::ThumbHeight(track, (unsigned int)shown.size(),
			 (unsigned int)WrappedLines(GetTextRoom()).size(), INPUT_LINE_HEIGHT);
		 Scrollbar::Draw(GetX() + GetXSize() - INPUT_BORDER - Scrollbar::Width(), GetY() + INPUT_BORDER,
			 track, Scrollbar::ThumbTop(GetY() + INPUT_BORDER, track, thumb, firstLine, MaxFirstLine()),
			 thumb, false);
	 }

	 //Draw the cursor! Drawn as a character rather than a line, because a line
	 //in a palette colour never showed up here, while the text beside it plainly
	 //does.
	 CursorTick();
	 if (ShowCursor() && focused && caretLine >= 0) {
		 DWORD cursorFont = D2WIN_SetTextSize(GetFont());
		 wchar_t caret[] = { L'|', 0 };
		 D2WIN_DrawText(caret,
			 GetX() + INPUT_PADDING_X + caretX - INPUT_CARET_NUDGE,
			 GetY() + paddingTop + caretLine * INPUT_LINE_HEIGHT + baseline, textColor, 0);
		 D2WIN_SetTextSize(cursorFont);
	 }

	 Unlock();
 }


 bool Inputhook::OnKey(bool up, BYTE key, LPARAM lParam) {
	 if (!IsFocused())
		 return false;
	 Lock();
	 bool ctrlState = ((GetKeyState(VK_LCONTROL) & 0x80) || (GetKeyState(VK_RCONTROL) & 0x80));
	 bool shiftState = ((GetKeyState(VK_LSHIFT) & 0x80) || (GetKeyState(VK_RSHIFT) & 0x80));
	 //An empty box has no text for the horizontal arrows to move through, so a box
	 //that took focus of its own accord doesn't cost its owner those keys.
	 if (text.length() == 0 && (key == VK_LEFT || key == VK_RIGHT)) {
		 Unlock();
		 return false;
	 }
	 if (!up && key != VK_ESCAPE && key != VK_TAB && key != VK_RETURN)
		 engaged = true;
	 if (maxLines > 0 && OnLineKey(up, key, shiftState)) {
		 Unlock();
		 return true;
	 }
	 switch(key) {
		case VK_BACK:
			if (!up)
				Backspace();
		break;
		case VK_DELETE:
			if (!up && text.length() != GetCursorPosition()) {
				Erase(GetCursorPosition(), 1);
			}
		break;
		case VK_TAB:
			//Tab isn't text, and is left unswallowed so whatever owns the box can
			//use it to move between the panels of its window.
			Unlock();
			return false;
		case VK_ESCAPE:
			//Escape drops focus, and is not swallowed: what else the press does
			//is for whatever owns the box. A window keeps the press to a box
			//somebody put the caret in, and closes on it where the box only
			//took focus on its own, since that box eating the first press
			//reads as the key not working.
			if (up)
				SetFocused(false);
			Unlock();
			return false;
		case VK_RETURN:
			//Enter isn't text; hand it to the owner to act on. In a box of lines
			//it starts a new one, and Ctrl+Enter is what is handed on.
			if (!up && keepsLines && !ctrlState) {
				engaged = true;
				InputText("\n");
			} else if (!up && onSubmit) {
				Post(onSubmit);
			}
		break;
		case VK_LEFT:
			//An arrow on its own puts the caret at that end of the selection
			//and lets the selection go.
			if (!up && !shiftState && IsSelected()) {
				CollapseSelection(GetSelectionPosition());
			} else if (!up && GetCursorPosition() != 0) {
				if (shiftState) {
					if (IsSelected()) {
						if (GetSelectionPosition() == GetCursorPosition()) {
							SetSelectionPosition(GetSelectionPosition() - 1);
							SetSelectionLength(GetSelectionLength() + 1);
						} else {
							SetSelectionLength(GetSelectionLength() - 1);
						}
					} else {
						SetSelectionPosition(GetCursorPosition() - 1);
						SetSelectionLength(1);
					}
				}
				DecreaseCursorPosition(1);
			}
		break;
		case VK_RIGHT:
			if (!up && !shiftState && IsSelected()) {
				CollapseSelection(GetSelectionPosition() + GetSelectionLength());
			} else if (!up && GetCursorPosition() != text.length()) {
				if (shiftState) {
					if (IsSelected()) {
						if (GetCursorPosition() == (GetSelectionPosition() + GetSelectionLength())) {
							SetSelectionLength(GetSelectionLength() + 1);
						} else {
							SetSelectionPosition(GetSelectionPosition() + 1);
							SetSelectionLength(GetSelectionLength() - 1);
						}
					} else {
						SetSelectionPosition(GetCursorPosition());
						SetSelectionLength(1);
					}
				}
				IncreaseCursorPosition(1);
			}
		break;
		default:
			if (up) {
				Unlock();
				return true;
			}

			if (ctrlState) {
				//Select All
				if (key == 0x41)
					SelectAll();
				OpenClipboard(NULL);
				//Paste
				if (key == 0x56) {
					HANDLE pHandle = GetClipboardData(CF_TEXT);
					if (!pHandle) {
						CloseClipboard();
						Unlock();
						return true;
					}
					const char* copied = (const char*)GlobalLock(pHandle);
					if (copied)
						InputText(keepsLines ? PastedLines(copied) : PastedText(copied));
					GlobalUnlock(pHandle);
				}
				//Copy & Cut
				if (key == 0x43 || key == 0x58) {
					if (!IsSelected() || text.length() == 0) {
						CloseClipboard();
						Unlock();
						return true;
					}

					Lock();
					string mText = text.substr(GetSelectionPosition(), GetSelectionLength());
					if (keepsLines)
						mText = CopiedLines(mText);
			
					HGLOBAL hGlobal = GlobalAlloc(GMEM_MOVEABLE, (mText.size() + 1) * sizeof(CHAR)); 
					char* szStr = (char*)GlobalLock(hGlobal);
					memcpy(szStr, mText.c_str(), mText.size() * sizeof(CHAR));
					GlobalUnlock(hGlobal);
					EmptyClipboard();
					SetClipboardData(CF_TEXT, hGlobal);

					if (key == 0x58) {
						Erase(GetSelectionPosition(), GetSelectionLength());

						ResetSelection();
					}
					Unlock();
				}
				CloseClipboard();
				Unlock();
				return true;
			}

			BYTE layout[256];
			WORD out[2];
			CHAR szChar[10];
			GetKeyboardState(layout);
			if (ToAscii(key, (lParam & 0xFF0000), layout, out, 0) == 0) {
				Unlock();
				return false;
			}
			//Only printable characters belong in the box; control codes would
			//otherwise be inserted verbatim.
			if (out[0] < ' ' || out[0] == 0x7F) {
				Unlock();
				return true;
			}
			sprintf_s(szChar, sizeof(szChar), "%c", out[0]);

			InputText(szChar);
		break;
	 }
	 Unlock();
	 return true;
 }

 void Inputhook::SetCompact(bool compact) {
	 Lock();
	 paddingTop = compact ? INPUT_COMPACT_PADDING_TOP : INPUT_PADDING_TOP;
	 paddingBottom = compact ? INPUT_COMPACT_PADDING_BOTTOM : INPUT_PADDING_BOTTOM;
	 Unlock();
 }

 Inputhook::~Inputhook() {
	 if (Inputhook::current == this)
		 Inputhook::current = NULL;
 }

 void Inputhook::SetFocused(bool isFocused) {
	 if (isFocused) {
		 if (Inputhook::current && Inputhook::current != this)
			 Inputhook::current->SetFocused(false);
		 Lock();
		 if (!focused)
			 engaged = true;
		 focused = true;
		 Unlock();
		 Inputhook::current = this;
		 if (!HasFocus())
			 Hook::SetFocus(this, false);
		 return;
	 }

	 Lock();
	 focused = false;
	 engaged = false;
	 //The selection goes with the focus. A highlighted run left behind in a box
	 //nobody is typing in reads as text still being edited, and the next click
	 //into the box would type over it.
	 ResetSelection();
	 Unlock();
	 if (Inputhook::current == this)
		 Inputhook::current = NULL;
	 if (HasFocus())
		 Hook::SetFocus(NULL, false);
 }

 bool Inputhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	 //A drag ends wherever the button comes up, usually away from the box it
	 //started in, and the box keeps the caret and what was selected.
	 if (up && dragging) {
		 Lock();
		 dragging = false;
		 Unlock();
		 if (InRange(x, y))
			 Clicked();
		 return true;
	 }
	 if (InRange(x, y)) {
		 //Take focus on the press, so the box responds the moment it is clicked.
		 if (!up) {
			 //Where two boxes overlap, the click lands on both: the hooks are
			 //offered it front to back, so the one in front has already taken the
			 //caret by the time this runs, and it keeps it.
			 if (Inputhook::current && Inputhook::current != this &&
					 Inputhook::current->InRange(x, y))
				 return true;
			 //Clearing and selecting happen only on the click that takes focus,
			 //so clicking a box you are already typing in doesn't throw the text
			 //away. Any other press puts the caret where it landed and starts
			 //a selection from there, should the mouse move before it is let go.
			 bool takingFocus = !IsFocused();
			 if (takingFocus && clearOnFocus)
				 Clear();
			 else if (takingFocus && selectOnFocus)
				 SelectAll();
			 else
				 BeginDrag((int)x, (int)y);
			 SetFocused(true);
			 Lock();
			 engaged = true;
			 Unlock();
		 }
		 if (up)
			 Clicked();
		 return true;
	 } else {
		 SetFocused(false);
	 }
	 return false;
 }

 bool Inputhook::OnRightClick(bool up, unsigned int x, unsigned int y) {
		if (!HasOnRightClick() || !InRange(x, y))
			return false;
		if (up)
			RightClicked();
		return true;
 }

 bool Inputhook::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	 if (maxLines == 0 || !InRange(x, y))
		 return false;
	 Lock();
	 const int most = (int)MaxFirstLine();
	 firstLine = (unsigned int)(std::min)((std::max)((int)firstLine - notches, 0), most);
	 Unlock();
	 return most > 0;
 }

 unsigned int Inputhook::XOfPosition(unsigned int pos) {
	 Lock();
	 TextLine run;
	 if (maxLines > 0) {
		 const std::vector<TextLine>& all = WrappedLines(GetTextRoom());
		 run = all[LineOf(all, pos)];
	 } else {
		 GetShownRun(run.from, run.length);
	 }
	 unsigned int at = (pos < run.from) ? 0 : (pos - run.from);
	 if (at > run.length)
		 at = run.length;
	 unsigned int x = GetX() + INPUT_PADDING_X + ShownWidth(run.from, at);
	 Unlock();
	 return x;
 }

 void Inputhook::Splice(unsigned int pos, unsigned int len, const std::string& str, unsigned int caret) {
	 Lock();
	 if (pos + len <= text.length()) {
		 text.replace(pos, len, str);
		 engaged = true;
		 CollapseSelection((std::min)(caret, (unsigned int)text.length()));
	 }
	 Unlock();
 }

 void Inputhook::InputText(string newText) {
	 Lock();

	 //If we have text selected, replace the text with the new text
	 if (IsSelected()) {
		 Replace(GetSelectionPosition(), GetSelectionLength(), newText);
		 ResetSelection();
	 //Otherwise just add the text at the cursor position.
	 } else {
		 text.insert(GetCursorPosition(), newText);
		 IncreaseCursorPosition(newText.length());
	 }

	 Unlock();
 }

 void Inputhook::Backspace() {
	 Lock();
	 if (IsSelected()) {
		 Erase(GetSelectionPosition(), GetSelectionLength());
		 ResetSelection();
	 } else {
		 if (GetCursorPosition() == 0) {
			 Unlock();
			 return;
		 }
		 text.erase(GetCursorPosition() - 1, 1);
		 //The text ahead of the caret closes up towards it, and the caret stays
		 //where it is.
		 if (textPos > 0)
			textPos -= 1;
		 DecreaseCursorPosition(1);
	 }
	 Unlock();
 }

void Inputhook::Replace(unsigned int pos, unsigned int len, std::string str) {
	if ((unsigned int)pos + len > text.length())
		return;
	Lock();
	text.replace(pos, len, str);
	SetCursorPosition(pos + str.length());
	ShowCursorRun();
	Unlock();
}

void Inputhook::Erase(unsigned int pos, unsigned int len) {
	if ((unsigned int)pos + len > text.length())
		return;
	Lock();
	text.erase(pos,len);
	SetCursorPosition(pos);
	ShowCursorRun();
	Unlock();
}