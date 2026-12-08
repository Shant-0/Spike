CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -Iinclude
LDFLAGS = -pthread
TARGET  = spike
SRC     = $(wildcard src/*.c)

.PHONY: all clean run debug

all: $(TARGET)

$(TARGET): $(SRC) $(wildcard include/*.h)
	$(CC) $(CFLAGS) $(SRC) $(LDFLAGS) -o $@

run: $(TARGET)
	@mkdir -p data
	./$(TARGET)

debug:
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined $(SRC) $(LDFLAGS) -o $(TARGET)-debug

clean:
	rm -f $(TARGET) $(TARGET)-debug
