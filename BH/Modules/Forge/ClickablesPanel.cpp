#include "ClickablesPanel.h"
#include <algorithm>
#include "ForgeControls.h"
#include "../Maphack/UnitMarks.h"
#include "../Settings/SettingsRegistry.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Organisms/Popups.h"

using namespace Drawing;
using namespace ShrineMarks;

// The least the list is shown in: the chests under their caption, the shrines'
// caption and two of them. With more it scrolls.
#define CP_LIST_MIN_HEIGHT	(2 * MM_CAPTION_HEIGHT + 7 * MM_ROW_HEIGHT)

// Under the list: what adds a shrine, clear of the last row and of the foot of
// the tab.
#define CP_FOOTER_GAP		Tokens::Space::S
#define CP_FOOTER_FOOT		Tokens::Space::XXS
#define CP_ADD_INSET		2

// Between how a shrine's marker is drawn and what the shrine does, and the rows
// of its editor beside those of its look: what heads each part, and what it does
// in as many lines as the longest takes at the narrowest.
#define CP_SECTION_GAP		Tokens::Space::M
#define CP_FORM_ROWS		4

#define CP_CHESTS_CAPTION	"Chests"
#define CP_SHRINES_CAPTION	"Shrines"
#define CP_SHRINES_HELP \
	"No shrine is marked until its kind is added here. One that is added is marked " \
	"while it is in the active area around you and has not been used: the game does " \
	"not say what a shrine does before then."

ClickablesPanel::ClickablesPanel(UI* ui, std::string name, Settings::Section section,
		MarkList* shrines) :
		MarkerPanel(ui, name, section), shrines(shrines), model(shrines->Get()),
		seenRevision(shrines->Revision()), built(false), editingKind(-1), form(NULL),
		editor(NULL), addAction(NULL), drawn(NULL), wantAdd(false), addPicked(-1),
		removeConfirmed(-1) {
}

// Built as the panel first draws with the chests' markers in, which is on the
// thread that can measure text.
void ClickablesPanel::BuildControls() {
	built = true;
	typedef Flexhook::Rule Rule;

	form = DetailColumn()->Add(new Flexhook(DetailColumn()->GetContent(), Flexhook::Column),
		Rule::Grow());
	form->SetActive(false);
	Flexhook* look = AddSection(form, "Look", &lookFold);
	editor = look->Add(new MapIconhook(look->GetContent(), 0, 0, &editing.style,
		MapIconOptions(UnitMarks::Icons(), true, true)));
	form->AddSpace(CP_SECTION_GAP);
	AddPassage(does, AddSection(form, "Matches", &matchFold));

	Flexhook* under = ListFoot()->Add(new Flexhook(ListFoot()->GetContent(), Flexhook::Row));
	under->SetPadding(CP_ADD_INSET, CP_FOOTER_GAP, 0, CP_FOOTER_FOOT);
	addAction = under->Add(ForgeControls::Link(under->GetContent(), "+ Add shrine",
		[this]() { wantAdd = true; }));
	addAction->SetActive(true);

	for (const Settings::Descriptor& setting : Settings::All()) {
		if (setting.kind == Settings::KindToggle && setting.key == CustomizeSetting) {
			drawn = setting.toggleValue;
			drawnLabel = setting.label;
		}
	}

	Measure();
}

// The marks as something else left them: a revert, or a reload.
void ClickablesPanel::TakeMarks() {
	CloseRowMenu();
	model = shrines->Get();
	seenRevision = shrines->Revision();
	const bool kept = editingKind >= 0 && Find(model, (unsigned int)editingKind) >= 0;
	if (editingKind >= 0 && !kept)
		list->SelectFirst();
	LoadEditing(kept ? editingKind : -1);
}

void ClickablesPanel::Commit() {
	shrines->Set(model);
	seenRevision = shrines->Revision();
}

void ClickablesPanel::LoadEditing(int kind) {
	editingKind = kind;
	const int index = kind < 0 ? -1 : Find(model, (unsigned int)kind);
	if (index >= 0)
		editing = model[index];
}

// What the controls hold, put back into the list where it differs from what the
// list has.
void ClickablesPanel::CollectEditing() {
	const int index = Find(model, (unsigned int)editingKind);
	if (index >= 0 && editing != model[index]) {
		model[index] = editing;
		Commit();
	}
}

// The kinds with no marker, under what adds one.
void ClickablesPanel::OfferKinds() {
	const std::vector<ShrineKind::Kind> kinds = Unmarked(model);
	if (kinds.empty())
		return;
	std::vector<MenuItem> items;
	for (ShrineKind::Kind kind : kinds)
		items.push_back(MenuItem(NameOf(kind).label));
	OpenMenuBy(addAction, items, [this, kinds](unsigned int item) { addPicked = kinds[item]; });
}

void ClickablesPanel::DoRequests() {
	if (wantAdd) {
		wantAdd = false;
		OfferKinds();
	}

	const int picked = addPicked;
	addPicked = -1;
	if (picked >= 0 && picked < ShrineKind::KindCount) {
		Add(model, (ShrineKind::Kind)picked);
		Commit();
		list->SetSelected(ExtraIdBase + picked);
		LoadEditing(picked);
	}

	int id;
	if (list->TakeRemove(id) && editingKind >= 0 && id == ExtraIdBase + editingKind) {
		const int asked = editingKind;
		AskToDelete("Delete marker", std::string("Delete the marker of the ") +
			NameOf((ShrineKind::Kind)asked).label + " shrine?",
			[this, asked]() { removeConfirmed = asked; });
	}

	// Only while the marker asked about is still the one in hand, which a reload
	// from another client could have changed under the dialog.
	const int confirmed = removeConfirmed;
	removeConfirmed = -1;
	const int index = confirmed < 0 ? -1 : Find(model, (unsigned int)confirmed);
	if (index >= 0 && confirmed == editingKind) {
		model.erase(model.begin() + index);
		Commit();
		// The one that took its place, or with none after it the one before, or
		// with none left the last of the chests.
		const int next = (std::min)(index, (int)model.size() - 1);
		if (next >= 0)
			list->SetSelected(ExtraIdBase + (int)model[next].kind);
		else
			list->SelectLast();
		LoadEditing(next >= 0 ? (int)model[next].kind : -1);
	}
}

void ClickablesPanel::Sync() {
	if (MarkerCount() == 0)
		return;
	if (!built)
		BuildControls();

	if (shrines->Revision() != seenRevision)
		TakeMarks();
	DoRequests();

	const int selected = list->GetSelected();
	int kind = selected >= ExtraIdBase ? selected - ExtraIdBase : -1;
	if (kind >= 0 && Find(model, (unsigned int)kind) < 0) {
		kind = -1;
		list->SelectFirst();
	}
	if (kind != editingKind)
		LoadEditing(kind);
	if (editingKind >= 0)
		CollectEditing();

	addAction->SetEnabled(model.size() < ShrineKind::KindCount);
}

std::string ClickablesPanel::MarkersCaption() {
	return CP_CHESTS_CAPTION;
}

void ClickablesPanel::AppendRows(std::vector<MarkerListRow>& rows) {
	rows.push_back(MarkerListRow::Caption(CP_SHRINES_CAPTION, CP_SHRINES_HELP));
	for (const Mark& mark : model) {
		const Named& named = NameOf((ShrineKind::Kind)mark.kind);
		rows.push_back(MarkerListRow::Marker(ExtraIdBase + (int)mark.kind, named.label,
			mark.style, named.help).Removable());
	}
}

void ClickablesPanel::MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
		unsigned int& detailHeight, unsigned int& listMinHeight) {
	listMinHeight = (std::min)(listMinHeight, (unsigned int)CP_LIST_MIN_HEIGHT);
	if (!built)
		return;

	labelWidth = (std::max)(labelWidth, editor->GetNaturalLabelWidth());
	editor->SetLabelWidth(labelWidth);
	detailMinWidth = (std::max)(detailMinWidth, editor->GetMinXSize());
	detailHeight = (std::max)(detailHeight, CP_FORM_ROWS * MAP_ICON_ROW_HEIGHT +
		CP_SECTION_GAP + editor->GetHeightFor(editor->GetMinXSize()));
}

// The form lays itself out, so all that is left is to say whether it is there
// and what the shrine in hand does.
void ClickablesPanel::ShowExtra(int selectedId) {
	if (!built)
		return;
	const bool on = editingKind >= 0 && selectedId == ExtraIdBase + editingKind;
	form->SetActive(on);
	if (!on)
		return;
	editor->SetLabelWidth(LabelWidth());
	LayOutNow();
	FillPassage(does, NameOf((ShrineKind::Kind)editingKind).help);
}

std::string ClickablesPanel::GetStatus() {
	if (list->GetSelected() < ExtraIdBase)
		return MarkerPanel::GetStatus();
	if (drawn && !drawn->state)
		return "Not drawn while " + drawnLabel + " is off";
	return std::string();
}
