#pragma once
#include <string>
#include <vector>
#include "MarkerPanel.h"
#include "../Maphack/ShrineMarks.h"

namespace Drawing {
	class Buttonhook;
}

// The Forge's Clickables tab: the chests' markers, which are the registry's and
// are listed and edited as any tab's markers are, and under them the shrines'.
//
// No kind of shrine has a marker until it is given one here, from a menu of the
// kinds that have none, so a kind is never listed twice. One that is listed is
// edited as a chest's marker is, and taken out again by the cross on its row.
//
// The controls edit a copy of the marker in hand, which is put back into the
// list whenever it differs. Nothing holds a pointer into the list itself, so it
// can be reverted or reloaded under the panel.
class ClickablesPanel : public MarkerPanel {
	private:
		ShrineMarks::MarkList* shrines;
		std::vector<ShrineMarks::Mark> model;	// the marks as last taken or given
		unsigned int seenRevision;
		bool built;

		// The marker in hand, as the controls hold it. A row is numbered by its
		// kind, so the one in hand stays so as others come and go around it.
		int editingKind;						// a ShrineKind::Kind, -1 for none
		ShrineMarks::Mark editing;

		// What edits a shrine's marker, laid down the editor's column and put away
		// whole while a chest is picked.
		Drawing::Flexhook* form;
		Drawing::MapIconhook* editor;
		Passage does;
		Drawing::Buttonhook* addAction;

		// The setting no shrine's marker is drawn without, and what it is called.
		Toggle* drawn;
		std::string drawnLabel;

		// Asked for by a click, which is not on the thread the list is changed
		// on, and done as the panel next draws.
		bool wantAdd;
		int addPicked;			// the kind picked from the menu, or -1
		int removeConfirmed;	// the kind the dialog was answered for, or -1

		void BuildControls();
		void TakeMarks();
		void Commit();
		void LoadEditing(int kind);
		void CollectEditing();
		void DoRequests();
		void OfferKinds();

	protected:
		void Sync();
		std::string MarkersCaption();
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
			unsigned int& detailHeight, unsigned int& listMinHeight);
		void ShowExtra(int selectedId);

	public:
		// The tab is called name, shows the markers registered under category,
		// and edits the shrines' marks given.
		ClickablesPanel(Drawing::UI* ui, std::string name, Settings::Section section,
			ShrineMarks::MarkList* shrines);

		std::string GetStatus();
};
