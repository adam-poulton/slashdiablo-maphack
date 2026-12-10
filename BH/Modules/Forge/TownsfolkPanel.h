#pragma once
#include <string>
#include <vector>
#include "FieldPairs.h"
#include "MarkerPanel.h"
#include "../Maphack/TownsfolkMarks.h"

class Townsfolk;

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Texthook;
}

// The Forge's Townsfolk tab: the marker and the name all townsfolk are drawn with,
// and under it everyone there is, by the act they are in, each of whom can be given
// a marker and a name of their own.
//
// The marker of all townsfolk is the registry's, and edited as any tab's markers
// are, with the name it has added under it. A person is edited the same way, with
// each part able to be left as all townsfolk have it.
//
// The controls edit a copy of the person in hand, which is put back into the list
// whenever it differs. Nothing holds a pointer into the list itself, so it can be
// reverted or reloaded under the panel.
class TownsfolkPanel : public MarkerPanel {
	private:
		Townsfolk* townsfolk;
		std::vector<TownsfolkMarks::Change> model;	// the changes as last taken or given
		unsigned int seenRevision;
		bool built;

		// The person in hand, as the controls hold them. Their style keeps what was
		// last chosen for a part that is switched to unchanged, which the list's own
		// copy does not.
		int editingIndex;				// into the model, -1 for none
		TownsfolkMarks::Change editing;
		MapIconStyle editingBase;		// what they are shown laid over

		// The name of all townsfolk, under their marker and to its columns.
		FieldPairs everyoneFields;
		Drawing::Combohook* everyoneColor;
		Drawing::Texthook* everyoneColorLabel;

		// What edits a person, laid down the editor's column and put away whole
		// while all townsfolk are picked.
		Drawing::Flexhook* form;
		Drawing::MapIconhook* editor;
		FieldPairs fields;
		Drawing::Combohook* nameBox;
		Drawing::Combohook* colorBox;
		Drawing::Texthook* colorLabel;
		unsigned int shownBaseColor;	// the colour Unchanged was last written in
		Passage where;

		void BuildControls();
		void LoadEditing(int index);
		void CollectEditing();
		void UpdateColors();
		void UpdateNames();
		TownsfolkMarks::Mark MarkInHand();

	protected:
		void Sync();
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
			unsigned int& detailHeight, unsigned int& listMinHeight);
		void ShowExtra(int selectedId);

	public:
		// The tab is called name, shows the marker registered under category, and
		// edits the townsfolk given.
		TownsfolkPanel(Drawing::UI* ui, std::string name, Settings::Section section,
			Townsfolk* townsfolk);

		std::string GetStatus();
};
