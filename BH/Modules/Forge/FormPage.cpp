#include "FormPage.h"
#include <algorithm>
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Layout/WholeRows.h"
#include "../../Drawing/Molecules/Sectionhook.h"
#include "../../Drawing/Motion/Fold.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Organisms/Scrollhook/Scrollhook.h"

using namespace Drawing;

FormPage::FormPage(HookGroup* tab) : readOnly(false), adding(-1) {
	box = new Scrollhook(tab, 0, 0, 0, 0);
	box->SetActive(false);
}

HookGroup* FormPage::Content() {
	return box->GetContent();
}

Flexhook* FormPage::MakeRow() {
	Flexhook* row = new Flexhook(box->GetContent(), Flexhook::Row);
	row->SetTextLine(MAP_ICON_ROW_TEXT_TOP);
	row->SetActive(false);
	row->SetEnabled(!readOnly);
	made.push_back(row);
	return row;
}

Flexhook* FormPage::MakeHeading(const std::string& text, Fold* fold) {
	Flexhook* row = MakeRow();
	row->Add(new Sectionhook(row->GetContent(), text, fold), Flexhook::Rule::Grow());
	row->SetEnabled(true);
	headings.push_back(row);
	return row;
}

void FormPage::Keep(MapIconhook* editor) {
	editor->SetActive(false);
	editor->SetEnabled(!readOnly);
	made.push_back(editor);
}

void FormPage::SetReadOnly(bool only) {
	if (only == readOnly)
		return;
	readOnly = only;
	for (Hook* each : made)
		if (std::find(headings.begin(), headings.end(), each) == headings.end())
			each->SetEnabled(!only);
}

void FormPage::Destroy(Flexhook* row) {
	made.erase(std::remove(made.begin(), made.end(), (Hook*)row), made.end());
	headings.erase(std::remove(headings.begin(), headings.end(), (Hook*)row), headings.end());
	for (size_t i = given.size(); i-- > 0; )
		if (given[i].first == row)
			given.erase(given.begin() + i);
	revealed.erase(std::remove(revealed.begin(), revealed.end(), (Hook*)row), revealed.end());
	box->Destroy(row);
}

bool FormPage::Place(bool shown, unsigned int x, unsigned int y, unsigned int width,
		unsigned int height, const std::string& key) {
	box->SetActive(shown);
	if (!shown)
		return false;
	box->SetBaseX(x);
	box->SetBaseY(y);
	box->SetSize(width, height);

	bool moved = false;
	for (const Part& part : parts)
		moved = moved || (part.given && part.fold->Room((int)part.full) != (int)part.room);
	std::string wanted = std::to_string(width) + "/" + key;
	if (wanted == laidOut && !moved)
		return false;
	laidOut = wanted;
	box->ClearRows();
	given.clear();
	for (Part& part : parts)
		part.given = false;
	return true;
}

unsigned int FormPage::Width() {
	return box->GetContentWidth();
}

unsigned int FormPage::Gutter() {
	return box->GetGutterWidth();
}

void FormPage::Add(Flexhook* row, unsigned int clear) {
	unsigned int height = (std::max)(row->GetHeightFor(Width()), MAP_ICON_ROW_HEIGHT + clear);
	if (adding >= 0)
		held.push_back({ row, NULL, height });
	else
		Give(row, height);
}

void FormPage::Give(Flexhook* row, unsigned int height) {
	unsigned int index = box->AddRow(height);
	row->SetBaseX(0);
	row->SetBaseY(box->GetRowY(index));
	row->Resize(Width(), height);
	box->AddToRow(index, row);
	given.push_back({ row, index });
}

void FormPage::Add(MapIconhook* editor) {
	editor->SetXSize(Width());
	unsigned int height = 0;
	for (unsigned int band = 0; band < editor->GetBandCount(); band++)
		height += editor->GetBandHeight(band);
	if (adding >= 0)
		held.push_back({ NULL, editor, height });
	else
		Give(editor, editor->GetBandCount());
}

void FormPage::Give(MapIconhook* editor, unsigned int bands) {
	unsigned int index = box->AddBanded(editor, editor, bands);
	editor->SetBaseX(0);
	editor->SetBaseY(box->GetRowY(index));
	given.push_back({ editor, index });
}

void FormPage::AddGap(unsigned int height) {
	if (adding >= 0)
		held.push_back({ NULL, NULL, height });
	else
		box->AddRow(height);
}

void FormPage::BeginPart(Flexhook* heading, Fold* fold) {
	Add(heading);
	for (adding = 0; adding < (int)parts.size(); adding++)
		if (parts[adding].heading == heading)
			return;
	parts.push_back({ fold, heading, 0, 0, false, false });
}

// The rows that are whole in the room the part has, and clear space for the rest
// of that room, so what is under the part slides by the pixel rather than the row.
void FormPage::EndPart() {
	Part& part = parts[adding];
	adding = -1;
	part.full = 0;
	for (const Held& each : held)
		part.full += each.height;
	part.room = (unsigned int)part.fold->Room((int)part.full);
	part.given = true;

	unsigned int left = part.room;
	for (const Held& each : held) {
		if (each.editor) {
			std::vector<unsigned int> bands;
			for (unsigned int band = 0; band < each.editor->GetBandCount(); band++)
				bands.push_back(each.editor->GetBandHeight(band));
			const unsigned int whole = WholeRows(bands, (int)left);
			if (whole > 0)
				Give(each.editor, whole);
			for (unsigned int band = 0; band < whole; band++)
				left -= bands[band];
			if (whole < bands.size())
				break;
			continue;
		}
		if (each.height > left)
			break;
		if (each.row)
			Give(each.row, each.height);
		else
			box->AddRow(each.height);
		left -= each.height;
	}
	if (left > 0)
		box->AddRow(left);
	held.clear();

	// A part opened low on the page is followed down as it opens, as far as
	// leaves its heading in view.
	if (part.fold->IsFolded()) {
		part.opening = true;
	} else if (part.opening) {
		Reveal(given.back().first);
		Reveal(part.heading);
		part.opening = part.room < part.full;
	}
}

// The box switches on what it was given as it next draws. What it was not given
// is put away here, and what it was is left as it is, so a box being typed in
// keeps its caret through the rows around it changing.
void FormPage::End() {
	for (Hook* each : made) {
		bool shown = false;
		for (const std::pair<Hook*, unsigned int>& row : given)
			shown = shown || row.first == each;
		if (!shown)
			each->SetActive(false);
	}
	for (Hook* each : revealed)
		for (const std::pair<Hook*, unsigned int>& row : given)
			if (row.first == each)
				box->ScrollRowIntoView(row.second);
	revealed.clear();
}

void FormPage::ToTop() {
	box->SetScrollRow(0);
}
