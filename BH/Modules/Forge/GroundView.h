#pragma once
#include <functional>
#include <string>
#include <vector>
#include "GroundSpots.h"
#include "../../Constants.h"
#include "../../Drawing/Hook.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "../../Drawing/Atoms/UnitSprite/Facing.h"

// Items lying on the ground of a place in the game, life size, each under its label
// as the game draws it with Alt held: on the star of the Chaos Sanctuary, whose
// floor is as busy and as bright as any a label has to be read against.
//
// The items are put down in rows round the middle of the star, near each other and
// with no label over another. Rows past what the view is tall enough for are
// scrolled to, the ground moving with them, and more slowly where they would go on
// past the star. One with no label is hidden, and lies there without it as it does in
// a game.
class GroundView : public Drawing::Hook {
	public:
		struct Item {
			int id;					// for whoever is told of it being clicked
			std::string picture;	// what it is drawn as: ItemDescription::Base::groundImage
			std::string label;		// as the game writes it, colour codes and new lines and all
			TextColor color;		// what the label is in where it names no colour

			bool operator==(const Item& other) const {
				return id == other.id && picture == other.picture && label == other.label &&
					color == other.color;
			};
		};

		GroundView(Drawing::HookGroup* group);

		// Told the id of an item that is clicked, where every click is heard. Without
		// it the items are only to be looked at.
		void SetOnPicked(std::function<void(int)> handler) { Lock(); onPicked = handler; Unlock(); };

		void SetItems(const std::vector<Item>& shown);

		// Puts a box of the automap with a marker on it to the left of the ground, as a
		// LookTile has.
		void SetMarker(const MapIconStyle& shown);

		// Keeps clear of the ground's right side what a scrollbar takes, whether or not
		// there is one.
		void SetGutter(bool kept) { Lock(); gutter = kept; Unlock(); };

		void Place(unsigned int x, unsigned int y, unsigned int width, unsigned int height);
		unsigned int GetXSize() { return xSize; };
		unsigned int GetYSize() { return ySize; };
		unsigned int GetNaturalXSize() { return 0; };
		unsigned int GetNaturalYSize() { return ySize; };
		void SetHeight(unsigned int height) { Lock(); ySize = height; Unlock(); };
		void Resize(unsigned int width, unsigned int height) { Lock(); xSize = width; Unlock(); };

		void OnDraw();
		bool OnLeftClick(bool up, unsigned int x, unsigned int y);
		bool OnMouseWheel(int notches, unsigned int x, unsigned int y);

	private:
		// A label as it was last fitted to the ground, and how big the game draws it.
		struct Label {
			std::wstring text;
			int width, height;
		};

		std::vector<Item> items;
		std::vector<Label> labels;
		GroundSpots::Ground ground;
		unsigned int xSize, ySize;
		unsigned int laidFor;			// the width the items were last put down on, 0 for afresh
		bool gutter;
		bool mapped;
		MapIconStyle marker;
		std::function<void(int)> onPicked;

		unsigned int firstRow;
		bool dragging;
		int grabbedAt;					// how far down the thumb it is held

		Drawing::Sprite::Box Inside();
		void LayItems(int width);
		unsigned int MostFirst(int height) const;
		int RowFoot(unsigned int row) const;
		int OriginY(const Drawing::Sprite::Box& inside) const;
		int LookedAt(const Drawing::Sprite::Box& inside) const;
		Drawing::Sprite::Box LabelBox(size_t item, const Drawing::Sprite::Box& inside) const;
		int ItemAt(int x, int y);

		unsigned int BarLeft();
		unsigned int ThumbHeight();
		unsigned int ThumbTop();
};
