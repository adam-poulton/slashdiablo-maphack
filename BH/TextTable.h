#pragma once
#include <cctype>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

// One of the game's tab separated tables held as its text, read by column name
// whatever its case. For the tables too wide to be worth keeping as anything
// more, where a handful of columns is all that is wanted.
class TextTable {
	private:
		std::map<std::string, size_t> columns;
		std::vector<std::vector<std::string>> rows;

		// A cell with a comma in it is written in quotes by the spreadsheet the
		// tables were kept in, and is given without them.
		static std::vector<std::string> Split(const std::string& line) {
			std::vector<std::string> cells;
			size_t start = 0;
			while (true) {
				size_t tab = line.find('\t', start);
				std::string cell = line.substr(start, tab == std::string::npos ? tab : tab - start);
				if (cell.size() >= 2 && cell.front() == '"' && cell.back() == '"')
					cell = cell.substr(1, cell.size() - 2);
				cells.push_back(cell);
				if (tab == std::string::npos)
					break;
				start = tab + 1;
			}
			return cells;
		}

	public:
		static std::string Lower(std::string text) {
			for (char& c : text)
				c = (char)std::tolower((unsigned char)c);
			return text;
		}

		explicit TextTable(const std::string& text) {
			size_t start = 0;
			bool header = true;
			while (start < text.size()) {
				size_t end = text.find('\n', start);
				if (end == std::string::npos)
					end = text.size();
				std::string line = text.substr(start, end - start);
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				start = end + 1;
				std::vector<std::string> cells = Split(line);
				if (header) {
					for (size_t i = 0; i < cells.size(); i++)
						columns.emplace(Lower(cells[i]), i);
					header = false;
				} else {
					rows.push_back(cells);
				}
			}
		}

		size_t Rows() const { return rows.size(); }

		// Columns are named in lower case. Empty where the table has no such
		// column or the row stops short of it.
		std::string Cell(size_t row, const std::string& column) const {
			std::map<std::string, size_t>::const_iterator found = columns.find(column);
			if (found == columns.end() || found->second >= rows[row].size())
				return std::string();
			return rows[row][found->second];
		}

		// Zero for a cell that is empty or holds no number.
		int Int(size_t row, const std::string& column) const {
			return std::atoi(Cell(row, column).c_str());
		}

		bool Flag(size_t row, const std::string& column) const {
			return Int(row, column) != 0;
		}

		// Whether the cell holds a whole number, which a row that only divides
		// the table does not.
		bool Number(size_t row, const std::string& column, unsigned int& value) const {
			std::string cell = Cell(row, column);
			if (cell.empty() || !std::isdigit((unsigned char)cell[0]))
				return false;
			value = (unsigned int)std::strtoul(cell.c_str(), NULL, 10);
			return true;
		}
};
