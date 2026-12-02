#pragma once
#include <string>
#include "Atoms/Boxhook/Boxhook.h"
#include "Atoms/Icons/Icons.h"
#include "Tokens/Tokens.h"

namespace Drawing {
	// The look of a heading that folds away what is under it, shared by every
	// panel that draws one: the lists in the info and accounts windows and the
	// sections of the settings window. One of these rather than a set per panel,
	// so a heading reads the same wherever the user meets it.
	//
	// A heading is drawn as three parts: the fold marker, the label, and - only
	// while it is folded - how many things it is hiding. The marker is an arrow,
	// at the label while the heading is folded and down at what is under it
	// while it is open. The marker and the count keep the dim colour throughout,
	// so they read as furniture rather than as part of the heading; the label
	// alone carries the heading's colour and lifts under the mouse.
	#define UI_GROUP_MARKER_SIZE	7	// the square the arrow is drawn in
	#define UI_GROUP_MARKER_GAP		::Drawing::Tokens::Space::XS	// marker to label
	#define UI_GROUP_COUNT_GAP		::Drawing::Tokens::Space::XS	// label to the count after it

	// How far what is under a heading sits in from the heading's own text.
	#define UI_GROUP_INDENT			::Drawing::Tokens::Space::M

	// A list whose rows nest, with groups under groups, draws each group's marker
	// in the column its rows draw their own icon in, and steps everything under
	// it in by UI_GROUP_NEST_STEP: far enough that a row's icon stands clear of
	// the guide. The guide is a line down from an open group's marker, past
	// everything under it, so a row is seen to be its group's however far down
	// the group it is. The guide of the group holding the row in hand is lit.
	#define UI_GROUP_NEST_STEP		::Drawing::Tokens::Space::L

	inline Icons::Kind GroupMarkerIcon(bool folded) {
		return folded ? Icons::ChevronRight : Icons::ChevronDown;
	}

	// Draws a stretch of a group's guide, one pixel wide, with x where the
	// group's marker is centred.
	inline void DrawGroupGuide(unsigned int x, unsigned int y, unsigned int height, bool lit) {
		Boxhook::Draw(x, y, 1, height, lit ? Tokens::Fill::Mark : Tokens::Fill::Rule, BTNormal);
	}

	// Where the label starts, past the column the marker is drawn in.
	inline unsigned int GroupLabelOffset() {
		return UI_GROUP_MARKER_SIZE + UI_GROUP_MARKER_GAP;
	}

	// Draws a heading's marker at the start of a line of text of the given
	// height, in the middle of that height.
	inline void DrawGroupMarker(unsigned int x, unsigned int textY, unsigned int textHeight,
			bool folded, int color = Tokens::Fill::Mark) {
		const unsigned int drop = textHeight > UI_GROUP_MARKER_SIZE ?
			(textHeight - UI_GROUP_MARKER_SIZE) / 2 : 0;
		Icons::Draw(GroupMarkerIcon(folded), x, textY + drop, UI_GROUP_MARKER_SIZE, color);
	}

	// What a folded heading says it is hiding, and nothing at all where there is
	// nothing to count: a heading over no countable rows would otherwise read [0].
	inline std::string GroupCountText(unsigned int count) {
		return (count > 0) ? ("[" + std::to_string(count) + "]") : std::string();
	}
};
