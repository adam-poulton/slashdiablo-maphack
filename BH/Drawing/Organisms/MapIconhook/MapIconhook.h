#pragma once
#include <vector>
#include "../../Hook.h"
#include "../../Molecules/Combohook/Combohook.h"
#include "../Scrollhook/Scrollhook.h"
#include "../../Layout/Columns.h"
#include "../../MapIcon/MapIconStyle.h"

namespace Drawing {
	class Texthook;
	class Buttonhook;
	class Sliderhook;
	class Colorhook;
	class Checkhook;

	// The pitch the editor's rows are laid out on, the icon's row apart, how far
	// down a row its text sits, and the space between a label and the control it
	// names. Public so that whoever shows the editor can lay rows of its own under
	// it to the same rhythm.
	#define MAP_ICON_ROW_HEIGHT		::Drawing::Tokens::Size::RowForm
	#define MAP_ICON_ROW_TEXT_TOP	6
	#define MAP_ICON_LABEL_GAP		::Drawing::Tokens::Space::L

	// The name over a style's preview, the line it is given, and the least tall
	// the preview is drawn. Public so that a preview shown apart from its editor
	// is the same box.
	#define MAP_ICON_PREVIEW_LABEL			"On the map"
	#define MAP_ICON_PREVIEW_HEIGHT			56
	#define MAP_ICON_PREVIEW_LABEL_HEIGHT	16

	// The icons a style can be given, as a dropdown: each option is the icon,
	// drawn as the style draws it, and its name. Past a handful the list scrolls,
	// so it stays the size it is however many icons there come to be. It is a box
	// carrying an icon, and as tall as one (Tokens::Size::ControlIcon), so the
	// icons have room round them.
	//
	// For a style laid over another, the first option is to leave the icon as it
	// is, shown as the icon the base has.
	class MapIconCombohook : public Combohook {
		private:
			MapIconStyle* style;
			std::vector<MapIcon::Icon> icons;
			const MapIconOverride* partial;

			// How many options stand ahead of the icons.
			unsigned int Lead() const { return partial ? 1 : 0; };

			// Where the style's icon is among those offered, which is what the box
			// shows and the list picks; kept in step with the style as it draws.
			unsigned int index;

			static std::vector<std::string> Labels(const std::vector<MapIcon::Icon>& icons,
				bool unchanged);
			static unsigned int Width(const std::vector<MapIcon::Icon>& icons, bool unchanged);
			void DrawIcon(MapIcon::Icon shown, const MapIcon::Look& look, int cx, int cy);
		protected:
			void DrawOption(unsigned int option, unsigned int x, unsigned int y,
				unsigned int width, unsigned int room, TextColor color);
			unsigned int GetRowHeight();
			void OnSelected(unsigned int option);
		public:
			MapIconCombohook(HookGroup* group, unsigned int x, unsigned int y,
				MapIconStyle* style, std::vector<MapIcon::Icon> icons,
				const MapIconOverride* partial = NULL);

			unsigned int GetYSize();
			unsigned int GetTextInset();
			void OnDraw();
	};

	// A name the map writes over a marker: centred on it, on a baseline so many
	// rows above the marker's centre. No text is no name.
	struct MapIconName {
		std::string text;
		unsigned int font;
		TextColor color;
		int rise;

		MapIconName() : font(Tokens::Type::Body), color(White), rise(0) {};
		MapIconName(const std::string& text, unsigned int font, TextColor color, int rise) :
			text(text), font(font), color(color), rise(rise) {};
	};

	// The style as it will look on the automap: the icon on a patch of map, with
	// its line running in to it from where the player might be, in a box of
	// whatever size it is given. A shape is drawn at the size the map draws it,
	// and the two buttons in the corner of the box magnify it, as far as there
	// is room for, to make out its border and fill. A name is drawn with it at
	// life size only, as text cannot be magnified.
	class MapIconPreviewhook : public Hook {
		private:
			MapIconStyle* style;
			MapIconName name;
			unsigned int xSize, ySize;
			unsigned int zoom;		// how many times life size a shape is asked for
			unsigned int scale;		// and was last drawn, which is no more than fits
			Buttonhook* zoomOut;
			Buttonhook* zoomIn;

			void Zoom(int by);
			void ShowZoom(bool shown, unsigned int most);
			void DrawPane(int left, int top, int width, int height, unsigned int scale);
		public:
			MapIconPreviewhook(HookGroup* group, unsigned int x, unsigned int y,
				MapIconStyle* style);
			~MapIconPreviewhook();

			void SetName(const MapIconName& shown);
			void SetSize(unsigned int width, unsigned int height);
			void Resize(unsigned int width, unsigned int height) { SetSize(width, height); };
			void OnDraw();

			unsigned int GetXSize() { return xSize; };
			unsigned int GetYSize() { return ySize; };
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetNaturalYSize() { return MAP_ICON_PREVIEW_HEIGHT; };
	};

	class MapIconhook;

	// The corner the editor's controls are laid out from, which is the editor's
	// own. A group of its own rather than the editor itself, as ScrollContent is:
	// a Hook and a HookGroup both answer to GetX and GetY.
	class MapIconContent : public HookGroup {
		private:
			MapIconhook* editor;
		public:
			MapIconContent(MapIconhook* owner) : editor(owner) {};

			unsigned int GetX();
			unsigned int GetY();
			unsigned int GetXSize();
			unsigned int GetYSize();
			bool IsActive();
			bool IsEnabled();
			HookVisibility GetVisibility();
			bool IsCoveredAt(unsigned int x, unsigned int y);
			HookGroup* GetWindow();
	};

	// Edits how one kind of marker is drawn: its icon and size, the colours of the
	// icon's fill and border and how wide the border is, and the line to it. One
	// hook holding its controls, so it can be dropped into any panel, moved and put
	// away as one, and is drawn by whatever draws the panel.
	//
	// The controls are a form, with labels in a column of their own, and the
	// preview stands at their right, under its name. Where there is the room the
	// form is in two columns: the size beside the icon, and what depends on a
	// row beside that row in place of under it. Where the options leave the
	// preview out, whoever shows the editor draws GetShown() in a
	// MapIconPreviewhook of its own, and says where the second column starts.
	//
	// It shows only what the options offer, and greys out what the style in hand
	// has no use for: an icon drawn in the game's own colours has no size or
	// colour to choose, a border of no colour has no width, a line that is off has
	// no colour either. A compact editor leaves those rows out instead.
	//
	// Given an override, it edits a style laid over another: the icon can be left
	// as it is, the line is left, taken away or drawn, and the preview shows the
	// two together.
	//
	// In a scrolling box it is taller than a row, so it shows itself in bands,
	// each a row of the form. A preview spans them, and is drawn only while all
	// of them are in view.
	class MapIconhook : public Hook, public Banded {
		private:
			MapIconStyle* style;
			MapIconOptions options;
			MapIconOverride partial;
			bool overrides;
			MapIconStyle shown;		// what the preview draws
			MapIconContent* content;

			Texthook* iconLabel;
			MapIconCombohook* icon;
			Texthook* sizeLabel;
			Sliderhook* size;
			Colorhook* fill;
			Colorhook* border;
			Texthook* widthLabel;
			Sliderhook* width;
			Checkhook* line;
			Texthook* lineLabel;
			Combohook* lineChange;
			Colorhook* lineColor;
			Texthook* previewLabel;
			MapIconPreviewhook* preview;

			unsigned int xSize, ySize;
			unsigned int labelWidth;

			// The rows there can be, from the top down.
			enum Row { IconRow, SizeRow, FillRow, BorderRow, WidthRow, LineRow, LineColorRow };

			// What is on each: a control, with a label ahead of it where the
			// control does not name itself. One that follows goes beside the row
			// before it where there is a second column; one that depends on the
			// row before it is set in under it where there is not.
			struct Part {
				Row row;
				Texthook* label;
				Hook* control;
				bool follows, depends;
			};
			std::vector<Part> parts;

			// The bands there are, as Layout() placed them, each with a part in the
			// first column and perhaps one in the second.
			struct Band {
				unsigned int height;
				const Part* first;
				const Part* second;
			};
			std::vector<Band> bands;
			unsigned int givenSecond = 0;
			bool compact = false;
			unsigned int laidFor = 0;		// the rows Layout() last placed, as bits of Row
			unsigned int shownFirst = 0;	// the bands last asked to show
			unsigned int shownCount = ~0u;
			unsigned int Applicable();
			std::vector<Band> BandsFor(bool two, unsigned int rows);
			unsigned int HeightOf(const std::vector<Band>& of);
			Columns::Previewed ColumnsFor(unsigned int wide);

			// The most the sliders' readouts take, so they can share one rail.
			unsigned int ReadoutRoom();

			void Build();
			void Layout();

			// Brings the controls up to date with the style: which are greyed out,
			// and what the preview shows.
			void Update();
		public:
			MapIconhook(HookGroup* group, unsigned int x, unsigned int y,
				MapIconStyle* style, MapIconOptions options);
			MapIconhook(HookGroup* group, unsigned int x, unsigned int y,
				MapIconStyle* style, MapIconOptions options, MapIconOverride partial);
			~MapIconhook();

			// The width the editor is laid out to, and how tall it is at it.
			unsigned int GetXSize() { return xSize; };
			void SetXSize(unsigned int width);
			void Resize(unsigned int width, unsigned int height) { SetXSize(width); };
			unsigned int GetYSize() { return ySize; };
			unsigned int GetHeightFor(unsigned int wide);

			// The narrowest one column of the controls fits in, its labels
			// included, and the narrowest the editor does: that, and the preview
			// where there is one.
			unsigned int GetColumnWidth();
			unsigned int GetMinXSize();

			// Where an editor without a preview starts its second column, so that
			// it lines up with the rows around it, or 0 for one column.
			void SetSecondColumn(unsigned int x);

			// Where the second column starts at the width the editor has, or 0 where
			// it is laid in one, for a row under the editor to share its columns.
			unsigned int GetSecondColumn() { return (unsigned int)ColumnsFor(xSize).second; };

			// The column the labels are written in, ahead of the controls they name.
			// The editor measures what its own labels need; a panel with labelled
			// rows of its own under the editor widens it, so every control starts at
			// the same place.
			unsigned int GetNaturalLabelWidth();
			unsigned int GetLabelWidth() { return labelWidth; };
			void SetLabelWidth(unsigned int width);

			// Leaves out the rows the style in hand has no use for: a shape's for
			// an icon that is not one, the width of a border that has no colour,
			// the colour of a line that is off. The editor is then as tall as
			// what is left, and changes height only in Refresh(), which whoever
			// lays it out calls before asking how tall it is.
			void SetCompact(bool leavesOut);

			// The name the preview shows over the marker, where there is a preview.
			void SetName(const MapIconName& name);

			// Lays the editor out again if the style has come to have a use for
			// other rows than are there, and brings the controls up to date.
			void Refresh();

			// What the style comes to on the map, as of the last Refresh(): for
			// one laid over another, the two together.
			const MapIconStyle& GetShown() const { return shown; };

			unsigned int GetBandCount() { return (unsigned int)bands.size(); };
			unsigned int GetBandHeight(unsigned int band) { return band < bands.size() ? bands[band].height : 0; };
			void ShowBands(unsigned int first, unsigned int count);

			// The bands that are whole. A preview is drawn only with all of them,
			// and the last band waits for one that reaches further down.
			void ShowTo(int height);

			void OnDraw();
	};
};
