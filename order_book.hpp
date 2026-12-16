#ifndef ORDER_BOOK_HPP
#define ORDER_BOOK_HPP

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <unordered_map>

// Prices are whole numbers of ticks, never floating point.
using OrderId = uint32_t;
using Price = uint32_t;
using Qty = uint32_t;

enum class Side : uint8_t
{
	Buy,
	Sell
};

// Price-time priority book for one instrument. Not thread-safe.
//
// Each side is a map of price level -> FIFO queue, and an index maps every
// resting order id to its queue position, so cancel is O(log levels) and
// matching touches only the orders it fills.
//
// Events are reported to a Sink with:
//   executed(resting_id, new_id, execution_id, price, count)
//   filled(resting_id)   -- the resting order left the book fully filled
class OrderBook
{
public:
	// Matches the order against the other side and rests any remainder.
	// Returns the count left resting (0 if fully filled).
	// The caller must not reuse the id of an order that is still resting.
	template <typename Sink>
	Qty add(Side side, OrderId id, Price price, Qty count, Sink& sink)
	{
		assert(!contains(id) && "order id is already resting");
		if(side == Side::Buy)
		{
			count = match(asks_, id, count, [price](Price level) { return level <= price; }, sink);
			if(count > 0)
				rest(bids_, side, id, price, count);
		}
		else
		{
			count = match(bids_, id, count, [price](Price level) { return level >= price; }, sink);
			if(count > 0)
				rest(asks_, side, id, price, count);
		}
		return count;
	}

	// ---- New order types. Bodies are stubs: this is your part. ----
	// Tests: make test-order-types (tests/order_types_test.cpp).

	// Market order: matches at any price until it is filled or the other
	// side is empty. Never rests. Returns the count that was not filled.
	template <typename Sink>
	Qty market(Side side, OrderId id, Qty count, Sink& sink)
	{
		(void) side, (void) id, (void) sink;
		return count;  // TODO
	}

	// Immediate-or-cancel: like add(), but the part that does not fill right
	// away is dropped instead of resting. Returns the count that was not filled.
	template <typename Sink>
	Qty ioc(Side side, OrderId id, Price price, Qty count, Sink& sink)
	{
		(void) side, (void) id, (void) price, (void) sink;
		return count;  // TODO
	}

	// Fill-or-kill: if the whole count can fill now at `price` or better, it
	// trades like add(). Otherwise nothing happens at all (no trades).
	// Returns true if it filled.
	template <typename Sink>
	bool fok(Side side, OrderId id, Price price, Qty count, Sink& sink)
	{
		(void) side, (void) id, (void) price, (void) count, (void) sink;
		return false;  // TODO
	}

	enum class ReplaceResult
	{
		Rejected,   // unknown id, or new count is 0
		KeptPlace,  // same price, count not bigger: changed in place
		LostPlace,  // removed and added again as a new limit order
	};

	// Changes a resting order to `new_price` and `new_count` (the new count
	// still to fill). Same price and a count that is not bigger: keeps its
	// place in line. Anything else: goes to the back of the line at the new
	// price, and may trade right away like add(). The order keeps its id, and
	// its execution ids keep counting from where they were.
	template <typename Sink>
	ReplaceResult replace(OrderId id, Price new_price, Qty new_count, Sink& sink)
	{
		(void) id, (void) new_price, (void) new_count, (void) sink;
		return ReplaceResult::Rejected;  // TODO
	}

	bool cancel(OrderId id)
	{
		auto it = index_.find(id);
		if(it == index_.end())
			return false;
		if(it->second.side == Side::Buy)
			erase(bids_, it->second);
		else
			erase(asks_, it->second);
		index_.erase(it);
		return true;
	}

	bool contains(OrderId id) const { return index_.count(id) != 0; }
	size_t size() const { return index_.size(); }

private:
	struct Resting
	{
		OrderId id;
		Qty count;
		uint32_t executions;
	};
	using Queue = std::list<Resting>;

	struct Handle
	{
		Side side;
		Price price;
		Queue::iterator pos;
	};

	template <typename Levels, typename Crosses, typename Sink>
	Qty match(Levels& levels, OrderId new_id, Qty count, Crosses crosses, Sink& sink)
	{
		while(count > 0 && !levels.empty())
		{
			auto level = levels.begin();
			if(!crosses(level->first))
				break;
			Queue& queue = level->second;
			while(count > 0 && !queue.empty())
			{
				Resting& resting = queue.front();
				Qty qty = std::min(count, resting.count);
				count -= qty;
				resting.count -= qty;
				++resting.executions;
				sink.executed(resting.id, new_id, resting.executions, level->first, qty);
				if(resting.count == 0)
				{
					sink.filled(resting.id);
					index_.erase(resting.id);
					queue.pop_front();
				}
			}
			if(queue.empty())
				levels.erase(level);
		}
		return count;
	}

	template <typename Levels>
	void rest(Levels& levels, Side side, OrderId id, Price price, Qty count)
	{
		Queue& queue = levels[price];
		queue.push_back({ id, count, 0 });
		[[maybe_unused]] bool inserted = index_.emplace(id, Handle { side, price, std::prev(queue.end()) }).second;
		assert(inserted);
	}

	template <typename Levels>
	void erase(Levels& levels, const Handle& handle)
	{
		auto level = levels.find(handle.price);
		level->second.erase(handle.pos);
		if(level->second.empty())
			levels.erase(level);
	}

	std::map<Price, Queue, std::greater<>> bids_;
	std::map<Price, Queue, std::less<>> asks_;
	std::unordered_map<OrderId, Handle> index_;
};

#endif
