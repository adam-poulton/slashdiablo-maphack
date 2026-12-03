#include "FormPage.h"
#include <algorithm>
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Organisms/Scrollhook/Scrollhook.h"

using namespace Drawing;

FormPage::FormPage(HookGroup* tab) {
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
	made.push_back(row);
	return row;
}

void FormPage::Keep(MapIconhook* editor) {
	editor->SetActive(false);
	made.push_back(editor);
}

void FormPage::Destroy(Flexhook* row) {
	made.erase(std::remove(made.begin(), made.end(), (Hook*)row), made.end());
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

	std::string wanted = std::to_string(width) + "/" + key;
	if (wanted == laidOut)
		return false;
	laidOut = wanted;
	box->ClearRows();
	given.clear();
	return true;
}

unsigned int FormPage::Width() {
	return box->GetContentWidth();
}

unsigned int FormPage::Gutter() {
	return box->GetGutterWidth();
}

void FormPage::Add(Flexhook* row, unsigned int clear) {
	unsigned int width = Width();
	unsigned int height = (std::max)(row->GetHeightFor(width), MAP_ICON_ROW_HEIGHT + clear);
	unsigned int index = box->AddRow(height);
	row->SetBaseX(0);
	row->SetBaseY(box->GetRowY(index));
	row->Resize(width, height);
	box->AddToRow(index, row);
	given.push_back({ row, index });
}

void FormPage::Add(MapIconhook* editor) {
	editor->SetXSize(Width());
	unsigned int index = box->AddBanded(editor, editor);
	editor->SetBaseX(0);
	editor->SetBaseY(box->GetRowY(index));
	given.push_back({ editor, index });
}

void FormPage::AddGap(unsigned int height) {
	box->AddRow(height);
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
