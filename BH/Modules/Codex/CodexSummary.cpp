#include "CodexSummary.h"
#include <algorithm>
#include "../../BH.h"
#include "../Forge/ForgeWindow.h"
#include "../Item/ItemForgeSeed.h"
#include "../../Drawing/Molecules/Buttonhook/Buttonhook.h"

using namespace Drawing;

// The least a list is left with before the pane is docked beside it, which is a
// runeword's name and the longest run of runes, and for a table never less than
// its columns need; and the pane's share of the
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

// Between the picture and the first line, and how much of the picture is
// scrolled at a time, which is about a line and goes evenly into the squares of
// the inventory every picture is drawn to.
#define SUMMARY_IMAGE_GAP		Tokens::Space::S
#define SUMMARY_IMAGE_BAND		14

#define SUMMARY_HINT_TEXT		"Select an item to view"

// Between a panel's toolbar and its list.
#define SUMMARY_TOOLBAR_GAP		Tokens::Space::S
#define SUMMARY_RULE_TEXT		"+ Forge rule"

namespace {

bool imagesShown = true;

// The picture in the docked pane, shown a band at a time as the pane scrolls.
class SummaryImage : public Hook, public Banded {
	private:
		const ItemImage* image;
		unsigned int firstBand, bandCount;

	public:
		SummaryImage(HookGroup* group, unsigned int x, unsigned int y, const ItemImage* image) :
			Hook(group, x, y), image(image), firstBand(0), bandCount(0) {};

		unsigned int GetXSize() { return image->GetXSize(); };
		unsigned int GetYSize() { return image->GetYSize(); };

		unsigned int GetBandCount() {
			return (image->GetYSize() + SUMMARY_IMAGE_BAND - 1) / SUMMARY_IMAGE_BAND;
		};
		unsigned int GetBandHeight(unsigned int band) {
			unsigned int above = band * SUMMARY_IMAGE_BAND;
			return above < image->GetYSize() ?
				(std::min)((unsigned int)SUMMARY_IMAGE_BAND, image->GetYSize() - above) : 0;
		};
		void ShowBands(unsigned int first, unsigned int count) {
			firstBand = first;
			bandCount = count;
		};

		void OnDraw() {
			if (IsActive())
				image->Draw((int)GetX(), (int)GetY(), firstBand * SUMMARY_IMAGE_BAND,
					bandCount * SUMMARY_IMAGE_BAND);
		};
};

}	// namespace

void CodexSummary::SetImagesShown(bool shown) {
	imagesShown = shown;
}

CodexSummary::CodexSummary(UITab* tab, Rows rows) : tab(tab), list(NULL), table(NULL), described(-1),
		image(NULL), imageWanted(false), docked(false), shown(false), filledWidth(0),
		panePercent(SUMMARY_PANE_PERCENT), paneLeast(SUMMARY_PANE_MIN), paneMost(SUMMARY_PANE_MAX) {
	typedef Flexhook::Rule Rule;

	// Placed and switched on by Show().
	floating = new Tooltiphook(InGame, 0, 0);
	floating->SetFill(Tokens::Fill::Base);
	floating->SetActive(false);

	root = new Flexhook(tab, Flexhook::Row);
	root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, 0);
	root->SetAlign(Flex::AlignStretch);
	Flexhook* main = root->Add(new Flexhook(root->GetContent(), Flexhook::Column), Rule::Grow());
	main->SetAlign(Flex::AlignStretch);
	toolbar = main->Add(new Flexhook(main->GetContent(), Flexhook::Row),
		Rule::Fixed(Tokens::Size::Control + SUMMARY_TOOLBAR_GAP));
	toolbar->SetPadding(0, 0, 0, SUMMARY_TOOLBAR_GAP);
	toolbar->SetAlign(Flex::AlignCenter);
	toolbar->SetActive(false);
	if (rows == InTable) {
		// A table's scrollbar is as tall as the table, so it stops short of the
		// footer's rule as the pane's does. A list's stops at its last whole row.
		main->SetPadding(0, 0, 0, FOOTER_RULE_CLEARANCE);
		table = main->Add(new Tablehook(main->GetContent(), 0, 0, 0, 0), Rule::Grow());
		table->SetSelects(true);
	} else {
		list = main->Add(new Listhook(main->GetContent(), 0, 0, 0, 0), Rule::Grow());
	}

	// The line and the pane's scrollbar stop short of the footer's rule, as far
	// as the search band leaves them below the search box. How wide the pane is
	// follows the panel, and is said each frame.
	side = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	side->SetAlign(Flex::AlignStretch);
	side->SetPadding(SUMMARY_GAP, 0, 0, FOOTER_RULE_CLEARANCE);
	side->AddDivider();
	side->AddSpace(SUMMARY_PAD);
	Flexhook* column = side->Add(new Flexhook(side->GetContent(), Flexhook::Column), Rule::Grow());
	column->SetAlign(Flex::AlignStretch);
	Flexhook* text = column->Add(new Flexhook(column->GetContent(), Flexhook::Stack), Rule::Grow());
	text->SetPadding(0, SUMMARY_TOP, 0, 0);
	hint = text->Add(new Emptyhook(text->GetContent(), 0, 0, SUMMARY_HINT_TEXT));
	pane = text->Add(new Scrollhook(text->GetContent(), 0, 0, 0, 0));

	foot = column->Add(new Flexhook(column->GetContent(), Flexhook::Row),
		Rule::Fixed(Tokens::Space::XS + Tokens::Size::Control));
	foot->SetPadding(0, Tokens::Space::XS, 0, 0);
	foot->SetAlign(Flex::AlignCenter);
	foot->AddSpace(0, 1);
	Buttonhook* rule = foot->Add(new Buttonhook(foot->GetContent(), 0, 0, Tokens::Size::Control,
		std::string(SUMMARY_RULE_TEXT)));
	rule->SetOnClick([this]() { MakeRule(described); });
	foot->AddSpace(0, 1);
	foot->SetActive(false);

	side->SetActive(false);
}

Flexhook* CodexSummary::GetToolbar() {
	toolbar->SetActive(true);
	return toolbar;
}

void CodexSummary::SetHint(const std::string& text) {
	hint->SetText(text);
}

void CodexSummary::SetPaneShare(unsigned int percent, unsigned int least, unsigned int most) {
	panePercent = percent;
	paneLeast = least;
	paneMost = most;
}

void CodexSummary::OfferRules(std::function<bool(int)> canStart, std::function<void(int)> start) {
	offered = canStart;
	make = start;
	if (table)
		table->SetRowAction(Icons::Plus, [this](int row) { MakeRule(row); });
	else
		list->SetRowAction(Icons::Plus, [this](int row) { MakeRule(row); });
}

void CodexSummary::OfferItemRules(std::function<const Catalogue::Source*(int)> sourceAt,
		std::function<const std::vector<Catalogue::Source>&()> catalogue) {
	OfferRules([sourceAt](int row) { return sourceAt(row) != NULL; },
		[sourceAt, catalogue](int row) {
			ForgeWindow* forge = (ForgeWindow*)BH::moduleManager->Get("forge");
			if (forge)
				forge->AddItemRule(ItemForge::SeedRule(*sourceAt(row), catalogue()));
		});
}

void CodexSummary::MakeRule(int row) {
	if (offered && offered(row))
		make(row);
}

int CodexSummary::HoveredRow() {
	return table ? table->GetHoveredRow() : list->GetHoveredRow();
}

void CodexSummary::ShowFoot() {
	foot->SetActive(shown && offered && offered(described));
}

void CodexSummary::Fit() {
	const unsigned int width = tab->GetXSize();
	root->Resize(width, tab->GetYSize());
	const unsigned int content = width > 2 * UI_CONTENT_MARGIN ?
		width - 2 * UI_CONTENT_MARGIN : 0;

	const bool wasDocked = docked;
	const unsigned int rowsLeast = table ? (std::max)((unsigned int)SUMMARY_LIST_MIN, table->GetMinXSize()) :
		SUMMARY_LIST_MIN;
	docked = content >= rowsLeast + SUMMARY_GAP + paneLeast;
	side->SetActive(docked);

	const bool imageStale = shown && imageWanted != imagesShown;
	if (imageStale)
		FindImage();

	if (!docked) {
		floating->SetMaxWidth(content);
		if (shown && (wasDocked || imageStale))
			floating->SetLines(lines, image);
		return;
	}

	unsigned int share = (content * panePercent) / 100;
	if (share < paneLeast)
		share = paneLeast;
	if (share > paneMost)
		share = paneMost;
	root->SetRule(side, Flexhook::Rule::Fixed((int)(SUMMARY_GAP + share)));

	hint->SetActive(!shown);
	floating->SetActive(false);
	if (shown && (imageStale || pane->GetContentWidth() != filledWidth))
		FillPane();
}

void CodexSummary::FindImage() {
	imageWanted = imagesShown;
	image = imageWanted ? ItemImage::Find(picture) : NULL;
}

// The picture, then one row of the box to each line of text, and one hook to each
// line that says anything, all centred as the game centres an item's description.
void CodexSummary::FillPane() {
	pane->ClearContents();
	unsigned int width = pane->GetContentWidth();
	filledWidth = width;
	if (width == 0)
		return;
	if (filler) {
		filler(pane, width);
		return;
	}
	if (image) {
		SummaryImage* picture = new SummaryImage(pane->GetContent(),
			width > image->GetXSize() ? (width - image->GetXSize()) / 2 : 0, 0, image);
		pane->AddBanded(picture, picture);
		pane->AddRow(SUMMARY_IMAGE_GAP);
	}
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

void CodexSummary::SetLines(const std::vector<TooltipLine>& newLines,
		const ItemPicture& newPicture) {
	lines = newLines;
	filler = nullptr;
	picture = newPicture;
	FindImage();
	if (docked)
		FillPane();
	else
		floating->SetLines(lines, image);
}

void CodexSummary::SetContent(const std::vector<TooltipLine>& newLines, Filler fill) {
	lines = newLines;
	filler = fill;
	picture = ItemPicture();
	image = NULL;
	if (docked)
		FillPane();
	else
		floating->SetLines(lines, NULL);
}

void CodexSummary::Refill() {
	if (shown && docked)
		FillPane();
}

void CodexSummary::Show(int row) {
	shown = true;
	described = row;
	ShowFoot();
	if (docked) {
		hint->SetActive(false);
		return;
	}
	// Where it fits depends on how big the lines made it.
	floating->PlaceBeside(tab->GetX(), tab->GetY(), tab->GetXSize(), tab->GetYSize());
	// The row selected is described for as long as it is, which is not to be over a
	// window since brought in front, as the Forge is to make a rule of the row.
	floating->SetActive(HoveredRow() >= 0 || !tab->IsCoveredIn(floating->GetX(),
		floating->GetY(), floating->GetXSize(), floating->GetYSize()));
}

void CodexSummary::Hide() {
	floating->SetActive(false);
	if (shown && docked)
		pane->ClearContents();
	shown = false;
	described = -1;
	ShowFoot();
	hint->SetActive(true);
}
