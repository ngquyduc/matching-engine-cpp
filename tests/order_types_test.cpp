// Tests for market, IOC, FOK and replace. Run with: make test-order-types
// Input and output line formats are listed at the top of book_driver.hpp.
// "K id n" means order id ended with n not filled.

#include <sstream>
#include <string>

#include "book_driver.hpp"
#include "check.hpp"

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

// ---- Market ----

TEST(market_buy_takes_any_price)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "S 1 X 100 2\n"
	                     "S 2 X 200 2\n"
	                     "B 3 X 0 3 MKT\n"),
	    "S 1 X 100 2\n"
	    "S 2 X 200 2\n"
	    "E 1 3 1 100 2\n"
	    "E 2 3 1 200 1\n");
	CHECK_EQ(driver.resting(), 1u);  // only what is left of #2
}

TEST(market_sell_takes_best_buys_first)
{
	CHECK_EQ(run("B 1 X 90 1\n"
	             "B 2 X 100 1\n"
	             "S 3 X 0 2 MKT\n"),
	    "B 1 X 90 1\n"
	    "B 2 X 100 1\n"
	    "E 2 3 1 100 1\n"
	    "E 1 3 1 90 1\n");
}

TEST(market_order_never_rests)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "S 1 X 100 2\n"
	                     "B 2 X 0 5 MKT\n"),
	    "S 1 X 100 2\n"
	    "E 1 2 1 100 2\n"
	    "K 2 3\n");
	CHECK_EQ(driver.resting(), 0u);
}

TEST(market_order_on_empty_side_fills_nothing)
{
	CHECK_EQ(run("B 1 X 0 5 MKT\n"), "K 1 5\n");
}

// ---- IOC (immediate or cancel) ----

TEST(ioc_fills_what_it_can_and_drops_the_rest)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "S 1 X 100 2\n"
	                     "S 2 X 105 2\n"
	                     "B 3 X 101 5 IOC\n"),
	    "S 1 X 100 2\n"
	    "S 2 X 105 2\n"
	    "E 1 3 1 100 2\n"
	    "K 3 3\n");                    // 105 is above the limit, so it stops
	CHECK_EQ(driver.resting(), 1u);  // #2 is still there, #3 did not rest
}

TEST(ioc_full_fill_drops_nothing)
{
	CHECK_EQ(run("S 1 X 100 5\n"
	             "B 2 X 100 5 IOC\n"),
	    "S 1 X 100 5\n"
	    "E 1 2 1 100 5\n");
}

TEST(ioc_with_no_match_drops_everything)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "S 1 X 100 5\n"
	                     "B 2 X 99 5 IOC\n"),
	    "S 1 X 100 5\n"
	    "K 2 5\n");
	CHECK_EQ(driver.resting(), 1u);
}

TEST(ioc_sell_side)
{
	CHECK_EQ(run("B 1 X 100 2\n"
	             "S 2 X 100 3 IOC\n"),
	    "B 1 X 100 2\n"
	    "E 1 2 1 100 2\n"
	    "K 2 1\n");
}

// ---- FOK (fill or kill) ----

TEST(fok_fills_across_levels_when_there_is_enough)
{
	CHECK_EQ(run("S 1 X 100 2\n"
	             "S 2 X 101 3\n"
	             "B 3 X 101 5 FOK\n"),
	    "S 1 X 100 2\n"
	    "S 2 X 101 3\n"
	    "E 1 3 1 100 2\n"
	    "E 2 3 1 101 3\n");
}

TEST(fok_without_enough_does_nothing_at_all)
{
	CHECK_EQ(run("S 1 X 100 2\n"
	             "B 2 X 100 5 FOK\n"
	             "B 3 X 100 2\n"),
	    "S 1 X 100 2\n"
	    "K 2 5\n"
	    "E 1 3 1 100 2\n");  // execution id 1: #2 did not trade with #1
}

TEST(fok_counts_only_prices_within_its_limit)
{
	CHECK_EQ(run("S 1 X 100 2\n"
	             "S 2 X 105 10\n"
	             "B 3 X 101 5 FOK\n"),
	    "S 1 X 100 2\n"
	    "S 2 X 105 10\n"
	    "K 3 5\n");
}

TEST(fok_exact_quantity_fills)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "B 1 X 100 3\n"
	                     "B 2 X 100 2\n"
	                     "S 3 X 100 5 FOK\n"),
	    "B 1 X 100 3\n"
	    "B 2 X 100 2\n"
	    "E 1 3 1 100 3\n"
	    "E 2 3 1 100 2\n");
	CHECK_EQ(driver.resting(), 0u);
}

// ---- Replace ----

TEST(replace_smaller_count_keeps_place)
{
	CHECK_EQ(run("B 1 X 100 10\n"
	             "B 2 X 100 10\n"
	             "R 1 100 4\n"
	             "S 3 X 100 5\n"),
	    "B 1 X 100 10\n"
	    "B 2 X 100 10\n"
	    "R 1 A\n"
	    "E 1 3 1 100 4\n"   // #1 is still first, now with 4
	    "E 2 3 1 100 1\n");
}

TEST(replace_same_count_keeps_place)
{
	CHECK_EQ(run("B 1 X 100 10\n"
	             "B 2 X 100 10\n"
	             "R 1 100 10\n"
	             "S 3 X 100 1\n"),
	    "B 1 X 100 10\n"
	    "B 2 X 100 10\n"
	    "R 1 A\n"
	    "E 1 3 1 100 1\n");
}

TEST(replace_bigger_count_goes_to_the_back)
{
	CHECK_EQ(run("B 1 X 100 10\n"
	             "B 2 X 100 10\n"
	             "R 1 100 15\n"
	             "S 3 X 100 12\n"),
	    "B 1 X 100 10\n"
	    "B 2 X 100 10\n"
	    "R 1 A\n"
	    "B 1 X 100 15\n"
	    "E 2 3 1 100 10\n"  // #2 is first now
	    "E 1 3 1 100 2\n");
}

TEST(replace_new_price_moves_to_that_level)
{
	CHECK_EQ(run("B 1 X 100 5\n"
	             "B 2 X 100 5\n"
	             "R 1 101 5\n"
	             "S 3 X 100 6\n"),
	    "B 1 X 100 5\n"
	    "B 2 X 100 5\n"
	    "R 1 A\n"
	    "B 1 X 101 5\n"
	    "E 1 3 1 101 5\n"   // 101 is now the best buy price
	    "E 2 3 1 100 1\n");
}

TEST(replace_lower_price_goes_behind_orders_already_there)
{
	CHECK_EQ(run("B 1 X 99 5\n"
	             "B 2 X 100 5\n"
	             "R 2 99 5\n"
	             "S 3 X 99 6\n"),
	    "B 1 X 99 5\n"
	    "B 2 X 100 5\n"
	    "R 2 A\n"
	    "B 2 X 99 5\n"
	    "E 1 3 1 99 5\n"
	    "E 2 3 1 99 1\n");
}

TEST(replace_can_trade_right_away)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "S 1 X 105 3\n"
	                     "B 2 X 100 5\n"
	                     "R 2 105 5\n"),
	    "S 1 X 105 3\n"
	    "B 2 X 100 5\n"
	    "R 2 A\n"
	    "E 1 2 1 105 3\n"
	    "B 2 X 105 2\n");
	CHECK_EQ(driver.resting(), 1u);
}

TEST(replace_that_fully_fills_leaves_nothing_resting)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "S 1 X 105 5\n"
	                     "B 2 X 100 5\n"
	                     "R 2 105 5\n"
	                     "C 2\n"),
	    "S 1 X 105 5\n"
	    "B 2 X 100 5\n"
	    "R 2 A\n"
	    "E 1 2 1 105 5\n"
	    "X 2 R\n");
	CHECK_EQ(driver.resting(), 0u);
}

TEST(replace_keeps_counting_execution_ids)
{
	CHECK_EQ(run("B 1 X 100 10\n"
	             "S 2 X 100 3\n"
	             "R 1 100 20\n"
	             "S 3 X 100 1\n"),
	    "B 1 X 100 10\n"
	    "E 1 2 1 100 3\n"
	    "R 1 A\n"
	    "B 1 X 100 20\n"
	    "E 1 3 2 100 1\n");  // second execution of #1
}

TEST(replace_unknown_or_filled_order_is_rejected)
{
	CHECK_EQ(run("R 9 100 5\n"
	             "B 1 X 100 5\n"
	             "S 2 X 100 5\n"
	             "R 1 100 5\n"),
	    "R 9 R\n"
	    "B 1 X 100 5\n"
	    "E 1 2 1 100 5\n"
	    "R 1 R\n");
}

TEST(replace_to_zero_is_rejected_and_order_stays)
{
	BookDriver driver;
	CHECK_EQ(run(driver, "B 1 X 100 5\n"
	                     "R 1 100 0\n"
	                     "S 2 X 100 5\n"),
	    "B 1 X 100 5\n"
	    "R 1 R\n"
	    "E 1 2 1 100 5\n");  // use cancel to remove an order
}

int main() { return run_all_tests(); }
