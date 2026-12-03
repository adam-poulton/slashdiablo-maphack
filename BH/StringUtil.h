#pragma once
#include <functional>
#include <string>
#include <vector>

/*
 * Small things done to strings, kept apart from the rest of Common.
 *
 * Nothing here touches the game. Common does, by way of what it includes, so
 * anything wanting to trim a string was reaching the whole of the game's entry
 * points to get it. These are what the item filter needs, and having them here
 * is what lets a rule be read without a client running.
 */

// Without the spaces and tabs at either end.
std::string Trim(std::string source);

std::string ToLower(const std::string& text);

// The parts one after another with the separator between them.
std::string Join(const std::vector<std::string>& parts, const std::string& separator);

// The same, or as many of the parts as fit and a count of the rest: "Ring +2".
// Where not even one fits with the count, it is the part that is cut short.
std::string JoinToFit(const std::vector<std::string>& parts, const std::string& separator,
	const std::function<bool(const std::string&)>& fits);

std::string ToUtf8(const std::wstring& text);

// True for the several ways a setting can say yes.
bool IsTrue(const char *str);
bool StringToBool(std::string str);
