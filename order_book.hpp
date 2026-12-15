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
