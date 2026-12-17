#pragma once
#include <string>
#include "../../Drawing/Organisms/Completionhook/Completionhook.h"
#include "../Item/LabelTokens.h"

namespace Drawing {
	class Inputhook;
}

/*
 * What a box written in tokens offers as one is typed in it: the tokens, and
 * once a stat's token is put in, the stats it can name, by their number in
 * ItemStatCost.txt and by the names GameStats has for them.
 */
namespace TokenCompletions {
	// What is offered for the text with the caret where it is.
	Drawing::Completions At(const std::string& text, unsigned int caret, LabelTokens::Where where);

	// Has a box written in tokens offer them as one is typed. The list is built
	// into the box's group, which owns it.
	Drawing::Inputhook* OfferTokens(Drawing::Inputhook* box, LabelTokens::Where where);
}
