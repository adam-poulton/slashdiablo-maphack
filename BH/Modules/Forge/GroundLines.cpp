#include "GroundLines.h"
#include <algorithm>

namespace GroundLines {
	// What starts one of the game's colour codes, which the character after it names.
	static const std::string ColourCode = "\377c";

	std::vector<std::string> Stack(const std::string& label) {
		std::vector<std::string> lines;
		std::string colour;
		size_t from = 0;
		while (true) {
			const size_t end = label.find('\n', from);
			std::string line = colour +
				label.substr(from, end == std::string::npos ? std::string::npos : end - from);
			const size_t last = line.rfind(ColourCode);
			if (last != std::string::npos && last + ColourCode.size() < line.size())
				colour = line.substr(last, ColourCode.size() + 1);
			lines.push_back(line);
			if (end == std::string::npos)
				break;
			from = end + 1;
		}
		std::reverse(lines.begin(), lines.end());
		return lines;
	}
}
