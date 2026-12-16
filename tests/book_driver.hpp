// Single-threaded stand-in for the engine, built on OrderBook.
// It prints the same lines as the engine, without timestamps, so its output
// can be compared with the expected outputs in tests/golden/.
// Used by the unit tests and by the replay program.

#ifndef TESTS_BOOK_DRIVER_HPP
#define TESTS_BOOK_DRIVER_HPP

#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "order_book.hpp"

class BookDriver
{
public:
	void order(Side side, OrderId id, const std::string& instrument, Price price, Qty count)
	{
		OrderBook& book = books_[instrument];
		Sink sink { *this };
		Qty left = book.add(side, id, price, count, sink);
		if(left > 0)
		{
			print((side == Side::Buy ? "B " : "S ") + std::to_string(id) + " " + instrument + " " + std::to_string(price) + " " + std::to_string(left));
			where_[id] = &book;
		}
	}

	void cancel(OrderId id)
	{
		auto it = where_.find(id);
		bool accepted = it != where_.end() && it->second->cancel(id);
		if(accepted)
			where_.erase(it);
		print("X " + std::to_string(id) + (accepted ? " A" : " R"));
	}

	// Runs one input line in the client format: "B 1 GOOG 100 5" or "C 1".
	// Other lines (comments, grader headers) are ignored.
	void command(const std::string& line)
	{
		std::istringstream in(line);
		std::string kind, instrument;
		OrderId id = 0;
		Price price = 0;
		Qty count = 0;
		in >> kind;
		if(kind == "C" && in >> id)
			cancel(id);
		else if((kind == "B" || kind == "S") && in >> id >> instrument >> price >> count)
			order(kind == "B" ? Side::Buy : Side::Sell, id, instrument, price, count);
	}

	// Returns the output so far as one string, one line each, and clears it.
	std::string take()
	{
		std::string all;
		for(const auto& line : out_)
			all += line + "\n";
		out_.clear();
		return all;
	}

	size_t resting() const { return where_.size(); }

private:
	struct Sink
	{
		BookDriver& driver;

		void executed(OrderId resting_id, OrderId new_id, uint32_t execution_id, Price price, Qty count)
		{
			driver.print("E " + std::to_string(resting_id) + " " + std::to_string(new_id) + " " + std::to_string(execution_id) + " " + std::to_string(price) + " " + std::to_string(count));
		}

		void filled(OrderId resting_id) { driver.where_.erase(resting_id); }
	};

	void print(std::string line) { out_.push_back(std::move(line)); }

	std::unordered_map<std::string, OrderBook> books_;  // instrument -> book
	std::unordered_map<OrderId, OrderBook*> where_;      // resting order -> its book
	std::vector<std::string> out_;
};

#endif
