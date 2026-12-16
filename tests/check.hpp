// A very small test framework, so tests build with the course Makefile and
// need no libraries. To be replaced by GoogleTest when CMake arrives.
//
//   TEST(name) { CHECK(x > 0); CHECK_EQ(a, b); }
//   int main() { return run_all_tests(); }
//
// A failed check prints the file, line and, for CHECK_EQ, both values, then
// the test keeps going. The program exits 1 if any check failed.

#ifndef TESTS_CHECK_HPP
#define TESTS_CHECK_HPP

#include <cstdio>
#include <functional>
#include <iostream>
#include <vector>

namespace check
{
struct Test
{
	const char* name;
	std::function<void()> fn;
};

inline std::vector<Test>& tests()
{
	static std::vector<Test> all;
	return all;
}

inline int& failures()
{
	static int count = 0;
	return count;
}

struct Register
{
	Register(const char* name, std::function<void()> fn) { tests().push_back({ name, std::move(fn) }); }
};

template <typename A, typename B>
void check_eq(const A& a, const B& b, const char* a_text, const char* b_text, const char* file, int line)
{
	if(a == b)
		return;
	std::cout << "  FAIL " << file << ":" << line << ": " << a_text << " == " << b_text << "\n"
	          << "       left:  " << a << "\n"
	          << "       right: " << b << "\n";
	++failures();
}
} // namespace check

#define CHECK_CONCAT2(a, b) a##b
#define CHECK_CONCAT(a, b) CHECK_CONCAT2(a, b)

#define TEST(name)                                                                \
	static void name();                                                           \
	static check::Register CHECK_CONCAT(register_, name) { #name, name };          \
	static void name()

#define CHECK(cond)                                                                       \
	do                                                                                    \
	{                                                                                     \
		if(!(cond))                                                                       \
		{                                                                                 \
			std::cout << "  FAIL " << __FILE__ << ":" << __LINE__ << ": " << #cond << "\n"; \
			++check::failures();                                                          \
		}                                                                                 \
	} while(0)

#define CHECK_EQ(a, b) check::check_eq((a), (b), #a, #b, __FILE__, __LINE__)

inline int run_all_tests()
{
	int failed_tests = 0;
	for(const auto& test : check::tests())
	{
		int before = check::failures();
		test.fn();
		bool ok = check::failures() == before;
		if(!ok)
			++failed_tests;
		std::cout << (ok ? "ok    " : "FAILED") << " " << test.name << "\n";
	}
	std::cout << check::tests().size() - failed_tests << " passed, " << failed_tests << " failed\n";
	return failed_tests == 0 ? 0 : 1;
}

#endif
