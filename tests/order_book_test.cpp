// Unit tests for OrderBook. Run with: make test
//
// Most tests feed client-format lines through BookDriver and compare the
// output with what the engine should print (timestamps left out).

#include <sstream>
#include <string>

#include "book_driver.hpp"
#include "check.hpp"
#include "order_book.hpp"

// Runs every line of `input` and returns the output.
static std::string run(BookDriver& driver, const std::string& input)
{
	std::istringstream lines(input);
	std::string line;
	while(std::getline(lines, line))
		driver.command(line);
	return driver.take();
}

static std::string run(const std::string& input)
{
	BookDriver driver;
	return run(driver, input);
}

// ---- Examples from the assignment spec ----

TEST(spec_example1_full_match_against_two_orders)
{
	CHECK_EQ(run("S 123 GOOG 2700 10\n"
	             "S 124 GOOG 2701 25\n"
	             "B 125 GOOG 2705 30\n"),
	    "S 123 GOOG 2700 10\n"
	    "S 124 GOOG 2701 25\n"
	    "E 123 125 1 2700 10\n"
	    "E 124 125 1 2701 20\n");
}

TEST(spec_example2_partial_match_then_rest)
{
	CHECK_EQ(run("S 201 AMZN 3250 5\n"
	             "S 202 AMZN 3260 1\n"
	             "B 203 AMZN 3290 10\n"),
	    "S 201 AMZN 3250 5\n"
	    "S 202 AMZN 3260 1\n"
	    "E 201 203 1 3250 5\n"
	    "E 202 203 1 3260 1\n"
	    "B 203 AMZN 3290 4\n");
}

TEST(spec_example3_execution_id_counts_up)
{
	CHECK_EQ(run("B 301 KEKW 3250 500\n"
	             "S 302 KEKW 3200 1\n"
	             "S 303 KEKW 3200 5\n"
	             "S 304 KEKW 3200 5\n"),
	    "B 301 KEKW 3250 500\n"
	    "E 301 302 1 3250 1\n"
	    "E 301 303 2 3250 5\n"
	    "E 301 304 3 3250 5\n");
}

TEST(spec_example4_cancels)
{
	CHECK_EQ(run("B 125 GOOG 2705 30\n"
	             "S 202 AMZN 3260 1\n"
	             "C 125\n"
	             "C 125\n"
	             "S 124 GOOG 2701 25\n"
	             "B 203 AMZN 3290 10\n"
	             "C 202\n"
	             "C 203\n"),
	    "B 125 GOOG 2705 30\n"
	    "S 202 AMZN 3260 1\n"
	    "X 125 A\n"
	    "X 125 R\n"   // already cancelled
	    "S 124 GOOG 2701 25\n"
	    "E 202 203 1 3260 1\n"
	    "B 203 AMZN 3290 9\n"
	    "X 202 R\n"   // already filled
	    "X 203 A\n");
}

TEST(spec_example5_cancel_before_order_exists)
{
	CHECK_EQ(run("C 125\n"
	             "B 125 GOOG 2705 30\n"
	             "C 125\n"
	             "S 126 GOOG 2705 30\n"
	             "B 127 GOOG 2705 30\n"
	             "C 126\n"),
	    "X 125 R\n"
	    "B 125 GOOG 2705 30\n"
	    "X 125 A\n"
	    "S 126 GOOG 2705 30\n"
	    "E 126 127 1 2705 30\n"
	    "X 126 R\n");
}

// ---- Priority ----

TEST(better_price_wins_over_earlier_time)
{
	CHECK_EQ(run("S 1 GOOG 2000 1\n"
	             "S 2 GOOG 2000 1\n"
	             "S 3 GOOG 1000 1\n"
	             "S 4 GOOG 1000 1\n"
	             "B 5 GOOG 5000 4\n"),
	    "S 1 GOOG 2000 1\n"
	    "S 2 GOOG 2000 1\n"
	    "S 3 GOOG 1000 1\n"
	    "S 4 GOOG 1000 1\n"
	    "E 3 5 1 1000 1\n"
	    "E 4 5 1 1000 1\n"
	    "E 1 5 1 2000 1\n"
	    "E 2 5 1 2000 1\n");
}

TEST(sell_matches_highest_buy_first)
{
	CHECK_EQ(run("B 1 X 100 1\n"
	             "B 2 X 102 1\n"
	             "B 3 X 101 1\n"
	             "S 4 X 100 3\n"),
	    "B 1 X 100 1\n"
	    "B 2 X 102 1\n"
	    "B 3 X 101 1\n"
	    "E 2 4 1 102 1\n"
	    "E 3 4 1 101 1\n"
	    "E 1 4 1 100 1\n");
}

TEST(partially_filled_order_keeps_its_place)
{
	CHECK_EQ(run("B 1 X 100 10\n"
	             "B 2 X 100 10\n"
	             "S 3 X 100 4\n"
	             "S 4 X 100 10\n"),
	    "B 1 X 100 10\n"
	    "B 2 X 100 10\n"
	    "E 1 3 1 100 4\n"
	    "E 1 4 2 100 6\n"
	    "E 2 4 1 100 4\n");
}

TEST(no_trade_when_prices_do_not_cross)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "B 1 X 99 5\n"
	                     "S 2 X 100 5\n"),
	    "B 1 X 99 5\n"
	    "S 2 X 100 5\n");
	CHECK_EQ(driver.resting(), 2u);
}

TEST(instruments_do_not_match_each_other)
{
	CHECK_EQ(run("B 1 AAA 100 5\n"
	             "S 2 BBB 100 5\n"),
	    "B 1 AAA 100 5\n"
	    "S 2 BBB 100 5\n");
}

TEST(sweep_several_levels_then_rest_the_remainder)
{
	CHECK_EQ(run("S 1 X 100 2\n"
	             "S 2 X 101 2\n"
	             "S 3 X 105 2\n"
	             "B 4 X 101 10\n"
	             "B 5 X 105 1\n"),
	    "S 1 X 100 2\n"
	    "S 2 X 101 2\n"
	    "S 3 X 105 2\n"
	    "E 1 4 1 100 2\n"
	    "E 2 4 1 101 2\n"
	    "B 4 X 101 6\n"     // 105 is too expensive, so the rest of #4 waits
	    "E 3 5 1 105 1\n"); // #5 skips past #4 (a buy) to the sell at 105
}

// ---- Cancel ----

TEST(cancel_from_the_middle_of_a_level)
{
	CHECK_EQ(run("B 1 X 100 1\n"
	             "B 2 X 100 1\n"
	             "B 3 X 100 1\n"
	             "C 2\n"
	             "S 4 X 100 2\n"),
	    "B 1 X 100 1\n"
	    "B 2 X 100 1\n"
	    "B 3 X 100 1\n"
	    "X 2 A\n"
	    "E 1 4 1 100 1\n"
	    "E 3 4 1 100 1\n");
}

TEST(cancel_last_order_empties_the_level)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "B 1 X 100 1\n"
	                     "C 1\n"
	                     "S 2 X 100 1\n"),
	    "B 1 X 100 1\n"
	    "X 1 A\n"
	    "S 2 X 100 1\n");  // nothing left to match
	CHECK_EQ(driver.resting(), 1u);
}

TEST(cancel_unknown_order_is_rejected)
{
	CHECK_EQ(run("C 42\n"), "X 42 R\n");
}

TEST(cancel_partially_filled_order)
{
	CHECK_EQ(run("B 1 X 100 10\n"
	             "S 2 X 100 3\n"
	             "C 1\n"
	             "S 3 X 100 1\n"),
	    "B 1 X 100 10\n"
	    "E 1 2 1 100 3\n"
	    "X 1 A\n"
	    "S 3 X 100 1\n");
}

// ---- OrderBook directly ----

namespace
{
struct CountingSink
{
	int executions = 0;
	int fills = 0;
	void executed(OrderId, OrderId, uint32_t, Price, Qty) { ++executions; }
	void filled(OrderId) { ++fills; }
};
} // namespace

TEST(book_tracks_which_orders_are_resting)
{
	OrderBook book;
	CountingSink sink;
	CHECK_EQ(book.add(Side::Buy, 1, 100, 5, sink), 5u);
	CHECK(book.contains(1));
	CHECK_EQ(book.size(), 1u);

	CHECK_EQ(book.add(Side::Sell, 2, 100, 5, sink), 0u);  // fills #1 exactly
	CHECK(!book.contains(1));
	CHECK(!book.contains(2));
	CHECK_EQ(book.size(), 0u);
	CHECK_EQ(sink.executions, 1);
	CHECK_EQ(sink.fills, 1);

	CHECK(!book.cancel(1));
}

int main() { return run_all_tests(); }
