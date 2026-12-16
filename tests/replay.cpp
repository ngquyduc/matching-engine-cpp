// Reads client-format lines from stdin, runs them through OrderBook (single
// thread, no sockets), and prints what the engine would print, without
// timestamps. scripts/golden/replay_check.sh compares this with tests/golden/.
//
// Usage: build/replay < tests/basic-example1.in

#include <iostream>
#include <string>

#include "book_driver.hpp"

int main()
{
	std::ios::sync_with_stdio(false);
	BookDriver driver;
	std::string line;
	while(std::getline(std::cin, line))
	{
		driver.command(line);
		std::cout << driver.take();
	}
	return 0;
}
