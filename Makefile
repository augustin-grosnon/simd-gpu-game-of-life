CXX         = g++
CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -mavx512f -mfma -ffast-math -funroll-loops -g3
DEBUG_FLAGS = -std=c++23 -O0 -Wall -Wextra -mavx512f -g -fsanitize=address -fsanitize=undefined
LDFLAGS     = -lGL -lGLEW -lglfw -ltbb

INCLUDE_DIRS := include include/core include/engine include/graphics include/game
SRC_DIRS     := src src/core src/engine src/graphics src/game
BUILDDIR      = build

INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))
SOURCES  := $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS  := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))
MAIN_SRC := src/main.cpp
NONMAIN_SOURCES := $(filter-out $(MAIN_SRC),$(SOURCES))
NONMAIN_OBJECTS := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(NONMAIN_SOURCES))
BENCH_SRCS := tools/bench/simBench.cpp
BENCH_BIN  := $(BUILDDIR)/sim-bench

NAME = game_of_life

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(NAME)

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR)
	@for dir in $(SRC_DIRS); do mkdir -p $(BUILDDIR)/$$dir; done

$(BUILDDIR)/%.o: %.cpp
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(EXTRA_DEFINES) $(INCLUDES) -c $< -o $@

$(NAME): $(OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(NAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directory"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binary $(NAME)"
	@rm -f $(NAME)

re: fclean all

debug: fclean
	@echo -e "$(YELLOW)[DEBUG]$(RESET) Building in debug mode"
	@$(MAKE) CXXFLAGS="$(DEBUG_FLAGS)" -s

build_bench: dirs $(BENCH_BIN)

$(BENCH_BIN): $(NONMAIN_OBJECTS) $(BENCH_SRCS)
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling bench $<"
	@$(CXX) $(CXXFLAGS) $(EXTRA_DEFINES) $(INCLUDES) $(NONMAIN_OBJECTS) $(BENCH_SRCS) -o $@ $(LDFLAGS)

run_bench:
	@echo -e "$(GREEN)[RUN]$(RESET) Running benchmark..."
	@python3 ./tools/bench/run_all.py

.PHONY: all clean fclean re dirs bench build_bench run_bench
