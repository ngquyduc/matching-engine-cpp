#ifndef ENGINE_HPP
#define ENGINE_HPP

#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "io.hpp"
#include "order_book.hpp"

class Engine
{
public:
	void accept(ClientConnection conn);

private:
	struct Instrument
	{
		std::mutex mut;
		OrderBook book;
	};

	void connection_thread(ClientConnection conn);
	void add(Side side, const ClientCommand& input);
	void cancel(OrderId order_id);
	Instrument& instrument(const std::string& name);

	// Lock order: an Instrument's mut before orders_mut. instruments_mut is
	// never held while taking either of the others.
	std::mutex instruments_mut;
	std::unordered_map<std::string, std::unique_ptr<Instrument>> instruments;

	std::mutex orders_mut;
	// Orders that are resting, or being added right now -> their instrument.
	std::unordered_map<OrderId, Instrument*> orders;
};

inline std::chrono::microseconds::rep getCurrentTimestamp() noexcept
{
	return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

#endif
