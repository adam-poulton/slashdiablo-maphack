#pragma once
#include <functional>
#include <string>
#include <vector>
#include "MarkerList.h"
#include "../Settings/SettingsLayout.h"
#include "../Window/UIPanel.h"
#include "../../Config.h"
#include "../../Drawing/Organisms/MapIconhook/MapIconhook.h"
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Motion/Fold.h"

namespace Drawing {
	class Bannerhook;
	class Buttonhook;
	class Dialoghook;
	class Menuhook;
	struct MenuItem;
}

// How one kind of marker on the automap is drawn, one marker at a time: the list
// of them down the left, a rule, and the one picked edited on the right.
//
// Built from what the modules register under its category rather than from
// anything it knows itself, so it can stand in any window. A map icon setting is
// a marker; any other setting whose parent is a marker is shown with it, under
// its editor.
//
// The list is a share of the tab's width, the same in every tab built from this,
// so the line beside it stays where it is as the tabs are turned. The editor takes
// the rest of the width, and what the two need between them is the smallest the
// window can be made. What each marker covers is the tip over its name, and said
// under its editor.
//
// The list, the line and the editor's column are a row of containers. The
// editor of a marker and what is attached to it are laid down that column, and
// a derived panel lays what it edits there too, and what it has over and under
// the list in the room kept for that.
//
// A tab with more to list than the registry's markers is a panel derived from
// this one. It gives rows of its own after the markers, under ids from
// ExtraIdBase up, and lays out whatever edits the one of them that is picked.
class MarkerPanel : public UIPanel {
	protected:
		// Text down a column of a form, a row to each line it is broken into at the
		// column's width.
		struct Passage {
			Drawing::Flexhook* column;
			std::vector<Drawing::Flexhook*> rows;
			std::vector<Drawing::Texthook*> lines;
			std::string text;		// what the lines were last filled with,
			unsigned int width;		// and broken to

			Passage() : column(NULL), width(0) {};
		};

		// Whether how things look is folded away, and what they match: one of each
		// for the tab, so a part that is folded stays so whatever is picked.
		Drawing::Fold lookFold, matchFold;

	private:
		struct Attached {
			std::string key;
			Drawing::Flexhook* line;	// the row its label and control are laid across
			Drawing::Hook* control;
		};

		// A row of a form and the label it starts with, which is given the
		// column every label shares once that has been measured.
		struct FormRow {
			Drawing::Flexhook* line;
			Drawing::Texthook* label;
		};
		std::vector<FormRow> formRows;

		struct Marker {
			std::string key;
			std::string label;
			MapIconStyle* style;
			MapIconOptions options;
			Drawing::MapIconhook* editor;
			std::vector<Attached> attached;

			// What the marker covers, shown over its name while it is pointed at.
			std::string help;

			// The setting the marker hangs off, where that is one that can be
			// switched off, and what it is called.
			bool* parentBool;
			Toggle* parentToggle;
			std::string parentLabel;
		};

		Settings::Section section;
		std::vector<Marker> markers;
		unsigned int builtVersion;	// registry version the markers were built for

		// What stops the Forge's files being saved, across the top of the tab
		// over everything else, since nothing in any tab is kept until it is
		// fixed. Under it, the row the rest is laid across.
		Drawing::Flexhook* frame;
		Drawing::Flexhook* bannerRow;
		Drawing::Bannerhook* banner;

		// The list in a column of its own, between what a derived panel puts
		// over it and under it; a line; and the column the editor of the marker
		// picked is laid down.
		Drawing::Flexhook* root;
		Drawing::Flexhook* listColumn;
		Drawing::Flexhook* listHead;
		Drawing::Flexhook* listFoot;
		Drawing::Flexhook* listButtons;	// made with the first button under the list
		Drawing::Flexhook* detail;

		// A marker's part of that column: its editor, then what it matches, which
		// is what it covers said in full and whatever is attached to it.
		Drawing::Flexhook* markerForm;
		Drawing::Flexhook* looks;
		Drawing::Flexhook* moreLooks;
		Passage covers;
		Drawing::Flexhook* attachedRows;

		// Not in the tab: a tip sits wherever there is room for it, which may be
		// outside the window.
		Drawing::Tooltiphook* tip;
		int shownTip;				// the row it was last filled for, or -1

		// Over the screen rather than in the tab, as a dialog and a menu are.
		Drawing::Dialoghook* confirm;
		Drawing::Menuhook* menu;

		// Measured when the markers are built: the label column the editors and
		// what is attached to them share, and the least the editor column and the
		// whole panel can be.
		unsigned int labelWidth;
		unsigned int detailMinWidth;
		unsigned int minWidth, minHeight;

		// The RowsRevision() the list was last given its rows at.
		unsigned int rowsGiven;

		// Whether the tab was in front as it last drew.
		bool wasFront;

		// Adds a marker for every map icon registered since the last time, and
		// what is attached to each. Done as it draws rather than when built, since
		// modules register as they load and this may be built before they have.
		void EnsureMarkers();
		void FindParent(Marker& marker, const std::string& parentKey);
		void PushRows();
		void Layout();
		Drawing::Texthook* StartWithLabel(Drawing::Flexhook* line, const char* label);

		void UpdateTip();
		void HideTip();
		void UpdateBanner();

		// Whether there is anything to list, and so anything to lay out.
		bool HasRows() { return !markers.empty() || ListsWithoutMarkers(); };

	protected:
		// A derived panel's own rows are numbered from here, clear of the
		// markers, which are numbered as they were registered.
		static const int ExtraIdBase = 1000;

		MarkerListhook* list;

		unsigned int MarkerCount() const { return (unsigned int)markers.size(); };
		const MapIconStyle& MarkerStyle(unsigned int index) const { return *markers[index].style; };
		const MapIconOptions& MarkerOptions(unsigned int index) const { return markers[index].options; };

		// Why the markers are not on the map whatever they are set to: the
		// setting they hang off is off. Empty while it is on.
		std::string ParentOffStatus() const;

		// Whether a row is picked whenever there is one to pick, for a derived panel
		// that can have none of its rows in hand.
		virtual bool KeepsPick() { return true; };

		// Works out the sizes again, for a derived panel whose own needs have
		// changed.
		void Measure();

		// The column over the list and the column the editors are laid down,
		// for a derived panel that lays its own controls with them, and the
		// column the labels of all of it share.
		Drawing::Flexhook* ListHead() { return listHead; };
		Drawing::Flexhook* DetailColumn() { return detail; };

		// A button on the row under the list, for what adds to the list: laid
		// from the left in the order added, and after PushListButtonsApart()
		// from the far end.
		Drawing::Buttonhook* AddListButton(const char* label, std::function<void()> clicked);
		void PushListButtonsApart();
		unsigned int LabelWidth() const { return labelWidth; };

		// A row of a form, added to a column: as tall as one of an editor's own
		// rows, and with its text on the line theirs is on. One with a label
		// starts with it, in the column every label shares, and what the label
		// names is added after it. The label is handed back where it is asked
		// for, for a row whose label changes.
		Drawing::Flexhook* AddPlainRow(Drawing::Flexhook* column);
		Drawing::Flexhook* AddFormRow(Drawing::Flexhook* column, const char* label,
			Drawing::Texthook** made = NULL);

		// A row that holds two fields, and a field of such a row, which starts
		// with its label as a form row does. One with no label starts with what is
		// added to it, for a control that names itself.
		Drawing::Flexhook* AddPairRow(Drawing::Flexhook* column);
		Drawing::Flexhook* AddField(Drawing::Flexhook* pair, const char* label,
			Drawing::Texthook** made = NULL);

		// Adds a part that folds to a column: its heading, and under that the
		// column handed back, which what is in the part is added to.
		Drawing::Flexhook* AddSection(Drawing::Flexhook* column, const char* text,
			Drawing::Fold* fold);

		// The column under a marker's own editor, for a derived panel that says more
		// of how each marker looks than its style holds.
		Drawing::Flexhook* LooksColumn() { return moreLooks; };

		// A marker's own editor, for a derived panel that lays rows to its columns or
		// names its marker in its preview.
		Drawing::MapIconhook* MarkerEditor(unsigned int index) { return markers[index].editor; };

		// Adds a passage to a column, and says what it reads. Filled once the column
		// has been laid out, since it is broken to the column's width.
		void AddPassage(Passage& passage, Drawing::Flexhook* column);
		void FillPassage(Passage& passage, const std::string& text);

		// Lays the whole tab out now, for a derived panel that has to read
		// where something of its own went before the frame is drawn.
		void LayOutNow() { frame->LayOut(); };

		// Asks in a dialog whether to delete something, under what is being
		// deleted. What deleting does is run once it is confirmed, with the other
		// queued events. Measures text, so from the draw thread.
		void AskToDelete(const std::string& title, const std::string& question,
			std::function<void()> confirmed);

		// Opens a menu for a row of the list, where the list says it was asked for,
		// and sends it away where the rows turn out not to be the ones there were.
		// From the draw thread, as AskToDelete() is.
		void OpenRowMenu(unsigned int x, unsigned int y, const std::vector<Drawing::MenuItem>& items,
			std::function<void(unsigned int)> picked);
		void CloseRowMenu();

		// Opens a menu of things to choose from under what was clicked for it. From
		// the draw thread, as AskToDelete() is.
		void OpenMenuBy(Drawing::Hook* opener, const std::vector<Drawing::MenuItem>& items,
			std::function<void(unsigned int)> picked);

		// A labelled row as tall as what is added to it, for a box that grows with
		// its text.
		Drawing::Flexhook* AddTallRow(Drawing::Flexhook* column, const char* label);

		// What a derived panel adds. All but Sync() and AppendRows() are asked
		// only once the markers are built.
		//
		// Sync() is called every frame before anything is laid out, for bringing
		// what the panel edits and what it shows into step.
		virtual void Sync() {};

		// Whether the tab has rows of its own to show where the registry holds
		// no marker for it, as a tab that lists nothing but what it edits does.
		virtual bool ListsWithoutMarkers() { return false; };

		// The caption over the markers, for a tab that lists more than them.
		virtual std::string MarkersCaption() { return std::string(); };

		// Its rows, after the markers.
		virtual void AppendRows(std::vector<MarkerListRow>& rows) {};

		// For a tab with so many rows that they are not worth giving every frame,
		// what moves on each time they change. 0, for one that does not say, is
		// rows given every frame.
		virtual unsigned int RowsRevision() { return 0; };

		// Widens what was measured to what its own controls need: the label
		// column it shares with the editors, the least the editor column can be,
		// the tallest the editor column gets, and the least the list can be shown
		// in, which is all of its rows unless the panel says less.
		virtual void MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
			unsigned int& detailHeight, unsigned int& listMinHeight) {};

		// Says which of its controls the row picked has a use for, and puts the
		// rest away. The containers place whatever is left.
		virtual void ShowExtra(int selectedId) {};

		// Whether something of the panel's is open over the tab, which tips and
		// the list's keys keep out from under.
		virtual bool OverlayOpen() { return false; };

	public:
		// The tab is called name, and shows what is registered under category.
		MarkerPanel(Drawing::UI* ui, std::string name, Settings::Section section);
		~MarkerPanel();

		void OnDraw();
		void OnClose();
		bool OnKey(bool up, BYTE key);
		std::string GetStatus();

		unsigned int GetMinWidth() { return minWidth; };
		unsigned int GetMinHeight();

		// What the window's footer calls something just made on the tab and still
		// in hand, which it offers to discard or to confirm, or nothing where there
		// is no such thing, and whether it can be confirmed as it stands. Told from
		// a click, so what is told is done as the tab next draws.
		virtual std::string InHand() { return std::string(); };
		virtual bool CanConfirmInHand() { return true; };
		virtual void DiscardInHand() {};
		virtual void ConfirmInHand() {};
};
