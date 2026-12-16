// Single-threaded stand-in for the engine, built on OrderBook.
// It prints the same lines as the engine, without timestamps, so its output
// can be compared with the expected outputs in tests/golden/.
// Used by the unit tests and by the replay program.
//
// Input lines (the first three are the course client format):
//   B 1 GOOG 100 5        limit buy (S for sell)
//   C 1                   cancel
//   B 1 GOOG 0 5 MKT      market order (price is ignored)
//   B 1 GOOG 100 5 IOC    immediate-or-cancel
//   B 1 GOOG 100 5 FOK    fill-or-kill
//   R 1 105 3             replace order 1: new price 105, new count 3
//
// Output lines (the first three are the engine's format, minus timestamps):
//   B 1 GOOG 100 5        order rests in the book (S for sell)
//   E 1 2 1 100 5         trade: resting id, new id, execution id, price, count
//   X 1 A                 cancel accepted (R: rejected)
//   K 1 3                 order 1 ended with 3 not filled (MKT, IOC, FOK)
//   R 1 A                 replace accepted (R: rejected); a re-added order
//                         is then printed like a new one
// The K and R lines are test-only for now. Their real wire format comes in
// step 4, when the engine learns the new order types.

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
			rested(side, id, instrument, price, left, book);
	}

	void market(Side side, OrderId id, const std::string& instrument, Qty count)
	{
		Sink sink { *this };
		killed(id, books_[instrument].market(side, id, count, sink));
	}

	void ioc(Side side, OrderId id, const std::string& instrument, Price price, Qty count)
	{
		Sink sink { *this };
		killed(id, books_[instrument].ioc(side, id, price, count, sink));
	}

	void fok(Side side, OrderId id, const std::string& instrument, Price price, Qty count)
	{
		Sink sink { *this };
		if(!books_[instrument].fok(side, id, price, count, sink))
			killed(id, count);
	}

	void replace(OrderId id, Price price, Qty count)
	{
		auto it = where_.find(id);
		if(it == where_.end())
		{
			print("R " + std::to_string(id) + " R");
			return;
		}
		Resting info = it->second;
		Sink sink { *this, id };
		size_t first_line = out_.size();
		auto result = info.book->replace(id, price, count, sink);
		// The R line goes before any trades the replace caused.
		out_.insert(out_.begin() + first_line, "R " + std::to_string(id) + (result == OrderBook::ReplaceResult::Rejected ? " R" : " A"));
		if(result != OrderBook::ReplaceResult::LostPlace)
			return;
		// Re-added as a new order: it may have traded before resting.
		where_.erase(id);
		if(info.book->contains(id))
			rested(info.side, id, info.instrument, price, count - sink.traded, *info.book);
	}

	void cancel(OrderId id)
	{
		auto it = where_.find(id);
		bool accepted = it != where_.end() && it->second.book->cancel(id);
		if(accepted)
			where_.erase(it);
		print("X " + std::to_string(id) + (accepted ? " A" : " R"));
	}

	// Runs one input line (formats above). Other lines are ignored.
	void command(const std::string& line)
	{
		std::istringstream in(line);
		std::string kind, instrument, type;
		OrderId id = 0;
		Price price = 0;
		Qty count = 0;
		in >> kind;
		if(kind == "C" && in >> id)
			cancel(id);
		else if(kind == "R" && in >> id >> price >> count)
			replace(id, price, count);
		else if((kind == "B" || kind == "S") && in >> id >> instrument >> price >> count)
		{
			Side side = kind == "B" ? Side::Buy : Side::Sell;
			in >> type;
			if(type == "MKT")
				market(side, id, instrument, count);
			else if(type == "IOC")
				ioc(side, id, instrument, price, count);
			else if(type == "FOK")
				fok(side, id, instrument, price, count);
			else
				order(side, id, instrument, price, count);
		}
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
	struct Resting
	{
		OrderBook* book;
		std::string instrument;
		Side side;
	};

	struct Sink
	{
		BookDriver& driver;
		OrderId incoming = 0;  // if set, count what this order traded
		Qty traded = 0;

		void executed(OrderId resting_id, OrderId new_id, uint32_t execution_id, Price price, Qty count)
		{
			if(new_id == incoming)
				traded += count;
			driver.print("E " + std::to_string(resting_id) + " " + std::to_string(new_id) + " " + std::to_string(execution_id) + " " + std::to_string(price) + " " + std::to_string(count));
		}

		void filled(OrderId resting_id) { driver.where_.erase(resting_id); }
	};

	void rested(Side side, OrderId id, const std::string& instrument, Price price, Qty count, OrderBook& book)
	{
		print((side == Side::Buy ? "B " : "S ") + std::to_string(id) + " " + instrument + " " + std::to_string(price) + " " + std::to_string(count));
		where_[id] = Resting { &book, instrument, side };
	}

	void killed(OrderId id, Qty count)
	{
		if(count > 0)
			print("K " + std::to_string(id) + " " + std::to_string(count));
	}

	void print(std::string line) { out_.push_back(std::move(line)); }

	std::unordered_map<std::string, OrderBook> books_;  // instrument -> book
	std::unordered_map<OrderId, Resting> where_;        // resting order -> where it is
	std::vector<std::string> out_;
};

#endif
