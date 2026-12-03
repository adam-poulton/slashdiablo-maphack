#include "StringUtil.h"
#include <Windows.h>
#include <algorithm>
#include <string.h>

std::string Trim(std::string source) {
	source = source.erase(0, source.find_first_not_of(" "));
	source = source.erase(source.find_last_not_of(" ") + 1);
	source = source.erase(0, source.find_first_not_of("\t"));
	source = source.erase(source.find_last_not_of("\t") + 1);
	return source;
}
std::string ToLower(const std::string& text) {
	std::string result(text);
	std::transform(result.begin(), result.end(), result.begin(), ::tolower);
	return result;
}
std::string Join(const std::vector<std::string>& parts, const std::string& separator) {
	std::string result;
	for (unsigned int i = 0; i < parts.size(); i++) {
		if (i > 0)
			result += separator;
		result += parts[i];
	}
	return result;
}
std::string JoinToFit(const std::vector<std::string>& parts, const std::string& separator,
		const std::function<bool(const std::string&)>& fits) {
	std::string whole = Join(parts, separator);
	if (parts.empty() || fits(whole))
		return whole;
	auto counted = [&parts](const std::string& said, size_t shown) {
		return shown < parts.size() ? said + " +" + std::to_string(parts.size() - shown) : said;
	};
	std::string said = parts[0], best;
	for (size_t shown = 1; shown < parts.size(); shown++) {
		std::string tried = counted(said, shown);
		if (!fits(tried))
			break;
		best = tried;
		said += separator + parts[shown];
	}
	if (!best.empty())
		return best;
	for (size_t length = parts[0].size(); length > 0; length--) {
		best = counted(parts[0].substr(0, length - 1) + "..", 1);
		if (fits(best))
			break;
	}
	return best;
}
std::string ToUtf8(const std::wstring& text) {
	if (text.empty())
		return std::string();
	int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), NULL, 0, NULL, NULL);
	std::string utf8(length, '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &utf8[0], length, NULL, NULL);
	return utf8;
}
bool IsTrue(const char *str) {
	return (_stricmp(str, "1") == 0 || _stricmp(str, "y") == 0 || _stricmp(str, "yes") == 0 || _stricmp(str, "true") == 0);
}
bool StringToBool(std::string str) {
	return IsTrue(str.c_str());
}
