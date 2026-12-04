#include "CodexSummary.h"

using namespace Drawing;

// The least a list is left with before the pane is docked beside it, which is a
// runeword's name and the longest run of runes; and the pane's share of the
// panel past that, between the narrowest a stat line reads at without wrapping
// most of them and the widest the game's own description of an item gets.
#define SUMMARY_LIST_MIN		372
#define SUMMARY_PANE_PERCENT	45
#define SUMMARY_PANE_MIN		250
#define SUMMARY_PANE_MAX		400

// Between the list and the line, between the line and the text, and above the
// first line of it.
#define SUMMARY_GAP				Tokens::Space::S
#define SUMMARY_PAD				Tokens::Space::S
#define SUMMARY_TOP				Tokens::Space::XS

// The pitch a floating description's lines are drawn at, so the two read alike.
#define SUMMARY_LINE_HEIGHT		12
#define SUMMARY_FONT			Tokens::Type::Body

#define SUMMARY_HINT_TEXT		"Select an item to view"

CodexSummary::CodexSummary(UITab* tab) : tab(tab), docked(false), shown(false),
		filledWidth(0) {
	typedef Flexhook::Rule Rule;

	// Placed and switched on by Show().
	floating = new Tooltiphook(InGame, 0, 0);
	floating->SetFill(Tokens::Fill::Base);
	floating->SetActive(false);

	root = new Flexhook(tab, Flexhook::Row);
	root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, 0);
	root->SetAlign(Flex::AlignStretch);
	list = root->Add(new Listhook(root->GetContent(), 0, 0, 0, 0), Rule::Grow());

	// The line and the pane's scrollbar stop short of the footer's rule, as far
	// as the search band leaves them below the search box. How wide the pane is
	// follows the panel, and is said each frame.
	side = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	side->SetAlign(Flex::AlignStretch);
	side->SetPadding(SUMMARY_GAP, 0, 0, FOOTER_RULE_CLEARANCE);
	side->AddDivider();
	side->AddSpace(SUMMARY_PAD);
	Flexhook* text = side->Add(new Flexhook(side->GetContent(), Flexhook::Stack), Rule::Grow());
	text->SetPadding(0, SUMMARY_TOP, 0, 0);
	hint = text->Add(new Emptyhook(text->GetContent(), 0, 0, SUMMARY_HINT_TEXT));
	pane = text->Add(new Scrollhook(text->GetContent(), 0, 0, 0, 0));
	side->SetActive(false);
}

void CodexSummary::Fit() {
	const unsigned int width = tab->GetXSize();
	root->Resize(width, tab->GetYSize());
	const unsigned int content = width > 2 * UI_CONTENT_MARGIN ?
		width - 2 * UI_CONTENT_MARGIN : 0;

	const bool wasDocked = docked;
	docked = content >= SUMMARY_LIST_MIN + SUMMARY_GAP + SUMMARY_PANE_MIN;
	side->SetActive(docked);
	if (!docked) {
		floating->SetMaxWidth(content);
		if (wasDocked && shown)
			floating->SetLines(lines);
		return;
	}

	unsigned int share = (content * SUMMARY_PANE_PERCENT) / 100;
	if (share < SUMMARY_PANE_MIN)
		share = SUMMARY_PANE_MIN;
	if (share > SUMMARY_PANE_MAX)
		share = SUMMARY_PANE_MAX;
	root->SetRule(side, Flexhook::Rule::Fixed((int)(SUMMARY_GAP + share)));

	hint->SetActive(!shown);
	floating->SetActive(false);
	if (shown && pane->GetContentWidth() != filledWidth)
		FillPane();
}

// One row of the box to each line of text, and one hook to each line that says
// anything, centred as the game centres an item's description.
void CodexSummary::FillPane() {
	pane->ClearContents();
	unsigned int width = pane->GetContentWidth();
	filledWidth = width;
	if (width == 0)
		return;
	for (const TooltipLine& line : lines) {
		if (line.text.empty()) {
			pane->AddRow(SUMMARY_LINE_HEIGHT);
			continue;
		}
		for (const std::string& piece :
				Texthook::WrapBalanced(line.text, width, SUMMARY_FONT)) {
			unsigned int row = pane->AddRow(SUMMARY_LINE_HEIGHT);
			unsigned int pieceWidth =
				(unsigned int)Texthook::GetTextSize(piece, SUMMARY_FONT).x;
			Texthook* text = new Texthook(pane->GetContent(),
				width > pieceWidth ? (width - pieceWidth) / 2 : 0,
				pane->GetRowY(row), "%s", piece.c_str());
			text->SetColor(line.color);
			pane->AddToRow(row, text);
		}
	}
}

void CodexSummary::SetLines(const std::vector<TooltipLine>& newLines) {
	lines = newLines;
	if (docked)
		FillPane();
	else
		floating->SetLines(lines);
}

void CodexSummary::Show() {
	shown = true;
	if (docked) {
		hint->SetActive(false);
		return;
	}
	// Where it fits depends on how big the lines made it.
	floating->PlaceBeside(tab->GetX(), tab->GetY(), tab->GetXSize(), tab->GetYSize());
	floating->SetActive(true);
}

// Anywhere past the list's right edge, the gap before the line included, so the
// pointer does not let go of the pane on its way across to it.
bool CodexSummary::OverPane() {
	unsigned int x = Hook::GetMouseX(), y = Hook::GetMouseY();
	return x >= side->GetX() && x < side->GetX() + side->GetXSize() &&
		y >= side->GetY() && y < side->GetY() + side->GetYSize();
}

// A description in the pane stays while the pointer is on the pane, although
// that takes it off the row that raised it: reaching the pane is how one too
// long for it is scrolled.
void CodexSummary::Hide() {
	floating->SetActive(false);
	if (shown && docked && tab->IsActive() && OverPane())
		return;
	if (shown && docked)
		pane->ClearContents();
	shown = false;
	hint->SetActive(true);
}
