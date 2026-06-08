CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -g
VFLAGS  = --leak-check=full --error-exitcode=1 --track-origins=yes
SRC_DIR = src
SRCS    = $(wildcard $(SRC_DIR)/*.c)
OBJS    = $(SRCS:.c=.o)
TARGET  = minishell

.PHONY: all clean debug valgrind test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

debug:
	$(MAKE) CFLAGS="$(CFLAGS) -fsanitize=address,undefined"

valgrind: $(TARGET)
	valgrind $(VFLAGS) ./$(TARGET)

test: $(TARGET)
	@bash tests/run_tests.sh

clean:
	rm -f $(SRC_DIR)/*.o $(TARGET)
