#pragma once
#include <string>
#include <vector>

// An item's label as the game shows it on the ground.
namespace GroundLines {
	// The label's lines from the top down. The game stacks them from the bottom
	// up, the first line lowest, and a colour the label sets runs on into the
	// lines after it, so each line starts with the colour code the line before it
	// ended in.
	std::vector<std::string> Stack(const std::string& label);
}
