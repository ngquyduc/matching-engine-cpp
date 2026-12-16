CC = clang
CXX = clang++

CFLAGS := $(CFLAGS) -g -O3 -Wall -Wextra -pedantic -Werror -std=c18 -pthread
CXXFLAGS := $(CXXFLAGS) -g -O3 -Wall -Wextra -pedantic -Werror -std=c++20 -pthread

BUILDDIR = build

SRCS = main.cpp engine.cpp io.cpp

all: engine client

engine: $(SRCS:%=$(BUILDDIR)/%.o)
	$(LINK.cc) $^ $(LOADLIBES) $(LDLIBS) -o $@

client: $(BUILDDIR)/client.cpp.o
	$(LINK.cc) $^ $(LOADLIBES) $(LDLIBS) -o $@

# make test: unit tests, then OrderBook replay, then the real engine over sockets.
.PHONY: test
test: engine client $(BUILDDIR)/order_book_test $(BUILDDIR)/replay
	./$(BUILDDIR)/order_book_test
	scripts/golden/replay_check.sh
	scripts/golden/check.sh

TEST_HEADERS = order_book.hpp tests/check.hpp tests/book_driver.hpp

$(BUILDDIR)/order_book_test: tests/order_book_test.cpp $(TEST_HEADERS) | $(BUILDDIR)
	$(CXX) $(CXXFLAGS) -I. $< -o $@

# Tests for market, IOC, FOK and replace. Kept out of `make test` until the
# order types are written; then add it there.
.PHONY: test-order-types
test-order-types: $(BUILDDIR)/order_types_test
	./$(BUILDDIR)/order_types_test

$(BUILDDIR)/order_types_test: tests/order_types_test.cpp $(TEST_HEADERS) | $(BUILDDIR)
	$(CXX) $(CXXFLAGS) -I. $< -o $@

$(BUILDDIR)/replay: tests/replay.cpp $(TEST_HEADERS) | $(BUILDDIR)
	$(CXX) $(CXXFLAGS) -I. $< -o $@

.PHONY: clean
clean:
	rm -rf $(BUILDDIR)
	rm -f client engine

DEPFLAGS = -MT $@ -MMD -MP -MF $(BUILDDIR)/$<.d
COMPILE.cpp = $(CXX) $(DEPFLAGS) $(CXXFLAGS) $(CPPFLAGS) $(TARGET_ARCH) -c

$(BUILDDIR)/%.cpp.o: %.cpp | $(BUILDDIR)
	$(COMPILE.cpp) $(OUTPUT_OPTION) $<

$(BUILDDIR): ; @mkdir -p $@

DEPFILES := $(SRCS:%=$(BUILDDIR)/%.d) $(BUILDDIR)/client.cpp.d

-include $(DEPFILES)
