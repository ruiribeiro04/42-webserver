UNIT_SRCS	:= $(wildcard tests/unit/*.cpp)
UNIT_OBJS	:= $(UNIT_SRCS:%.cpp=$(BUILD)/%.o)
UNIT_BIN	:= $(BUILD)/unit_tests

SANITIZE	:= -g -fno-omit-frame-pointer -fsanitize=address,undefined
STRICT		:= -Wpedantic -Wshadow -Wconversion -Wsign-conversion \
	-Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual -Wcast-align \
	-Wcast-qual -Wpointer-arith -Wundef

$(UNIT_BIN): $(UNIT_OBJS) $(filter-out $(BUILD)/srcs/main.o,$(OBJS))
	$(CXX) $(CXXFLAGS) $^ -o $@

test-unit: $(UNIT_BIN)
	./$(UNIT_BIN)

test: test-unit $(NAME)
	python3 tests/integration.py ./$(NAME)

test-san:
	$(MAKE) BUILD=build-san NAME=build-san/webserv \
		CXXFLAGS="$(CXXFLAGS) $(SANITIZE)" test

strict:
	$(MAKE) BUILD=build-strict NAME=build-strict/webserv \
		CXXFLAGS="$(CXXFLAGS) $(STRICT)" build-strict/webserv

rules: $(NAME)
	bash tests/rules.sh ./$(NAME)

stress: $(NAME)
	python3 tests/stress.py ./$(NAME)

siege: $(NAME)
	bash tests/siege.sh ./$(NAME)

valgrind: $(NAME)
	python3 tests/integration.py ./$(NAME) --valgrind

.PHONY: test test-unit test-san strict rules stress siege valgrind

-include $(UNIT_OBJS:.o=.d)
