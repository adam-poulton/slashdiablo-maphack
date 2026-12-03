#include "ConfigText.h"
#include <vector>
#include "StringUtil.h"

namespace ConfigText {
	namespace {
		std::vector<std::string> LinesOf(const std::string& text) {
			std::vector<std::string> lines;
			size_t start = 0;
			while (true) {
				const size_t end = text.find('\n', start);
				std::string line = text.substr(start, end == std::string::npos ? end : end - start);
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				lines.push_back(line);
				if (end == std::string::npos)
					return lines;
				start = end + 1;
			}
		}

		// The line with what stands between its colon and its comment replaced,
		// keeping the space either side of the value.
		std::string WithValue(const std::string& line, const std::string& value) {
			const size_t comment = line.find("//");
			const std::string setting = line.substr(0, comment);
			const size_t after = setting.find(':') + 1;
			const size_t first = setting.find_first_not_of(" \t", after);
			const size_t last = setting.find_last_not_of(" \t");

			std::string changed = setting.substr(0, first);
			if (changed.back() == ':')
				changed += " ";
			changed += value;
			if (first != std::string::npos)
				changed += setting.substr(last + 1);
			if (comment != std::string::npos)
				changed += line.substr(comment);
			return changed;
		}
	}

	std::string Apply(const std::string& text, const std::map<std::string, std::string>& values) {
		std::map<std::string, std::string> left = values;
		std::vector<std::string> kept;
		for (const std::string& line : LinesOf(text)) {
			const std::string setting = line.substr(0, line.find("//"));
			const size_t colon = setting.find(':');
			std::map<std::string, std::string>::iterator found = colon == std::string::npos ?
				left.end() : left.find(Trim(setting.substr(0, colon)));
			if (found == left.end()) {
				kept.push_back(line);
				continue;
			}
			if (!found->second.empty())
				kept.push_back(WithValue(line, found->second));
			left.erase(found);
		}

		// A file that ends its last line keeps it ended.
		const bool ended = !kept.empty() && kept.back().empty();
		if (ended)
			kept.pop_back();
		for (const std::pair<const std::string, std::string>& each : left) {
			if (!each.second.empty())
				kept.push_back(each.first + ": " + each.second);
		}
		if (ended)
			kept.push_back("");

		return Join(kept, "\r\n");
	}
}
