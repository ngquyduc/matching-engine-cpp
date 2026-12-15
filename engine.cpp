#include <cstring>
#include <thread>

#include "engine.hpp"
#include "io.hpp"

void Engine::accept(ClientConnection connection)
{
	std::thread(&Engine::connection_thread, this, std::move(connection)).detach();
}

Engine::Instrument& Engine::instrument(const std::string& name)
{
	std::scoped_lock lock { instruments_mut };
	auto& slot = instruments[name];
	if(!slot)
		slot = std::make_unique<Instrument>();
	return *slot;
}

void Engine::add(Side side, const ClientCommand& input)
{
	size_t len = strnlen(input.instrument, sizeof(input.instrument));
	if(len == 0 || len == sizeof(input.instrument) || input.price == 0 || input.count == 0)
	{
		SyncCerr {} << "Invalid order " << input.order_id << std::endl;
		return;
	}
	std::string name(input.instrument, len);
	Instrument& inst = instrument(name);

	// Check and reserve the id in one step, so two threads can't both add it.
	{
		std::scoped_lock lock { orders_mut };
		if(!orders.emplace(input.order_id, &inst).second)
		{
			SyncCerr {} << "Duplicate order id " << input.order_id << std::endl;
			return;
		}
	}

	struct Sink
	{
		Engine& engine;

		void executed(OrderId resting_id, OrderId new_id, uint32_t execution_id, Price price, Qty count)
		{
			Output::OrderExecuted(resting_id, new_id, execution_id, price, count, getCurrentTimestamp());
		}

		void filled(OrderId resting_id)
		{
			std::scoped_lock lock { engine.orders_mut };
			engine.orders.erase(resting_id);
		}
	} sink { *this };

	std::scoped_lock lock { inst.mut };
	Qty left = inst.book.add(side, input.order_id, input.price, input.count, sink);
	if(left > 0)
	{
		Output::OrderAdded(input.order_id, name.c_str(), input.price, left, side == Side::Sell, getCurrentTimestamp());
	}
	else
	{
		// Fully filled on arrival: it never rests, so drop the reservation.
		std::scoped_lock orders_lock { orders_mut };
		orders.erase(input.order_id);
	}
}

void Engine::cancel(OrderId order_id)
{
	Instrument* inst = nullptr;
	{
		std::scoped_lock lock { orders_mut };
		auto it = orders.find(order_id);
		if(it != orders.end())
			inst = it->second;
	}
	if(!inst)
	{
		Output::OrderDeleted(order_id, false, getCurrentTimestamp());
		return;
	}

	std::scoped_lock lock { inst->mut };
	bool accepted = inst->book.cancel(order_id);
	if(accepted)
	{
		std::scoped_lock orders_lock { orders_mut };
		orders.erase(order_id);
	}
	Output::OrderDeleted(order_id, accepted, getCurrentTimestamp());
}

void Engine::connection_thread(ClientConnection connection)
{
	while(true)
	{
		ClientCommand input {};
		switch(connection.readInput(input))
		{
			case ReadResult::Error: SyncCerr {} << "Error reading input" << std::endl; return;
			case ReadResult::EndOfFile: return;
			case ReadResult::Success: break;
		}

		switch(input.type)
		{
			case input_buy: add(Side::Buy, input); break;
			case input_sell: add(Side::Sell, input); break;
			case input_cancel: cancel(input.order_id); break;
			default: SyncCerr {} << "Unknown command " << static_cast<int>(input.type) << std::endl; break;
		}
	}
}
