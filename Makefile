# webserv — C++98 build system
#
#   all        build ./webserv
#   clean      remove objects and intermediate files
#   fclean     clean + remove the binary and reports
#   re         fclean + all
#   test-fast  unit tests
#   test       unit + integration tests
#   test-san   unit + integration under ASan/UBSan
#   check      full gate: build, no-relink, tests, compliance, valgrind
#   stress     fuzz, slowloris, 10 MB upload, RSS, signals, permissions
#   siege      short siege benchmark, gate 99.5% availability
#   dashboard  regenerate docs/dashboard.html from docs/progress.json
#   setup      install the git hooks

NAME         := webserv
CXX          ?= c++
CXXFLAGS     ?=
CPPFLAGS     := -Iheaders -D_POSIX_C_SOURCE=200809L
DEPFLAGS     := -MMD -MP
LDFLAGS      :=

# Strict warning set (decision D-14): conversions and C-style casts are errors.
STRICT_WARNINGS := -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast \
	-Wnon-virtual-dtor -Woverloaded-virtual -Wcast-align -Wcast-qual \
	-Wpointer-arith -Wfloat-equal -Wdouble-promotion -Wundef -Wpedantic
PROJECT_CXXFLAGS := -std=c++98 -Wall -Wextra -Werror $(STRICT_WARNINGS) $(CXXFLAGS)

BUILD_DIR    := build
OBJ_DIR      := $(BUILD_DIR)/obj
SRC_DIR      := srcs
UNIT_DIR     := tests/unit
UNIT_BIN     := $(BUILD_DIR)/unit_tests
UNIT_OBJ_DIR := $(BUILD_DIR)/unit-obj
REPORTS_DIR  := reports
PYTHON       ?= python3
VALGRIND     ?= valgrind

SRCS := $(shell find $(SRC_DIR) -name '*.cpp' | sort)
OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)
LIB_OBJS := $(filter-out $(OBJ_DIR)/main.o,$(OBJS))

UNIT_SRCS := $(shell find $(UNIT_DIR) -name '*.cpp' | sort)
UNIT_OBJS := $(patsubst $(UNIT_DIR)/%.cpp,$(UNIT_OBJ_DIR)/%.o,$(UNIT_SRCS))
UNIT_DEPS := $(UNIT_OBJS:.o=.d)

RM := rm -rf

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(PROJECT_CXXFLAGS) $(LDFLAGS) $(OBJS) -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(PROJECT_CXXFLAGS) $(CPPFLAGS) $(DEPFLAGS) -c $< -o $@

$(UNIT_OBJ_DIR)/%.o: $(UNIT_DIR)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(PROJECT_CXXFLAGS) $(CPPFLAGS) -I$(UNIT_DIR) $(DEPFLAGS) -c $< -o $@

$(UNIT_BIN): $(UNIT_OBJS) $(LIB_OBJS)
	$(CXX) $(PROJECT_CXXFLAGS) $(LDFLAGS) $(UNIT_OBJS) $(LIB_OBJS) -o $@

test-fast: $(UNIT_BIN)
	@mkdir -p $(REPORTS_DIR)
	@./$(UNIT_BIN) --json $(REPORTS_DIR)/unit.json

stress: all
	@$(PYTHON) tests/stress/run.py --root $(CURDIR) --reports $(REPORTS_DIR)

siege: all
	@bash tools/siege.sh

test: test-fast $(NAME)
	@if [ -f tests/integration/run.py ]; then \
		$(PYTHON) tests/integration/run.py --root $(CURDIR) \
			--reports $(REPORTS_DIR) --binary $(NAME); \
	else \
		echo "integration suite: not implemented yet (planned for phase 4)"; \
	fi

test-san:
	@$(MAKE) --no-print-directory BUILD_DIR=build/sanitize \
		NAME=build/sanitize/webserv \
		CXXFLAGS="-g -fno-omit-frame-pointer -fsanitize=address,undefined" \
		test

check: all check-relink test compliance style valgrind-smoke
	@echo "✓ check passed"

check-relink:
	@if ! $(MAKE) -q $(NAME); then \
		echo "✗ relink: $(NAME) is not up to date after a full build"; \
		exit 1; \
	fi
	@echo "✓ no relink"

valgrind-smoke: $(UNIT_BIN)
	@mkdir -p $(REPORTS_DIR)
	@rm -f $(REPORTS_DIR)/valgrind.log
	@if command -v $(VALGRIND) >/dev/null 2>&1; then \
		$(VALGRIND) --quiet --error-exitcode=1 --leak-check=full \
			--errors-for-leak-kinds=all ./$(UNIT_BIN) && \
			echo "valgrind clean" > $(REPORTS_DIR)/valgrind.log && \
			echo "✓ valgrind clean"; \
	else \
		echo "valgrind: not available, skipping"; \
	fi

compliance:
	@bash tools/compliance.sh

style:
	@bash tools/style_check.sh

dashboard:
	@$(PYTHON) tools/dashboard.py
	@echo "✓ docs/dashboard.html regenerated"

selfcheck:
	@$(PYTHON) tools/eval_selfcheck.py --root $(CURDIR) \
		--reports $(REPORTS_DIR) --progress docs/progress.json

setup:
	@mkdir -p .git/hooks
	@cp tools/hooks/pre-commit .git/hooks/pre-commit
	@chmod +x .git/hooks/pre-commit
	@echo "✓ pre-commit hook installed"

clean:
	@$(RM) $(BUILD_DIR)

fclean: clean
	@$(RM) $(NAME) $(REPORTS_DIR)

re: fclean all

.PHONY: all clean fclean re test test-fast test-san stress siege check \
	check-relink valgrind-smoke compliance style dashboard selfcheck setup

-include $(DEPS) $(UNIT_DEPS)
