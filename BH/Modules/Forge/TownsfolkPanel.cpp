#include "TownsfolkPanel.h"
#include <algorithm>
#include "ForgeControls.h"
#include "../Maphack/Townsfolk.h"
#include "../Tracking/HudStyle.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Molecules/Checkhook/Checkhook.h"
#include "../../Drawing/Molecules/Combohook/Combohook.h"

using namespace Drawing;
using namespace TownsfolkMarks;

// The least the list is shown in: all townsfolk, two places' captions and a few
// people. With more it scrolls.
#define TP_LIST_MIN_HEIGHT	(2 * MM_CAPTION_HEIGHT + 7 * MM_ROW_HEIGHT)

// Between how a person is drawn and where they are found, and the rows of their
// editor beside those of their marker where no field goes next to another: what
// heads each part, the name, and where they are found.
#define TP_SECTION_GAP		Tokens::Space::M
#define TP_FORM_ROWS		6

#define TP_COLOR_LABEL		"Name color"
#define TP_UNCHANGED		"Unchanged"

// What stands for whoever's name it is in the preview of all townsfolk.
#define TP_ANY_NAME			"Name"

// The editor writes what a person has in the place of the line as the place it
// holds in its own list, so the two have to be the same list.
static_assert((int)MapIconOverride::LineUnchanged == (int)UnitMarks::LineUnchanged &&
	(int)MapIconOverride::LineOff == (int)UnitMarks::LineOff &&
	(int)MapIconOverride::LineOn == (int)UnitMarks::LineOn,
	"the editor's line choices are the line changes");

TownsfolkPanel::TownsfolkPanel(UI* ui, std::string name, Settings::Section section,
		Townsfolk* townsfolk) :
		MarkerPanel(ui, name, section), townsfolk(townsfolk),
		model(townsfolk->People().Get()), seenRevision(townsfolk->People().Revision()),
		built(false), editingIndex(-1), everyoneColor(NULL), everyoneColorLabel(NULL),
		form(NULL), editor(NULL), nameBox(NULL), colorBox(NULL), colorLabel(NULL),
		shownBaseColor(~0u) {
}

// Built as the panel first draws with its marker in, which is on the thread that
// can measure text.
void TownsfolkPanel::BuildControls() {
	built = true;
	typedef Flexhook::Rule Rule;

	std::vector<std::string> colors = HudStyle::ColorNames();
	colors.insert(colors.begin(), TP_UNCHANGED);
	const unsigned int colorWidth = ForgeControls::ComboWidth(colors);
	// In NameChange order.
	const std::vector<std::string> names = { TP_UNCHANGED, "Hidden", "Shown" };
	const unsigned int nameWidth = ForgeControls::ComboWidth(names);

	Flexhook* pair = AddPairRow(LooksColumn());
	Flexhook* field = AddField(pair, NULL);
	everyoneFields.Add(pair, field);
	field->Add(ForgeControls::Check(field->GetContent(), &townsfolk->Everyone().named,
		"Show name"))->SetActive(true);
	field = AddField(pair, TP_COLOR_LABEL, &everyoneColorLabel);
	everyoneFields.Add(pair, field);
	everyoneColor = field->Add(ForgeControls::Combo(field->GetContent(), colorWidth,
		&townsfolk->Everyone().nameColor, HudStyle::ColorNames()), Rule::Fixed((int)colorWidth));
	everyoneColor->SetOptionColors(HudStyle::OptionColors());
	everyoneColor->SetActive(true);

	form = DetailColumn()->Add(new Flexhook(DetailColumn()->GetContent(), Flexhook::Column),
		Rule::Grow());
	form->SetActive(false);
	Flexhook* look = AddSection(form, "Look", &lookFold);
	editor = look->Add(new MapIconhook(look->GetContent(), 0, 0, &editing.style, MarkerOptions(0),
		MapIconOverride(&editing.setsIcon, &editing.line, &editingBase)));
	pair = AddPairRow(look);
	field = AddField(pair, "Name");
	fields.Add(pair, field);
	nameBox = field->Add(ForgeControls::Combo(field->GetContent(), nameWidth, &editing.name,
		names), Rule::Fixed((int)nameWidth));
	nameBox->SetActive(true);
	field = AddField(pair, TP_COLOR_LABEL, &colorLabel);
	fields.Add(pair, field);
	colorBox = field->Add(ForgeControls::Combo(field->GetContent(), colorWidth, &editing.nameColor,
		colors), Rule::Fixed((int)colorWidth));
	colorBox->SetActive(true);

	form->AddSpace(TP_SECTION_GAP);
	AddPassage(where, AddSection(form, "Matches", &matchFold));

	Measure();
}

void TownsfolkPanel::LoadEditing(int index) {
	editingIndex = index;
	if (index < 0)
		return;
	editing = model[index];

	// A part that is unchanged starts, once it is changed, from what it was.
	const MapIconStyle& base = townsfolk->Everyone().style;
	const MapIconStyle own = editing.style;
	if (!editing.setsIcon) {
		editing.style = base;
		editing.style.lineColor = own.lineColor;
		editing.style.lineOpacity = own.lineOpacity;
	}
	if (editing.line != UnitMarks::LineOn) {
		editing.style.lineColor = base.lineColor;
		editing.style.lineOpacity = base.lineOpacity;
	}
}

// What the controls hold, put back into the list where it differs from what the
// list has.
void TownsfolkPanel::CollectEditing() {
	Change kept = editing;
	kept.Normalize();
	if (kept != model[editingIndex]) {
		model[editingIndex] = kept;
		townsfolk->People().Set(model);
		seenRevision = townsfolk->People().Revision();
	}
}

Mark TownsfolkPanel::MarkInHand() {
	return editingIndex >= 0 ? editing.Over(townsfolk->Everyone()) : townsfolk->Everyone();
}

// A name that is not drawn has no use for a colour. Unchanged is written in the
// colour it leaves the name.
void TownsfolkPanel::UpdateColors() {
	const bool named = MarkInHand().named;
	everyoneColor->SetEnabled(named);
	everyoneColorLabel->SetEnabled(named);
	colorBox->SetEnabled(named);
	colorLabel->SetEnabled(named);

	const unsigned int base = townsfolk->Everyone().nameColor;
	if (base == shownBaseColor)
		return;
	shownBaseColor = base;
	std::vector<TextColor> colors = HudStyle::OptionColors();
	colors.insert(colors.begin(), base < colors.size() ? colors[base] : Tokens::Text::Value);
	colorBox->SetOptionColors(colors);
}

static MapIconName Shown(const Mark& mark, const char* name) {
	if (!mark.named)
		return MapIconName();
	return MapIconName(name, NameFont, HudStyle::ColorOf(mark.nameColor), NameRise(mark.style));
}

// The names over the markers in the previews, as the map writes them.
void TownsfolkPanel::UpdateNames() {
	MarkerEditor(0)->SetName(Shown(townsfolk->Everyone(), TP_ANY_NAME));
	if (editingIndex >= 0)
		editor->SetName(Shown(MarkInHand(), People()[editingIndex].name));
}

void TownsfolkPanel::Sync() {
	if (MarkerCount() == 0)
		return;
	if (!built)
		BuildControls();

	// The changes as something else left them: a revert, or a reload.
	if (townsfolk->People().Revision() != seenRevision) {
		seenRevision = townsfolk->People().Revision();
		model = townsfolk->People().Get();
		LoadEditing(editingIndex);
	}

	const int selected = list->GetSelected();
	const int index = selected >= ExtraIdBase ? selected - ExtraIdBase : -1;
	if (index != editingIndex)
		LoadEditing(index);
	editingBase = townsfolk->Everyone().style;
	if (editingIndex >= 0)
		CollectEditing();
	UpdateColors();
	UpdateNames();
}

// Each person as they are drawn, under the place they are found in.
void TownsfolkPanel::AppendRows(std::vector<MarkerListRow>& rows) {
	const std::vector<Person>& people = People();
	for (size_t i = 0; i < people.size(); i++) {
		if (i == 0 || people[i].place != people[i - 1].place)
			rows.push_back(MarkerListRow::Caption(PlaceLabel(people[i].place)));
		rows.push_back(MarkerListRow::Marker(ExtraIdBase + (int)i, people[i].name,
			model[i].Over(townsfolk->Everyone()).style, people[i].where));
	}
}

void TownsfolkPanel::MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
		unsigned int& detailHeight, unsigned int& listMinHeight) {
	listMinHeight = (std::min)(listMinHeight, (unsigned int)TP_LIST_MIN_HEIGHT);
	if (!built)
		return;

	labelWidth = (std::max)(labelWidth, editor->GetNaturalLabelWidth());
	editor->SetLabelWidth(labelWidth);
	detailMinWidth = (std::max)(detailMinWidth,
		(std::max)(editor->GetMinXSize(), labelWidth + colorBox->GetXSize()));
	detailHeight = (std::max)(detailHeight, TP_FORM_ROWS * MAP_ICON_ROW_HEIGHT +
		TP_SECTION_GAP + editor->GetHeightFor(editor->GetMinXSize()));
}

// The forms lay themselves out, so all that is left is to say which is there and to
// lay its name to the columns of the marker over it.
void TownsfolkPanel::ShowExtra(int selectedId) {
	if (!built)
		return;
	const bool on = editingIndex >= 0 && selectedId == ExtraIdBase + editingIndex;
	form->SetActive(on);
	if (!on) {
		everyoneFields.AlignTo(LooksColumn()->GetXSize(), MarkerEditor(0)->GetSecondColumn());
		return;
	}
	editor->SetLabelWidth(LabelWidth());
	LayOutNow();
	fields.AlignTo(form->GetXSize(), editor->GetSecondColumn());
	FillPassage(where, People()[editingIndex].where);
}

std::string TownsfolkPanel::GetStatus() {
	if (MarkInHand().named && !Townsfolk::NamesShown())
		return "Names are not drawn while Show Names is off in the game's automap options";
	return MarkerPanel::GetStatus();
}
