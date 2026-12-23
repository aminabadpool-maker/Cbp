CC = gcc
CFLAGS = -std=c11 -O2 -Isrc -Wall -Wextra -Werror
LIBS = -lcurl
TARGET = cbp
SRCS = main.c src/http_curl.c src/json.c src/cli.c src/config.c
TEST_SRCS = tests/test_modules.c src/json.c src/cli.c

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LIBS)

asan: $(SRCS)
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined $(SRCS) -o $(TARGET)_asan $(LIBS)

test: $(TEST_SRCS)
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined $(TEST_SRCS) -o $(TARGET)_test
	./$(TARGET)_test
	rm -f $(TARGET)_test

clean:
	rm -f $(TARGET) $(TARGET)_asan $(TARGET)_test
.PHONY: test-cli
test-cli:
	bash tests/test_cli_integration.sh
.PHONY: ci
ci: test test-cli
