#include "ConditionTree.h"
#include <sstream>

namespace ConditionTree {
	namespace {
		enum SymbolKind {
			Operand,
			Negation,
			AndSymbol,
			OrSymbol,
			Open,
			Close
		};

		struct Symbol {
			SymbolKind kind;
			std::string text;
		};

		bool IsSyntax(char c) {
			return c == '!' || c == '(' || c == ')';
		}

		SymbolKind SyntaxKind(char c) {
			return c == '!' ? Negation : c == '(' ? Open : Close;
		}

		// Whether an AND goes unwritten between what was last read and this.
		bool EndsOperand(const std::vector<Symbol>& symbols) {
			return !symbols.empty() &&
				(symbols.back().kind == Operand || symbols.back().kind == Close);
		}

		void Push(std::vector<Symbol>& symbols, SymbolKind kind, const std::string& text) {
			bool startsOperand = kind == Operand || kind == Negation || kind == Open;
			if (startsOperand && EndsOperand(symbols))
				symbols.push_back({ AndSymbol, "" });
			symbols.push_back({ kind, text });
		}

		// The filter's own reading of a line: split at spaces, with the brackets
		// and negations at either end of each word taken off it.
		std::vector<Symbol> Symbols(const std::string& text) {
			std::vector<Symbol> symbols;
			std::stringstream words(text);
			std::string word;
			while (words >> word) {
				size_t start = 0;
				while (start < word.length() && IsSyntax(word[start]))
					Push(symbols, SyntaxKind(word[start++]), "");

				size_t end = word.length();
				while (end > start && IsSyntax(word[end - 1]))
					end--;

				std::string key = word.substr(start, end - start);
				if (key == "AND" || key == "&&")
					Push(symbols, AndSymbol, "");
				else if (key == "OR" || key == "||")
					Push(symbols, OrSymbol, "");
				else if (!key.empty())
					Push(symbols, Operand, key);

				for (size_t i = end; i < word.length(); i++)
					Push(symbols, SyntaxKind(word[i]), "");
			}
			return symbols;
		}

		class Reader {
			public:
				Reader(const std::vector<Symbol>& symbols) : symbols(symbols), at(0) {}

				bool Expression(Node& node) {
					Node first;
					if (!Unary(first))
						return false;
					node = first;
					while (at < symbols.size() &&
							(symbols[at].kind == AndSymbol || symbols[at].kind == OrSymbol)) {
						Node::Kind kind = symbols[at].kind == AndSymbol ? Node::And : Node::Or;
						const char* word = kind == Node::And ? "AND" : "OR";
						at++;
						Node next;
						if (at >= symbols.size() || symbols[at].kind == Close) {
							problem = std::string("Nothing follows ") + word;
							return false;
						}
						if (!Unary(next))
							return false;
						// A run of one operator is one node. A different one takes
						// everything read so far as its first child, which is the
						// grouping from the left.
						if (node.kind == kind && grown) {
							node.children.push_back(next);
						} else {
							std::vector<Node> children;
							children.push_back(node);
							children.push_back(next);
							node = Node(kind, children);
							grown = true;
						}
					}
					return true;
				}

				bool AtEnd() const { return at >= symbols.size(); }
				const std::string& Problem() const { return problem; }

				void Unexpected() {
					switch (symbols[at].kind) {
					case Close: problem = "A bracket is closed that was never opened"; break;
					default: problem = "The condition could not be read"; break;
					}
				}

			private:
				const std::vector<Symbol>& symbols;
				size_t at;
				std::string problem;
				// Whether the node in hand was made by the loop in Expression(),
				// and not handed up whole from inside brackets.
				bool grown = false;

				bool Unary(Node& node) {
					if (at >= symbols.size()) {
						problem = "The condition ends early";
						return false;
					}
					const Symbol& symbol = symbols[at];
					switch (symbol.kind) {
					case Operand:
						at++;
						node = Node(symbol.text);
						return true;
					case Negation: {
						at++;
						if (at >= symbols.size() || symbols[at].kind == Close ||
								symbols[at].kind == AndSymbol || symbols[at].kind == OrSymbol) {
							problem = "Nothing follows !";
							return false;
						}
						Node inner;
						if (!Unary(inner))
							return false;
						std::vector<Node> children;
						children.push_back(inner);
						node = Node(Node::Not, children);
						return true;
					}
					case Open: {
						at++;
						if (at < symbols.size() && symbols[at].kind == Close) {
							problem = "A pair of brackets has nothing in it";
							return false;
						}
						Reader inner(symbols);
						inner.at = at;
						if (!inner.Expression(node)) {
							problem = inner.problem;
							return false;
						}
						at = inner.at;
						if (at >= symbols.size() || symbols[at].kind != Close) {
							problem = "A bracket is opened and never closed";
							return false;
						}
						at++;
						return true;
					}
					case AndSymbol:
						problem = "Nothing comes before AND";
						return false;
					case OrSymbol:
						problem = "Nothing comes before OR";
						return false;
					default:
						problem = "A bracket is closed that was never opened";
						return false;
					}
				}
		};

		void PrintInto(const Node& node, bool bracket, std::string& text) {
			switch (node.kind) {
			case Node::Leaf:
				text += node.text;
				break;
			case Node::Not:
				text += "!";
				if (!node.children.empty())
					PrintInto(node.children[0], true, text);
				break;
			default: {
				bool wrap = bracket && node.children.size() != 1;
				if (wrap)
					text += "(";
				for (size_t i = 0; i < node.children.size(); i++) {
					if (i > 0)
						text += node.kind == Node::Or ? " OR " : " ";
					PrintInto(node.children[i], true, text);
				}
				if (wrap)
					text += ")";
				break;
			}
			}
		}

		void CollectLeaves(const Node& node, std::vector<std::string>& leaves) {
			if (node.kind == Node::Leaf)
				leaves.push_back(node.text);
			for (const Node& child : node.children)
				CollectLeaves(child, leaves);
		}
	}

	bool Parse(const std::string& text, Node& root, std::string* error) {
		root = Node();
		std::vector<Symbol> symbols = Symbols(text);
		if (symbols.empty())
			return true;

		Reader reader(symbols);
		Node read;
		bool whole = reader.Expression(read);
		if (whole && !reader.AtEnd()) {
			reader.Unexpected();
			whole = false;
		}
		if (!whole) {
			if (error)
				*error = reader.Problem();
			return false;
		}
		root = read;
		return true;
	}

	std::string Print(const Node& root) {
		std::string text;
		PrintInto(root, false, text);
		return text;
	}

	std::vector<std::string> Leaves(const Node& root) {
		std::vector<std::string> leaves;
		CollectLeaves(root, leaves);
		return leaves;
	}
}
