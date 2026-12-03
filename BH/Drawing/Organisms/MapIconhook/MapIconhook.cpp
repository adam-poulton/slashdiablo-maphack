#include "MapIconhook.h"
#include <algorithm>
#include "../../../D2Ptrs.h"
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Linehook/Linehook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../Molecules/Buttonhook/Buttonhook.h"
#include "../../Molecules/Checkhook/Checkhook.h"
#include "../Colorhook/Colorhook.h"
#include "../../Molecules/Sliderhook/Sliderhook.h"

using namespace Drawing;

// An option of the icon dropdown, and the box showing the one chosen: a square
// cell for the icon, as tall as a box carrying an icon is, then the name. The
// shapes are drawn at the size the marker list draws them. The icon's row keeps
// a pixel clear around the box in turn.
#define MIH_CELL				Tokens::Size::ControlIcon
#define MIH_CELL_ICON_SIZE		4
#define MIH_ICON_ROW_HEIGHT		(MIH_CELL + 2)
#define MIH_TEXT_HEIGHT			BodyTextHeight
#define MIH_CELL_TEXT_INSET		TextInset(Tokens::Type::Body, MIH_CELL)
static_assert(MIH_CELL >= MapIcon::ChestHeight + 4,
	"a cell holds the game's sprite clear of the frame");

// Where an option's name starts, the room kept between it and the arrow, and how
// many options the list shows before it scrolls.
#define MIH_OPTION_LABEL_LEFT	(MIH_CELL + Tokens::Space::XXS)
#define MIH_OPTION_ARROW_ROOM	6
#define MIH_OPTION_ROWS			6

// What an option for no icon shows instead of one: a short rule, in grey.
#define MIH_NONE_HALF_WIDTH		4
#define MIH_NONE_COLOR			Tokens::Fill::Mark

// What the options are drawn in when the style itself draws nothing at the
// marker, so there is still something to choose between: a grey outline.
#define MIH_BARE_LOOK			MapIcon::Look(MapIcon::NoColor, Tokens::Fill::Mark, 1)

// The editor's preview across its top, under its name, and the gap under it.
#define MIH_PREVIEW_LABEL_TEXT	"Preview"
#define MIH_PREVIEW_GAP			Tokens::Space::M

// A shape is drawn at the size the map draws it, or up to so many times that,
// where its border and fill can be made out, for as long as it keeps clear of
// the frame. Along the foot of the box are how many times life size it is, at
// the left, and the two buttons that change that, at the right.
#define MIH_PREVIEW_MAGNIFY_MOST	6
#define MIH_PREVIEW_PAD				4
#define MIH_PREVIEW_CAPTION_INSET	4
#define MIH_PREVIEW_CAPTION_COLOR	Tokens::Text::Muted
#define MIH_PREVIEW_ZOOM_SIDE		Tokens::Size::Control
#define MIH_PREVIEW_ZOOM_INSET		2

// Where the line in the preview starts: in from the bottom, and no further to
// the left of the icon than this, so it keeps one slope however wide the preview.
#define MIH_PREVIEW_LINE_INSET	8
#define MIH_PREVIEW_LINE_RUN	64
#define MIH_PREVIEW_EMPTY_TEXT	"Not drawn on the map"
#define MIH_PREVIEW_EMPTY_COLOR	Tokens::Text::Muted

// How far a setting that depends on another sits in from it, as the settings
// window has them.
#define MIH_INDENT				Tokens::Space::L

// The sliders' rail, which both share so their thumbs line up; and the least it
// is drawn at once the editor is narrower than it would like.
#define MIH_RAIL_WIDTH			96
#define MIH_RAIL_MIN			40
#define MIH_BORDER_UNIT			" px"

// What a style laid over another says of a part it leaves alone, and what it can
// do to the line, in MapIconOverride::Line order.
#define MIH_UNCHANGED_TEXT		"Unchanged"
static const char* const LineChanges[] = { MIH_UNCHANGED_TEXT, "None", "Drawn" };

/* MapIconCombohook
 */
std::vector<std::string> MapIconCombohook::Labels(const std::vector<MapIcon::Icon>& icons,
		bool unchanged) {
	std::vector<std::string> labels;
	if (unchanged)
		labels.push_back(MIH_UNCHANGED_TEXT);
	for (MapIcon::Icon icon : icons)
		labels.push_back(MapIcon::Label(icon));
	return labels;
}

unsigned int MapIconCombohook::Width(const std::vector<MapIcon::Icon>& icons,
		bool unchanged) {
	unsigned int widest = 0;
	for (const std::string& label : Labels(icons, unchanged)) {
		unsigned int width = (unsigned int)Texthook::GetTextSize(label, Tokens::Type::Body).x;
		if (width > widest)
			widest = width;
	}
	unsigned int arrow = (unsigned int)Texthook::GetTextSize("v", Tokens::Type::Body).x;
	return MIH_OPTION_LABEL_LEFT + widest + MIH_OPTION_ARROW_ROOM + arrow + COMBO_PADDING_X;
}

MapIconCombohook::MapIconCombohook(HookGroup* group, unsigned int x, unsigned int y,
		MapIconStyle* style, std::vector<MapIcon::Icon> icons,
		const MapIconOverride* partial) :
		Combohook(group, x, y, Width(icons, partial != NULL), &index,
			Labels(icons, partial != NULL)),
		style(style), icons(icons), partial(partial), index(0) {
	SetMaxVisible(MIH_OPTION_ROWS);
}

unsigned int MapIconCombohook::GetYSize() {
	return MIH_CELL;
}

unsigned int MapIconCombohook::GetRowHeight() {
	return MIH_CELL;
}

unsigned int MapIconCombohook::GetTextInset() {
	return MIH_CELL_TEXT_INSET;
}

void MapIconCombohook::OnSelected(unsigned int option) {
	if (option >= icons.size() + Lead())
		return;
	Lock();
	if (partial && option == 0) {
		*partial->setsIcon = false;
	} else {
		style->icon = icons[option - Lead()];
		if (partial)
			*partial->setsIcon = true;
	}
	Unlock();
}

void MapIconCombohook::DrawIcon(MapIcon::Icon shown, const MapIcon::Look& look,
		int cx, int cy) {
	if (shown == MapIcon::None) {
		// A box, which every renderer draws to the same pixels, as it does not
		// a line.
		Boxhook::Draw(cx - MIH_NONE_HALF_WIDTH, cy, 2 * MIH_NONE_HALF_WIDTH + 1, 1,
			MIH_NONE_COLOR, BTNormal);
		return;
	}
	MapIcon::Draw(shown, MIH_CELL_ICON_SIZE, cx, cy, look.Draws() ? look : MIH_BARE_LOOK);
}

void MapIconCombohook::DrawOption(unsigned int option, unsigned int x, unsigned int y,
		unsigned int width, unsigned int room, TextColor color) {
	if (option >= icons.size() + Lead())
		return;
	int cx = (int)x + MIH_CELL / 2;
	int cy = (int)y + MIH_CELL / 2;
	const char* label = MIH_UNCHANGED_TEXT;
	if (partial && option == 0) {
		const MapIconStyle& base = *partial->base;
		DrawIcon(base.DrawsIcon() ? base.Icon() : MapIcon::None, base.Look(), cx, cy);
	} else {
		MapIcon::Icon shown = icons[option - Lead()];
		DrawIcon(shown, style->Look(), cx, cy);
		label = MapIcon::Label(shown);
	}
	Texthook::Draw(x + MIH_OPTION_LABEL_LEFT, y + GetTextInset(), None, Tokens::Type::Body,
		color, "%s", label);
}

void MapIconCombohook::OnDraw() {
	if (partial && !*partial->setsIcon) {
		index = 0;
	} else {
		for (unsigned int i = 0; i < icons.size(); i++) {
			if (icons[i] == style->Icon()) {
				index = i + Lead();
				break;
			}
		}
	}
	Combohook::OnDraw();
}

/* MapIconPreviewhook
 */
MapIconPreviewhook::MapIconPreviewhook(HookGroup* group, unsigned int x, unsigned int y,
		MapIconStyle* style) : Hook(group, x, y), style(style), xSize(0), ySize(0),
		zoom(1), scale(1) {
	// After the preview in its group, so they are drawn over it.
	zoomOut = new Buttonhook(group, x, y, MIH_PREVIEW_ZOOM_SIDE, Icons::Minus);
	zoomIn = new Buttonhook(group, x, y, MIH_PREVIEW_ZOOM_SIDE, Icons::Plus);
	zoomOut->SetOnClick([this]() { Zoom(-1); });
	zoomIn->SetOnClick([this]() { Zoom(1); });
	for (Buttonhook* button : { zoomOut, zoomIn }) {
		button->SetVariant(Buttonhook::Tertiary);
		button->SetActive(false);
	}
}

MapIconPreviewhook::~MapIconPreviewhook() {
	delete zoomOut;
	delete zoomIn;
}

void MapIconPreviewhook::SetSize(unsigned int width, unsigned int height) {
	Lock();
	xSize = width;
	ySize = height;
	Unlock();
}

// From what is drawn, which is what the buttons are lit for.
void MapIconPreviewhook::Zoom(int by) {
	Lock();
	zoom = (unsigned int)(std::max)(1, (int)scale + by);
	Unlock();
}

// The buttons in the bottom right corner, each lit while there is further to go
// its way, or put away where there is nothing to magnify.
void MapIconPreviewhook::ShowZoom(bool shown, unsigned int most) {
	for (Buttonhook* button : { zoomOut, zoomIn })
		button->SetActive(shown);
	if (!shown)
		return;
	unsigned int top = GetBaseY() + ySize - MIH_PREVIEW_ZOOM_INSET - MIH_PREVIEW_ZOOM_SIDE;
	unsigned int right = GetBaseX() + xSize - MIH_PREVIEW_ZOOM_INSET;
	zoomIn->SetBaseX(right - MIH_PREVIEW_ZOOM_SIDE);
	zoomOut->SetBaseX(right - 2 * MIH_PREVIEW_ZOOM_SIDE);
	zoomOut->SetEnabled(scale > 1);
	zoomIn->SetEnabled(scale < most);
	zoomOut->SetBaseY(top);
	zoomIn->SetBaseY(top);
}

void MapIconPreviewhook::OnDraw() {
	if (!IsActive() || xSize < 2 * MIH_PREVIEW_ZOOM_SIDE + 2 * MIH_PREVIEW_ZOOM_INSET ||
			ySize < MIH_PREVIEW_ZOOM_SIDE + 2 * MIH_PREVIEW_ZOOM_INSET) {
		ShowZoom(false, 1);
		return;
	}
	Lock();
	int left = (int)GetX();
	int top = (int)GetY();
	Framehook::Draw(left, top, xSize, ySize, Tokens::Fill::Base, BTNormal);
	if (!style->Draws()) {
		Texthook::Draw(left + (int)xSize / 2, top + ((int)ySize - MIH_TEXT_HEIGHT) / 2,
			Center, Tokens::Type::Body, MIH_PREVIEW_EMPTY_COLOR, MIH_PREVIEW_EMPTY_TEXT);
		Unlock();
		ShowZoom(false, 1);
		return;
	}

	// The game's sprite is big enough to read as it is, and a line has nothing
	// to make out.
	if (!MapIcon::IsShape(style->Icon()) || !style->Look().Draws()) {
		DrawPane(left, top, (int)xSize, (int)ySize, 1);
		Unlock();
		ShowZoom(false, 1);
		return;
	}

	int footTop = top + (int)ySize - MIH_PREVIEW_ZOOM_INSET - MIH_PREVIEW_ZOOM_SIDE;
	bool bordered = style->borderColor != MapIcon::NoColor;
	MapIcon::Rect bounds = MapIcon::Extent(MapIcon::Rasterize(style->Icon(),
		style->size, bordered ? style->borderWidth : 0));
	unsigned int most = MapIcon::FitScale(bounds, xSize - 2 * MIH_PREVIEW_PAD,
		footTop - top - MIH_PREVIEW_PAD, MIH_PREVIEW_MAGNIFY_MOST);
	scale = (std::min)(zoom, most);

	DrawPane(left, top, (int)xSize, footTop - top, scale);
	Texthook::Draw(left + MIH_PREVIEW_CAPTION_INSET,
		footTop + (MIH_PREVIEW_ZOOM_SIDE - MIH_TEXT_HEIGHT) / 2, None, Tokens::Type::Body,
		MIH_PREVIEW_CAPTION_COLOR, "%ux", scale);
	Unlock();
	ShowZoom(true, most);
}

// The marker in the middle of a patch of the preview, each of its pixels drawn
// scale pixels square, with its line running in from the bottom left.
void MapIconPreviewhook::DrawPane(int left, int top, int width, int height,
		unsigned int scale) {
	int cx = left + width / 2;
	int cy = top + height / 2;
	// Drawn first so the icon sits on top of it, as it does on the map.
	if (style->line) {
		int fromX = cx - MIH_PREVIEW_LINE_RUN * (int)scale;
		if (fromX < left + MIH_PREVIEW_LINE_INSET)
			fromX = left + MIH_PREVIEW_LINE_INSET;
		int fromY = top + height - MIH_PREVIEW_LINE_INSET;
		// As many pixels thick as the pane is magnified: that many lines, stacked
		// across whichever way the line runs least, so they lie side by side
		// instead of along one another.
		bool shallow = (cx - fromX) > (fromY - cy);
		for (int i = 0; i < (int)scale; i++) {
			int offset = i - (int)scale / 2;
			int dx = shallow ? 0 : offset, dy = shallow ? offset : 0;
			Linehook::Draw(fromX + dx, fromY + dy, cx + dx, cy + dy, style->lineColor,
				style->lineOpacity);
		}
	}
	if (scale > 1)
		MapIcon::DrawMagnified(style->Icon(), style->size, scale, cx, cy, style->Look());
	else
		MapIcon::Draw(style->Icon(), style->size, cx, cy, style->Look());
}

/* MapIconContent
 */
unsigned int MapIconContent::GetX() {
	return editor->GetX();
}

unsigned int MapIconContent::GetY() {
	return editor->GetY();
}

unsigned int MapIconContent::GetXSize() {
	return editor->GetXSize();
}

unsigned int MapIconContent::GetYSize() {
	return editor->GetYSize();
}

bool MapIconContent::IsActive() {
	return editor->IsActive();
}

HookVisibility MapIconContent::GetVisibility() {
	return editor->GetScreen();
}

bool MapIconContent::IsCoveredAt(unsigned int x, unsigned int y) {
	return editor->IsCoveredAt(x, y);
}

HookGroup* MapIconContent::GetWindow() {
	return editor->GetGroup() ? editor->GetGroup()->GetWindow() : NULL;
}

/* MapIconhook
 */
static Texthook* Label(HookGroup* group, unsigned int x, const char* text) {
	Texthook* label = new Texthook(group, x, 0, text);
	label->SetColor(Tokens::Text::Label);
	return label;
}

MapIconhook::MapIconhook(HookGroup* group, unsigned int x, unsigned int y,
		MapIconStyle* style, MapIconOptions options) :
		Hook(group, x, y), style(style), options(options), overrides(false),
		shown(*style), content(NULL),
		iconLabel(NULL), icon(NULL), sizeLabel(NULL), size(NULL), fill(NULL),
		border(NULL), widthLabel(NULL), width(NULL), line(NULL), lineLabel(NULL),
		lineChange(NULL), lineColor(NULL),
		previewLabel(NULL), preview(NULL), xSize(0), ySize(0), labelWidth(0) {
	Build();
}

MapIconhook::MapIconhook(HookGroup* group, unsigned int x, unsigned int y,
		MapIconStyle* style, MapIconOptions options, MapIconOverride partial) :
		Hook(group, x, y), style(style), options(options), partial(partial),
		overrides(true), shown(partial.Over(*style)), content(NULL),
		iconLabel(NULL), icon(NULL), sizeLabel(NULL), size(NULL), fill(NULL),
		border(NULL), widthLabel(NULL), width(NULL), line(NULL), lineLabel(NULL),
		lineChange(NULL), lineColor(NULL),
		previewLabel(NULL), preview(NULL), xSize(0), ySize(0), labelWidth(0) {
	Build();
}

void MapIconhook::Build() {
	content = new MapIconContent(this);
	if (options.preview) {
		previewLabel = Label(content, 0, MIH_PREVIEW_LABEL_TEXT);
		preview = new MapIconPreviewhook(content, 0, 0, &shown);
	}
	if (!options.icons.empty()) {
		iconLabel = Label(content, 0, "Icon");
		icon = new MapIconCombohook(content, 0, 0, style, options.icons,
			overrides ? &partial : NULL);
	}
	if (options.size) {
		sizeLabel = Label(content, 0, "Size");
		size = new Sliderhook(content, 0, 0, MIH_RAIL_WIDTH, &style->size,
			MapIcon::MinSize, MapIcon::MaxSize, 1);
	}
	fill = new Colorhook(content, 0, 0, &style->fillColor, "Fill color");
	fill->SetAllowNone(true);
	fill->SetOpacity(&style->fillOpacity, MapIconStyle::IconOpacitySteps);
	border = new Colorhook(content, 0, 0, &style->borderColor, "Border color");
	border->SetAllowNone(true);
	border->SetOpacity(&style->borderOpacity, MapIconStyle::IconOpacitySteps);
	widthLabel = Label(content, MIH_INDENT, "Width");
	width = new Sliderhook(content, 0, 0, MIH_RAIL_WIDTH, &style->borderWidth,
		MapIcon::MinBorder, MapIcon::MaxBorder, 1, MIH_BORDER_UNIT);
	if (options.line) {
		if (overrides) {
			std::vector<std::string> changes(LineChanges, LineChanges + 3);
			unsigned int widest = 0;
			for (const std::string& change : changes)
				widest = (std::max)(widest,
			(unsigned int)Texthook::GetTextSize(change, Tokens::Type::Body).x);
			lineLabel = Label(content, 0, "Line");
			lineChange = new Combohook(content, 0, 0,
				COMBO_PADDING_X + widest + MIH_OPTION_ARROW_ROOM +
					(unsigned int)Texthook::GetTextSize("v", Tokens::Type::Body).x + COMBO_PADDING_X,
				partial.line, changes);
		} else {
			line = new Checkhook(content, 0, 0, &style->line, "Draw line");
			line->SetTextColor(Tokens::Text::Action);
			line->SetHoverColor(Tokens::Text::ActionHover);
		}
		lineColor = new Colorhook(content, MIH_INDENT, 0, &style->lineColor, "Line color");
		lineColor->SetOpacity(&style->lineOpacity, MapIconStyle::LineOpacitySteps);
	}
	labelWidth = GetNaturalLabelWidth();
	xSize = GetMinXSize();
	Layout();
}

MapIconhook::~MapIconhook() {
	// The controls take themselves out of the content group as they go, so it
	// goes last.
	delete iconLabel;
	delete icon;
	delete sizeLabel;
	delete size;
	delete fill;
	delete border;
	delete widthLabel;
	delete width;
	delete line;
	delete lineLabel;
	delete lineChange;
	delete lineColor;
	delete previewLabel;
	delete preview;
	delete content;
}

unsigned int MapIconhook::RowY(unsigned int rowTop, Hook* hook) {
	return rowTop + MAP_ICON_ROW_TEXT_TOP - hook->GetTextInset();
}

// A label's reach is from the column's left edge, so an indented one counts its
// indent.
unsigned int MapIconhook::GetNaturalLabelWidth() {
	unsigned int widest = 0;
	Texthook* labels[] = { iconLabel, sizeLabel, widthLabel, lineLabel };
	for (Texthook* label : labels) {
		if (label && label->GetBaseX() + label->GetXSize() > widest)
			widest = label->GetBaseX() + label->GetXSize();
	}
	return widest > 0 ? widest + MAP_ICON_LABEL_GAP : 0;
}

unsigned int MapIconhook::ReadoutRoom() {
	unsigned int room = 0;
	Sliderhook* sliders[] = { size, width };
	for (Sliderhook* slider : sliders) {
		if (slider && slider->ReadoutWidth() + SLIDER_READOUT_GAP > room)
			room = slider->ReadoutWidth() + SLIDER_READOUT_GAP;
	}
	return room;
}

unsigned int MapIconhook::GetMinXSize() {
	unsigned int controls = MIH_RAIL_WIDTH + ReadoutRoom();
	if (icon && icon->GetXSize() > controls)
		controls = icon->GetXSize();
	if (lineChange && lineChange->GetXSize() > controls)
		controls = lineChange->GetXSize();
	return labelWidth + controls;
}

void MapIconhook::SetXSize(unsigned int newWidth) {
	if (newWidth == xSize)
		return;
	xSize = newWidth;
	Layout();
}

void MapIconhook::SetLabelWidth(unsigned int newWidth) {
	if (newWidth == labelWidth)
		return;
	labelWidth = newWidth;
	Layout();
}

// The rows the style in hand has a use for, as bits of Row. All of them, unless
// the editor leaves out what has none.
unsigned int MapIconhook::Applicable() {
	if (!compact)
		return ~0u;
	const bool shape = MapIcon::IsShape(style->Icon()) && (!overrides || *partial.setsIcon);
	const bool lined = overrides ? *partial.line == MapIconOverride::LineOn : style->line;
	unsigned int rows = (1u << PreviewRow) | (1u << IconRow) | (1u << LineRow);
	if (shape)
		rows |= (1u << SizeRow) | (1u << FillRow) | (1u << BorderRow);
	if (shape && style->borderColor != MapIcon::NoColor)
		rows |= 1u << WidthRow;
	if (lined)
		rows |= 1u << LineColorRow;
	return rows;
}

// Row by row from the top, each a band. Where things are placed depends on the
// width, and on the style only in which rows there are.
void MapIconhook::Layout() {
	laidFor = Applicable();
	bands.clear();

	// One rail for both sliders, cut short only by an editor too narrow for it.
	unsigned int readout = ReadoutRoom();
	unsigned int room = xSize > labelWidth + readout ? xSize - labelWidth - readout : 0;
	unsigned int rail = room < MIH_RAIL_WIDTH ? room : MIH_RAIL_WIDTH;
	if (rail < MIH_RAIL_MIN)
		rail = MIH_RAIL_MIN;

	unsigned int row = 0;
	if (AddBand(PreviewRow, MAP_ICON_PREVIEW_LABEL_HEIGHT + MAP_ICON_PREVIEW_HEIGHT +
			MIH_PREVIEW_GAP, previewLabel, preview)) {
		previewLabel->SetBaseY(0);
		preview->SetBaseX(0);
		preview->SetBaseY(MAP_ICON_PREVIEW_LABEL_HEIGHT);
		preview->SetSize(xSize, MAP_ICON_PREVIEW_HEIGHT);
		row += bands.back().height;
	}
	if (AddBand(IconRow, MIH_ICON_ROW_HEIGHT, iconLabel, icon)) {
		// A row of its own height, its label centred on it as the others are.
		unsigned int textTop = TextInset(Tokens::Type::Body, MIH_ICON_ROW_HEIGHT);
		iconLabel->SetBaseY(row + textTop);
		icon->SetBaseX(labelWidth);
		icon->SetBaseY(row + textTop - icon->GetTextInset());
		row += MIH_ICON_ROW_HEIGHT;
	}
	if (AddBand(SizeRow, MAP_ICON_ROW_HEIGHT, sizeLabel, size)) {
		size->SetXSize(rail + size->ReadoutWidth() + SLIDER_READOUT_GAP);
		sizeLabel->SetBaseY(RowY(row, sizeLabel));
		size->SetBaseX(labelWidth);
		size->SetBaseY(RowY(row, size));
		row += MAP_ICON_ROW_HEIGHT;
	}
	if (AddBand(FillRow, MAP_ICON_ROW_HEIGHT, fill)) {
		fill->SetBaseY(RowY(row, fill));
		row += MAP_ICON_ROW_HEIGHT;
	}
	if (AddBand(BorderRow, MAP_ICON_ROW_HEIGHT, border)) {
		border->SetBaseY(RowY(row, border));
		row += MAP_ICON_ROW_HEIGHT;
	}
	if (AddBand(WidthRow, MAP_ICON_ROW_HEIGHT, widthLabel, width)) {
		width->SetXSize(rail + width->ReadoutWidth() + SLIDER_READOUT_GAP);
		widthLabel->SetBaseY(RowY(row, widthLabel));
		width->SetBaseX(labelWidth);
		width->SetBaseY(RowY(row, width));
		row += MAP_ICON_ROW_HEIGHT;
	}
	if (AddBand(LineRow, MAP_ICON_ROW_HEIGHT, lineChange ? (Hook*)lineLabel : (Hook*)line,
			lineChange)) {
		if (lineChange) {
			lineLabel->SetBaseY(RowY(row, lineLabel));
			lineChange->SetBaseX(labelWidth);
			lineChange->SetBaseY(RowY(row, lineChange));
		} else {
			line->SetBaseY(RowY(row, line));
		}
		row += MAP_ICON_ROW_HEIGHT;
	}
	if (AddBand(LineColorRow, MAP_ICON_ROW_HEIGHT, lineColor)) {
		lineColor->SetBaseY(RowY(row, lineColor));
		row += MAP_ICON_ROW_HEIGHT;
	}
	ySize = row;
	ShowBands(shownFirst, shownCount);
}

// Makes a band of a row the editor has and the style has a use for, and puts
// away the controls of one that is left out.
bool MapIconhook::AddBand(Row row, unsigned int height, Hook* first, Hook* second) {
	if (!first)
		return false;
	if (!(laidFor & (1u << row))) {
		first->SetActive(false);
		if (second)
			second->SetActive(false);
		return false;
	}
	Band band = { height, { first, second } };
	bands.push_back(band);
	return true;
}

void MapIconhook::ShowBands(unsigned int first, unsigned int count) {
	shownFirst = first;
	shownCount = count;
	for (unsigned int i = 0; i < bands.size(); i++) {
		for (Hook* hook : bands[i].hooks) {
			if (hook)
				hook->SetActive(i >= first && i - first < count);
		}
	}
}

void MapIconhook::SetCompact(bool leavesOut) {
	if (leavesOut == compact)
		return;
	compact = leavesOut;
	Layout();
}

void MapIconhook::Refresh() {
	if (Applicable() != laidFor)
		Layout();
	Update();
}

void MapIconhook::Update() {
	shown = overrides ? partial.Over(*style) : *style;
	bool shape = MapIcon::IsShape(style->Icon()) && (!overrides || *partial.setsIcon);
	bool bordered = shape && style->borderColor != MapIcon::NoColor;
	if (size) {
		size->SetEnabled(shape);
		sizeLabel->SetEnabled(shape);
	}
	fill->SetEnabled(shape);
	border->SetEnabled(shape);
	width->SetEnabled(bordered);
	widthLabel->SetEnabled(bordered);
	if (lineColor)
		lineColor->SetEnabled(overrides ? *partial.line == MapIconOverride::LineOn :
			style->line);
}

// The controls are in a group of the editor's own, which nothing else draws.
void MapIconhook::OnDraw() {
	if (!IsActive())
		return;
	if (compact)
		Update();
	else
		Refresh();
	for (HookIterator it = content->Hooks.begin(); it != content->Hooks.end(); ++it)
		(*it)->OnDraw();
}
