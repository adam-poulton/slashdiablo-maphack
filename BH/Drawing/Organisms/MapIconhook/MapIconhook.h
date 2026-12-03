#pragma once
#include <vector>
#include "../../Hook.h"
#include "../../Molecules/Combohook/Combohook.h"
#include "../Scrollhook/Scrollhook.h"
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

	// How tall a style's preview is drawn, and the line its name is given over
	// it. Public so that a preview shown apart from its editor is the same box.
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

	// The style as it will look on the automap: the icon on a patch of map, with
	// its line running in to it from where the player might be, in a box of
	// whatever size it is given. A shape is drawn at the size the map draws it,
	// and the two buttons in the corner of the box magnify it, as far as there
	// is room for, to make out its border and fill.
	class MapIconPreviewhook : public Hook {
		private:
			MapIconStyle* style;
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
			HookVisibility GetVisibility();
			bool IsCoveredAt(unsigned int x, unsigned int y);
			HookGroup* GetWindow();
	};

	// Edits how one kind of marker is drawn: its icon and size, the colours of the
	// icon's fill and border and how wide the border is, and the line to it. One
	// hook holding its controls, so it can be dropped into any panel, moved and put
	// away as one, and is drawn by whatever draws the panel.
	//
	// The preview runs across the top, under its name, at whatever width the
	// editor is given, and the controls are a form under it, with labels in a
	// column of their own. Where the options leave the preview out, whoever
	// shows the editor draws GetShown() in a MapIconPreviewhook of its own.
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
	// In a scrolling box it is taller than a row, so it shows itself in bands:
	// the preview, then each row of the form.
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
			enum Row { PreviewRow, IconRow, SizeRow, FillRow, BorderRow, WidthRow, LineRow,
				LineColorRow };

			// The rows there are, as Layout() placed them, each a band.
			struct Band {
				unsigned int height;
				Hook* hooks[2];
			};
			std::vector<Band> bands;
			bool compact = false;
			unsigned int laidFor = 0;		// the rows Layout() last placed, as bits of Row
			unsigned int shownFirst = 0;	// the bands last asked to show
			unsigned int shownCount = ~0u;
			unsigned int Applicable();
			bool AddBand(Row row, unsigned int height, Hook* first, Hook* second = NULL);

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

			// The width the editor is laid out to. The preview takes all of it;
			// the controls take what they need of it.
			unsigned int GetXSize() { return xSize; };
			void SetXSize(unsigned int width);
			void Resize(unsigned int width, unsigned int height) { SetXSize(width); };
			unsigned int GetYSize() { return ySize; };

			// The narrowest the controls fit in, label column included.
			unsigned int GetMinXSize();

			// The column the labels are written in, ahead of the controls they name.
			// The editor measures what its own labels need; a panel with labelled
			// rows of its own under the editor widens it, so every control starts at
			// the same place.
			unsigned int GetNaturalLabelWidth();
			unsigned int GetLabelWidth() { return labelWidth; };
			void SetLabelWidth(unsigned int width);

			// Where a hook goes in a row that starts at rowTop, so its text sits on
			// the row's line whatever the hook draws around it.
			static unsigned int RowY(unsigned int rowTop, Hook* hook);

			// Leaves out the rows the style in hand has no use for: a shape's for
			// an icon that is not one, the width of a border that has no colour,
			// the colour of a line that is off. The editor is then as tall as
			// what is left, and changes
			// height only in Refresh(), which whoever lays it out calls before
			// asking how tall it is.
			void SetCompact(bool leavesOut);

			// Lays the editor out again if the style has come to have a use for
			// other rows than are there, and brings the controls up to date.
			void Refresh();

			// What the style comes to on the map, as of the last Refresh(): for
			// one laid over another, the two together.
			const MapIconStyle& GetShown() const { return shown; };

			unsigned int GetBandCount() { return (unsigned int)bands.size(); };
			unsigned int GetBandHeight(unsigned int band) { return band < bands.size() ? bands[band].height : 0; };
			void ShowBands(unsigned int first, unsigned int count);

			void OnDraw();
	};
};
