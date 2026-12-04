#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "../../Constants.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "../../Drawing/Motion/Fold.h"

namespace Drawing {
	class Flexhook;
}
class FormPage;

// One item of the board: what the player knows it by, and what a filter makes of
// it.
struct TestCard {
	int id;						// the row of the tester's list it is
	std::string name;
	std::string label;			// as the game writes it, colour codes and all
	TextColor color;			// what the label is in where it names no colour
	MapIconStyle marker;		// one that draws nothing for none

	TestCard() : id(-1), color(White) { marker.icon = MapIcon::None; };
};

struct TestSection {
	std::string title;
	std::vector<TestCard> cards;
};

// Items as a filter shows them, together, for judging the filter at a glance: a
// line to each, of its name, its marker as the automap draws it and its label as
// it lies on the ground. The lines are under the sections their items are in, which
// fold, in as many columns as the page has room for, and a click on one picks its item.
//
// The rows are made in a page it is given, as ConditionForm's are.
class TestBoard {
	private:
		class Tile;

		struct Line {
			Drawing::Flexhook* row;
			std::vector<Tile*> tiles;
		};

		struct Heading {
			Drawing::Flexhook* row;
			Drawing::Fold fold;

			Heading() : row(NULL) {};
		};

		FormPage* page;
		std::function<void(int)> picked;
		std::vector<TestSection> sections;
		std::map<std::string, Heading> headings;		// by what each says
		std::vector<Line> lines;
		size_t columns;				// as the rows were last given

		TestBoard(const TestBoard&);
		TestBoard& operator=(const TestBoard&);

		Line& LineAt(size_t index);
		void Fill();

	public:
		// Built on the thread that can measure text. picked is told the id of an
		// item that is clicked, where every click is heard.
		TestBoard(FormPage* page, std::function<void(int)> picked);

		// What to show. The page has to be given the rows again only where
		// LayoutKey() has changed, which a label or a marker does not do.
		void Show(const std::vector<TestSection>& shown);
		std::string LayoutKey() const;

		// Gives the page the rows. Between its Place() and End().
		void AddRows();
};
